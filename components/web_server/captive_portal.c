#include <string.h>
#include <stdbool.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lwip/sockets.h>

#include "captive_portal.h"
#include "router_globals.h"

static const char *TAG = "captive_portal";
static TaskHandle_t dns_task_handle = NULL;
static volatile bool dns_running = false;

int captive_dns_build_reply(const uint8_t *req, size_t req_len,
                            uint8_t *resp, size_t resp_cap, uint32_t ap_ip_be)
{
    if (req == NULL || resp == NULL || req_len < 12 || resp_cap < req_len + 16)
    {
        return -1;
    }
    // Must be a standard query (QR == 0, Opcode == 0) with >= 1 question
    if ((req[2] & 0xF8) != 0 || (req[4] == 0 && req[5] == 0))
    {
        return -1;
    }

    // Walk QNAME safely to find the end of the first question
    size_t pos = 12;
    while (pos < req_len && req[pos] != 0)
    {
        uint8_t label_len = req[pos];
        if ((label_len & 0xC0) != 0 || pos + 1 + label_len >= req_len)
        {
            return -1;
        }
        pos += 1 + label_len;
    }
    if (pos + 5 > req_len)
    {
        return -1;
    }

    size_t q_end = pos + 5; // null byte + QTYPE(2) + QCLASS(2)
    uint16_t qtype = ((uint16_t)req[pos + 1] << 8) | req[pos + 2];
    uint16_t qclass = ((uint16_t)req[pos + 3] << 8) | req[pos + 4];

    memcpy(resp, req, q_end);
    resp[2] = 0x81; // QR=1, RD=1
    resp[3] = 0x80; // RA=1, RCODE=0
    resp[4] = 0x00;
    resp[5] = 0x01; // QDCOUNT=1
    resp[6] = 0x00;
    resp[7] = 0x00; // ANCOUNT=0 default (NODATA for AAAA/HTTPS/etc.)
    resp[8] = 0x00;
    resp[9] = 0x00;
    resp[10] = 0x00;
    resp[11] = 0x00;

    if (qtype == 1 && qclass == 1) // A IN
    {
        resp[7] = 0x01; // ANCOUNT=1
        uint8_t *ans = resp + q_end;
        ans[0] = 0xC0;
        ans[1] = 0x0C; // Pointer to QNAME at offset 12
        ans[2] = 0x00;
        ans[3] = 0x01; // TYPE A
        ans[4] = 0x00;
        ans[5] = 0x01; // CLASS IN
        ans[6] = 0x00;
        ans[7] = 0x00;
        ans[8] = 0x00;
        ans[9] = 0x3C; // TTL 60s
        ans[10] = 0x00;
        ans[11] = 0x04; // RDLENGTH 4
        memcpy(ans + 12, &ap_ip_be, 4);
        return (int)(q_end + 16);
    }

    return (int)q_end;
}

static void captive_dns_task(void *arg)
{
    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0)
    {
        ESP_LOGE(TAG, "Failed to create DNS socket");
        dns_running = false;
        dns_task_handle = NULL;
        vTaskDelete(NULL);
        return;
    }

    struct timeval tv = {.tv_sec = 1, .tv_usec = 0};
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    struct sockaddr_in bind_addr = {
        .sin_family = AF_INET,
        .sin_port = htons(53),
        .sin_addr.s_addr = htonl(INADDR_ANY),
    };
    if (bind(sock, (struct sockaddr *)&bind_addr, sizeof(bind_addr)) < 0)
    {
        ESP_LOGE(TAG, "Failed to bind DNS port 53");
        close(sock);
        dns_running = false;
        dns_task_handle = NULL;
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(TAG, "Captive portal setup DNS started");
    uint8_t rx[256];
    uint8_t tx[280];

    while (dns_running)
    {
        struct sockaddr_in client_addr;
        socklen_t addr_len = sizeof(client_addr);
        int len = recvfrom(sock, rx, sizeof(rx), 0, (struct sockaddr *)&client_addr, &addr_len);
        if (len > 0)
        {
            int reply_len = captive_dns_build_reply(rx, (size_t)len, tx, sizeof(tx), my_ap_ip);
            if (reply_len > 0)
            {
                sendto(sock, tx, (size_t)reply_len, 0, (struct sockaddr *)&client_addr, addr_len);
            }
        }
    }

    close(sock);
    dns_task_handle = NULL;
    ESP_LOGI(TAG, "Captive portal setup DNS stopped");
    vTaskDelete(NULL);
}

void start_captive_portal(void)
{
    if (ssid != NULL && strlen(ssid) > 0)
    {
        return; // Only active when STA Wi-Fi is unconfigured
    }
    if (dns_task_handle != NULL)
    {
        return;
    }
    dns_running = true;
    xTaskCreate(captive_dns_task, "captive_dns", configMINIMAL_STACK_SIZE * 3, NULL, 2, &dns_task_handle);
}

void stop_captive_portal(void)
{
    dns_running = false;
}
