/*
 * ESP32-P4 hardware RNG read path for MaiaRTOS.
 *
 * Adapted from ESP-IDF v5.4.2 (f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0)
 * components/esp_hw_support/hw_random.c, the source of LWIP_RAND in ESP-IDF's
 * lwipopts.h. SPDX-FileCopyrightText: 2016-2024 Espressif Systems (Shanghai)
 * CO LTD. SPDX-License-Identifier: Apache-2.0.
 *
 * Changes from upstream: no ESP-IDF headers/runtime; the CPU/APB ratio is read
 * from the same HP_SYS_CLKRST dividers used by rtc_clk_apb_freq_get(); the
 * rate-limit timestamp is kept per hart because mcycle is per core.
 */
#include <maia/soc/esp32p4_random.h>
#include <maia/soc/esp32p4_regs.h>

/* Upstream: CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ (360 on P4) * 14. */
#define RNG_APB_CYCLE_WAIT_NUM (360U * 14U)
#define RNG_HART_COUNT 2U

static uint32_t g_last_ccount[RNG_HART_COUNT];

static inline uint32_t read_mcycle(void) {
    uint32_t value;
    __asm__ volatile("csrr %0, mcycle" : "=r"(value));
    return value;
}

static inline uint32_t read_hart(void) {
    uint32_t hart;
    __asm__ volatile("csrr %0, mhartid" : "=r"(hart));
    return hart < RNG_HART_COUNT ? hart : 0U;
}

static uint32_t div_field(uint32_t reg, uint32_t shift) {
    return ((MAIA_MMIO32(reg) >> shift) & MAIA_ESP32P4_HP_CLKRST_DIV_NUM_V) + 1U;
}

/* cpu_freq / apb_freq per rtc_clk_apb_freq_get(): mem, sys and apb dividers. */
static uint32_t cpu_to_apb_freq_ratio(void) {
    return div_field(MAIA_ESP32P4_HP_CLKRST_ROOT_CLK_CTRL1_REG,
                     MAIA_ESP32P4_HP_CLKRST_MEM_CLK_DIV_NUM_S) *
           div_field(MAIA_ESP32P4_HP_CLKRST_ROOT_CLK_CTRL1_REG,
                     MAIA_ESP32P4_HP_CLKRST_SYS_CLK_DIV_NUM_S) *
           div_field(MAIA_ESP32P4_HP_CLKRST_ROOT_CLK_CTRL2_REG,
                     MAIA_ESP32P4_HP_CLKRST_APB_CLK_DIV_NUM_S);
}

/* lp_timer_hal_get_cycle_count() low word: snapshot to buffer 0, then read. */
static uint32_t lp_timer_counter_low(void) {
    MAIA_MMIO32(MAIA_ESP32P4_LP_TIMER_UPDATE_REG) =
        MAIA_ESP32P4_LP_TIMER_MAIN_TIMER_UPDATE;
    return MAIA_MMIO32(MAIA_ESP32P4_LP_TIMER_MAIN_BUF0_LOW_REG);
}

uint32_t maia_esp32p4_random(void) {
    const uint32_t hart = read_hart();
    const uint32_t wait_cycles = cpu_to_apb_freq_ratio() * RNG_APB_CYCLE_WAIT_NUM;
    uint32_t last_ccount = g_last_ccount[hart];
    uint32_t ccount;
    uint32_t result = 0U;

    for (uint32_t i = 0U; i < sizeof(result); i++) {
        do {
            ccount = read_mcycle();
            result ^= MAIA_MMIO32(MAIA_ESP32P4_WDEV_RND_REG);
        } while (ccount - last_ccount < wait_cycles);
        uint32_t lp_counter = lp_timer_counter_low() & 0xFFU;
        result ^= ((result ^ lp_counter) & 0xFFU) << (i * 8U);
    }
    g_last_ccount[hart] = ccount;
    return result ^ MAIA_MMIO32(MAIA_ESP32P4_WDEV_RND_REG);
}

void maia_esp32p4_fill_random(void *buf, size_t len) {
    uint8_t *bytes = (uint8_t *)buf;
    if (bytes == NULL) return;
    while (len > 0U) {
        uint32_t word = maia_esp32p4_random();
        for (size_t i = 0U; i < sizeof(word) && len > 0U; i++, len--) {
            *bytes++ = (uint8_t)(word >> (i * 8U));
        }
    }
}
