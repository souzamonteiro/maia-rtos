#ifndef MAIA_C6_NETIF_INPUT_H
#define MAIA_C6_NETIF_INPUT_H

#include <stdint.h>

#include "lwip/err.h"

struct netif;

#ifdef __cplusplus
extern "C" {
#endif

/* Receive one STA Ethernet frame and pass it to the configured netif input.
 * timeout_ticks is in MaiaRTOS kernel ticks; call from a task, not an ISR. */
err_t maia_tab5_c6_lwip_input_one(struct netif *netif, uint32_t timeout_ticks);

#ifdef __cplusplus
}
#endif

#endif
