#ifndef MAIA_P4_PPA_RGB565_H
#define MAIA_P4_PPA_RGB565_H
#include <stdint.h>
/* The DSI guard reads this under the same kernel lock as clock changes. */
uint32_t p4_ppa_owned_clocks(void);
/* Private camera worker, core 0 only, serialized by camera_service.
 * Only a held direct LCD lease permits DMA. Negative failure, zero success.
 * A fault quarantines camera staging until restart. */
typedef struct {
    uint32_t tx, rx, sr, ts, rs, desc, mismatch, elapsed, prep, dma_us;
} p4_ppa_report_t;
/* Call only while holding a direct LCD lease. Zero succeeds, positive
 * means untouched and safe for CPU fallback. On P4_PPA_UNDRAINED keep
 * both the lease and staging until hardware reset. */
enum { P4_PPA_UNDRAINED = -6 };
int p4_ppa_present(const uint16_t *pixels, uint16_t *front);
int p4_ppa_test(uint16_t *staging, p4_ppa_report_t *report);
#endif
