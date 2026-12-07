#ifndef MAIA_SOC_ESP32P4_ENTROPY_H
#define MAIA_SOC_ESP32P4_ENTROPY_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Largest single collection: bounds the time spent holding the kernel lock. */
#define MAIA_ESP32P4_SAR_ENTROPY_MAX 64U

typedef enum {
    MAIA_ESP32P4_ENTROPY_OK = 0,
    MAIA_ESP32P4_ENTROPY_INVALID,     /* NULL buffer or length outside [1, MAX]. */
    MAIA_ESP32P4_ENTROPY_BUSY,        /* Analog I2C master busy; nothing written. */
    MAIA_ESP32P4_ENTROPY_UNAVAILABLE, /* SAR analog route did not read back. */
    MAIA_ESP32P4_ENTROPY_TIMEOUT,     /* Analog I2C or SAR1 conversion timed out. */
    MAIA_ESP32P4_ENTROPY_RESTORE,     /* Prior state not restored: sticky fault. */
    MAIA_ESP32P4_ENTROPY_FAULTED      /* Earlier restore failure; refused. */
} maia_esp32p4_entropy_result_t;

typedef struct {
    uint32_t stage;          /* Last completed step, for diagnostics. */
    uint32_t sar_clk_div;    /* HP_SYS_CLKRST SAR1 divider field. */
    uint32_t timer_target;   /* Value written to ADC_TIMER_TARGET. */
    uint8_t sar_before[3];   /* SAR REGI2C registers 0x0, 0x1, 0x9 as found. */
    uint8_t sar_active[3];   /* Same registers read back while collecting. */
    uint32_t done_cycles;    /* mcycle delta until the first SAR1 conversion. */
    uint32_t collect_cycles; /* mcycle delta of the byte collection. */
    uint32_t restored;       /* 1 when every captured register read back. */
} maia_esp32p4_entropy_report_t;

/**
 * Fill @p buf with @p len bytes while the SAR ADC entropy source is enabled.
 *
 * Native port of ESP-IDF v5.4.2 bootloader_random_enable()/disable() and the
 * bootloader_fill_random() read loop. Every register it changes is captured
 * first and restored (and read back) on success and on failure; @p buf is
 * zeroed unless the result is OK. Output quality is the vendor procedure's and
 * has not been qualified statistically by MaiaRTOS.
 *
 * Thread context only, never from an ISR. Holds the global kernel lock with
 * local interrupts masked for the whole call: up to len * 5760 CPU cycles plus
 * bounded analog waits (about 1.2 ms at 360 MHz for the maximum length). The
 * caller must exclude every other SAR ADC, analog I2C (REGI2C) and PMU_RF_PWC
 * user, including the PSRAM MPLL routines. @p report may be NULL.
 */
maia_esp32p4_entropy_result_t maia_esp32p4_sar_entropy_fill(
    void *buf, size_t len, maia_esp32p4_entropy_report_t *report);

#ifdef __cplusplus
}
#endif

#endif
