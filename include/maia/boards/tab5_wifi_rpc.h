#ifndef MAIA_BOARDS_TAB5_WIFI_RPC_H
#define MAIA_BOARDS_TAB5_WIFI_RPC_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

int maia_tab5_wifi_rpc_init(void);
int32_t host_wifi_init(void);
int32_t host_wifi_get_sta_mac(uint8_t mac[6]);
int32_t host_wifi_scan(char *buffer, size_t max_length);
int32_t host_wifi_connect(const char *ssid, const char *pass);
int32_t host_wifi_disconnect(void);
int32_t host_wifi_status(char *buffer, size_t max_length);

/* Nonblocking apart from the short Wi-Fi state mutex; returns 1 while the C6
 * reports STA association. Task context only. */
int maia_tab5_wifi_rpc_is_associated(void);

/* Optional network-stack formatter for the IPv4 part of host_wifi_status. */
typedef int (*maia_tab5_wifi_ip_describer_fn)(char *buffer, size_t max_length);
void maia_tab5_wifi_rpc_set_ip_describer(maia_tab5_wifi_ip_describer_fn fn);

#ifdef __cplusplus
}
#endif

#endif
