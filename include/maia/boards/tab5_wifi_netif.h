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

/* Resolve an IPv4 host name with the DNS server learned from DHCP. On success
 * stores the address in network byte order and returns 0; returns -1 for bad
 * arguments or a stopped stack, -2 when the name does not resolve, -3 on
 * timeout. Blocks up to timeout_ms; one query at a time. Task context only. */
int maia_tab5_wifi_netif_resolve(const char *name, uint32_t *ipv4,
                                 uint32_t timeout_ms);

/* Send one IPv4 ICMP Echo request. destination is in network byte order.
 * Returns 0 with round_trip_us on reply, -1 if unavailable/invalid (including
 * timeout_ms outside 1..60000), -2 on send failure, or -3 on timeout. Task
 * context only. */
int maia_tab5_wifi_netif_ping(uint32_t destination, uint32_t timeout_ms,
                              uint32_t *round_trip_us);

#ifdef __cplusplus
}
#endif

#endif
