#ifndef MAIA_BOARDS_TAB5_WIFI_NETIF_H
#define MAIA_BOARDS_TAB5_WIFI_NETIF_H

/* lwIP STA network interface over the Tab5 ESP32-C6 link (Ethernet frames,
 * esp_hosted if_type 1). */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Start the lwIP core and the STA frame service task. Call once from boot,
 * after the C6 link and Wi-Fi RPC services are initialized. The netif is added
 * after the first STA association (its MAC is read over RPC) and DHCP runs
 * while associated. Returns 0 on success. Not ISR-safe. */
int maia_tab5_wifi_netif_start(void);

/* Format "IPv4 ..." plus frame counters into buffer. Thread-safe; returns
 * the snprintf result. */
int maia_tab5_wifi_netif_describe(char *buffer, size_t max_length);

#ifdef __cplusplus
}
#endif

#endif
