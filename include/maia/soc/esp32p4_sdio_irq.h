#ifndef MAIA_SOC_ESP32P4_SDIO_IRQ_H
#define MAIA_SOC_ESP32P4_SDIO_IRQ_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*maia_esp32p4_sdio_irq_fn)(void *arg);

/* Core-0 SDIO interrupt route. The callback runs in IRQ context and must not
 * block, allocate, or print. Claim is one-shot for the lifetime of the boot. */
int maia_esp32p4_sdio_irq_claim(maia_esp32p4_sdio_irq_fn callback, void *arg);
int maia_esp32p4_sdio_irq_rearm(void);
int maia_esp32p4_sdio_irq_dispatch(uint32_t clic_id);

#ifdef __cplusplus
}
#endif
#endif
