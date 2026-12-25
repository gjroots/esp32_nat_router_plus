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

#include <esp_err.h>
#include <lwip/opt.h>
#include <lwip/lwip_napt.h>

    struct portmap_table_entry
    {
        u32_t daddr;
        u16_t mport;
        u16_t dport;
        u8_t proto;
        u8_t valid;
    };
    extern struct portmap_table_entry portmap_tab[IP_PORTMAP_MAX];

    esp_err_t get_portmap_tab();
    esp_err_t apply_portmap_tab();
    esp_err_t delete_portmap_tab();

#ifdef __cplusplus
}
#endif
