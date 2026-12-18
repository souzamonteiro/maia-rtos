/* Original MaiaRTOS MIT. Native CPU root-clock upscale for ESP32-P4.
 * Sequence ported from ESP-IDF v5.4.2 (Apache-2.0, f5c3654a)
 * components/esp_hw_support/port/esp32p4/rtc_clk.c:206-277 and
 * components/hal/esp32p4/include/hal/clk_tree_ll.h:519-651; no SDK headers or
 * runtime. The applier lives in SRAM because MEM_CLK feeds the flash cache. */
#include <maia/soc/esp32p4_cpu_clock.h>

#ifndef MAIA_CPU_CLOCK_HOST_TEST
#include <maia/soc/esp32p4_regs.h>
#endif

#define FIELD8(v, s) (((v) >> (s)) & 0xFFU)
#define UPDATE_POLL_LIMIT 100000U

static inline __attribute__((always_inline)) maia_cpu_clock_result_t
classify(uint32_t src_reg, uint32_t ctrl0, uint32_t ctrl1, uint32_t ctrl2) {
    if ((src_reg & 3U) != 1U) {
        return MAIA_CPU_CLOCK_UNEXPECTED;
    }
    uint32_t cpu = FIELD8(ctrl0, 5U);
    uint32_t mem = FIELD8(ctrl1, 0U);
    uint32_t sys = FIELD8(ctrl1, 24U);
    uint32_t apb = FIELD8(ctrl2, 16U);
    /* Fractional numerators must be zero (integer dividers only). */
    if (FIELD8(ctrl0, 13U) != 0U || FIELD8(ctrl1, 8U) != 0U || FIELD8(ctrl2, 0U) != 0U ||
        FIELD8(ctrl2, 24U) != 0U) {
        return MAIA_CPU_CLOCK_UNEXPECTED;
    }
    if (cpu == 3U && mem == 0U && sys == 0U && apb == 0U) {
        return MAIA_CPU_CLOCK_OK;
    }
    if (cpu == 0U && mem == 1U && sys == 0U && apb == 1U) {
        return MAIA_CPU_CLOCK_ALREADY;
    }
    return MAIA_CPU_CLOCK_UNEXPECTED;
}

maia_cpu_clock_result_t maia_esp32p4_cpu_clock_classify(uint32_t src_reg, uint32_t ctrl0,
                                                        uint32_t ctrl1, uint32_t ctrl2) {
    return classify(src_reg, ctrl0, ctrl1, ctrl2);
}

#ifndef MAIA_CPU_CLOCK_HOST_TEST
#include <maia/console.h>

#define SRAM_TEXT __attribute__((section(".maia_flash_iram"), noinline, optimize("Os")))
#define CTRL0 MAIA_MMIO32(MAIA_ESP32P4_HP_CLKRST_ROOT_CLK_CTRL0_REG)
#define CTRL1 MAIA_MMIO32(MAIA_ESP32P4_HP_CLKRST_ROOT_CLK_CTRL1_REG)
#define CTRL2 MAIA_MMIO32(MAIA_ESP32P4_HP_CLKRST_ROOT_CLK_CTRL2_REG)
#define SRC   MAIA_MMIO32(MAIA_ESP32P4_LP_CLKRST_HP_CLK_CTRL_REG)

static SRAM_TEXT uint32_t bus_update(void) {
    CTRL0 |= MAIA_ESP32P4_HP_CLKRST_SOC_CLK_DIV_UPDATE;
    for (uint32_t i = 0U; i < UPDATE_POLL_LIMIT; ++i) {
        if ((CTRL0 & MAIA_ESP32P4_HP_CLKRST_SOC_CLK_DIV_UPDATE) == 0U) {
            return 1U;
        }
    }
    return 0U;
}

/* SRAM-resident: the MEM_CLK divider change must not fetch from flash cache.
 * Upscale order APB, SYS, MEM, CPU keeps every intermediate state within
 * MEM <= 200 MHz and APB <= 100 MHz; the source (already CPLL) is written last. */
static SRAM_TEXT uint32_t apply_360(void) {
    CTRL2 = (CTRL2 & ~(0xFFUL << 16U)) | (1UL << 16U);
    uint32_t ok = bus_update();
    CTRL1 &= ~(0xFFUL << 24U);
    ok &= bus_update();
    CTRL1 = (CTRL1 & ~0xFFUL) | 1UL;
    ok &= bus_update();
    CTRL0 &= ~((0xFFUL << 5U) | (0xFFUL << 13U) | (0xFFUL << 21U) |
               MAIA_ESP32P4_HP_CLKRST_SOC_CLK_DIV_UPDATE);
    ok &= bus_update();
    SRC = (SRC & ~3UL) | 1UL;
    return ok;
}

maia_cpu_clock_result_t maia_esp32p4_cpu_clock_set_360(maia_cpu_clock_report_t *r) {
    if (r == 0) {
        return MAIA_CPU_CLOCK_INVALID;
    }
    r->src_before   = SRC;
    r->ctrl0_before = CTRL0;
    r->ctrl1_before = CTRL1;
    r->ctrl2_before = CTRL2;
    maia_cpu_clock_result_t result = classify(r->src_before, r->ctrl0_before, r->ctrl1_before,
                                              r->ctrl2_before);
    if (result == MAIA_CPU_CLOCK_OK && apply_360() == 0U) {
        result = MAIA_CPU_CLOCK_TIMEOUT;
    }
    r->ctrl0_after = CTRL0;
    r->ctrl1_after = CTRL1;
    r->ctrl2_after = CTRL2;
    r->result      = (int32_t)result;
    return result;
}

static void put_hex(uint32_t v) {
    char text[11];
    text[0] = '0';
    text[1] = 'x';
    for (unsigned i = 0U; i < 8U; ++i) {
        uint32_t nibble = (v >> (28U - 4U * i)) & 0xFU;
        text[2U + i] = (char)(nibble < 10U ? '0' + nibble : 'a' + nibble - 10U);
    }
    text[10] = '\0';
    maia_console_puts(text);
}

void maia_esp32p4_cpu_clock_boot_switch(void) {
    maia_cpu_clock_report_t r;
    (void)maia_esp32p4_cpu_clock_set_360(&r);
    maia_console_puts("[CLK] cpu_switch result=");
    put_hex((uint32_t)r.result);
    maia_console_puts(" src=");
    put_hex(r.src_before);
    maia_console_puts(" ctrl0=");
    put_hex(r.ctrl0_before);
    maia_console_puts("->");
    put_hex(r.ctrl0_after);
    maia_console_puts(" ctrl1=");
    put_hex(r.ctrl1_before);
    maia_console_puts("->");
    put_hex(r.ctrl1_after);
    maia_console_puts(" ctrl2=");
    put_hex(r.ctrl2_before);
    maia_console_puts("->");
    put_hex(r.ctrl2_after);
    maia_console_puts("\n");
}
#endif
