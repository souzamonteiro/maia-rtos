#ifndef MAIA_MEDIA_CLOCK_SNAPSHOT_H
#define MAIA_MEDIA_CLOCK_SNAPSHOT_H
#include <maia/soc/esp32p4_regs.h>

/* Read-only HP clock controller snapshot. Bits 0/1/2 report JPEG/DMA2D/PPA
 * respectively. No access to gated peripherals, ownership or idle inference.
 * ESP-IDF f5c3654 hp_sys_clkrst_reg.h, see docs/hardware/EVIDENCE.md. */
typedef struct { unsigned clock, reset, force; } maia_media_clocks_t;
static inline maia_media_clocks_t maia_media_clocks(void) {
    uintptr_t base = MAIA_ESP32P4_HP_SYS_CLKRST_BASE;
    uint32_t clk = MAIA_MMIO32(base + 0x18U);
    uint32_t rst0 = MAIA_MMIO32(base + 0xc0U);
    uint32_t rst1 = MAIA_MMIO32(base + 0xc4U);
    uint32_t force = MAIA_MMIO32(base + 0xccU);
    return (maia_media_clocks_t){
        ((clk >> 8) & 1U) | ((clk >> 5) & 2U) | ((clk >> 7) & 4U),
        (rst0 >> 30) | ((rst1 & 1U) << 2),
        (force >> 15) & 7U
    };
}
#endif
