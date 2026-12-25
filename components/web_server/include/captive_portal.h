#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

int captive_dns_build_reply(const uint8_t *req, size_t req_len,
                            uint8_t *resp, size_t resp_cap, uint32_t ap_ip_be);
void start_captive_portal(void);
void stop_captive_portal(void);

#ifdef __cplusplus
}
#endif
