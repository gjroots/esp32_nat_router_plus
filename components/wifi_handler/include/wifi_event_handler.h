/**
 * @author Jaya Satish
 *
 *@copyright Copyright (c) 2023
 *Licensed under MIT
 *
 */

#pragma once

#ifdef __cplusplus
extern "C"
{
#endif

#include <freertos/event_groups.h>
#include <esp_event.h>
#include <esp_err.h>
#define JOIN_TIMEOUT_MS (3000)

    extern EventGroupHandle_t wifi_event_group;
    extern int WIFI_CONNECTED_BIT;
    void wifi_events_register_init(void);
    void set_dns_server(esp_netif_dns_info_t dnsIP);
    void start_wifi_watchdog(void);
    void wifi_pause_sta_for_scan(void);
    void wifi_resume_sta_after_scan(void);
    extern volatile bool is_scanning_progress;

#ifdef __cplusplus
}
#endif
