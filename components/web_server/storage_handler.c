/**
 * @author Jaya Satish
 *
 *@copyright Copyright (c) 2023
 *Licensed under MIT
 *
 */
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <esp_log.h>
#include <cJSON.h>
#include <lwip/inet.h>
#include <nvs.h>
#include "cmd_nvs.h"
#include "auth_handler.h"
#include "router_globals.h"
#include "request_handler.h"
#include "initialization.h"
#include "utils.h"
#include "mac_filter.h"

static const char *TAG = "url_handler/storage_handler";

typedef enum {
    STR_PLAIN = 0,
    STR_IP_OPTIONAL,
    STR_IP_REQUIRED,
} str_param_kind_t;

static const cJSON *get_json_field(const cJSON *root, const char *key, const char *fallback_key)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(root, key);
    if (item == NULL && fallback_key != NULL)
    {
        item = cJSON_GetObjectItemCaseSensitive(root, fallback_key);
    }
    return item;
}

static void save_str_param(nvs_handle_t handle, const cJSON *root,
                           const char *param_key, const char *fallback_key,
                           const char *nvs_key, char **target,
                           str_param_kind_t kind, bool *ok)
{
    const cJSON *item = get_json_field(root, param_key, fallback_key);
    if (!cJSON_IsString(item) || item->valuestring == NULL)
    {
        return;
    }

    char *val = strdup(item->valuestring);
    if (val == NULL)
    {
        *ok = false;
        return;
    }

    if (kind == STR_IP_OPTIONAL && val[0] == '\0')
    {
        *target = val;
        if (nvs_set_str(handle, nvs_key, "") != ESP_OK)
        {
            *ok = false;
        }
        return;
    }

    if (kind != STR_PLAIN && strcmp(val, "default") != 0 && !is_valid_ip(val))
    {
        ESP_LOGE(TAG, "Invalid IP for %s: %s", nvs_key, val);
        free(val);
        *ok = false;
        return;
    }

    *target = val;
    if (strcmp(nvs_key, "custom_dns_ip") == 0 && strcmp(val, "default") == 0)
    {
        return;
    }

    esp_err_t err = nvs_set_str(handle, nvs_key, val);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "NVS set str %s failed (%s)", nvs_key, esp_err_to_name(err));
        *ok = false;
    }
}

static void save_int_param(nvs_handle_t handle, const cJSON *root,
                           const char *param_key, const char *nvs_key,
                           int *target, bool *ok)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(root, param_key);
    if (item == NULL)
    {
        return;
    }
    if (cJSON_IsNumber(item))
    {
        *target = item->valueint;
    }
    else if (cJSON_IsString(item) && item->valuestring != NULL)
    {
        *target = atoi(item->valuestring);
    }
    else
    {
        return;
    }
    esp_err_t err = nvs_set_i32(handle, nvs_key, *target);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "NVS set i32 %s failed (%s)", nvs_key, esp_err_to_name(err));
        *ok = false;
    }
}

static void save_bool_param(nvs_handle_t handle, const cJSON *root,
                            const char *param_key, const char *nvs_key,
                            bool *target, bool *ok)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(root, param_key);
    if (item == NULL)
    {
        return;
    }
    if (cJSON_IsBool(item))
    {
        *target = cJSON_IsTrue(item);
    }
    else if (cJSON_IsString(item) && item->valuestring != NULL)
    {
        *target = str_to_bool(item->valuestring);
    }
    else
    {
        return;
    }
    esp_err_t err = nvs_set_i32(handle, nvs_key, bool_to_int(*target));
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "NVS set bool %s failed (%s)", nvs_key, esp_err_to_name(err));
        *ok = false;
    }
}

//-----------------------------------------------------------------------------
esp_err_t save_settings_data_handler(httpd_req_t *req)
{
    if (req->content_len <= 0 || req->content_len > 2048)
    {
        return httpd_resp_send(req, "false", HTTPD_RESP_USE_STRLEN);
    }

    char *body = malloc(req->content_len + 1);
    if (body == NULL)
    {
        return ESP_ERR_NO_MEM;
    }

    int received = 0;
    while (received < req->content_len)
    {
        int ret = httpd_req_recv(req, body + received, req->content_len - received);
        if (ret <= 0)
        {
            if (ret == HTTPD_SOCK_ERR_TIMEOUT)
            {
                continue;
            }
            free(body);
            return httpd_resp_send(req, "false", HTTPD_RESP_USE_STRLEN);
        }
        received += ret;
    }
    body[received] = '\0';

    cJSON *root = cJSON_Parse(body);
    free(body);
    if (!cJSON_IsObject(root))
    {
        cJSON_Delete(root);
        return httpd_resp_send(req, "false", HTTPD_RESP_USE_STRLEN);
    }

    nvs_handle_t handle;
    esp_err_t err = nvs_open(PARAM_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "NVS open failed (%s)", esp_err_to_name(err));
        cJSON_Delete(root);
        return httpd_resp_send(req, "false", HTTPD_RESP_USE_STRLEN);
    }

    bool valid_query = true;
    save_str_param(handle, root, "ssid", NULL, "ssid", &ssid, STR_PLAIN, &valid_query);
    save_str_param(handle, root, "password", NULL, "passwd", &passwd, STR_PLAIN, &valid_query);
    save_str_param(handle, root, "ent_username", NULL, "ent_username", &ent_username, STR_PLAIN, &valid_query);
    save_str_param(handle, root, "ent_identity", "ent_password", "ent_identity", &ent_identity, STR_PLAIN, &valid_query);
    save_str_param(handle, root, "apSsid", NULL, "ap_ssid", &ap_ssid, STR_PLAIN, &valid_query);
    save_str_param(handle, root, "apPassword", NULL, "ap_passwd", &ap_passwd, STR_PLAIN, &valid_query);

    save_str_param(handle, root, "staticIP", NULL, "static_ip", &static_ip, STR_IP_OPTIONAL, &valid_query);
    save_str_param(handle, root, "subnetMask", NULL, "subnet_mask", &subnet_mask, STR_IP_OPTIONAL, &valid_query);
    save_str_param(handle, root, "gateway", "gateWay", "gateway_addr", &gateway_addr, STR_IP_OPTIONAL, &valid_query);
    save_str_param(handle, root, "apIP", NULL, "ap_ip", &ap_ip, STR_IP_REQUIRED, &valid_query);
    save_str_param(handle, root, "dnsIP", NULL, "custom_dns_ip", &customDNSip, STR_IP_OPTIONAL, &valid_query);

    save_str_param(handle, root, "adminUsername", NULL, "auth_username", &authUsername, STR_PLAIN, &valid_query);
    save_str_param(handle, root, "adminPassword", NULL, "auth_password", &authPass, STR_PLAIN, &valid_query);
    save_str_param(handle, root, "hostname", NULL, "hostname", &hostname, STR_PLAIN, &valid_query);
    auth_info.username = authUsername;
    auth_info.password = authPass;

    save_int_param(handle, root, "maxLoginAttempts", "max_attempts", &max_login_attempts, &valid_query);
    save_int_param(handle, root, "blockingTimeMin", "lockout_min", &lock_out_time_minutes, &valid_query);
    save_int_param(handle, root, "watchdogSec", "watchdog_sec", &watchdog_sec, &valid_query);
    save_int_param(handle, root, "rebootHours", "reboot_hours", &reboot_hours, &valid_query);
    save_int_param(handle, root, "txPower", "tx_power", &tx_power, &valid_query);
    save_int_param(handle, root, "apBandwidth", "ap_bw", &ap_bandwidth, &valid_query);
    reboot_hours = (reboot_hours < 0) ? 0 : (reboot_hours > 720 ? 720 : reboot_hours);
    tx_power = (tx_power < 8 || tx_power > 84) ? 80 : tx_power;
    ap_bandwidth = (ap_bandwidth == 40) ? 40 : 20;

    save_bool_param(handle, root, "randMacAp", "randomize_mac", &IsRandomizeMacEnable, &valid_query);
    save_bool_param(handle, root, "CustomDns", "custom_dns", &IsCustomDnsEnable, &valid_query);
    save_bool_param(handle, root, "ledEnable", "led_enable", &IsLedEnable, &valid_query);
    save_bool_param(handle, root, "webServer", "web_server", &IsWebServerEnable, &valid_query);
    save_bool_param(handle, root, "darkMode", "dark_mode", &IsDarkModeEnable, &valid_query);
    save_bool_param(handle, root, "macFilterEnable", "mac_Filter", &IsMacFilterEnable, &valid_query);
    save_bool_param(handle, root, "apHidden", "ap_hidden", &IsApHidden, &valid_query);

    const cJSON *mac_add = cJSON_GetObjectItemCaseSensitive(root, "add_mac_address");
    if (cJSON_IsString(mac_add) && mac_add->valuestring != NULL)
    {
        store_mac_address_in_nvs(mac_add->valuestring);
        refresh_mac_filter();
    }

    const cJSON *mac_rem = cJSON_GetObjectItemCaseSensitive(root, "remove_mac_address");
    if (cJSON_IsString(mac_rem) && mac_rem->valuestring != NULL)
    {
        remove_mac_address_from_nvs(mac_rem->valuestring);
        refresh_mac_filter();
    }

    const cJSON *flt_type = cJSON_GetObjectItemCaseSensitive(root, "filter_list_type");
    if (cJSON_IsString(flt_type) && flt_type->valuestring != NULL)
    {
        IsAllowList = word_check(flt_type->valuestring, "Allow");
        if (nvs_set_i32(handle, "Is_allow_list", bool_to_int(IsAllowList)) != ESP_OK)
        {
            valid_query = false;
        }
        refresh_mac_filter();
    }

    esp_err_t commit_err = valid_query ? nvs_commit(handle) : ESP_FAIL;
    nvs_close(handle);
    cJSON_Delete(root);
    return httpd_resp_send(req, (valid_query && commit_err == ESP_OK) ? "true" : "false", HTTPD_RESP_USE_STRLEN);
}

//-----------------------------------------------------------------------------
esp_err_t save_portmap_data_handler(httpd_req_t *req)
{
    size_t query_buf_len = httpd_req_get_url_query_len(req) + 1;
    char *query_buf = malloc(query_buf_len);
    if (query_buf == NULL)
    {
        return ESP_ERR_NO_MEM;
    }

    if (httpd_req_get_url_query_str(req, query_buf, query_buf_len) != ESP_OK)
    {
        free(query_buf);
        return httpd_resp_send(req, "false", HTTPD_RESP_USE_STRLEN);
    }

    char action[16] = {0};
    char proto_str[8] = {0};
    char ext_port_str[16] = {0};
    char int_ip_str[32] = {0};
    char int_port_str[16] = {0};

    httpd_query_key_value(query_buf, "action", action, sizeof(action));
    httpd_query_key_value(query_buf, "proto", proto_str, sizeof(proto_str));
    httpd_query_key_value(query_buf, "extPort", ext_port_str, sizeof(ext_port_str));
    httpd_query_key_value(query_buf, "intIp", int_ip_str, sizeof(int_ip_str));
    httpd_query_key_value(query_buf, "intPort", int_port_str, sizeof(int_port_str));
    free(query_buf);

    uint8_t proto;
    if (strcasecmp(proto_str, "TCP") == 0)
    {
        proto = PROTO_TCP;
    }
    else if (strcasecmp(proto_str, "UDP") == 0)
    {
        proto = PROTO_UDP;
    }
    else
    {
        return httpd_resp_send(req, "false", HTTPD_RESP_USE_STRLEN);
    }

    int ext_port = atoi(ext_port_str);
    if (ext_port < 1 || ext_port > 65535)
    {
        return httpd_resp_send(req, "false", HTTPD_RESP_USE_STRLEN);
    }

    esp_err_t err = ESP_FAIL;
    if (strcmp(action, "add") == 0)
    {
        int int_port = atoi(int_port_str);
        if (int_port >= 1 && int_port <= 65535 && is_valid_ip(int_ip_str))
        {
            err = add_portmap(proto, (uint16_t)ext_port, ipaddr_addr(int_ip_str), (uint16_t)int_port);
        }
    }
    else if (strcmp(action, "del") == 0)
    {
        err = del_portmap(proto, (uint16_t)ext_port);
    }

    return httpd_resp_send(req, (err == ESP_OK) ? "true" : "false", HTTPD_RESP_USE_STRLEN);
}

//-----------------------------------------------------------------------------
esp_err_t kick_client_data_handler(httpd_req_t *req)
{
    size_t query_buf_len = httpd_req_get_url_query_len(req) + 1;
    char *query_buf = malloc(query_buf_len);
    if (query_buf == NULL)
    {
        return ESP_ERR_NO_MEM;
    }

    esp_err_t err = ESP_FAIL;
    if (httpd_req_get_url_query_str(req, query_buf, query_buf_len) == ESP_OK)
    {
        char mac_param[48] = {0};
        if (httpd_query_key_value(query_buf, "mac", mac_param, sizeof(mac_param)) == ESP_OK)
        {
            char *mac = url_decode(mac_param);
            if (mac != NULL)
            {
                err = kick_client_by_mac(mac);
                free(mac);
            }
        }
    }
    free(query_buf);
    return httpd_resp_send(req, (err == ESP_OK) ? "true" : "false", HTTPD_RESP_USE_STRLEN);
}
