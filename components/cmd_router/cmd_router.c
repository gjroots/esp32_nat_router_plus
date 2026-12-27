/* The CLI commands of the router

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/

#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include "esp_log.h"
#include "esp_console.h"
#include "esp_system.h"
#include "argtable3/argtable3.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#include "nvs.h"
#include "esp_wifi.h"

#include "lwip/ip4_addr.h"
#if !IP_NAPT
#error "IP_NAPT must be defined"
#endif
#include "lwip/lwip_napt.h"

#include "router_globals.h"
#include "cmd_router.h"

#ifdef CONFIG_FREERTOS_USE_STATS_FORMATTING_FUNCTIONS
#define WITH_TASKS_INFO 1
#endif

static const char *TAG = "cmd_router";

static void register_set_sta(void);
static void register_set_sta_static(void);
static void register_set_ap(void);
static void register_set_ap_hidden(void);
static void register_set_ap_ip(void);
static void register_set_hostname(void);
static void register_set_watchdog(void);
static void register_set_reboot_hours(void);
static void register_set_tx_power(void);
static void register_set_ap_bw(void);
static void register_set_led_gpio(void);
static void register_set_mac_cmds(void);
static void register_set_ap_dns(void);
static void register_kick(void);
static void register_show(void);
static void register_portmap(void);

static esp_err_t save_nvs_kv_pairs(const char *const keys[], const char *const vals[], size_t count)
{
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(PARAM_NAMESPACE, NVS_READWRITE, &nvs);
    if (err != ESP_OK) {
        return err;
    }
    for (size_t i = 0; i < count && err == ESP_OK; i++) {
        err = nvs_set_str(nvs, keys[i], vals[i]);
    }
    if (err == ESP_OK) {
        err = nvs_commit(nvs);
    }
    nvs_close(nvs);
    return err;
}

static esp_err_t save_nvs_str_val(const char *key, const char *val)
{
    return save_nvs_kv_pairs(&key, &val, 1);
}

static esp_err_t save_nvs_i32_val(const char *key, int32_t val)
{
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(PARAM_NAMESPACE, NVS_READWRITE, &nvs);
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_set_i32(nvs, key, val);
    if (err == ESP_OK) {
        err = nvs_commit(nvs);
    }
    nvs_close(nvs);
    return err;
}

esp_err_t kick_client_by_mac(const char *mac_str)
{
    unsigned int b[6];
    if (mac_str == NULL || sscanf(mac_str, "%02x:%02x:%02x:%02x:%02x:%02x",
                                  &b[0], &b[1], &b[2], &b[3], &b[4], &b[5]) != 6) {
        return ESP_ERR_INVALID_ARG;
    }
    uint8_t mac[6];
    for (int i = 0; i < 6; i++) {
        mac[i] = (uint8_t)b[i];
    }
    uint16_t aid = 0;
    esp_err_t err = esp_wifi_ap_get_sta_aid(mac, &aid);
    if (err != ESP_OK) {
        return err;
    }
    return esp_wifi_deauth_sta(aid);
}

void preprocess_string(char* str)
{
    char *p, *q;

    for (p = q = str; *p != 0; p++)
    {
        if (*(p) == '%' && *(p + 1) != 0 && *(p + 2) != 0)
        {
            // quoted hex
            uint8_t a;
            p++;
            if (*p <= '9')
                a = *p - '0';
            else
                a = toupper((unsigned char)*p) - 'A' + 10;
            a <<= 4;
            p++;
            if (*p <= '9')
                a += *p - '0';
            else
                a += toupper((unsigned char)*p) - 'A' + 10;
            *q++ = a;
        } else {
            *q++ = *p;
        }
    }
    *q = '\0';
}

esp_err_t get_config_param_str(char* name, char** param)
{
    nvs_handle_t nvs;

    esp_err_t err = nvs_open(PARAM_NAMESPACE, NVS_READONLY, &nvs);
    if (err != ESP_OK) {
        return err;
    }
    size_t len;
    if ((err = nvs_get_str(nvs, name, NULL, &len)) == ESP_OK) {
        *param = (char *)malloc(len);
        if (*param == NULL) {
            nvs_close(nvs);
            return ESP_ERR_NO_MEM;
        }
        err = nvs_get_str(nvs, name, *param, &len);
        if (err == ESP_OK) {
            ESP_LOGI(TAG, "%s %s", name, *param);
        }
    }
    nvs_close(nvs);
    return err;
}

esp_err_t get_config_param_int(char* name, int* param)
{
    nvs_handle_t nvs;

    esp_err_t err = nvs_open(PARAM_NAMESPACE, NVS_READONLY, &nvs);
    if (err != ESP_OK) {
        return err;
    }
    if ((err = nvs_get_i32(nvs, name, (int32_t*)(param))) == ESP_OK) {
        ESP_LOGI(TAG, "%s %d", name, *param);
    }
    nvs_close(nvs);
    return err;
}

esp_err_t get_config_param_blob(char* name, uint8_t* blob,  size_t blob_len)
{
    nvs_handle_t nvs;

    esp_err_t err = nvs_open(PARAM_NAMESPACE, NVS_READONLY, &nvs);
    if (err != ESP_OK) {
        return err;
    }
    size_t len;
    if ((err = nvs_get_blob(nvs, name, NULL, &len)) == ESP_OK) {
        if (len != blob_len) {
            nvs_close(nvs);
            return ESP_ERR_NVS_INVALID_LENGTH;
        }
        err = nvs_get_blob(nvs, name, blob, &len);
        if (err == ESP_OK) {
            ESP_LOGI(TAG, "%s: %d", name, len);
        }
    }
    nvs_close(nvs);
    return err;
}

static int reset_config(int argc, char **argv)
{
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(PARAM_NAMESPACE, NVS_READWRITE, &nvs);
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_erase_all(nvs);
    if (err == ESP_OK) {
        err = nvs_commit(nvs);
    }
    nvs_close(nvs);
    if (err == ESP_OK) {
        printf("Router configuration erased. Restarting...\n");
        esp_restart();
    }
    return err;
}

static void register_reset_config(void)
{
    const esp_console_cmd_t cmd = {
        .command = "reset",
        .help = "Erase saved router settings and restart",
        .hint = NULL,
        .func = &reset_config,
    };
    ESP_ERROR_CHECK(esp_console_cmd_register(&cmd));
}

void register_router(void)
{
    register_set_sta();
    register_set_sta_static();
    register_set_ap();
    register_set_ap_hidden();
    register_set_ap_ip();
    register_set_hostname();
    register_set_watchdog();
    register_set_reboot_hours();
    register_set_tx_power();
    register_set_ap_bw();
    register_set_led_gpio();
    register_set_mac_cmds();
    register_set_ap_dns();
    register_kick();
    register_portmap();
    register_show();
    register_reset_config();
}

/** Arguments used by 'set_sta' function */
static struct {
    struct arg_str* ssid;
    struct arg_str* password;
    struct arg_str* ent_username;
    struct arg_str* ent_identity;
    struct arg_end* end;
} set_sta_arg;

/* 'set_sta' command */
int set_sta(int argc, char **argv)
{
    if (arg_parse(argc, argv, (void **) &set_sta_arg) != 0) {
        arg_print_errors(stderr, set_sta_arg.end, argv[0]);
        return 1;
    }

    preprocess_string((char*)set_sta_arg.ssid->sval[0]);
    preprocess_string((char*)set_sta_arg.password->sval[0]);

    const char *keys[] = {"ssid", "passwd", "ent_username", "ent_identity"};
    const char *vals[] = {
        set_sta_arg.ssid->sval[0],
        set_sta_arg.password->sval[0],
        set_sta_arg.ent_username->count > 0 ? set_sta_arg.ent_username->sval[0] : "",
        set_sta_arg.ent_identity->count > 0 ? set_sta_arg.ent_identity->sval[0] : "",
    };
    esp_err_t err = save_nvs_kv_pairs(keys, vals, 4);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "STA settings %s stored.", vals[0]);
    }
    return err;
}

static void register_set_sta(void)
{
    set_sta_arg.ssid = arg_str1(NULL, NULL, "<ssid>", "SSID");
    set_sta_arg.password = arg_str1(NULL, NULL, "<passwd>", "Password");
    set_sta_arg.ent_username = arg_str0("-u", "--username", "<ent_username>", "Enterprise username");
    set_sta_arg.ent_identity = arg_str0("-a", "--identity", "<ent_identity>", "Enterprise identity");
    set_sta_arg.end = arg_end(2);

    const esp_console_cmd_t cmd = {
        .command = "set_sta",
        .help = "Set SSID and password of the STA interface",
        .hint = NULL,
        .func = &set_sta,
        .argtable = &set_sta_arg
    };
    ESP_ERROR_CHECK( esp_console_cmd_register(&cmd) );
}


/** Arguments used by 'set_sta_static' function */
static struct {
    struct arg_str *static_ip;
    struct arg_str *subnet_mask;
    struct arg_str *gateway_addr;
    struct arg_end *end;
} set_sta_static_arg;

/* 'set_sta_static' command */
int set_sta_static(int argc, char **argv)
{
    if (arg_parse(argc, argv, (void **) &set_sta_static_arg) != 0) {
        arg_print_errors(stderr, set_sta_static_arg.end, argv[0]);
        return 1;
    }

    preprocess_string((char*)set_sta_static_arg.static_ip->sval[0]);
    preprocess_string((char*)set_sta_static_arg.subnet_mask->sval[0]);
    preprocess_string((char*)set_sta_static_arg.gateway_addr->sval[0]);

    const char *keys[] = {"static_ip", "subnet_mask", "gateway_addr"};
    const char *vals[] = {
        set_sta_static_arg.static_ip->sval[0],
        set_sta_static_arg.subnet_mask->sval[0],
        set_sta_static_arg.gateway_addr->sval[0],
    };
    for (int i = 0; i < 3; i++) {
        if (strlen(vals[i]) > 0 && ipaddr_addr(vals[i]) == IPADDR_NONE) {
            printf("Invalid IP: %s\n", vals[i]);
            return 1;
        }
    }
    esp_err_t err = save_nvs_kv_pairs(keys, vals, 3);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "STA Static IP settings %s/%s/%s stored.", vals[0], vals[1], vals[2]);
    }
    return err;
}

static void register_set_sta_static(void)
{
    set_sta_static_arg.static_ip = arg_str1(NULL, NULL, "<ip>", "IP");
    set_sta_static_arg.subnet_mask = arg_str1(NULL, NULL, "<subnet>", "Subnet Mask");
    set_sta_static_arg.gateway_addr = arg_str1(NULL, NULL, "<gw>", "Gateway Address");
    set_sta_static_arg.end = arg_end(3);

    const esp_console_cmd_t cmd = {
        .command = "set_sta_static",
        .help = "Set Static IP for the STA interface",
        .hint = NULL,
        .func = &set_sta_static,
        .argtable = &set_sta_static_arg
    };
    ESP_ERROR_CHECK( esp_console_cmd_register(&cmd) );
}

/** Arguments used by 'set_ap' function */
static struct {
    struct arg_str *ssid;
    struct arg_str *password;
    struct arg_end *end;
} set_ap_args;

/* 'set_ap' command */
int set_ap(int argc, char **argv)
{
    if (arg_parse(argc, argv, (void **) &set_ap_args) != 0) {
        arg_print_errors(stderr, set_ap_args.end, argv[0]);
        return 1;
    }

    preprocess_string((char*)set_ap_args.ssid->sval[0]);
    preprocess_string((char*)set_ap_args.password->sval[0]);

    if (strlen(set_ap_args.password->sval[0]) < 8) {
        printf("AP will be open (no passwd needed).\n");
    }

    const char *keys[] = {"ap_ssid", "ap_passwd"};
    const char *vals[] = {set_ap_args.ssid->sval[0], set_ap_args.password->sval[0]};
    esp_err_t err = save_nvs_kv_pairs(keys, vals, 2);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "AP settings %s stored.", vals[0]);
    }
    return err;
}

static void register_set_ap(void)
{
    set_ap_args.ssid = arg_str1(NULL, NULL, "<ssid>", "SSID of AP");
    set_ap_args.password = arg_str1(NULL, NULL, "<passwd>", "Password of AP");
    set_ap_args.end = arg_end(2);

    const esp_console_cmd_t cmd = {
        .command = "set_ap",
        .help = "Set SSID and password of the SoftAP",
        .hint = NULL,
        .func = &set_ap,
        .argtable = &set_ap_args
    };
    ESP_ERROR_CHECK( esp_console_cmd_register(&cmd) );
}

static struct {
    struct arg_int *hidden;
    struct arg_end *end;
} set_ap_hidden_arg;

static int set_ap_hidden_cmd(int argc, char **argv)
{
    if (arg_parse(argc, argv, (void **) &set_ap_hidden_arg) != 0) {
        arg_print_errors(stderr, set_ap_hidden_arg.end, argv[0]);
        return 1;
    }
    int hidden = set_ap_hidden_arg.hidden->ival[0] ? 1 : 0;
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(PARAM_NAMESPACE, NVS_READWRITE, &nvs);
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_set_i32(nvs, "ap_hidden", hidden);
    if (err == ESP_OK) {
        err = nvs_commit(nvs);
    }
    nvs_close(nvs);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "AP hidden SSID %s (restart to apply).", hidden ? "enabled" : "disabled");
    }
    return err;
}

static void register_set_ap_hidden(void)
{
    set_ap_hidden_arg.hidden = arg_int1(NULL, NULL, "<0|1>", "Hide AP SSID (1=hidden, 0=visible)");
    set_ap_hidden_arg.end = arg_end(1);
    const esp_console_cmd_t cmd = {
        .command = "set_ap_hidden",
        .help = "Hide or unhide SoftAP SSID broadcast",
        .hint = NULL,
        .func = &set_ap_hidden_cmd,
        .argtable = &set_ap_hidden_arg
    };
    ESP_ERROR_CHECK(esp_console_cmd_register(&cmd));
}
static struct {
    struct arg_str *ap_ip_str;
    struct arg_end *end;
} set_ap_ip_arg;


/* 'set_ap_ip' command */
int set_ap_ip(int argc, char **argv)
{
    if (arg_parse(argc, argv, (void **) &set_ap_ip_arg) != 0) {
        arg_print_errors(stderr, set_ap_ip_arg.end, argv[0]);
        return 1;
    }

    preprocess_string((char*)set_ap_ip_arg.ap_ip_str->sval[0]);
    const char *ip = set_ap_ip_arg.ap_ip_str->sval[0];
    if (ipaddr_addr(ip) == IPADDR_NONE) {
        printf("Invalid AP IP: %s\n", ip);
        return 1;
    }
    esp_err_t err = save_nvs_str_val("ap_ip", ip);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "AP IP address %s stored.", ip);
    }
    return err;
}

static void register_set_ap_ip(void)
{
    set_ap_ip_arg.ap_ip_str = arg_str1(NULL, NULL, "<ip>", "IP");
    set_ap_ip_arg.end = arg_end(1);

    const esp_console_cmd_t cmd = {
        .command = "set_ap_ip",
        .help = "Set IP for the AP interface",
        .hint = NULL,
        .func = &set_ap_ip,
        .argtable = &set_ap_ip_arg
    };
    ESP_ERROR_CHECK( esp_console_cmd_register(&cmd) );
}

static struct {
    struct arg_str *hostname_str;
    struct arg_end *end;
} set_hostname_arg;

static int set_hostname_cmd(int argc, char **argv)
{
    if (arg_parse(argc, argv, (void **) &set_hostname_arg) != 0) {
        arg_print_errors(stderr, set_hostname_arg.end, argv[0]);
        return 1;
    }
    const char *name = set_hostname_arg.hostname_str->sval[0];
    if (strlen(name) > 32) {
        printf("Hostname must be <= 32 chars\n");
        return 1;
    }
    esp_err_t err = save_nvs_str_val("hostname", name);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Hostname '%s' stored (restart to apply).", name);
    }
    return err;
}

static void register_set_hostname(void)
{
    set_hostname_arg.hostname_str = arg_str1(NULL, NULL, "<name>", "Hostname (\"\" to clear)");
    set_hostname_arg.end = arg_end(1);
    const esp_console_cmd_t cmd = {
        .command = "set_hostname",
        .help = "Set device hostname",
        .hint = NULL,
        .func = &set_hostname_cmd,
        .argtable = &set_hostname_arg
    };
    ESP_ERROR_CHECK(esp_console_cmd_register(&cmd));
}

static struct {
    struct arg_int *seconds;
    struct arg_end *end;
} set_watchdog_arg;

static int set_watchdog_cmd(int argc, char **argv)
{
    if (arg_parse(argc, argv, (void **) &set_watchdog_arg) != 0) {
        arg_print_errors(stderr, set_watchdog_arg.end, argv[0]);
        return 1;
    }
    int sec = set_watchdog_arg.seconds->ival[0];
    if (sec < 0) {
        printf("Timeout must be >= 0 seconds\n");
        return 1;
    }
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(PARAM_NAMESPACE, NVS_READWRITE, &nvs);
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_set_i32(nvs, "watchdog_sec", sec);
    if (err == ESP_OK) {
        err = nvs_commit(nvs);
    }
    nvs_close(nvs);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Reconnect watchdog set to %d s (0 = disabled).", sec);
    }
    return err;
}

static void register_set_watchdog(void)
{
    set_watchdog_arg.seconds = arg_int1(NULL, NULL, "<seconds>", "Reboot timeout if uplink is down (0=off)");
    set_watchdog_arg.end = arg_end(1);
    const esp_console_cmd_t cmd = {
        .command = "set_watchdog",
        .help = "Set STA reconnect watchdog timeout in seconds",
        .hint = NULL,
        .func = &set_watchdog_cmd,
        .argtable = &set_watchdog_arg
    };
    ESP_ERROR_CHECK(esp_console_cmd_register(&cmd));
}

static struct {
    struct arg_int *val;
    struct arg_end *end;
} set_int_arg;

static int set_reboot_hours_cmd(int argc, char **argv)
{
    if (arg_parse(argc, argv, (void **) &set_int_arg) != 0) {
        arg_print_errors(stderr, set_int_arg.end, argv[0]);
        return 1;
    }
    int hrs = set_int_arg.val->ival[0];
    if (hrs < 0 || hrs > 720) {
        printf("Reboot hours must be 0..720\n");
        return 1;
    }
    esp_err_t err = save_nvs_i32_val("reboot_hours", hrs);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Scheduled reboot set to %d h (0 = off).", hrs);
    }
    return err;
}

static void register_set_reboot_hours(void)
{
    set_int_arg.val = arg_int1(NULL, NULL, "<value>", "Value");
    set_int_arg.end = arg_end(1);
    const esp_console_cmd_t cmd = {
        .command = "set_reboot_hours",
        .help = "Scheduled reboot interval in hours (0=off, max 720)",
        .hint = NULL,
        .func = &set_reboot_hours_cmd,
        .argtable = &set_int_arg
    };
    ESP_ERROR_CHECK(esp_console_cmd_register(&cmd));
}

static int set_tx_power_cmd(int argc, char **argv)
{
    if (arg_parse(argc, argv, (void **) &set_int_arg) != 0) {
        arg_print_errors(stderr, set_int_arg.end, argv[0]);
        return 1;
    }
    int pwr = set_int_arg.val->ival[0];
    if (pwr < 8 || pwr > 84) {
        printf("TX power must be 8..84 (0.25 dBm units)\n");
        return 1;
    }
    esp_err_t err = save_nvs_i32_val("tx_power", pwr);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "TX power set to %d (restart to apply).", pwr);
    }
    return err;
}

static void register_set_tx_power(void)
{
    const esp_console_cmd_t cmd = {
        .command = "set_tx_power",
        .help = "Set Wi-Fi max TX power (8..84 in 0.25 dBm units)",
        .hint = NULL,
        .func = &set_tx_power_cmd,
        .argtable = &set_int_arg
    };
    ESP_ERROR_CHECK(esp_console_cmd_register(&cmd));
}

static int set_ap_bw_cmd(int argc, char **argv)
{
    if (arg_parse(argc, argv, (void **) &set_int_arg) != 0) {
        arg_print_errors(stderr, set_int_arg.end, argv[0]);
        return 1;
    }
    int bw = set_int_arg.val->ival[0];
    if (bw != 20 && bw != 40) {
        printf("AP bandwidth must be 20 or 40 MHz\n");
        return 1;
    }
    esp_err_t err = save_nvs_i32_val("ap_bw", bw);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "AP bandwidth set to %d MHz (restart to apply).", bw);
    }
    return err;
}

static void register_set_ap_bw(void)
{
    const esp_console_cmd_t cmd = {
        .command = "set_ap_bw",
        .help = "Set SoftAP channel bandwidth (20 or 40 MHz)",
        .hint = NULL,
        .func = &set_ap_bw_cmd,
        .argtable = &set_int_arg
    };
    ESP_ERROR_CHECK(esp_console_cmd_register(&cmd));
}

static int set_led_gpio_cmd(int argc, char **argv)
{
    if (arg_parse(argc, argv, (void **) &set_int_arg) != 0) {
        arg_print_errors(stderr, set_int_arg.end, argv[0]);
        return 1;
    }
    int gpio = set_int_arg.val->ival[0];
    if (gpio < -1 || gpio > 48) {
        printf("LED GPIO must be -1 (board default) or 0..48\n");
        return 1;
    }
    esp_err_t err = save_nvs_i32_val("led_gpio", gpio);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "LED GPIO set to %d (restart to apply).", gpio);
    }
    return err;
}

static void register_set_led_gpio(void)
{
    const esp_console_cmd_t cmd = {
        .command = "set_led_gpio",
        .help = "Set status LED GPIO (-1=board default, 0..48)",
        .hint = NULL,
        .func = &set_led_gpio_cmd,
        .argtable = &set_int_arg
    };
    ESP_ERROR_CHECK(esp_console_cmd_register(&cmd));
}

static struct {
    struct arg_str *mac;
    struct arg_end *end;
} set_mac_arg;

static int set_mac_common(int argc, char **argv, const char *nvs_key, const char *label)
{
    if (arg_parse(argc, argv, (void **) &set_mac_arg) != 0) {
        arg_print_errors(stderr, set_mac_arg.end, argv[0]);
        return 1;
    }
    const char *mac = set_mac_arg.mac->sval[0];
    unsigned int b[6];
    if (strlen(mac) > 0 && sscanf(mac, "%02x:%02x:%02x:%02x:%02x:%02x",
                                  &b[0], &b[1], &b[2], &b[3], &b[4], &b[5]) != 6) {
        printf("Invalid MAC format (expected xx:xx:xx:xx:xx:xx or \"\" to clear)\n");
        return 1;
    }
    esp_err_t err = save_nvs_str_val(nvs_key, mac);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "%s MAC '%s' stored (restart to apply).", label, mac);
    }
    return err;
}

static int set_sta_mac_cmd(int argc, char **argv) { return set_mac_common(argc, argv, "sta_mac", "STA"); }
static int set_ap_mac_cmd(int argc, char **argv)  { return set_mac_common(argc, argv, "ap_mac", "AP"); }

static void register_set_mac_cmds(void)
{
    set_mac_arg.mac = arg_str1(NULL, NULL, "<mac>", "MAC xx:xx:xx:xx:xx:xx (\"\" to clear)");
    set_mac_arg.end = arg_end(1);
    const esp_console_cmd_t sta_cmd = {
        .command = "set_sta_mac",
        .help = "Set custom STA MAC address",
        .hint = NULL,
        .func = &set_sta_mac_cmd,
        .argtable = &set_mac_arg
    };
    const esp_console_cmd_t ap_cmd = {
        .command = "set_ap_mac",
        .help = "Set custom AP MAC address",
        .hint = NULL,
        .func = &set_ap_mac_cmd,
        .argtable = &set_mac_arg
    };
    ESP_ERROR_CHECK(esp_console_cmd_register(&sta_cmd));
    ESP_ERROR_CHECK(esp_console_cmd_register(&ap_cmd));
}

static struct {
    struct arg_str *dns_ip;
    struct arg_end *end;
} set_ap_dns_arg;

static int set_ap_dns_cmd(int argc, char **argv)
{
    if (arg_parse(argc, argv, (void **) &set_ap_dns_arg) != 0) {
        arg_print_errors(stderr, set_ap_dns_arg.end, argv[0]);
        return 1;
    }
    const char *ip = set_ap_dns_arg.dns_ip->sval[0];
    bool enable = strlen(ip) > 0;
    if (enable && ipaddr_addr(ip) == IPADDR_NONE) {
        printf("Invalid DNS IP address\n");
        return 1;
    }
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(PARAM_NAMESPACE, NVS_READWRITE, &nvs);
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_set_i32(nvs, "custom_dns", enable ? 1 : 0);
    if (err == ESP_OK && enable) {
        err = nvs_set_str(nvs, "custom_dns_ip", ip);
    }
    if (err == ESP_OK) {
        err = nvs_commit(nvs);
    }
    nvs_close(nvs);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Custom AP DNS %s (restart to apply).", enable ? ip : "disabled");
    }
    return err;
}

static void register_set_ap_dns(void)
{
    set_ap_dns_arg.dns_ip = arg_str1(NULL, NULL, "<ip>", "DNS IP (\"\" to disable)");
    set_ap_dns_arg.end = arg_end(1);
    const esp_console_cmd_t cmd = {
        .command = "set_ap_dns",
        .help = "Set custom DNS server for AP clients",
        .hint = NULL,
        .func = &set_ap_dns_cmd,
        .argtable = &set_ap_dns_arg
    };
    ESP_ERROR_CHECK(esp_console_cmd_register(&cmd));
}

/** Arguments used by 'portmap' function */
static struct {
    struct arg_str *add_del;
    struct arg_str *TCP_UDP;
    struct arg_int *ext_port;
    struct arg_str *int_ip;
    struct arg_int *int_port;
    struct arg_end *end;
} portmap_args;

/* 'portmap' command */
int portmap(int argc, char **argv)
{
    int nerrors = arg_parse(argc, argv, (void **) &portmap_args);
    if (nerrors != 0) {
        arg_print_errors(stderr, portmap_args.end, argv[0]);
        return 1;
    }

    bool add;
    if (strcmp((char *)portmap_args.add_del->sval[0], "add")== 0) {
        add = true;
    } else if (strcmp((char *)portmap_args.add_del->sval[0], "del")== 0) {
        add = false;
    } else {
        printf("Must be 'add' or 'del'\n");
        return 1;
    }

    uint8_t tcp_udp;
    if (strcasecmp((char *)portmap_args.TCP_UDP->sval[0], "TCP") == 0) {
        tcp_udp = PROTO_TCP;
    } else if (strcasecmp((char *)portmap_args.TCP_UDP->sval[0], "UDP") == 0) {
        tcp_udp = PROTO_UDP;
    } else {
        printf("Must be 'TCP' or 'UDP'\n");
        return 1;
    }

    int ext_port_i = portmap_args.ext_port->ival[0];
    int int_port_i = portmap_args.int_port->ival[0];
    uint32_t int_ip = ipaddr_addr((char *)portmap_args.int_ip->sval[0]);
    if (ext_port_i < 1 || ext_port_i > 65535 || int_port_i < 1 || int_port_i > 65535 || int_ip == IPADDR_NONE) {
        printf("Invalid port (1-65535) or IP\n");
        return 1;
    }

    if (add) {
        add_portmap(tcp_udp, (uint16_t)ext_port_i, int_ip, (uint16_t)int_port_i);
    } else {
        del_portmap(tcp_udp, (uint16_t)ext_port_i);
    }

    return ESP_OK;
}

static void register_portmap(void)
{
    portmap_args.add_del = arg_str1(NULL, NULL, "[add|del]", "add or delete portmapping");
    portmap_args.TCP_UDP = arg_str1(NULL, NULL, "[TCP|UDP]", "TCP or UDP port");
    portmap_args.ext_port = arg_int1(NULL, NULL, "<ext_portno>", "external port number");
    portmap_args.int_ip = arg_str1(NULL, NULL, "<int_ip>", "internal IP");
    portmap_args.int_port = arg_int1(NULL, NULL, "<int_portno>", "internal port number");
    portmap_args.end = arg_end(5);

    const esp_console_cmd_t cmd = {
        .command = "portmap",
        .help = "Add or delete a portmapping to the router",
        .hint = NULL,
        .func = &portmap,
        .argtable = &portmap_args
    };
    ESP_ERROR_CHECK( esp_console_cmd_register(&cmd) );
}

/* 'show' command */
static int show(int argc, char **argv)
{
    char* ssid = NULL;
    char* ent_username = NULL;
    char* ent_identity = NULL;
    char* passwd = NULL;
    char* static_ip = NULL;
    char* subnet_mask = NULL;
    char* gateway_addr = NULL;
    char* ap_ssid = NULL;
    char* ap_passwd = NULL;
    char* host = NULL;
    char* sta_m = NULL;
    char* ap_m = NULL;
    int wdg = 0;
    int ap_hid = 0;
    int reb_h = 0;
    int pwr = 80;
    int bw = 20;
    int led = -1;

    get_config_param_str("ssid", &ssid);
    get_config_param_str("ent_username", &ent_username);
    get_config_param_str("ent_identity", &ent_identity);
    get_config_param_str("passwd", &passwd);
    get_config_param_str("static_ip", &static_ip);
    get_config_param_str("subnet_mask", &subnet_mask);
    get_config_param_str("gateway_addr", &gateway_addr);
    get_config_param_str("ap_ssid", &ap_ssid);
    get_config_param_str("ap_passwd", &ap_passwd);
    get_config_param_str("hostname", &host);
    get_config_param_str("sta_mac", &sta_m);
    get_config_param_str("ap_mac", &ap_m);
    get_config_param_int("watchdog_sec", &wdg);
    get_config_param_int("reboot_hours", &reb_h);
    get_config_param_int("tx_power", &pwr);
    get_config_param_int("ap_bw", &bw);
    get_config_param_int("led_gpio", &led);
    get_config_param_int("ap_hidden", &ap_hid);

    printf("STA SSID: %s Password: %s Enterprise: %s %s\n",
        ssid != NULL ? ssid : "<undef>",
        passwd != NULL ? passwd : "<undef>",
        ((ent_username != NULL) && (strlen(ent_username) > 0)) ? ent_username : "<not active>",
        ((ent_username != NULL) && (strlen(ent_username) > 0) && (ent_identity != NULL) && (strlen(ent_identity) > 0)) ? ent_identity : ""
    );
    printf("AP SSID: %s Password: %s Hidden: %s\n", ap_ssid != NULL ? ap_ssid : "<undef>",
        ap_passwd != NULL ? ap_passwd : "<undef>", ap_hid ? "yes" : "no");
    printf("Hostname: %s | Watchdog: %ds | Reboot: %dh | TX Power: %d | AP BW: %dMHz | LED GPIO: %d | STA MAC: %s | AP MAC: %s\n",
        (host != NULL && strlen(host) > 0) ? host : "<default>",
        wdg, reb_h, pwr, (bw == 40 ? 40 : 20), led,
        (sta_m != NULL && strlen(sta_m) > 0) ? sta_m : "<default>",
        (ap_m != NULL && strlen(ap_m) > 0) ? ap_m : "<default>");
    ip4_addr_t addr;
    addr.addr = my_ap_ip;
    printf("AP IP address: " IPSTR "\n", IP2STR(&addr));

    if (ssid != NULL) free(ssid);
    if (ent_username != NULL) free(ent_username);
    if (ent_identity != NULL) free(ent_identity);
    if (passwd != NULL) free(passwd);
    if (static_ip != NULL) free(static_ip);
    if (subnet_mask != NULL) free(subnet_mask);
    if (gateway_addr != NULL) free(gateway_addr);
    if (ap_ssid != NULL) free(ap_ssid);
    if (ap_passwd != NULL) free(ap_passwd);
    if (host != NULL) free(host);
    if (sta_m != NULL) free(sta_m);
    if (ap_m != NULL) free(ap_m);

    printf("Uplink AP %sconnected\n", ap_connect?"":"not ");
    if (ap_connect) {
        addr.addr = my_ip;
        printf ("IP: " IPSTR "\n", IP2STR(&addr));
    }
    printf("%d Stations connected\n", connect_count);

    print_portmap_tab();

    return 0;
}

static struct {
    struct arg_str *mac;
    struct arg_end *end;
} kick_arg;

static int kick_cmd(int argc, char **argv)
{
    if (arg_parse(argc, argv, (void **) &kick_arg) != 0) {
        arg_print_errors(stderr, kick_arg.end, argv[0]);
        return 1;
    }
    esp_err_t err = kick_client_by_mac(kick_arg.mac->sval[0]);
    if (err == ESP_OK) {
        printf("Disconnected %s\n", kick_arg.mac->sval[0]);
    } else {
        printf("Failed to disconnect %s (%s)\n", kick_arg.mac->sval[0], esp_err_to_name(err));
    }
    return err;
}

static void register_kick(void)
{
    kick_arg.mac = arg_str1(NULL, NULL, "<mac>", "Client MAC xx:xx:xx:xx:xx:xx");
    kick_arg.end = arg_end(1);
    const esp_console_cmd_t cmd = {
        .command = "kick",
        .help = "Disconnect a connected AP client by MAC",
        .hint = NULL,
        .func = &kick_cmd,
        .argtable = &kick_arg
    };
    ESP_ERROR_CHECK(esp_console_cmd_register(&cmd));
}

static void register_show(void)
{
    const esp_console_cmd_t cmd = {
        .command = "show",
        .help = "Get status and config of the router",
        .hint = NULL,
        .func = &show,
    };
    const esp_console_cmd_t status_cmd = {
        .command = "status",
        .help = "Alias for 'show'",
        .hint = NULL,
        .func = &show,
    };
    ESP_ERROR_CHECK( esp_console_cmd_register(&cmd) );
    ESP_ERROR_CHECK( esp_console_cmd_register(&status_cmd) );
}

