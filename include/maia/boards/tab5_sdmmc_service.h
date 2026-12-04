#ifndef MAIA_BOARDS_TAB5_SDMMC_SERVICE_H
#define MAIA_BOARDS_TAB5_SDMMC_SERVICE_H

#include <maia/boards/tab5_sdmmc_boot.h>
#include <maia/drivers/sd_read.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MAIA_TAB5_SDMMC_DMA_ALIGNMENT 128U
#define MAIA_TAB5_SDMMC_DMA_STORAGE_BYTES 3712U

/* Initialize the single slot-0 service from core 0, before the scheduler and
 * with interrupts disabled. The caller supplies a persistent, 128-byte-aligned
 * internal-SRAM buffer; it remains owned by this service until reset. VO4 must
 * already be verified enabled in bypass and the SD host must be idle and
 * clocked. This initializes/selects the card and claims the SD host and pins.
 * Identification uses the nominal 400 kHz clock; after selection, data
 * transfers use divider 1 while retaining the one-bit bus.
 * Failure after hardware access is sticky; no retry or teardown is supported.
 *
 * The Tab5 pin map has no connected card-detect signal. Initialization errors
 * therefore cannot distinguish absent media from other communication faults.
 * The service uses bounded synchronous requests in task context; overlapping
 * callers wait for the shared host (see maia_tab5_sdmmc_bus_acquire). It is
 * not ISR-safe. */
maia_sdmmc_boot_result_t maia_tab5_sdmmc_service_init(
    void *dma_storage, size_t dma_storage_bytes,
    maia_sdmmc_boot_report_t *report);

/* Returns the stable service device after successful initialization, else NULL. */
maia_sd_block_device_t *maia_tab5_sdmmc_service_device(void);

/* Shared-host arbitration with the slot-1 SDIO driver (task context only).
 * Slot-0 requests wait up to 2 s for the bus instead of failing BUSY.
 * acquire returns 1 when the caller owns the host, 0 on timeout. */
int maia_tab5_sdmmc_bus_acquire(uint32_t timeout_ms);
void maia_tab5_sdmmc_bus_release(void);
/* 1 when slot 0 initialized the shared host (reset, base clock, timeouts). */
int maia_tab5_sdmmc_slot0_owned(void);

#ifdef __cplusplus
}
#endif
#endif
