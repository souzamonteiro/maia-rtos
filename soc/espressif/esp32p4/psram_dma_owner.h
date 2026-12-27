/* Original MaiaRTOS MIT. Boot-only native SoC memory ownership. */
#ifndef MAIA_PSRAM_DMA_OWNER_H
#define MAIA_PSRAM_DMA_OWNER_H
#include <stdint.h>
/* Private PSRAM->DSI lifetime handoff, fixed4MiB boot reservation only.
 * acquire syncs cache, requires200MHz and idleDMA, freezes sync/stop; returns
 * the first frame source or0. live verifies owned roots/controller; release
 * only after actualDMA disabled/drained and table/guards match. Faults require
 * reboot. */
uint32_t maia_psram_window_dma_acquire(void);
int maia_psram_window_dma_live(void);
int maia_psram_window_dma_release(void);
/* Core0 IRQs-off begins an edit in the non-scanout frame while DMA reads the
 * other frame. Publish may run with IRQs enabled and writes back only the edited
 * range. The lease blocks window lifecycle changes; no other PSRAM/cache clients
 * are supported. Zero on refusal/fault; failed publish is sticky. */
uint32_t maia_psram_window_edit_begin(uint32_t source,uint32_t bytes);
/* Before a device writes into an edit lease, write back/invalidate its exact
 * range so dirty CPU cache lines cannot overwrite DMA output. Core0 only. */
int maia_psram_window_edit_prepare_dma_write(uint32_t source,uint32_t bytes);
/* After a drained device write, invalidate its range for CPU reads while
 * retaining the edit lease. */
int maia_psram_window_edit_sync_dma_write(uint32_t source,uint32_t bytes);
/* Write back CPU edits and return the range to DMA ownership. This does not
 * schedule a display swap; the LCD owner controls presentation separately. */
int maia_psram_window_edit_publish(uint32_t source,uint32_t bytes);
#ifdef MAIA_CAMERA_OVERLAP_TEST
/* Core 0 replace owner only. Sync one chunk of a guarded target or pinned front rows with
 * the edit lease held. Never publish or release either DMA target here. */
int maia_psram_window_preview_chunk(uint32_t base, uint32_t offset, uint32_t bytes);
/* Keep every cache call within a single mapped page of the edit lease. */
static inline int maia_psram_window_preview_range(uint32_t base, uint32_t offset, uint32_t bytes) {
    if (!bytes) return 0;
    while (bytes) {
        unsigned n = 65536U - ((base + offset) & 65535U);
        if (n > bytes) n = bytes;
        if (!maia_psram_window_preview_chunk(base, offset, n)) return 0;
        offset += n;
        bytes -= n;
    }
    return 1;
}
#endif
/* Direct scanout drawing: write back [address,address+bytes) of the DMA-owned
 * window (64-byte aligned outward). Any hart; the caller serializes ROM cache
 * operations (kernel lock). Zero on refusal/ROM failure; no state change. */
int maia_psram_window_direct_flush(uint32_t address,uint32_t bytes);
#endif
