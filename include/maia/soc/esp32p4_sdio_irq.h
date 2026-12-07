#ifndef MAIA_SOC_ESP32P4_SDIO_IRQ_H
#define MAIA_SOC_ESP32P4_SDIO_IRQ_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*maia_esp32p4_sdio_irq_fn)(void *arg);

typedef struct {
    uint32_t line;
    uint32_t source_map;
    uint32_t control;
} maia_esp32p4_sdio_irq_snapshot_t;

/* Core-0 SDIO interrupt route. The callback runs in IRQ context and must not
 * block, allocate, or print. Claim is one-shot for the lifetime of the boot. */
int maia_esp32p4_sdio_irq_claim(maia_esp32p4_sdio_irq_fn callback, void *arg);
int maia_esp32p4_sdio_irq_rearm(void);
int maia_esp32p4_sdio_irq_dispatch(uint32_t clic_id);
/* Thread-context, read-only snapshot; returns 1 when the route is owned. */
int maia_esp32p4_sdio_irq_read_snapshot(
    maia_esp32p4_sdio_irq_snapshot_t *snapshot);

#ifdef __cplusplus
}
#endif
#endif
