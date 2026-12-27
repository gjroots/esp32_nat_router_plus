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
#include <esp_system.h>
#include <esp_log.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/event_groups.h>
#include <freertos/timers.h>
#include <lwip/dns.h>
#include <lwip/lwip_napt.h>
#include <arpa/inet.h>
#include <esp_netif.h>
#include "lwip/sockets.h"

#include "router_globals.h"
#include "initialization.h"
#include "wifi_init.h"
#include "wifi_event_handler.h"
#include "router_handler.h"
#include "wifi_handler.h"
#include "mac_filter.h"
#include "utils.h"

static const char *TAG = "wifi_event_handler";
EventGroupHandle_t wifi_event_group;
int WIFI_CONNECTED_BIT = BIT0;

static const uint32_t WIFI_RETRY_BACKOFF_MS[] = {1000, 2000, 4000, 8000, 16000, 30000};
#define WIFI_RETRY_BACKOFF_LEN (sizeof(WIFI_RETRY_BACKOFF_MS) / sizeof(WIFI_RETRY_BACKOFF_MS[0]))
#define LIVENESS_TICK_MS 10000
#define LIVENESS_FAIL_THRESHOLD 6
#define LIVENESS_HEAP_FLOOR_BYTES 16384
static int wifi_retry_count = 0;
static TimerHandle_t retry_timer = NULL;

static void wifi_retry_timer_cb(TimerHandle_t xTimer)
{
    if (!ap_connect && !is_scanning_progress && ssid != NULL && ssid[0] != '\0')
    {
        esp_wifi_connect();
    }
}

static void schedule_wifi_retry(uint32_t delay_ms)
{
    if (retry_timer == NULL)
    {
        retry_timer = xTimerCreate("wifi_retry", pdMS_TO_TICKS(delay_ms), pdFALSE, NULL, wifi_retry_timer_cb);
    }
    if (retry_timer != NULL)
    {
        xTimerChangePeriod(retry_timer, pdMS_TO_TICKS(delay_ms), 0);
    }
}

void wifi_pause_sta_for_scan(void)
{
    if (retry_timer != NULL)
    {
        xTimerStop(retry_timer, 0);
    }
}

void wifi_resume_sta_after_scan(void)
{
    wifi_retry_count = 0;
    if (!ap_connect && ssid != NULL && ssid[0] != '\0')
    {
        // Delay reconnect slightly so the HTTP scan response finishes cleanly on SoftAP first
        schedule_wifi_retry(1500);
    }
}

void wifi_retry_handler(void)
{
    if (is_scanning_progress || ssid == NULL || ssid[0] == '\0')
    {
        return;
    }
    int idx = wifi_retry_count;
    if (idx >= (int)WIFI_RETRY_BACKOFF_LEN)
    {
        idx = (int)WIFI_RETRY_BACKOFF_LEN - 1;
    }
    uint32_t delay_ms = WIFI_RETRY_BACKOFF_MS[idx];
    wifi_retry_count++;
    ESP_LOGI(TAG, "Scheduling WiFi retry #%d in %lu ms", wifi_retry_count, (unsigned long)delay_ms);
    schedule_wifi_retry(delay_ms);
}
static void wifi_disconnect_handler(const uint8_t reason)
{
    ap_connect = false;
    switch (reason)
    {
    case WIFI_REASON_AUTH_EXPIRE:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
        ESP_LOGI(TAG, "Authentication failed");
        IsWifiAuthFail = true;
        wifi_retry_handler();
        break;
    default:
        IsWifiAuthFail = false;
        wifi_retry_handler();
        break;
    }
}

//-----------------------------------------------------------------------------
// Function to set DNS server
void set_dns_server(esp_netif_dns_info_t dnsIP) {
    esp_netif_dhcps_stop(wifiAP); // Stop DHCP server
    if (IsCustomDnsEnable || has_static_ip) {
        dnsIP.ip.type = ESP_IPADDR_TYPE_V4;
        if (customDNSip != NULL && is_valid_ip(customDNSip)) {
            dnsIP.ip.u_addr.ip4.addr = ipaddr_addr(customDNSip);
        } else {
            dnsIP.ip.u_addr.ip4.addr = ipaddr_addr(DEFAULT_DNS1);
        }
    }
    if (dnsIP.ip.u_addr.ip4.addr == 0 || dnsIP.ip.u_addr.ip4.addr == IPADDR_NONE) {
        dnsIP.ip.type = ESP_IPADDR_TYPE_V4;
        dnsIP.ip.u_addr.ip4.addr = ipaddr_addr(DEFAULT_DNS1);
    }
    ESP_ERROR_CHECK(esp_netif_set_dns_info(wifiAP, ESP_NETIF_DNS_MAIN, &dnsIP));
    uint8_t opt_val = 1; // OFFER DNS option
    ESP_ERROR_CHECK(esp_netif_dhcps_option(wifiAP, ESP_NETIF_OP_SET, ESP_NETIF_DOMAIN_NAME_SERVER, &opt_val, sizeof(opt_val)));
    ESP_LOGI(TAG, "Set DNS to: " IPSTR, IP2STR(&(dnsIP.ip.u_addr.ip4)));
    ESP_ERROR_CHECK(esp_netif_dhcps_start(wifiAP)); // Restart DHCP server
}

//-----------------------------------------------------------------------------
// wifi event handler
static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    esp_netif_dns_info_t dns = {0};

    if (WIFI_EVENT == event_base && WIFI_EVENT_AP_START == event_id)
    {
        esp_err_t napt_err = esp_netif_napt_enable(wifiAP);
        ESP_LOGI(TAG, "AP started; NAPT enable: %s", esp_err_to_name(napt_err));
    }
    else if (WIFI_EVENT == event_base && WIFI_EVENT_STA_START == event_id)
    {
        if (!is_scanning_progress && ssid != NULL && ssid[0] != '\0')
        {
            esp_wifi_connect();
        }
    }
    else if (WIFI_EVENT == event_base && WIFI_EVENT_STA_DISCONNECTED == event_id)
    {
        wifi_event_sta_disconnected_t *disconnected = (wifi_event_sta_disconnected_t *)event_data;
        xEventGroupClearBits(wifi_event_group, WIFI_CONNECTED_BIT);

        ESP_LOGI(TAG, "WiFi disconnected");
        wifi_disconnect_handler(disconnected->reason);
    }
    else if (IP_EVENT == event_base && IP_EVENT_STA_GOT_IP == event_id)
    {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        ESP_LOGI(TAG, "got ip:" IPSTR, IP2STR(&event->ip_info.ip));
        ap_connect = true;
        IsWifiAuthFail = false;
        wifi_retry_count = 0;
        wifi_pause_sta_for_scan();
        my_ip = event->ip_info.ip.addr;
        esp_err_t napt_err = esp_netif_napt_enable(wifiAP);
        if (napt_err != ESP_OK)
        {
            ESP_LOGE(TAG, "NAPT enable failed: %s", esp_err_to_name(napt_err));
        }
        delete_portmap_tab();
        apply_portmap_tab();

        if (esp_netif_get_dns_info(wifiSTA, ESP_NETIF_DNS_MAIN, &dns) != ESP_OK)
        {
            memset(&dns, 0, sizeof(dns));
        }
        set_dns_server(dns);
        xEventGroupSetBits(wifi_event_group, WIFI_CONNECTED_BIT);
    }
    else if (WIFI_EVENT == event_base && WIFI_EVENT_AP_STACONNECTED == event_id)
    {

        wifi_event_ap_staconnected_t *event = (wifi_event_ap_staconnected_t *)event_data;
        mac_filter(event->mac, event->aid);
        connect_count++;
        ESP_LOGI(TAG, "%d. station connected", connect_count);
    }
    else if (WIFI_EVENT == event_base && WIFI_EVENT_AP_STADISCONNECTED == event_id)
    {
        if (!(connect_count <= 0))
            connect_count--;
        ESP_LOGI(TAG, "station disconnected - %d remain", connect_count);
    }
}

//-----------------------------------------------------------------------------
// initiating wifi event registry
void wifi_events_register_init(void)
{
    esp_event_handler_instance_t instance_any_id;
    esp_event_handler_instance_t instance_got_ip;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        &instance_any_id));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT,
                                                        IP_EVENT_STA_GOT_IP,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        &instance_got_ip));
}

static void wifi_watchdog_task(void *arg)
{
    int down_sec = 0;
    int liveness_fails = 0;
    while (1)
    {
        vTaskDelay(pdMS_TO_TICKS(LIVENESS_TICK_MS));

        if (reboot_hours > 0 && system_uptime_s() >= (float)reboot_hours * 3600.0f)
        {
            ESP_LOGW(TAG, "Scheduled reboot after %d h uptime; restarting", reboot_hours);
            vTaskDelay(pdMS_TO_TICKS(200));
            esp_restart();
        }

        bool healthy = true;
        if (wifiAP != NULL && !esp_netif_is_netif_up(wifiAP))
        {
            ESP_LOGE(TAG, "SoftAP netif down");
            healthy = false;
        }
        size_t free_heap = esp_get_free_heap_size();
        if (free_heap < LIVENESS_HEAP_FLOOR_BYTES)
        {
            ESP_LOGE(TAG, "Free heap %u below %u B", (unsigned)free_heap, LIVENESS_HEAP_FLOOR_BYTES);
            healthy = false;
        }
        if (healthy)
        {
            liveness_fails = 0;
        }
        else if (++liveness_fails >= LIVENESS_FAIL_THRESHOLD)
        {
            ESP_LOGE(TAG, "Liveness threshold reached (%d/%d); restarting", liveness_fails, LIVENESS_FAIL_THRESHOLD);
            vTaskDelay(pdMS_TO_TICKS(200));
            esp_restart();
        }

        if (watchdog_sec <= 0 || ssid == NULL || strlen(ssid) == 0)
        {
            down_sec = 0;
            continue;
        }
        if (ap_connect)
        {
            down_sec = 0;
        }
        else
        {
            down_sec += (LIVENESS_TICK_MS / 1000);
            if (down_sec >= watchdog_sec)
            {
                ESP_LOGW(TAG, "STA disconnected for %d s (watchdog %d s); restarting", down_sec, watchdog_sec);
                vTaskDelay(pdMS_TO_TICKS(200));
                esp_restart();
            }
        }
    }
}

void start_wifi_watchdog(void)
{
    xTaskCreate(wifi_watchdog_task, "wifi_wdg", 3072, NULL, 1, NULL);
}
