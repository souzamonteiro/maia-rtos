/* Original MaiaRTOS MIT. Native ESP32-P4 CPU root-clock upscale (boot 90 MHz
 * to 360 MHz), following the divider order of ESP-IDF v5.4.2 rtc_clk.c. */
#ifndef MAIA_SOC_ESP32P4_CPU_CLOCK_H
#define MAIA_SOC_ESP32P4_CPU_CLOCK_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MAIA_CPU_CLOCK_OK         = 0,  /* boot 90 MHz state recognised / switched */
    MAIA_CPU_CLOCK_ALREADY    = 1,  /* already CPLL 360/180/180/90 */
    MAIA_CPU_CLOCK_INVALID    = -1, /* NULL report */
    MAIA_CPU_CLOCK_UNEXPECTED = -2, /* unknown source or dividers; untouched */
    MAIA_CPU_CLOCK_TIMEOUT    = -3  /* divider update bit never cleared */
} maia_cpu_clock_result_t;

typedef struct {
    uint32_t src_before;
    uint32_t ctrl0_before;
    uint32_t ctrl1_before;
    uint32_t ctrl2_before;
    uint32_t ctrl0_after;
    uint32_t ctrl1_after;
    uint32_t ctrl2_after;
    int32_t result;
} maia_cpu_clock_report_t;

/* Pure classifier of LP_CLKRST HP_CLK_CTRL and HP_SYS_CLKRST ROOT_CLK_CTRL0..2.
 * Thread/ISR safe; no MMIO. */
maia_cpu_clock_result_t maia_esp32p4_cpu_clock_classify(uint32_t src_reg, uint32_t ctrl0,
                                                        uint32_t ctrl1, uint32_t ctrl2);

/* Switch CPU 90 -> 360 MHz (MEM 180, SYS 180, APB 90). Boot-only: call on
 * core 0 with interrupts disabled and the second core parked. Runs from SRAM.
 * Refuses (no writes) unless the classifier reports MAIA_CPU_CLOCK_OK. */
maia_cpu_clock_result_t maia_esp32p4_cpu_clock_set_360(maia_cpu_clock_report_t *report);

/* Boot-time switch plus one console report line; call after console init. */
void maia_esp32p4_cpu_clock_boot_switch(void);

#ifdef __cplusplus
}
#endif

#endif
