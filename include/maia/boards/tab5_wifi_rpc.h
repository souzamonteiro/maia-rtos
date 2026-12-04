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

#ifdef __cplusplus
}
#endif

#endif
