/**
 * @author Jaya Satish
 *
 *@copyright Copyright (c) 2023
 *Licensed under MIT
 *
 */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/event_groups.h>
#include <esp_wifi.h>
#include <esp_eap_client.h>
#include <esp_netif.h>
#include <esp_err.h>
#include "lwip/ip4_addr.h"
#include "dhcpserver/dhcpserver.h"

#include "router_globals.h"
#include "initialization.h"
#include "wifi_init.h"
#include "wifi_event_handler.h"
#include "router_handler.h"
#include "mac_generator.h"

static const char *TAG = "wifi_handler";

esp_netif_t *wifiAP;
esp_netif_t *wifiSTA;

bool has_static_ip = false;

static bool parse_mac_str(const char *str, uint8_t mac[6])
{
    unsigned int b[6];
    if (str == NULL || strlen(str) == 0)
    {
        return false;
    }
    if (sscanf(str, "%02x:%02x:%02x:%02x:%02x:%02x",
               &b[0], &b[1], &b[2], &b[3], &b[4], &b[5]) != 6)
    {
        return false;
    }
    for (int i = 0; i < 6; i++)
    {
        mac[i] = (uint8_t)b[i];
    }
    return true;
}

//-----------------------------------------------------------------------------
// initiating wifi setup
void wifi_init()
{
    esp_log_level_set("wifi", ESP_LOG_NONE);
    wifi_event_group = xEventGroupCreate();
    esp_netif_init();
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    wifiAP = esp_netif_create_default_wifi_ap();
    wifiSTA = esp_netif_create_default_wifi_sta();

    if (hostname != NULL && strlen(hostname) > 0)
    {
        esp_netif_set_hostname(wifiSTA, hostname);
        esp_netif_set_hostname(wifiAP, hostname);
    }

    esp_netif_ip_info_t ipInfo_sta;
    if ((strlen(ssid) > 0) && (strlen(static_ip) > 0) && (strlen(subnet_mask) > 0) && (strlen(gateway_addr) > 0)) {
        has_static_ip = true;
        my_ip = ipInfo_sta.ip.addr = ipaddr_addr(static_ip);
        ipInfo_sta.gw.addr = ipaddr_addr(gateway_addr);
        ipInfo_sta.netmask.addr = ipaddr_addr(subnet_mask);
        esp_netif_dhcpc_stop(wifiSTA); // Don't run a DHCP client
        esp_netif_set_ip_info(wifiSTA, &ipInfo_sta);
        apply_portmap_tab();
    }

    my_ap_ip = ipaddr_addr(ap_ip);
    esp_netif_ip_info_t ipInfo_ap;
    ipInfo_ap.ip.addr = my_ap_ip;
    ipInfo_ap.gw.addr = my_ap_ip;
    IP4_ADDR(&ipInfo_ap.netmask, 255, 255, 255, 0);
    esp_netif_dhcps_stop(wifiAP); // Stop before setting IP WifiAP
    esp_netif_set_ip_info(wifiAP, &ipInfo_ap);
    uint8_t dhcps_dns_value = 1; // OFFER DNS option
    ESP_ERROR_CHECK(esp_netif_dhcps_option(wifiAP, ESP_NETIF_OP_SET, ESP_NETIF_DOMAIN_NAME_SERVER, &dhcps_dns_value, sizeof(dhcps_dns_value)));
    if (IsCustomDnsEnable || strlen(ssid) > 0) {
        esp_netif_dns_info_t dns = {0};
        dns.ip.type = ESP_IPADDR_TYPE_V4;
        dns.ip.u_addr.ip4.addr = (IsCustomDnsEnable && customDNSip != NULL && strlen(customDNSip) > 0)
                                     ? ipaddr_addr(customDNSip)
                                     : ipaddr_addr(DEFAULT_DNS1);
        esp_netif_set_dns_info(wifiAP, ESP_NETIF_DNS_MAIN, &dns);
    }
    esp_netif_dhcps_start(wifiAP);

    wifi_events_register_init();
    custom_mac_generator();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));

    /* ESP WIFI CONFIG */
    wifi_config_t wifi_config = {0};
    wifi_config_t ap_config = {
        .ap = {
            .authmode = WIFI_AUTH_WPA2_PSK,
            .ssid_hidden = IsApHidden ? 1 : 0,
            .max_connection = 10,
            .beacon_interval = 100,
            .pairwise_cipher = WIFI_CIPHER_TYPE_CCMP
        }
    };

    strlcpy((char *)ap_config.ap.ssid, ap_ssid, sizeof(ap_config.ap.ssid));
    if (strlen(ap_passwd) < 8) {
        ap_config.ap.authmode = WIFI_AUTH_OPEN;
    } else {
        strlcpy((char *)ap_config.ap.password, ap_passwd, sizeof(ap_config.ap.password));
    }

    if (strlen(ssid) > 0) {
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));

        // Set SSID
        strlcpy((char *)wifi_config.sta.ssid, ssid, sizeof(wifi_config.sta.ssid));
        // Set password
        if (strlen(ent_username) == 0) {
            ESP_LOGI(TAG, "STA regular connection");
            strlcpy((char *)wifi_config.sta.password, passwd, sizeof(wifi_config.sta.password));
        }
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
        if (strlen(ent_username) != 0) {
            ESP_LOGI(TAG, "STA enterprise connection");
            if (strlen(ent_identity) != 0) {
                esp_eap_client_set_identity((uint8_t *)ent_identity, strlen(ent_identity)); // Provide identity
            } else {
                esp_eap_client_set_identity((uint8_t *)ent_username, strlen(ent_username)); // Fallback to username
            }
            esp_eap_client_set_username((uint8_t *)ent_username, strlen(ent_username)); // Provide username
            esp_eap_client_set_password((uint8_t *)passwd, strlen(passwd)); // Provide password
            ESP_ERROR_CHECK(esp_wifi_sta_enterprise_enable());
        }

        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap_config));
    } else {
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap_config));
    }

    uint8_t custom_mac[6];
    if (parse_mac_str(sta_mac, custom_mac) && esp_wifi_set_mac(WIFI_IF_STA, custom_mac) != ESP_OK)
    {
        ESP_LOGW(TAG, "Failed to apply custom STA MAC: %s", sta_mac);
    }
    if (parse_mac_str(ap_mac, custom_mac) && esp_wifi_set_mac(WIFI_IF_AP, custom_mac) != ESP_OK)
    {
        ESP_LOGW(TAG, "Failed to apply custom AP MAC: %s", ap_mac);
    }

    ESP_ERROR_CHECK(esp_wifi_start());
    if (esp_wifi_set_max_tx_power((int8_t)tx_power) != ESP_OK)
    {
        ESP_LOGW(TAG, "Failed to set TX power (%d)", tx_power);
    }
    if (esp_wifi_set_bandwidth(WIFI_IF_AP, (ap_bandwidth == 40) ? WIFI_BW40 : WIFI_BW20) != ESP_OK)
    {
        ESP_LOGW(TAG, "Failed to set AP bandwidth (%d MHz)", ap_bandwidth);
    }
    start_wifi_watchdog();

    if (strlen(ssid) > 0) {
        ESP_LOGI(TAG, "wifi_init_apsta finished.");
        ESP_LOGI(TAG, "connect to ap SSID: %s ", ssid);
    } else {
        ESP_LOGI(TAG, "wifi_init_ap with default finished.");
    }
    xEventGroupWaitBits(wifi_event_group, WIFI_CONNECTED_BIT, pdFALSE, pdFALSE, JOIN_TIMEOUT_MS / portTICK_PERIOD_MS);
}

//-----------------------------------------------------------------------------