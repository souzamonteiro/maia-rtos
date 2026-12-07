#ifndef MAIA_BOARDS_TAB5_NETWORK_TIME_H
#define MAIA_BOARDS_TAB5_NETWORK_TIME_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

int maia_tab5_network_time_init(void);
void maia_tab5_network_time_set_unix_us(uint32_t seconds, uint32_t microseconds);
int maia_tab5_network_time_get_unix_seconds(uint64_t *seconds);

#ifdef __cplusplus
}
#endif

#endif
