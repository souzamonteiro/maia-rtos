#ifndef MAIA_BOARDS_TAB5_SDIO_H
#define MAIA_BOARDS_TAB5_SDIO_H

/* Native SDIO host on SDMMC slot 1 (GPIO matrix, pins 8-13) for the Tab5
 * ESP32-C6 co-processor. Task context only; every call arbitrates the
 * controller shared with the slot-0 microSD service. */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MAIA_SDIO_OK = 0,
    MAIA_SDIO_INVALID = -1,
    MAIA_SDIO_TIMEOUT = -2,
    MAIA_SDIO_IO = -3,
    MAIA_SDIO_BUSY = -4,
    MAIA_SDIO_RESPONSE = -5,
    MAIA_SDIO_NO_MEMORY = -6,
    MAIA_SDIO_NOT_READY = -7,
    MAIA_SDIO_HOST_STATE = -8
} maia_sdio_result_t;

#define MAIA_SDIO_BLOCK_BYTES 512U
#define MAIA_SDIO_MAX_TRANSFER 2048U

typedef struct {
    uint32_t ocr;
    uint32_t raw_status;
    uint32_t clock_khz;
    uint16_t rca;
    uint8_t stage;
    uint8_t functions;
    uint8_t cccr_rev;
    uint8_t card_cap;
    uint8_t bus_width;
    uint8_t cmd5_attempts;
} maia_tab5_sdio_info_t;

/* Resets the C6 (GPIO15), configures slot 1 and enumerates the SDIO card:
 * function 1 enabled with 512-byte blocks, 4-bit bus and transfer clock. */
maia_sdio_result_t maia_tab5_sdio_init(maia_tab5_sdio_info_t *info);

maia_sdio_result_t maia_tab5_sdio_read_byte(unsigned function, uint32_t address,
                                            uint8_t *value);
maia_sdio_result_t maia_tab5_sdio_write_byte(unsigned function, uint32_t address,
                                             uint8_t value);

/* CMD53 with incrementing address. Whole 512-byte blocks use block mode, the
 * tail uses byte mode. Lengths of 4 or more are padded to a multiple of 4,
 * so buffers must have room for that padding. */
maia_sdio_result_t maia_tab5_sdio_read(unsigned function, uint32_t address,
                                       void *buffer, size_t length);
maia_sdio_result_t maia_tab5_sdio_write(unsigned function, uint32_t address,
                                        const void *buffer, size_t length);

/* 1 when the controller latched the slot-1 SDIO interrupt (DAT1). Clears it. */
int maia_tab5_sdio_take_irq(void);

/* Enable/disable the slot-1 SDIO interrupt in the shared host controller.
 * Task context only; arbitrates the SDMMC controller with the microSD service. */
maia_sdio_result_t maia_tab5_sdio_irq_enable(int enabled);

#if defined(MAIA_DIAGNOSTIC_C6_IRQ_ONLY) || defined(MAIA_DIAGNOSTIC_C6_IRQ_TRACE)
typedef struct {
    uint32_t host_ctrl;
    uint32_t host_intmask;
    uint32_t host_rintsts_before;
    uint32_t host_rintsts_after;
    uint8_t cccr_int_enable;
} maia_tab5_sdio_irq_diagnostic_t;

/* Thread-context, read-only snapshot; CMD52 reads CCCR INT_ENABLE. */
maia_sdio_result_t maia_tab5_sdio_irq_diagnostic_snapshot(
    maia_tab5_sdio_irq_diagnostic_t *snapshot);
#endif

#ifdef __cplusplus
}
#endif
#endif
