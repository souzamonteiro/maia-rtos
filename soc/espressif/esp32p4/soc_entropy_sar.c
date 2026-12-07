/*
 * ESP32-P4 SAR ADC entropy source for MaiaRTOS.
 *
 * Adapted from ESP-IDF v5.4.2 (f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0):
 * components/bootloader_support/src/bootloader_random_esp32p4.c,
 * bootloader_random.c (bootloader_fill_random) and the REGI2C master access in
 * components/esp_rom/patches/esp_rom_regi2c_esp32p4.c.
 * SPDX-FileCopyrightText: 2010-2025 Espressif Systems (Shanghai) CO LTD.
 * SPDX-License-Identifier: Apache-2.0 (LICENSES/Apache-2.0.txt).
 *
 * Changes from upstream: no ESP-IDF headers/runtime or ROM helpers; register
 * state is captured and restored with read-back instead of the upstream
 * disable writes; every wait is bounded; the stale SAR1 done flag is cleared
 * before waiting for a fresh conversion; SAR REGI2C writes are read back.
 */
#include <maia/arch/irq.h>
#include <maia/soc/esp32p4_entropy.h>
#include <maia/soc/esp32p4_regs.h>

#ifdef MAIA_ENTROPY_TEST
uint32_t maia_entropy_test_read(uintptr_t address);
void maia_entropy_test_write(uintptr_t address, uint32_t value);
uint32_t maia_entropy_test_cycles(void);
#define ent_read maia_entropy_test_read
#define ent_write maia_entropy_test_write
#define ent_cycles maia_entropy_test_cycles
#else
static inline uint32_t ent_read(uintptr_t address) { return MAIA_MMIO32(address); }
static inline void ent_write(uintptr_t address, uint32_t value) {
    MAIA_MMIO32(address) = value;
    __asm__ volatile("fence iorw, iorw" ::: "memory");
}
static inline uint32_t ent_cycles(void) {
    uint32_t value;
    __asm__ volatile("csrr %0, mcycle" : "=r"(value));
    return value;
}
#endif

/* reg_base.h: HPPERIPH1 0x500C0000, LPAON 0x50110000, LPPERIPH 0x50120000. */
#define SOC_CLK_CTRL2   (MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0x1CU) /* bit5 ADC APB. */
#define PERI_CLK_CTRL23 (MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xA0U) /* bit0 ADC. */
#define PERI_CLK_CTRL24 (MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xA4U) /* [7:0] SAR1 div. */
#define ADC_APB_CLK_EN  (1UL << 5U)
#define ADC_CLK_EN      (1UL << 0U)
#define LP_PERI_CLK_EN  0x50120000U                    /* lpperi_reg.h */
#define LP_I2CMST_CLK   (1UL << 27U)
#define ANA_CTRL0       0x50124000U                    /* i2c_ana_mst_reg.h */
#define ANA_CONF1       (ANA_CTRL0 + 0x1CU)
#define ANA_CONF2       (ANA_CTRL0 + 0x20U)
#define ANA_CONF_FIELD  0x00FFFFFFU
#define ANA_SAR_SELECT  (1UL << 7U)
#define ANA_BUSY        (1UL << 25U)
#define ANA_WRITE       (1UL << 24U)
#define PMU_RF_PWC      0x5011515CU                    /* pmu_reg.h */
#define PMU_PERIF_I2C   (1UL << 27U)
#define MEAS1_MUX       0x50127010U                    /* lp_adc_reg.h */
#define SAR1_DIG_FORCE  (1UL << 31U)
#define ADC_CTRL        0x500DE000U                    /* adc_reg.h */
#define ADC_CTRL2       (ADC_CTRL + 0x04U)
#define ADC_PATT_TAB1   (ADC_CTRL + 0x18U)
#define ADC_INT_RAW     (ADC_CTRL + 0x54U)
#define ADC_INT_CLR     (ADC_CTRL + 0x5CU)
#define ADC_START_FORCE (1UL << 0U)
#define ADC_PATT_LEN_M  (0xFUL << 14U)
#define ADC_XPD_SAR_M   (0xFUL << 26U)   /* XPD_SAR1_FORCE [27:26], SAR2 [29:28]. */
#define ADC_TIMER_EN    (1UL << 24U)
#define ADC_TIMER_M     (0xFFFUL << 12U)
#define ADC_SAR1_DONE   (1UL << 31U)

/* regi2c_saradc.h: block 0x69, host 0. */
#define SAR_BLOCK       0x69U
#define SAR_INIT_LOW    0x0U
#define SAR_INIT_HIGH   0x1U
#define SAR_VDD_GRP1    0x9U   /* ENT_VDD_GRP1 bit4, DTEST_VDD_GRP1 [3:0]. */
#define SAR_INIT_CODE   2166U
#define SAR_ENT         0x10U

/* bootloader_random.c: CPU_CLK_FREQ_MHZ_BTLD * 16, at the 360 MHz maximum. */
#define BYTE_WAIT_CYCLES (360U * 16U)
#define ANA_POLL_BUDGET  100000U
#define DONE_WAIT_CYCLES (360U * 10000U)

enum { R_CLK2, R_CLK23, R_LPCLK, R_PMU, R_MEAS1, R_CONF1, R_CONF2, R_CTRL, R_CTRL2, R_PATT, R_COUNT };
static const uintptr_t k_regs[R_COUNT] = {
    SOC_CLK_CTRL2, PERI_CLK_CTRL23, LP_PERI_CLK_EN, PMU_RF_PWC, MEAS1_MUX,
    ANA_CONF1, ANA_CONF2, ADC_CTRL, ADC_CTRL2, ADC_PATT_TAB1,
};
static const uint8_t k_sar_addr[3] = {SAR_INIT_LOW, SAR_INIT_HIGH, SAR_VDD_GRP1};
static int g_faulted;

static int ana_idle(void) {
    for (uint32_t i = 0U; i < ANA_POLL_BUDGET; ++i)
        if ((ent_read(ANA_CTRL0) & ANA_BUSY) == 0U) return 1;
    return 0;
}

static int sar_read(uint8_t address, uint8_t *value) {
    if (!ana_idle()) return 0;
    ent_write(ANA_CTRL0, SAR_BLOCK | ((uint32_t)address << 8U));
    if (!ana_idle()) return 0;
    *value = (uint8_t)(ent_read(ANA_CTRL0) >> 16U);
    return 1;
}

/* Read-modify-write of bits [msb:lsb], as regi2c_write_mask_impl. */
static int sar_write_mask(uint8_t address, uint32_t msb, uint32_t lsb, uint32_t data) {
    uint8_t current;
    if (!sar_read(address, &current)) return 0;
    const uint32_t mask = ((1UL << (msb - lsb + 1U)) - 1U) << lsb;
    const uint32_t value = ((uint32_t)current & ~mask) | ((data << lsb) & mask);
    ent_write(ANA_CTRL0, SAR_BLOCK | ((uint32_t)address << 8U) | ANA_WRITE | ((value & 0xFFU) << 16U));
    return ana_idle();
}

static void set_bits(uintptr_t address, uint32_t mask, uint32_t value) {
    ent_write(address, (ent_read(address) & ~mask) | (value & mask));
}

/* Collect @p len bytes: the bootloader_fill_random() SOC_LP_TIMER loop. */
static void collect(uint8_t *out, size_t len) {
    for (size_t i = 0U; i < len; ++i) {
        uint32_t random = ent_read(MAIA_ESP32P4_WDEV_RND_REG);
        const uint32_t start = ent_cycles();
        do {
            random ^= ent_read(MAIA_ESP32P4_WDEV_RND_REG);
        } while (ent_cycles() - start < BYTE_WAIT_CYCLES);
        ent_write(MAIA_ESP32P4_LP_TIMER_UPDATE_REG, MAIA_ESP32P4_LP_TIMER_MAIN_TIMER_UPDATE);
        random ^= ent_read(MAIA_ESP32P4_LP_TIMER_MAIN_BUF0_LOW_REG) & 0xFFU;
        out[i] = (uint8_t)random;
    }
}

static maia_esp32p4_entropy_result_t enable_and_collect(
    uint8_t *out, size_t len, maia_esp32p4_entropy_report_t *r, int *sar_saved) {
    for (uint32_t i = 0U; i < 3U; ++i)
        if (!sar_read(k_sar_addr[i], &r->sar_before[i])) return MAIA_ESP32P4_ENTROPY_TIMEOUT;
    *sar_saved = 1;
    r->stage = 2U;

    r->sar_clk_div = ent_read(PERI_CLK_CTRL24) & 0xFFU;
    set_bits(ADC_CTRL, ADC_START_FORCE, ADC_START_FORCE);
    if (!sar_write_mask(SAR_INIT_HIGH, 3U, 0U, SAR_INIT_CODE >> 8U) ||
        !sar_write_mask(SAR_INIT_LOW, 7U, 0U, SAR_INIT_CODE & 0xFFU))
        return MAIA_ESP32P4_ENTROPY_TIMEOUT;
    /* Four pattern items: channel 10, attenuation 3; pattern length 0. */
    const uint32_t item = (10UL << 2U) | 3UL;
    ent_write(ADC_PATT_TAB1, (item << 18U) | (item << 12U) | (item << 6U) | item);
    set_bits(ADC_CTRL, ADC_PATT_LEN_M | ADC_XPD_SAR_M, ADC_XPD_SAR_M);
    if (!sar_write_mask(SAR_VDD_GRP1, 4U, 4U, 1U) || !sar_write_mask(SAR_VDD_GRP1, 3U, 0U, 0U))
        return MAIA_ESP32P4_ENTROPY_TIMEOUT;
    for (uint32_t i = 0U; i < 3U; ++i)
        if (!sar_read(k_sar_addr[i], &r->sar_active[i])) return MAIA_ESP32P4_ENTROPY_TIMEOUT;
    if (r->sar_active[0] != (SAR_INIT_CODE & 0xFFU) ||
        (r->sar_active[1] & 0xFU) != (SAR_INIT_CODE >> 8U) ||
        (r->sar_active[2] & 0x1FU) != SAR_ENT)
        return MAIA_ESP32P4_ENTROPY_UNAVAILABLE;
    r->stage = 3U;

    set_bits(ADC_CTRL, ADC_START_FORCE, 0U);
    ent_write(ADC_INT_CLR, ADC_SAR1_DONE);
    r->timer_target = (r->sar_clk_div * 25U) & 0xFFFU;
    set_bits(ADC_CTRL2, ADC_TIMER_EN | ADC_TIMER_M, ADC_TIMER_EN | (r->timer_target << 12U));
    const uint32_t wait_start = ent_cycles();
    while ((ent_read(ADC_INT_RAW) & ADC_SAR1_DONE) == 0U) {
        if (ent_cycles() - wait_start > DONE_WAIT_CYCLES) return MAIA_ESP32P4_ENTROPY_TIMEOUT;
    }
    r->done_cycles = ent_cycles() - wait_start;
    ent_write(ADC_INT_CLR, ADC_SAR1_DONE);
    r->stage = 4U;

    const uint32_t collect_start = ent_cycles();
    collect(out, len);
    r->collect_cycles = ent_cycles() - collect_start;
    r->stage = 5U;
    return MAIA_ESP32P4_ENTROPY_OK;
}

/* Undo in reverse dependency order: analog fields while routed and powered,
 * ADC registers while clocked, then route, power and clock gates. */
static int restore(const uint32_t *saved, const maia_esp32p4_entropy_report_t *r, int sar_saved) {
    int ok = 1;
    if (sar_saved) {
        for (uint32_t i = 3U; i-- > 0U;) {
            uint8_t check;
            if (!sar_write_mask(k_sar_addr[i], 7U, 0U, r->sar_before[i]) ||
                !sar_read(k_sar_addr[i], &check) || check != r->sar_before[i])
                ok = 0;
        }
    }
    for (uint32_t i = R_COUNT; i-- > 0U;) {
        /* ANA_CONF1/2 [31:24] are read-only status. */
        const uint32_t mask = (i == R_CONF1 || i == R_CONF2) ? ANA_CONF_FIELD : 0xFFFFFFFFU;
        ent_write(k_regs[i], saved[i]);
        if (((ent_read(k_regs[i]) ^ saved[i]) & mask) != 0U) ok = 0;
    }
    ent_write(ADC_INT_CLR, ADC_SAR1_DONE);
    return ok;
}

maia_esp32p4_entropy_result_t maia_esp32p4_sar_entropy_fill(
    void *buf, size_t len, maia_esp32p4_entropy_report_t *report) {
    maia_esp32p4_entropy_report_t local;
    maia_esp32p4_entropy_report_t *r = report != NULL ? report : &local;
    uint8_t *out = (uint8_t *)buf;
    for (size_t i = 0U; i < sizeof *r; ++i) ((volatile uint8_t *)r)[i] = 0U;
    if (out == NULL || len == 0U || len > MAIA_ESP32P4_SAR_ENTROPY_MAX)
        return MAIA_ESP32P4_ENTROPY_INVALID;
    for (size_t i = 0U; i < len; ++i) out[i] = 0U;

    const uintptr_t token = maia_arch_irq_save();
    maia_esp32p4_entropy_result_t result;
    if (g_faulted) {
        result = MAIA_ESP32P4_ENTROPY_FAULTED;
    } else if ((ent_read(ANA_CTRL0) & ANA_BUSY) != 0U) {
        result = MAIA_ESP32P4_ENTROPY_BUSY;
    } else {
        uint32_t saved[R_COUNT];
        int sar_saved = 0;
        for (uint32_t i = 0U; i < R_COUNT; ++i) saved[i] = ent_read(k_regs[i]);
        r->stage = 1U;
        set_bits(SOC_CLK_CTRL2, ADC_APB_CLK_EN, ADC_APB_CLK_EN);
        set_bits(PERI_CLK_CTRL23, ADC_CLK_EN, ADC_CLK_EN);
        set_bits(MEAS1_MUX, SAR1_DIG_FORCE, SAR1_DIG_FORCE);
        set_bits(PMU_RF_PWC, PMU_PERIF_I2C, PMU_PERIF_I2C);
        set_bits(LP_PERI_CLK_EN, LP_I2CMST_CLK, LP_I2CMST_CLK);
        /* regi2c_enable_block(): clear both route fields, select SAR. */
        ent_write(ANA_CONF2, (saved[R_CONF2] & ~ANA_CONF_FIELD) | ANA_SAR_SELECT);
        ent_write(ANA_CONF1, saved[R_CONF1] & ~ANA_CONF_FIELD);
        result = enable_and_collect(out, len, r, &sar_saved);
        if (restore(saved, r, sar_saved)) {
            r->restored = 1U;
        } else {
            g_faulted = 1;
            result = MAIA_ESP32P4_ENTROPY_RESTORE;
        }
    }
    maia_arch_irq_restore(token);
    if (result != MAIA_ESP32P4_ENTROPY_OK)
        for (size_t i = 0U; i < len; ++i) ((volatile uint8_t *)out)[i] = 0U;
    return result;
}
