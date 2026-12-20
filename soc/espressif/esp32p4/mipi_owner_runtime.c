/*
 * CSI clock/reset sequence adapted from ESP-IDF f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0.
 * SPDX-FileCopyrightText: 2023-2024 Espressif Systems (Shanghai) CO LTD
 * SPDX-License-Identifier: MIT AND Apache-2.0
 */

#include <maia/arch/irq.h>
#include <maia/kernel.h>
#include <maia/soc/esp32p4_regs.h>

#include "mipi_clock_fields_internal.h"
#include "mipi_owner_runtime_internal.h"

#ifdef MAIA_MIPI_OWNER_RUNTIME_TEST
int maia_mipi_owner_test_scheduler_started(void);
uint32_t maia_mipi_owner_test_read(uintptr_t address);
void maia_mipi_owner_test_write(uintptr_t address, uint32_t value);
#define owner_scheduler_started maia_mipi_owner_test_scheduler_started
#define owner_read maia_mipi_owner_test_read
#define owner_write maia_mipi_owner_test_write
#else
#define owner_scheduler_started maia_sched_started
#define owner_read(address) MAIA_MMIO32(address)
static void owner_write(uintptr_t address, uint32_t value) {
    MAIA_MMIO32(address) = value;
    __asm__ volatile("fence iorw, iorw" ::: "memory");
}
#endif

#define OWNER_CAMERA_SYS_CLK MAIA_ESP32P4_HP_MIPI_SYS_CLK_REG
#define OWNER_CAMERA_PHY_CLK MAIA_ESP32P4_HP_MIPI_PHY_CLK_REG
#define OWNER_CAMERA_ISP_CLK (MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xA8U)
#define OWNER_CAMERA_RESET (MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xC0U)
#define OWNER_CAMERA_NORST (MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xCCU)
#define OWNER_CPU_CLK (MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0x14U)
#define OWNER_REF20_DIV (MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0x28U)
#define OWNER_REF20_GATE (MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0x2CU)
#define OWNER_CSI_HOST 0x5009F000U
#define OWNER_CSI_BRIDGE 0x5009F800U
#define OWNER_CSI_BRIDGE_DATA_ENABLE (OWNER_CSI_BRIDGE + 0x04U)
#define OWNER_CSI_BRIDGE_HOST_CONTROL (OWNER_CSI_BRIDGE + 0x40U)
#define OWNER_CSI_PHY_TEST_CTRL0 (OWNER_CSI_HOST + 0x50U)
#define OWNER_CSI_PHY_TEST_CTRL1 (OWNER_CSI_HOST + 0x54U)
#define OWNER_CSI_HOST_CLOCK (1U << 11U)
#define OWNER_CSI_BRIDGE_CLOCK (1U << 10U)
#define OWNER_CSI_CONFIG_CLOCK (1U << 4U)
#define OWNER_CSI_BRIDGE_CLOCK_LANE_ENABLE (1U << 0U)
#define OWNER_CSI_BRIDGE_CONFIG_CLOCK_ENABLE (1U << 1U)
#define OWNER_CSI_HOST_RESET (1U << 27U)
#define OWNER_CSI_BRIDGE_RESET (1U << 28U)
#define OWNER_CSI_ISP_RESET (1U << 29U)
#define OWNER_CSI_PHY_TEST_CTRL0_MASK 0x3U
#define OWNER_CSI_PHY_TEST_CTRL1_MASK ((1U << 16U) | 0xFFU)
#define OWNER_CSI_PHY_TEST_DOUT_MASK (0x7FU << 8U)
#define OWNER_CSI_PHY_TEST_CODE_NORMAL 0x00U
#define OWNER_CSI_PHY_TEST_CODE_HS_FREQ 0x44U
/* Pinned v5.4.2 selector; see EVIDENCE.md for the reference-capture scope. */
#define OWNER_CAMERA_HS_FREQ_RANGE 0x07U
#define OWNER_CAMERA_HS_FREQ_DATA (OWNER_CAMERA_HS_FREQ_RANGE << 1U)
#define OWNER_CSI_HOST_N_LANES_MASK 0x7U
#define OWNER_CSI_DPHY_STOPSTATE_MASK ((1U << 0U) | (1U << 16U))
#define OWNER_CAMERA_DPHY_READY_TIMEOUT_TICKS 100U
#define OWNER_CAMERA_DPHY_READY_MAX_POLLS 100000U
#define OWNER_CAMERA_DPHY_TICK_SAMPLE_INTERVAL 1024U
#define OWNER_DMA_CHEN0 (MAIA_ESP32P4_GDMA_BASE + 0x18U)
#define OWNER_DMA_CHEN1 (MAIA_ESP32P4_GDMA_BASE + 0x1CU)
#define OWNER_DMA_INTSTATUS0 (MAIA_ESP32P4_GDMA_BASE + 0x30U)
#define OWNER_DMA_RESET (MAIA_ESP32P4_GDMA_BASE + 0x58U)
#define OWNER_DMA_CH1_FIFO (MAIA_ESP32P4_GDMA_BASE + 0x234U)
#define OWNER_DMA_CH1_STATUS (MAIA_ESP32P4_GDMA_BASE + 0x288U)
#define OWNER_DMA_CH1_SIGNAL (MAIA_ESP32P4_GDMA_BASE + 0x290U)
#define OWNER_DMA_CH1_ENABLE_STATE_MASK ((1U << 1U) | (1U << 17U))

typedef maia_esp32p4_mipi_owner_result_t (*owner_transition_t)(
    maia_esp32p4_mipi_owner_state_t *state,
    maia_esp32p4_mipi_owner_id_t owner);

static maia_esp32p4_mipi_owner_state_t s_mipi_owner;

static int camera_task_context(void) {
    if (!owner_scheduler_started() || maia_arch_core_id() != 0U) {
        return 0;
    }
    uintptr_t previous = maia_arch_irq_save_local();
    maia_arch_irq_restore_local(previous);
    return (previous & 8U) != 0U;
}

static uint32_t camera_capture_inherited_isp(void) {
#if defined(MAIA_DIAGNOSTIC_CAMERA_RAW8_FRAME) || defined(MAIA_TAB5_CAMERA_APP)
    /* USB-reset snapshot; equals the ESP-IDF PLL160 ISP clock target. The
     * capture diagnostic releases ISP reset only for its frame and re-parks it. */
    return 0x02800000U;
#else
    return 0U;
#endif
}

static maia_esp32p4_mipi_owner_result_t camera_parked_readback(
    maia_esp32p4_camera_preflight_report_t *report, uint32_t allowed_isp) {
    uint32_t cpu = owner_read(OWNER_CPU_CLK);
    uint32_t sys = owner_read(OWNER_CAMERA_SYS_CLK);
    uint32_t phy = owner_read(OWNER_CAMERA_PHY_CLK);
    uint32_t isp = owner_read(OWNER_CAMERA_ISP_CLK);
    uint32_t reset = owner_read(OWNER_CAMERA_RESET);
    uint32_t norst = owner_read(OWNER_CAMERA_NORST);

    report->sys_fields = sys & MAIA_MIPI_CAMERA_SYS_FIELDS;
    report->phy_fields = phy & MAIA_MIPI_CAMERA_PHY_FIELDS;
    report->isp_fields = isp & MAIA_MIPI_CAMERA_ISP_FIELDS;
    report->reset_fields = reset & MAIA_MIPI_CAMERA_RESET_FIELDS;
    report->norst_fields = norst & MAIA_MIPI_CAMERA_NORST_FIELDS;

    if (report->sys_fields != 0U || report->phy_fields != 0U ||
        (report->isp_fields != 0U && report->isp_fields != allowed_isp) ||
        report->reset_fields != MAIA_MIPI_CAMERA_RESET_FIELDS ||
        report->norst_fields != 0U) {
        report->failure_flags |=
            MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_PARKED_FIELDS;
        return MAIA_ESP32P4_MIPI_OWNER_VERIFY;
    }

    if ((cpu & (1U << 13U)) == 0U || (sys & (1U << 5U)) == 0U) {
        report->failure_flags |=
            MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_DMA_BUS_CLOCK;
        return MAIA_ESP32P4_MIPI_OWNER_BUSY;
    }

    uint32_t dma_reset = owner_read(OWNER_DMA_RESET);
    uint32_t chen0 = owner_read(OWNER_DMA_CHEN0);
    uint32_t chen1 = owner_read(OWNER_DMA_CHEN1);
    uint32_t intstatus0 = owner_read(OWNER_DMA_INTSTATUS0);
    uint32_t ch1_status = owner_read(OWNER_DMA_CH1_STATUS);
    uint32_t ch1_fifo = owner_read(OWNER_DMA_CH1_FIFO);
    uint32_t ch1_signal = owner_read(OWNER_DMA_CH1_SIGNAL);

    if ((dma_reset & 1U) != 0U) {
        report->failure_flags |=
            MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_DMA_RESET;
    }
    if ((chen0 & OWNER_DMA_CH1_ENABLE_STATE_MASK) != 0U) {
        report->failure_flags |=
            MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_DMA_ENABLE;
    }
    if ((chen1 & (1U << 1U)) != 0U) {
        report->failure_flags |=
            MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_DMA_ABORT;
    }
    if ((intstatus0 & (1U << 1U)) != 0U) {
        report->failure_flags |=
            MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_DMA_PENDING;
    }
    if (ch1_status != 0U) {
        report->failure_flags |=
            MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_DMA_STATUS;
    }
    if ((ch1_fifo & 0x7FFFU) != 0U) {
        report->failure_flags |=
            MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_DMA_FIFO;
    }
    report->dma_ch1_signal = ch1_signal;
    uint32_t signal_writable =
        ch1_signal & MAIA_ESP32P4_MIPI_OWNER_DMA_CH1_SIGNAL_WRITABLE_MASK;
    if (signal_writable != 0U &&
        signal_writable !=
            MAIA_ESP32P4_MIPI_OWNER_DMA_CH1_SIGNAL_WRITABLE_MASK) {
        report->failure_flags |=
            MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_DMA_SIGNAL;
    }
    if (report->failure_flags != 0U) {
        return MAIA_ESP32P4_MIPI_OWNER_BUSY;
    }

    if (owner_read(OWNER_CPU_CLK) != cpu ||
        owner_read(OWNER_CAMERA_SYS_CLK) != sys ||
        owner_read(OWNER_CAMERA_PHY_CLK) != phy ||
        owner_read(OWNER_CAMERA_ISP_CLK) != isp ||
        owner_read(OWNER_CAMERA_RESET) != reset ||
        owner_read(OWNER_CAMERA_NORST) != norst ||
        owner_read(OWNER_DMA_RESET) != dma_reset ||
        (owner_read(OWNER_DMA_CHEN0) & OWNER_DMA_CH1_ENABLE_STATE_MASK) !=
            (chen0 & OWNER_DMA_CH1_ENABLE_STATE_MASK) ||
        (owner_read(OWNER_DMA_CHEN1) & (1U << 1U)) !=
            (chen1 & (1U << 1U)) ||
        (owner_read(OWNER_DMA_INTSTATUS0) & (1U << 1U)) !=
            (intstatus0 & (1U << 1U)) ||
        owner_read(OWNER_DMA_CH1_STATUS) != ch1_status ||
        owner_read(OWNER_DMA_CH1_FIFO) != ch1_fifo ||
        owner_read(OWNER_DMA_CH1_SIGNAL) != ch1_signal) {
        report->failure_flags |=
            MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_READBACK;
        return MAIA_ESP32P4_MIPI_OWNER_VERIFY;
    }

    return MAIA_ESP32P4_MIPI_OWNER_OK;
}

static int camera_update_field_observed(uintptr_t address, uint32_t mask,
                                        uint32_t bits,
                                        uint32_t *observed_out) {
    uint32_t before = owner_read(address);
    uint32_t expected = (before & ~mask) | bits;
    if (before != expected) {
        owner_write(address, expected);
    }
    uint32_t observed = owner_read(address);
    if (observed_out != 0) {
        *observed_out = observed;
    }
    return observed == expected;
}

static int camera_update_field(uintptr_t address, uint32_t mask,
                               uint32_t bits) {
    return camera_update_field_observed(address, mask, bits, 0);
}

static int camera_write_dphy_test_register(uintptr_t address, uint32_t value,
                                           uint32_t mask) {
    owner_write(address, value);
    return (owner_read(address) & mask) == (value & mask);
}

static int camera_program_dphy_hs_frequency_step(
    maia_esp32p4_camera_csi_report_t *report,
    int bridge_reset_asserted) {
    switch (report->stage) {
    case MAIA_ESP32P4_CAMERA_CSI_PARKED_ACCESS: {
        uint32_t reset = owner_read(OWNER_CAMERA_RESET);
        uint32_t phy_clock = owner_read(OWNER_CAMERA_PHY_CLK);
        uint32_t expected_resets =
            OWNER_CSI_ISP_RESET |
            (bridge_reset_asserted ? OWNER_CSI_BRIDGE_RESET : 0U);
        if ((reset & (OWNER_CSI_HOST_RESET | OWNER_CSI_BRIDGE_RESET |
                      OWNER_CSI_ISP_RESET)) != expected_resets ||
            (phy_clock & (OWNER_CSI_CONFIG_CLOCK | 0x3U)) !=
                (OWNER_CSI_CONFIG_CLOCK | 0x3U) ||
            (owner_read(OWNER_REF20_GATE) & (1U << 8U)) == 0U ||
            ((owner_read(OWNER_REF20_DIV) >> 16U) & 0xFFU) != 23U ||
            (owner_read(OWNER_CSI_HOST + 0x08U) & 1U) != 0U ||
            (owner_read(OWNER_CSI_HOST + 0x40U) & 1U) != 0U ||
            (owner_read(OWNER_CSI_HOST + 0x44U) & 1U) != 0U ||
            (!bridge_reset_asserted &&
             (owner_read(OWNER_CSI_BRIDGE + 0x04U) & 1U) != 0U)) {
            return 0;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_ACCESS_VERIFIED;
        return 1;
    }
    case MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_ACCESS_VERIFIED:
        if (!camera_write_dphy_test_register(
                OWNER_CSI_PHY_TEST_CTRL1,
                (1U << 16U) | OWNER_CSI_PHY_TEST_CODE_NORMAL,
                OWNER_CSI_PHY_TEST_CTRL1_MASK)) {
            return 0;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_RESET;
        return 1;
    case MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_RESET:
        if (!camera_write_dphy_test_register(
                OWNER_CSI_PHY_TEST_CTRL0, 1U,
                OWNER_CSI_PHY_TEST_CTRL0_MASK)) {
            return 0;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_RESET_ASSERTED;
        return 1;
    case MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_RESET_ASSERTED:
    case MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_RESET_RELEASED:
        if (!camera_write_dphy_test_register(
                OWNER_CSI_PHY_TEST_CTRL0, 0U,
                OWNER_CSI_PHY_TEST_CTRL0_MASK)) {
            return 0;
        }
        report->stage =
            report->stage == MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_RESET_ASSERTED
                ? MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_RESET_RELEASED
                : MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_IDLE;
        return 1;
    case MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_IDLE:
        if (!camera_write_dphy_test_register(
                OWNER_CSI_PHY_TEST_CTRL1,
                (1U << 16U) | OWNER_CSI_PHY_TEST_CODE_HS_FREQ,
                OWNER_CSI_PHY_TEST_CTRL1_MASK)) {
            return 0;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_CODE;
        return 1;
    case MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_CODE:
        if (!camera_write_dphy_test_register(
                OWNER_CSI_PHY_TEST_CTRL0, 2U,
                OWNER_CSI_PHY_TEST_CTRL0_MASK)) {
            return 0;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_CODE_LATCH_ASSERTED;
        return 1;
    case MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_CODE_LATCH_ASSERTED:
        if (!camera_write_dphy_test_register(
                OWNER_CSI_PHY_TEST_CTRL0, 0U,
                OWNER_CSI_PHY_TEST_CTRL0_MASK)) {
            return 0;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_CODE_LATCHED;
        return 1;
    case MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_CODE_LATCHED:
        if (!camera_write_dphy_test_register(
                OWNER_CSI_PHY_TEST_CTRL1, OWNER_CAMERA_HS_FREQ_DATA,
                OWNER_CSI_PHY_TEST_CTRL1_MASK)) {
            return 0;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_DATA_REGISTER_WRITTEN;
        return 1;
    case MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_DATA_REGISTER_WRITTEN:
        if (!camera_write_dphy_test_register(
                OWNER_CSI_PHY_TEST_CTRL0, 2U,
                OWNER_CSI_PHY_TEST_CTRL0_MASK)) {
            return 0;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_DATA_LATCH_ASSERTED;
        return 1;
    case MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_DATA_LATCH_ASSERTED:
        if (!camera_write_dphy_test_register(
                OWNER_CSI_PHY_TEST_CTRL0, 0U,
                OWNER_CSI_PHY_TEST_CTRL0_MASK)) {
            return 0;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_DATA_WRITTEN;
        return 1;
    case MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_DATA_WRITTEN: {
        uint32_t test_ctrl1 = owner_read(OWNER_CSI_PHY_TEST_CTRL1);
        report->dphy_test_dout = (test_ctrl1 >> 8U) & 0x7FU;
        if ((test_ctrl1 & OWNER_CSI_PHY_TEST_DOUT_MASK) !=
            (OWNER_CAMERA_HS_FREQ_DATA << 8U)) {
            return 0;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_VERIFIED;
        return 1;
    }
    default:
        return report->stage ==
               MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_VERIFIED;
    }
}

static int camera_program_dphy_hs_frequency(
    maia_esp32p4_camera_csi_report_t *report,
    int bridge_reset_asserted) {
    while (report->stage !=
           MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_VERIFIED) {
        if (!camera_program_dphy_hs_frequency_step(
                report, bridge_reset_asserted)) {
            return 0;
        }
    }
    return 1;
}

static maia_esp32p4_mipi_owner_result_t camera_prepare_csi_locked(
    maia_esp32p4_camera_csi_report_t *report) {
    const maia_esp32p4_mipi_owner_id_t camera = MAIA_ESP32P4_MIPI_OWNER_CAMERA;
    if (s_mipi_owner.phase[camera] != MAIA_ESP32P4_MIPI_OWNER_PHASE_RESERVED ||
        s_mipi_owner.phase[MAIA_ESP32P4_MIPI_OWNER_DISPLAY] !=
            MAIA_ESP32P4_MIPI_OWNER_PHASE_SETTLED) {
        return MAIA_ESP32P4_MIPI_OWNER_STATE;
    }
    maia_esp32p4_camera_preflight_report_t preflight = {0};
    maia_esp32p4_mipi_owner_result_t result = camera_parked_readback(&preflight, 0U);
    if (result != MAIA_ESP32P4_MIPI_OWNER_OK) {
        return result;
    }
    if ((owner_read(OWNER_REF20_GATE) & (1U << 8U)) == 0U ||
        ((owner_read(OWNER_REF20_DIV) >> 16U) & 0xFFU) != 23U) {
        return MAIA_ESP32P4_MIPI_OWNER_BUSY;
    }
    result = maia_esp32p4_mipi_owner_state_begin_first_effect(&s_mipi_owner,
                                                            camera);
    if (result != MAIA_ESP32P4_MIPI_OWNER_OK) {
        return result;
    }
    report->stage = MAIA_ESP32P4_CAMERA_CSI_EFFECT_STARTED;

    /*
     * ESP-IDF f5c3654: s_csi_claim_controller, then the first mipi_csi_brg_claim,
     * then the PHY config clock. Parked preflight already established asserted
     * host/bridge resets, disabled clocks and PLL_F20M mux selection.
     */
    if (!camera_update_field(OWNER_CAMERA_SYS_CLK, OWNER_CSI_HOST_CLOCK,
                             OWNER_CSI_HOST_CLOCK) ||
        !camera_update_field(OWNER_CAMERA_RESET, OWNER_CSI_HOST_RESET, 0U)) {
        goto failed;
    }
    report->stage = MAIA_ESP32P4_CAMERA_CSI_HOST_ACCESS;
    if (!camera_update_field(OWNER_CAMERA_SYS_CLK, OWNER_CSI_BRIDGE_CLOCK,
                             OWNER_CSI_BRIDGE_CLOCK) ||
        !camera_update_field(OWNER_CAMERA_RESET, OWNER_CSI_BRIDGE_RESET, 0U) ||
        !camera_update_field(OWNER_CSI_BRIDGE + 0x40U, 1U, 1U)) {
        goto failed;
    }
    report->stage = MAIA_ESP32P4_CAMERA_CSI_BRIDGE_ACCESS;
    if (!camera_update_field(OWNER_CAMERA_PHY_CLK, OWNER_CSI_CONFIG_CLOCK,
                             OWNER_CSI_CONFIG_CLOCK)) {
        goto failed;
    }
    report->stage = MAIA_ESP32P4_CAMERA_CSI_PHY_CLOCK;
    report->host_version = owner_read(OWNER_CSI_HOST);
    if (report->host_version != 0x3135302AU ||
        (owner_read(OWNER_CSI_HOST + 0x08U) & 1U) != 0U ||
        (owner_read(OWNER_CSI_HOST + 0x40U) & 1U) != 0U ||
        (owner_read(OWNER_CSI_HOST + 0x44U) & 1U) != 0U ||
        (owner_read(OWNER_CSI_BRIDGE + 0x04U) & 1U) != 0U) {
        goto failed;
    }
    report->stage = MAIA_ESP32P4_CAMERA_CSI_PARKED_ACCESS;
    if (!camera_program_dphy_hs_frequency(report, 0)) {
        goto failed;
    }
    return MAIA_ESP32P4_MIPI_OWNER_OK;

failed:
    result = maia_esp32p4_mipi_owner_state_quarantine(&s_mipi_owner, camera);
    return result == MAIA_ESP32P4_MIPI_OWNER_OK
               ? MAIA_ESP32P4_MIPI_OWNER_VERIFY : result;
}

static maia_esp32p4_mipi_owner_result_t camera_dphy_setup_advance_locked(
    maia_esp32p4_camera_csi_report_t *report) {
    const maia_esp32p4_mipi_owner_id_t camera =
        MAIA_ESP32P4_MIPI_OWNER_CAMERA;
    if (s_mipi_owner.phase[camera] !=
        MAIA_ESP32P4_MIPI_OWNER_PHASE_EFFECT_STARTED) {
        return MAIA_ESP32P4_MIPI_OWNER_STATE;
    }
    if (s_mipi_owner.phase[MAIA_ESP32P4_MIPI_OWNER_DISPLAY] !=
        MAIA_ESP32P4_MIPI_OWNER_PHASE_SETTLED) {
        goto failed;
    }

    maia_esp32p4_mipi_owner_result_t result;
    switch (report->stage) {
    case MAIA_ESP32P4_CAMERA_CSI_NOT_STARTED: {
        maia_esp32p4_camera_preflight_report_t preflight = {0};
        result = camera_parked_readback(&preflight, camera_capture_inherited_isp());
        if (result != MAIA_ESP32P4_MIPI_OWNER_OK ||
            (owner_read(OWNER_REF20_GATE) & (1U << 8U)) == 0U ||
            ((owner_read(OWNER_REF20_DIV) >> 16U) & 0xFFU) != 23U) {
            goto failed;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_PREFLIGHT_VERIFIED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    }
    case MAIA_ESP32P4_CAMERA_CSI_PREFLIGHT_VERIFIED:
        if (!camera_update_field(OWNER_CAMERA_SYS_CLK, OWNER_CSI_HOST_CLOCK,
                                 OWNER_CSI_HOST_CLOCK) ||
            !camera_update_field(OWNER_CAMERA_RESET, OWNER_CSI_HOST_RESET,
                                 0U)) {
            goto failed;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_HOST_ACCESS;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_HOST_ACCESS:
        /* Mirror the pinned mipi_csi_brg_claim clock/reset ordering. */
        if (!camera_update_field(OWNER_CAMERA_SYS_CLK,
                                 OWNER_CSI_BRIDGE_CLOCK,
                                 OWNER_CSI_BRIDGE_CLOCK)) {
            goto failed;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK:
        if (!camera_update_field(OWNER_CAMERA_RESET,
                                 OWNER_CSI_BRIDGE_RESET,
                                 OWNER_CSI_BRIDGE_RESET)) {
            goto failed;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_RESET_ASSERTED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_RESET_ASSERTED:
        if (!camera_update_field(OWNER_CAMERA_RESET,
                                 OWNER_CSI_BRIDGE_RESET, 0U)) {
            goto failed;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_RESET_RELEASED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_RESET_RELEASED:
        if (!camera_update_field(OWNER_CSI_BRIDGE + 0x40U, 1U, 1U)) {
            goto failed;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_BRIDGE_ACCESS;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_ACCESS:
        if (!camera_update_field(OWNER_CAMERA_PHY_CLK,
                                 OWNER_CSI_CONFIG_CLOCK,
                                 OWNER_CSI_CONFIG_CLOCK)) {
            goto failed;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_PHY_CLOCK;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_PHY_CLOCK:
        report->system_clock = owner_read(OWNER_CAMERA_SYS_CLK);
        if ((report->system_clock &
             (OWNER_CSI_HOST_CLOCK | OWNER_CSI_BRIDGE_CLOCK)) !=
            (OWNER_CSI_HOST_CLOCK | OWNER_CSI_BRIDGE_CLOCK)) {
            goto failed;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_SYSTEM_CLOCK_VERIFIED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_SYSTEM_CLOCK_VERIFIED:
        report->system_reset = owner_read(OWNER_CAMERA_RESET);
        if ((report->system_reset &
             (OWNER_CSI_HOST_RESET | OWNER_CSI_BRIDGE_RESET |
              OWNER_CSI_ISP_RESET)) !=
            OWNER_CSI_ISP_RESET) {
            goto failed;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_SYSTEM_RESET_VERIFIED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_SYSTEM_RESET_VERIFIED:
        report->phy_clock = owner_read(OWNER_CAMERA_PHY_CLK);
        if ((report->phy_clock & OWNER_CSI_CONFIG_CLOCK) == 0U) {
            goto failed;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_PHY_CONFIG_CLOCK_VERIFIED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_PHY_CONFIG_CLOCK_VERIFIED:
        report->host_version = owner_read(OWNER_CSI_HOST);
        if (report->host_version != 0x3135302AU) {
            goto failed;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_HOST_VERSION_VERIFIED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_HOST_VERSION_VERIFIED:
        if ((owner_read(OWNER_CAMERA_RESET) &
             (OWNER_CSI_HOST_RESET | OWNER_CSI_BRIDGE_RESET |
              OWNER_CSI_ISP_RESET)) !=
            OWNER_CSI_ISP_RESET) {
            goto failed;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_HOST_RESET_VERIFIED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_HOST_RESET_VERIFIED:
        if ((owner_read(OWNER_CSI_HOST + 0x08U) & 1U) != 0U) {
            goto failed;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_HOST_ENABLE_VERIFIED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_HOST_ENABLE_VERIFIED:
        if ((owner_read(OWNER_CSI_HOST + 0x40U) & 1U) != 0U) {
            goto failed;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_HOST_SHUTDOWN_VERIFIED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_HOST_SHUTDOWN_VERIFIED:
        if ((owner_read(OWNER_CSI_HOST + 0x44U) & 1U) != 0U) {
            goto failed;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_PARKED_ACCESS;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_PARKED_ACCESS:
    case MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_ACCESS_VERIFIED:
    case MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_RESET:
    case MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_RESET_ASSERTED:
    case MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_RESET_RELEASED:
    case MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_IDLE:
    case MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_CODE:
    case MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_CODE_LATCH_ASSERTED:
    case MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_CODE_LATCHED:
    case MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_DATA_REGISTER_WRITTEN:
    case MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_DATA_LATCH_ASSERTED:
    case MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_DATA_WRITTEN:
        if (!camera_program_dphy_hs_frequency_step(report, 0)) {
            goto failed;
        }
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_VERIFIED:
        if (!camera_update_field(OWNER_CSI_HOST + 0x04U,
                                 OWNER_CSI_HOST_N_LANES_MASK, 0U)) {
            goto failed;
        }
        report->active_lanes = 1U;
        report->stage = MAIA_ESP32P4_CAMERA_CSI_DPHY_LANES_CONFIGURED;
        if (!camera_update_field(OWNER_CSI_HOST + 0x40U, 1U, 1U)) {
            goto failed;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_DPHY_SHUTDOWN_RELEASED;
        if (!camera_update_field(OWNER_CSI_HOST + 0x44U, 1U, 1U)) {
            goto failed;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_DPHY_RESET_RELEASED;
        if (!camera_update_field(OWNER_CSI_HOST + 0x08U, 1U, 1U)) {
            goto failed;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_HOST_RESET_RELEASED;
        report->stage = MAIA_ESP32P4_CAMERA_CSI_DPHY_STOPSTATE_WAIT;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    default:
        return MAIA_ESP32P4_MIPI_OWNER_STATE;
    }

failed:
    result = maia_esp32p4_mipi_owner_state_quarantine(&s_mipi_owner, camera);
    return result == MAIA_ESP32P4_MIPI_OWNER_OK
               ? MAIA_ESP32P4_MIPI_OWNER_VERIFY : result;
}

static maia_esp32p4_mipi_owner_result_t
camera_bridge_clock_probe_advance_locked(
    maia_esp32p4_camera_csi_report_t *report) {
    const maia_esp32p4_mipi_owner_id_t camera =
        MAIA_ESP32P4_MIPI_OWNER_CAMERA;
    if (s_mipi_owner.phase[camera] !=
        MAIA_ESP32P4_MIPI_OWNER_PHASE_EFFECT_STARTED) {
        return MAIA_ESP32P4_MIPI_OWNER_STATE;
    }
    if (s_mipi_owner.phase[MAIA_ESP32P4_MIPI_OWNER_DISPLAY] !=
        MAIA_ESP32P4_MIPI_OWNER_PHASE_SETTLED) {
        goto failed;
    }

    maia_esp32p4_mipi_owner_result_t result;
    switch (report->stage) {
    case MAIA_ESP32P4_CAMERA_CSI_NOT_STARTED: {
        maia_esp32p4_camera_preflight_report_t preflight = {0};
        result = camera_parked_readback(&preflight, 0U);
        if (result != MAIA_ESP32P4_MIPI_OWNER_OK ||
            (owner_read(OWNER_REF20_GATE) & (1U << 8U)) == 0U ||
            ((owner_read(OWNER_REF20_DIV) >> 16U) & 0xFFU) != 23U) {
            goto failed;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_PREFLIGHT_VERIFIED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    }
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_PREFLIGHT_VERIFIED:
        if (!camera_update_field(OWNER_CAMERA_SYS_CLK,
                                 OWNER_CSI_HOST_CLOCK,
                                 OWNER_CSI_HOST_CLOCK) ||
            !camera_update_field(OWNER_CAMERA_RESET,
                                 OWNER_CSI_HOST_RESET, 0U)) {
            goto failed;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_HOST_ACCESS;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_HOST_ACCESS:
        if (!camera_update_field(OWNER_CAMERA_SYS_CLK,
                                 OWNER_CSI_BRIDGE_CLOCK,
                                 OWNER_CSI_BRIDGE_CLOCK)) {
            goto failed;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_BRIDGE_CLOCK;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_BRIDGE_CLOCK:
        if (!camera_update_field(OWNER_CAMERA_PHY_CLK,
                                 OWNER_CSI_CONFIG_CLOCK,
                                 OWNER_CSI_CONFIG_CLOCK)) {
            goto failed;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_PHY_CLOCK;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_PHY_CLOCK:
        report->system_clock = owner_read(OWNER_CAMERA_SYS_CLK);
        report->system_reset = owner_read(OWNER_CAMERA_RESET);
        report->phy_clock = owner_read(OWNER_CAMERA_PHY_CLK);
        if ((report->system_clock &
             (OWNER_CSI_HOST_CLOCK | OWNER_CSI_BRIDGE_CLOCK)) !=
                (OWNER_CSI_HOST_CLOCK | OWNER_CSI_BRIDGE_CLOCK) ||
            (report->system_reset &
             (OWNER_CSI_HOST_RESET | OWNER_CSI_BRIDGE_RESET |
              OWNER_CSI_ISP_RESET)) !=
                (OWNER_CSI_BRIDGE_RESET | OWNER_CSI_ISP_RESET) ||
            (report->phy_clock & OWNER_CSI_CONFIG_CLOCK) == 0U) {
            goto failed;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_READBACK_VERIFIED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_READBACK_VERIFIED:
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_HOST_VERSION_PENDING;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_HOST_VERSION_PENDING:
        report->host_version = owner_read(OWNER_CSI_HOST);
        if (report->host_version != 0x3135302AU) {
            goto failed;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_HOST_VERSION_VERIFIED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    default:
        return MAIA_ESP32P4_MIPI_OWNER_STATE;
    }

failed:
    result = maia_esp32p4_mipi_owner_state_quarantine(&s_mipi_owner, camera);
    return result == MAIA_ESP32P4_MIPI_OWNER_OK
               ? MAIA_ESP32P4_MIPI_OWNER_VERIFY : result;
}

maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_camera_dphy_setup_advance(
    maia_esp32p4_camera_csi_report_t *report) {
    if (report == 0) {
        return MAIA_ESP32P4_MIPI_OWNER_INVALID;
    }
    if (!camera_task_context()) {
        return MAIA_ESP32P4_MIPI_OWNER_CONTEXT;
    }

    uintptr_t irq = maia_arch_irq_save();
    maia_esp32p4_mipi_owner_result_t result =
        camera_dphy_setup_advance_locked(report);
    maia_arch_irq_restore(irq);
    return result;
}

maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_camera_bridge_clock_probe_advance(
    maia_esp32p4_camera_csi_report_t *report) {
    if (report == 0) {
        return MAIA_ESP32P4_MIPI_OWNER_INVALID;
    }
    if (!camera_task_context()) {
        return MAIA_ESP32P4_MIPI_OWNER_CONTEXT;
    }

    uintptr_t irq = maia_arch_irq_save();
    maia_esp32p4_mipi_owner_result_t result =
        camera_bridge_clock_probe_advance_locked(report);
    maia_arch_irq_restore(irq);
    return result;
}

static maia_esp32p4_mipi_owner_result_t
camera_bridge_clock_lane_off_probe_advance_locked(
    maia_esp32p4_camera_csi_report_t *report) {
    const maia_esp32p4_mipi_owner_id_t camera =
        MAIA_ESP32P4_MIPI_OWNER_CAMERA;
    if (s_mipi_owner.phase[camera] !=
        MAIA_ESP32P4_MIPI_OWNER_PHASE_EFFECT_STARTED) {
        return MAIA_ESP32P4_MIPI_OWNER_STATE;
    }
    if (s_mipi_owner.phase[MAIA_ESP32P4_MIPI_OWNER_DISPLAY] !=
        MAIA_ESP32P4_MIPI_OWNER_PHASE_SETTLED) {
        goto failed;
    }

    maia_esp32p4_mipi_owner_result_t result;
    switch (report->stage) {
    case MAIA_ESP32P4_CAMERA_CSI_NOT_STARTED: {
        maia_esp32p4_camera_preflight_report_t preflight = {0};
        result = camera_parked_readback(&preflight, 0U);
        if (result != MAIA_ESP32P4_MIPI_OWNER_OK ||
            (owner_read(OWNER_REF20_GATE) & (1U << 8U)) == 0U ||
            ((owner_read(OWNER_REF20_DIV) >> 16U) & 0xFFU) != 23U) {
            goto failed;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_PREFLIGHT_VERIFIED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    }
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_PREFLIGHT_VERIFIED:
        if (!camera_update_field(OWNER_CAMERA_SYS_CLK,
                                 OWNER_CSI_HOST_CLOCK,
                                 OWNER_CSI_HOST_CLOCK) ||
            !camera_update_field(OWNER_CAMERA_RESET,
                                 OWNER_CSI_HOST_RESET, 0U)) {
            goto failed;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_HOST_ACCESS;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_HOST_ACCESS:
        if (!camera_update_field(OWNER_CAMERA_SYS_CLK,
                                 OWNER_CSI_BRIDGE_CLOCK,
                                 OWNER_CSI_BRIDGE_CLOCK)) {
            goto failed;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_MODULE_CLOCK;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_MODULE_CLOCK: {
        uint32_t reset = owner_read(OWNER_CAMERA_RESET);
        owner_write(OWNER_CAMERA_RESET, reset | OWNER_CSI_BRIDGE_RESET);
        report->system_reset = owner_read(OWNER_CAMERA_RESET);
        if ((report->system_reset &
             (OWNER_CSI_HOST_RESET | OWNER_CSI_BRIDGE_RESET |
              OWNER_CSI_ISP_RESET)) !=
            (OWNER_CSI_BRIDGE_RESET | OWNER_CSI_ISP_RESET)) {
            goto failed;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_RESET_ASSERTED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    }
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_RESET_ASSERTED:
        if (!camera_update_field(OWNER_CAMERA_RESET,
                                 OWNER_CSI_BRIDGE_RESET, 0U)) {
            goto failed;
        }
        report->system_reset = owner_read(OWNER_CAMERA_RESET);
        if ((report->system_reset &
             (OWNER_CSI_HOST_RESET | OWNER_CSI_BRIDGE_RESET |
              OWNER_CSI_ISP_RESET)) != OWNER_CSI_ISP_RESET ||
            (owner_read(OWNER_CSI_HOST + 0x08U) & 1U) != 0U ||
            (owner_read(OWNER_CSI_HOST + 0x40U) & 1U) != 0U ||
            (owner_read(OWNER_CSI_HOST + 0x44U) & 1U) != 0U ||
            (owner_read(OWNER_CSI_BRIDGE_DATA_ENABLE) & 1U) != 0U) {
            goto failed;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_RESET_RELEASED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_RESET_RELEASED: {
        uint32_t control = owner_read(OWNER_CSI_BRIDGE_HOST_CONTROL);
        if ((control & OWNER_CSI_BRIDGE_CONFIG_CLOCK_ENABLE) == 0U ||
            (owner_read(OWNER_CSI_BRIDGE_DATA_ENABLE) & 1U) != 0U) {
            goto failed;
        }
        uint32_t expected = control & ~OWNER_CSI_BRIDGE_CLOCK_LANE_ENABLE;
        if (control != expected) {
            owner_write(OWNER_CSI_BRIDGE_HOST_CONTROL, expected);
        }
        report->bridge_host_control =
            owner_read(OWNER_CSI_BRIDGE_HOST_CONTROL);
        if (report->bridge_host_control != expected ||
            (report->bridge_host_control &
             OWNER_CSI_BRIDGE_CONFIG_CLOCK_ENABLE) == 0U ||
            (report->bridge_host_control &
             OWNER_CSI_BRIDGE_CLOCK_LANE_ENABLE) != 0U ||
            (owner_read(OWNER_CSI_BRIDGE_DATA_ENABLE) & 1U) != 0U) {
            goto failed;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_CLOCK_LANE_OFF;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    }
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_CLOCK_LANE_OFF:
        if (!camera_update_field(OWNER_CAMERA_PHY_CLK,
                                 OWNER_CSI_CONFIG_CLOCK,
                                 OWNER_CSI_CONFIG_CLOCK)) {
            goto failed;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_PHY_CLOCK;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_PHY_CLOCK:
        report->system_clock = owner_read(OWNER_CAMERA_SYS_CLK);
        report->system_reset = owner_read(OWNER_CAMERA_RESET);
        report->phy_clock = owner_read(OWNER_CAMERA_PHY_CLK);
        report->bridge_host_control =
            owner_read(OWNER_CSI_BRIDGE_HOST_CONTROL);
        if ((report->system_clock &
             (OWNER_CSI_HOST_CLOCK | OWNER_CSI_BRIDGE_CLOCK)) !=
                (OWNER_CSI_HOST_CLOCK | OWNER_CSI_BRIDGE_CLOCK) ||
            (report->system_reset &
             (OWNER_CSI_HOST_RESET | OWNER_CSI_BRIDGE_RESET |
              OWNER_CSI_ISP_RESET)) != OWNER_CSI_ISP_RESET ||
            (report->phy_clock &
             (OWNER_CSI_CONFIG_CLOCK | 0x3U)) !=
                (OWNER_CSI_CONFIG_CLOCK | 0x3U) ||
            (report->bridge_host_control &
             (OWNER_CSI_BRIDGE_CLOCK_LANE_ENABLE |
              OWNER_CSI_BRIDGE_CONFIG_CLOCK_ENABLE)) !=
                OWNER_CSI_BRIDGE_CONFIG_CLOCK_ENABLE ||
            (owner_read(OWNER_CSI_BRIDGE_DATA_ENABLE) & 1U) != 0U) {
            goto failed;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_READBACK_VERIFIED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_READBACK_VERIFIED:
        report->stage = MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_HOST_VERSION_PENDING;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_HOST_VERSION_PENDING:
        report->host_version = owner_read(OWNER_CSI_HOST);
        if (report->host_version != 0x3135302AU) {
            goto failed;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_HOST_VERSION_VERIFIED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    default:
        return MAIA_ESP32P4_MIPI_OWNER_STATE;
    }

failed:
    result = maia_esp32p4_mipi_owner_state_quarantine(&s_mipi_owner, camera);
    return result == MAIA_ESP32P4_MIPI_OWNER_OK
               ? MAIA_ESP32P4_MIPI_OWNER_VERIFY : result;
}

maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_camera_bridge_clock_lane_off_probe_advance(
    maia_esp32p4_camera_csi_report_t *report) {
    if (report == 0) {
        return MAIA_ESP32P4_MIPI_OWNER_INVALID;
    }
    if (!camera_task_context()) {
        return MAIA_ESP32P4_MIPI_OWNER_CONTEXT;
    }

    uintptr_t irq = maia_arch_irq_save();
    maia_esp32p4_mipi_owner_result_t result =
        camera_bridge_clock_lane_off_probe_advance_locked(report);
    maia_arch_irq_restore(irq);
    return result;
}

static maia_esp32p4_mipi_owner_result_t
camera_bridge_config_clock_off_probe_advance_locked(
    maia_esp32p4_camera_csi_report_t *report) {
    const maia_esp32p4_mipi_owner_id_t camera =
        MAIA_ESP32P4_MIPI_OWNER_CAMERA;
    if (s_mipi_owner.phase[camera] !=
        MAIA_ESP32P4_MIPI_OWNER_PHASE_EFFECT_STARTED) {
        return MAIA_ESP32P4_MIPI_OWNER_STATE;
    }
    if (s_mipi_owner.phase[MAIA_ESP32P4_MIPI_OWNER_DISPLAY] !=
        MAIA_ESP32P4_MIPI_OWNER_PHASE_SETTLED) {
        goto failed;
    }

    maia_esp32p4_mipi_owner_result_t result;
    switch (report->stage) {
    case MAIA_ESP32P4_CAMERA_CSI_NOT_STARTED: {
        maia_esp32p4_camera_preflight_report_t preflight = {0};
        result = camera_parked_readback(&preflight, 0U);
        if (result != MAIA_ESP32P4_MIPI_OWNER_OK ||
            (owner_read(OWNER_REF20_GATE) & (1U << 8U)) == 0U ||
            ((owner_read(OWNER_REF20_DIV) >> 16U) & 0xFFU) != 23U) {
            goto failed;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_PREFLIGHT_VERIFIED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    }
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_PREFLIGHT_VERIFIED:
        if (!camera_update_field(OWNER_CAMERA_SYS_CLK,
                                 OWNER_CSI_HOST_CLOCK,
                                 OWNER_CSI_HOST_CLOCK) ||
            !camera_update_field(OWNER_CAMERA_RESET,
                                 OWNER_CSI_HOST_RESET, 0U)) {
            goto failed;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_HOST_ACCESS;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_HOST_ACCESS:
        if (!camera_update_field(OWNER_CAMERA_SYS_CLK,
                                 OWNER_CSI_BRIDGE_CLOCK,
                                 OWNER_CSI_BRIDGE_CLOCK)) {
            goto failed;
        }
        report->stage = MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_MODULE_CLOCK;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_MODULE_CLOCK: {
        uint32_t reset = owner_read(OWNER_CAMERA_RESET);
        owner_write(OWNER_CAMERA_RESET, reset | OWNER_CSI_BRIDGE_RESET);
        report->system_reset = owner_read(OWNER_CAMERA_RESET);
        if ((report->system_reset &
             (OWNER_CSI_HOST_RESET | OWNER_CSI_BRIDGE_RESET |
              OWNER_CSI_ISP_RESET)) !=
            (OWNER_CSI_BRIDGE_RESET | OWNER_CSI_ISP_RESET)) {
            goto failed;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_RESET_ASSERTED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    }
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_RESET_ASSERTED:
        if (!camera_update_field(OWNER_CAMERA_RESET,
                                 OWNER_CSI_BRIDGE_RESET, 0U)) {
            goto failed;
        }
        report->system_reset = owner_read(OWNER_CAMERA_RESET);
        if ((report->system_reset &
             (OWNER_CSI_HOST_RESET | OWNER_CSI_BRIDGE_RESET |
              OWNER_CSI_ISP_RESET)) != OWNER_CSI_ISP_RESET ||
            (owner_read(OWNER_CSI_HOST + 0x08U) & 1U) != 0U ||
            (owner_read(OWNER_CSI_HOST + 0x40U) & 1U) != 0U ||
            (owner_read(OWNER_CSI_HOST + 0x44U) & 1U) != 0U ||
            (owner_read(OWNER_CSI_BRIDGE_DATA_ENABLE) & 1U) != 0U) {
            goto failed;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_RESET_RELEASED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_RESET_RELEASED: {
        uint32_t control = owner_read(OWNER_CSI_BRIDGE_HOST_CONTROL);
        if ((control & OWNER_CSI_BRIDGE_CLOCK_LANE_ENABLE) == 0U ||
            (control & OWNER_CSI_BRIDGE_CONFIG_CLOCK_ENABLE) == 0U ||
            (owner_read(OWNER_CSI_BRIDGE_DATA_ENABLE) & 1U) != 0U) {
            goto failed;
        }
        uint32_t expected = control & ~OWNER_CSI_BRIDGE_CONFIG_CLOCK_ENABLE;
        if (control != expected) {
            owner_write(OWNER_CSI_BRIDGE_HOST_CONTROL, expected);
        }
        report->bridge_host_control =
            owner_read(OWNER_CSI_BRIDGE_HOST_CONTROL);
        if (report->bridge_host_control != expected ||
            (report->bridge_host_control &
             OWNER_CSI_BRIDGE_CLOCK_LANE_ENABLE) == 0U ||
            (report->bridge_host_control &
             OWNER_CSI_BRIDGE_CONFIG_CLOCK_ENABLE) != 0U ||
            (owner_read(OWNER_CSI_BRIDGE_DATA_ENABLE) & 1U) != 0U) {
            goto failed;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_CLOCK_CONFIG_OFF;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    }
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_CLOCK_CONFIG_OFF:
        if (!camera_update_field(OWNER_CAMERA_PHY_CLK,
                                 OWNER_CSI_CONFIG_CLOCK,
                                 OWNER_CSI_CONFIG_CLOCK)) {
            goto failed;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_PHY_CLOCK;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_PHY_CLOCK:
        report->system_clock = owner_read(OWNER_CAMERA_SYS_CLK);
        report->system_reset = owner_read(OWNER_CAMERA_RESET);
        report->phy_clock = owner_read(OWNER_CAMERA_PHY_CLK);
        report->bridge_host_control =
            owner_read(OWNER_CSI_BRIDGE_HOST_CONTROL);
        if ((report->system_clock &
             (OWNER_CSI_HOST_CLOCK | OWNER_CSI_BRIDGE_CLOCK)) !=
                (OWNER_CSI_HOST_CLOCK | OWNER_CSI_BRIDGE_CLOCK) ||
            (report->system_reset &
             (OWNER_CSI_HOST_RESET | OWNER_CSI_BRIDGE_RESET |
              OWNER_CSI_ISP_RESET)) != OWNER_CSI_ISP_RESET ||
            (report->phy_clock &
             (OWNER_CSI_CONFIG_CLOCK | 0x3U)) !=
                (OWNER_CSI_CONFIG_CLOCK | 0x3U) ||
            (report->bridge_host_control &
             (OWNER_CSI_BRIDGE_CLOCK_LANE_ENABLE |
              OWNER_CSI_BRIDGE_CONFIG_CLOCK_ENABLE)) !=
                OWNER_CSI_BRIDGE_CLOCK_LANE_ENABLE ||
            (owner_read(OWNER_CSI_BRIDGE_DATA_ENABLE) & 1U) != 0U) {
            goto failed;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_READBACK_VERIFIED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_READBACK_VERIFIED:
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_HOST_VERSION_PENDING;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_HOST_VERSION_PENDING:
        report->host_version = owner_read(OWNER_CSI_HOST);
        if (report->host_version != 0x3135302AU) {
            goto failed;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_HOST_VERSION_VERIFIED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    default:
        return MAIA_ESP32P4_MIPI_OWNER_STATE;
    }

failed:
    result = maia_esp32p4_mipi_owner_state_quarantine(&s_mipi_owner, camera);
    return result == MAIA_ESP32P4_MIPI_OWNER_OK
               ? MAIA_ESP32P4_MIPI_OWNER_VERIFY : result;
}

maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_camera_bridge_config_clock_off_probe_advance(
    maia_esp32p4_camera_csi_report_t *report) {
    if (report == 0) {
        return MAIA_ESP32P4_MIPI_OWNER_INVALID;
    }
    if (!camera_task_context()) {
        return MAIA_ESP32P4_MIPI_OWNER_CONTEXT;
    }

    uintptr_t irq = maia_arch_irq_save();
    maia_esp32p4_mipi_owner_result_t result =
        camera_bridge_config_clock_off_probe_advance_locked(report);
    maia_arch_irq_restore(irq);
    return result;
}

static maia_esp32p4_mipi_owner_result_t
camera_bridge_both_clocks_off_probe_advance_locked(
    maia_esp32p4_camera_csi_report_t *report) {
    const maia_esp32p4_mipi_owner_id_t camera =
        MAIA_ESP32P4_MIPI_OWNER_CAMERA;
    if (s_mipi_owner.phase[camera] !=
        MAIA_ESP32P4_MIPI_OWNER_PHASE_EFFECT_STARTED ||
        s_mipi_owner.phase[MAIA_ESP32P4_MIPI_OWNER_DISPLAY] !=
            MAIA_ESP32P4_MIPI_OWNER_PHASE_SETTLED) {
        return MAIA_ESP32P4_MIPI_OWNER_STATE;
    }

    maia_esp32p4_mipi_owner_result_t result;
    switch (report->stage) {
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_HOST_VERSION_VERIFIED:
        if (report->host_version != 0x3135302AU ||
            (owner_read(OWNER_CSI_BRIDGE_HOST_CONTROL) &
             (OWNER_CSI_BRIDGE_CLOCK_LANE_ENABLE |
              OWNER_CSI_BRIDGE_CONFIG_CLOCK_ENABLE)) !=
                OWNER_CSI_BRIDGE_CLOCK_LANE_ENABLE ||
            (owner_read(OWNER_CSI_BRIDGE_DATA_ENABLE) & 1U) != 0U) {
            goto failed;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_CONFIG_CLOCK_OFF_CONFIRMED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_CONFIG_CLOCK_OFF_CONFIRMED: {
        uint32_t control = owner_read(OWNER_CSI_BRIDGE_HOST_CONTROL);
        if ((control & (OWNER_CSI_BRIDGE_CLOCK_LANE_ENABLE |
                        OWNER_CSI_BRIDGE_CONFIG_CLOCK_ENABLE)) !=
                OWNER_CSI_BRIDGE_CLOCK_LANE_ENABLE ||
            (owner_read(OWNER_CSI_BRIDGE_DATA_ENABLE) & 1U) != 0U ||
            !camera_update_field(OWNER_CSI_BRIDGE_HOST_CONTROL,
                                 OWNER_CSI_BRIDGE_CLOCK_LANE_ENABLE, 0U)) {
            goto failed;
        }
        report->bridge_host_control =
            owner_read(OWNER_CSI_BRIDGE_HOST_CONTROL);
        if ((report->bridge_host_control &
             (OWNER_CSI_BRIDGE_CLOCK_LANE_ENABLE |
              OWNER_CSI_BRIDGE_CONFIG_CLOCK_ENABLE)) != 0U ||
            (owner_read(OWNER_CSI_BRIDGE_DATA_ENABLE) & 1U) != 0U) {
            goto failed;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_CLOCKS_OFF;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    }
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_CLOCKS_OFF:
        report->system_clock = owner_read(OWNER_CAMERA_SYS_CLK);
        report->system_reset = owner_read(OWNER_CAMERA_RESET);
        report->phy_clock = owner_read(OWNER_CAMERA_PHY_CLK);
        report->bridge_host_control =
            owner_read(OWNER_CSI_BRIDGE_HOST_CONTROL);
        if ((report->system_clock &
             (OWNER_CSI_HOST_CLOCK | OWNER_CSI_BRIDGE_CLOCK)) !=
                (OWNER_CSI_HOST_CLOCK | OWNER_CSI_BRIDGE_CLOCK) ||
            (report->system_reset &
             (OWNER_CSI_HOST_RESET | OWNER_CSI_BRIDGE_RESET |
              OWNER_CSI_ISP_RESET)) != OWNER_CSI_ISP_RESET ||
            (report->phy_clock &
             (OWNER_CSI_CONFIG_CLOCK | 0x3U)) !=
                (OWNER_CSI_CONFIG_CLOCK | 0x3U) ||
            (report->bridge_host_control &
             (OWNER_CSI_BRIDGE_CLOCK_LANE_ENABLE |
              OWNER_CSI_BRIDGE_CONFIG_CLOCK_ENABLE)) != 0U ||
            (owner_read(OWNER_CSI_BRIDGE_DATA_ENABLE) & 1U) != 0U) {
            goto failed;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_READBACK_VERIFIED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_READBACK_VERIFIED:
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_HOST_VERSION_PENDING;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_HOST_VERSION_PENDING:
        report->host_version = owner_read(OWNER_CSI_HOST);
        if (report->host_version != 0x3135302AU) {
            goto failed;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_HOST_VERSION_VERIFIED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    default:
        return MAIA_ESP32P4_MIPI_OWNER_STATE;
    }

failed:
    result = maia_esp32p4_mipi_owner_state_quarantine(&s_mipi_owner, camera);
    return result == MAIA_ESP32P4_MIPI_OWNER_OK
               ? MAIA_ESP32P4_MIPI_OWNER_VERIFY : result;
}

maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_camera_bridge_both_clocks_off_probe_advance(
    maia_esp32p4_camera_csi_report_t *report) {
    if (report == 0) {
        return MAIA_ESP32P4_MIPI_OWNER_INVALID;
    }
    if (report->stage == MAIA_ESP32P4_CAMERA_CSI_NOT_STARTED ||
        (report->stage >=
             MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_PREFLIGHT_VERIFIED &&
         report->stage <=
             MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_HOST_VERSION_PENDING)) {
        return maia_esp32p4_mipi_owner_camera_bridge_config_clock_off_probe_advance(
            report);
    }
    if (!camera_task_context()) {
        return MAIA_ESP32P4_MIPI_OWNER_CONTEXT;
    }

    uintptr_t irq = maia_arch_irq_save();
    maia_esp32p4_mipi_owner_result_t result =
        camera_bridge_both_clocks_off_probe_advance_locked(report);
    maia_arch_irq_restore(irq);
    return result;
}

static maia_esp32p4_mipi_owner_result_t
camera_bridge_and_phy_config_clocks_off_probe_advance_locked(
    maia_esp32p4_camera_csi_report_t *report) {
    const maia_esp32p4_mipi_owner_id_t camera =
        MAIA_ESP32P4_MIPI_OWNER_CAMERA;
    if (s_mipi_owner.phase[camera] !=
        MAIA_ESP32P4_MIPI_OWNER_PHASE_EFFECT_STARTED ||
        s_mipi_owner.phase[MAIA_ESP32P4_MIPI_OWNER_DISPLAY] !=
            MAIA_ESP32P4_MIPI_OWNER_PHASE_SETTLED) {
        return MAIA_ESP32P4_MIPI_OWNER_STATE;
    }

    maia_esp32p4_mipi_owner_result_t result;
    switch (report->stage) {
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_HOST_VERSION_VERIFIED:
        if (report->host_version != 0x3135302AU ||
            (owner_read(OWNER_CSI_BRIDGE_HOST_CONTROL) &
             (OWNER_CSI_BRIDGE_CLOCK_LANE_ENABLE |
              OWNER_CSI_BRIDGE_CONFIG_CLOCK_ENABLE)) != 0U ||
            (owner_read(OWNER_CSI_BRIDGE_DATA_ENABLE) & 1U) != 0U ||
            (owner_read(OWNER_CAMERA_PHY_CLK) &
             (OWNER_CSI_CONFIG_CLOCK | 0x3U)) !=
                (OWNER_CSI_CONFIG_CLOCK | 0x3U) ||
            !camera_update_field(OWNER_CAMERA_PHY_CLK,
                                 OWNER_CSI_CONFIG_CLOCK, 0U)) {
            goto failed;
        }
        report->phy_clock = owner_read(OWNER_CAMERA_PHY_CLK);
        report->bridge_host_control =
            owner_read(OWNER_CSI_BRIDGE_HOST_CONTROL);
        if ((report->phy_clock & (OWNER_CSI_CONFIG_CLOCK | 0x3U)) != 0x3U ||
            (report->bridge_host_control &
             (OWNER_CSI_BRIDGE_CLOCK_LANE_ENABLE |
              OWNER_CSI_BRIDGE_CONFIG_CLOCK_ENABLE)) != 0U ||
            (owner_read(OWNER_CSI_BRIDGE_DATA_ENABLE) & 1U) != 0U) {
            goto failed;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_DPHY_CONFIG_CLOCK_OFF;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_DPHY_CONFIG_CLOCK_OFF:
        report->system_clock = owner_read(OWNER_CAMERA_SYS_CLK);
        report->system_reset = owner_read(OWNER_CAMERA_RESET);
        report->phy_clock = owner_read(OWNER_CAMERA_PHY_CLK);
        report->bridge_host_control =
            owner_read(OWNER_CSI_BRIDGE_HOST_CONTROL);
        if ((report->system_clock &
             (OWNER_CSI_HOST_CLOCK | OWNER_CSI_BRIDGE_CLOCK)) !=
                (OWNER_CSI_HOST_CLOCK | OWNER_CSI_BRIDGE_CLOCK) ||
            (report->system_reset &
             (OWNER_CSI_HOST_RESET | OWNER_CSI_BRIDGE_RESET |
              OWNER_CSI_ISP_RESET)) != OWNER_CSI_ISP_RESET ||
            (report->phy_clock & (OWNER_CSI_CONFIG_CLOCK | 0x3U)) != 0x3U ||
            (report->bridge_host_control &
             (OWNER_CSI_BRIDGE_CLOCK_LANE_ENABLE |
              OWNER_CSI_BRIDGE_CONFIG_CLOCK_ENABLE)) != 0U ||
            (owner_read(OWNER_CSI_BRIDGE_DATA_ENABLE) & 1U) != 0U) {
            goto failed;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_DPHY_READBACK_VERIFIED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_DPHY_READBACK_VERIFIED:
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_DPHY_HOST_VERSION_PENDING;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    case MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_DPHY_HOST_VERSION_PENDING:
        report->host_version = owner_read(OWNER_CSI_HOST);
        if (report->host_version != 0x3135302AU) {
            goto failed;
        }
        report->stage =
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_DPHY_HOST_VERSION_VERIFIED;
        return MAIA_ESP32P4_MIPI_OWNER_OK;
    default:
        return MAIA_ESP32P4_MIPI_OWNER_STATE;
    }

failed:
    result = maia_esp32p4_mipi_owner_state_quarantine(&s_mipi_owner, camera);
    return result == MAIA_ESP32P4_MIPI_OWNER_OK
               ? MAIA_ESP32P4_MIPI_OWNER_VERIFY : result;
}

maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_camera_bridge_and_phy_config_clocks_off_probe_advance(
    maia_esp32p4_camera_csi_report_t *report) {
    if (report == 0) {
        return MAIA_ESP32P4_MIPI_OWNER_INVALID;
    }
    if (report->stage == MAIA_ESP32P4_CAMERA_CSI_NOT_STARTED ||
        (report->stage >=
             MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_PREFLIGHT_VERIFIED &&
         report->stage <=
             MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_HOST_VERSION_PENDING)) {
        return maia_esp32p4_mipi_owner_camera_bridge_both_clocks_off_probe_advance(
            report);
    }
    if (!camera_task_context()) {
        return MAIA_ESP32P4_MIPI_OWNER_CONTEXT;
    }

    uintptr_t irq = maia_arch_irq_save();
    maia_esp32p4_mipi_owner_result_t result =
        camera_bridge_and_phy_config_clocks_off_probe_advance_locked(report);
    maia_arch_irq_restore(irq);
    return result;
}

maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_camera_dphy_setup(
    maia_esp32p4_camera_csi_report_t *report) {
    if (report == 0) {
        return MAIA_ESP32P4_MIPI_OWNER_INVALID;
    }
    *report = (maia_esp32p4_camera_csi_report_t){0};
    if (!camera_task_context()) {
        return MAIA_ESP32P4_MIPI_OWNER_CONTEXT;
    }

    uintptr_t irq = maia_arch_irq_save();
    maia_esp32p4_mipi_owner_result_t result = MAIA_ESP32P4_MIPI_OWNER_OK;
    while (result == MAIA_ESP32P4_MIPI_OWNER_OK &&
           report->stage != MAIA_ESP32P4_CAMERA_CSI_DPHY_STOPSTATE_WAIT) {
        result = camera_dphy_setup_advance_locked(report);
    }
    maia_arch_irq_restore(irq);
    return result;
}

maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_camera_dphy_wait_stopstate(
    maia_esp32p4_camera_csi_report_t *report) {
    if (report == 0) {
        return MAIA_ESP32P4_MIPI_OWNER_INVALID;
    }
    if (!camera_task_context()) {
        return MAIA_ESP32P4_MIPI_OWNER_CONTEXT;
    }
    if (report->stage != MAIA_ESP32P4_CAMERA_CSI_DPHY_STOPSTATE_WAIT) {
        return MAIA_ESP32P4_MIPI_OWNER_STATE;
    }

    const maia_esp32p4_mipi_owner_id_t camera =
        MAIA_ESP32P4_MIPI_OWNER_CAMERA;
    uintptr_t irq = maia_arch_irq_save();
    int owner_active = s_mipi_owner.phase[camera] ==
                       MAIA_ESP32P4_MIPI_OWNER_PHASE_EFFECT_STARTED;
    maia_arch_irq_restore(irq);
    if (!owner_active) {
        return MAIA_ESP32P4_MIPI_OWNER_STATE;
    }

    const uint64_t start_us = maia_time_us();
    const uint64_t start_ticks = maia_tick_get();
    for (uint32_t poll = 0U;
         poll < OWNER_CAMERA_DPHY_READY_MAX_POLLS; ++poll) {
        report->dphy_poll_count = poll + 1U;
        report->dphy_stopstate = owner_read(OWNER_CSI_HOST + 0x4CU);
        if ((report->dphy_stopstate & OWNER_CSI_DPHY_STOPSTATE_MASK) ==
            OWNER_CSI_DPHY_STOPSTATE_MASK) {
            const uint64_t elapsed_us = maia_time_us() - start_us;
            report->dphy_elapsed_us =
                elapsed_us > UINT32_MAX ? UINT32_MAX : (uint32_t)elapsed_us;
            report->stage = MAIA_ESP32P4_CAMERA_CSI_DPHY_STOPSTATE_READY;
            return MAIA_ESP32P4_MIPI_OWNER_OK;
        }
        if ((poll % OWNER_CAMERA_DPHY_TICK_SAMPLE_INTERVAL) == 0U ||
            poll + 1U == OWNER_CAMERA_DPHY_READY_MAX_POLLS) {
            if (maia_tick_get() - start_ticks >=
                OWNER_CAMERA_DPHY_READY_TIMEOUT_TICKS) {
                break;
            }
        }
    }

    const uint64_t elapsed_us = maia_time_us() - start_us;
    report->dphy_elapsed_us =
        elapsed_us > UINT32_MAX ? UINT32_MAX : (uint32_t)elapsed_us;
    irq = maia_arch_irq_save();
    maia_esp32p4_mipi_owner_result_t result =
        maia_esp32p4_mipi_owner_state_quarantine(&s_mipi_owner, camera);
    maia_arch_irq_restore(irq);
    return result == MAIA_ESP32P4_MIPI_OWNER_OK
               ? MAIA_ESP32P4_MIPI_OWNER_VERIFY : result;
}

maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_camera_dphy_ready(
    maia_esp32p4_camera_csi_report_t *report) {
    maia_esp32p4_mipi_owner_result_t result =
        maia_esp32p4_mipi_owner_camera_dphy_setup(report);
    if (result != MAIA_ESP32P4_MIPI_OWNER_OK) {
        return result;
    }
    return maia_esp32p4_mipi_owner_camera_dphy_wait_stopstate(report);
}

maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_camera_prepare_csi(
    maia_esp32p4_camera_csi_report_t *report) {
    if (report == 0) {
        return MAIA_ESP32P4_MIPI_OWNER_INVALID;
    }
    *report = (maia_esp32p4_camera_csi_report_t){0};
    if (!camera_task_context()) {
        return MAIA_ESP32P4_MIPI_OWNER_CONTEXT;
    }
    uintptr_t irq = maia_arch_irq_save();
    maia_esp32p4_mipi_owner_result_t result = camera_prepare_csi_locked(report);
    maia_arch_irq_restore(irq);
    return result;
}

static maia_esp32p4_mipi_owner_result_t run_locked(
    owner_transition_t transition, maia_esp32p4_mipi_owner_id_t owner) {
    if (owner != MAIA_ESP32P4_MIPI_OWNER_DISPLAY &&
        owner != MAIA_ESP32P4_MIPI_OWNER_CAMERA) {
        return MAIA_ESP32P4_MIPI_OWNER_INVALID;
    }
    uintptr_t irq = maia_arch_irq_save();
    maia_esp32p4_mipi_owner_result_t result = transition(&s_mipi_owner, owner);
    maia_arch_irq_restore(irq);
    return result;
}

maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_reserve(
    maia_esp32p4_mipi_owner_id_t owner) {
    if (owner == MAIA_ESP32P4_MIPI_OWNER_CAMERA) {
        return MAIA_ESP32P4_MIPI_OWNER_STATE;
    }
    return run_locked(maia_esp32p4_mipi_owner_state_claim, owner);
}

maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_camera_reserve_parked(
    maia_esp32p4_camera_preflight_report_t *report) {
    if (report == 0) {
        return MAIA_ESP32P4_MIPI_OWNER_INVALID;
    }
    report->failure_flags = 0U;
    report->dma_ch1_signal = 0U;
    report->sys_fields = 0U;
    report->phy_fields = 0U;
    report->isp_fields = 0U;
    report->reset_fields = 0U;
    report->norst_fields = 0U;
    if (!camera_task_context()) {
        report->failure_flags |=
            MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_CONTEXT;
        return MAIA_ESP32P4_MIPI_OWNER_CONTEXT;
    }

    uintptr_t irq = maia_arch_irq_save();
    maia_esp32p4_mipi_owner_result_t result =
        maia_esp32p4_mipi_owner_state_claim(
            &s_mipi_owner, MAIA_ESP32P4_MIPI_OWNER_CAMERA);
    if (result == MAIA_ESP32P4_MIPI_OWNER_OK) {
        result = camera_parked_readback(report, camera_capture_inherited_isp());
        if (result != MAIA_ESP32P4_MIPI_OWNER_OK) {
            maia_esp32p4_mipi_owner_result_t cancel_result =
                maia_esp32p4_mipi_owner_state_cancel(
                    &s_mipi_owner, MAIA_ESP32P4_MIPI_OWNER_CAMERA);
            if (cancel_result != MAIA_ESP32P4_MIPI_OWNER_OK) {
                report->failure_flags |=
                    MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_CANCEL;
                result = cancel_result;
            }
        }
    } else if (result == MAIA_ESP32P4_MIPI_OWNER_BUSY) {
        report->failure_flags |=
            MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_OWNER;
    }
    maia_arch_irq_restore(irq);
    return result;
}

maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_camera_reset_field_probe(
    maia_esp32p4_camera_reset_probe_report_t *report) {
    if (report == 0) {
        return MAIA_ESP32P4_MIPI_OWNER_INVALID;
    }
    report->stage = MAIA_ESP32P4_CAMERA_RESET_PROBE_STAGE_NONE;
    report->preflight.failure_flags = 0U;
    report->preflight.dma_ch1_signal = 0U;
    report->preflight.sys_fields = 0U;
    report->preflight.phy_fields = 0U;
    report->preflight.isp_fields = 0U;
    report->preflight.reset_fields = 0U;
    report->preflight.norst_fields = 0U;
    report->reset_before = 0U;
    report->reset_release_readback = 0U;
    report->reset_restore_readback = 0U;
    report->lease_result = MAIA_ESP32P4_MIPI_OWNER_STATE;
    report->write_attempted = 0U;
    report->restore_verified = 0U;
    if (!camera_task_context()) {
        report->stage = MAIA_ESP32P4_CAMERA_RESET_PROBE_STAGE_PREFLIGHT;
        report->preflight.failure_flags |=
            MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_CONTEXT;
        return MAIA_ESP32P4_MIPI_OWNER_CONTEXT;
    }

    uintptr_t irq = maia_arch_irq_save();
    if (s_mipi_owner.phase[MAIA_ESP32P4_MIPI_OWNER_CAMERA] !=
        MAIA_ESP32P4_MIPI_OWNER_PHASE_RESERVED) {
        maia_arch_irq_restore(irq);
        return MAIA_ESP32P4_MIPI_OWNER_STATE;
    }

    maia_esp32p4_mipi_owner_result_t result =
        camera_parked_readback(&report->preflight, 0U);
    report->stage = MAIA_ESP32P4_CAMERA_RESET_PROBE_STAGE_PREFLIGHT;
    if (result != MAIA_ESP32P4_MIPI_OWNER_OK) {
        report->lease_result = maia_esp32p4_mipi_owner_state_cancel(
            &s_mipi_owner, MAIA_ESP32P4_MIPI_OWNER_CAMERA);
        if (report->lease_result != MAIA_ESP32P4_MIPI_OWNER_OK) {
            report->preflight.failure_flags |=
                MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_CANCEL;
            result = report->lease_result;
        }
        maia_arch_irq_restore(irq);
        return result;
    }

    report->reset_before = owner_read(OWNER_CAMERA_RESET);
    if ((report->reset_before & MAIA_MIPI_CAMERA_RESET_FIELDS) !=
        MAIA_MIPI_CAMERA_RESET_FIELDS) {
        report->preflight.failure_flags |=
            MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_PARKED_FIELDS;
        result = MAIA_ESP32P4_MIPI_OWNER_VERIFY;
        report->lease_result = maia_esp32p4_mipi_owner_state_cancel(
            &s_mipi_owner, MAIA_ESP32P4_MIPI_OWNER_CAMERA);
        if (report->lease_result != MAIA_ESP32P4_MIPI_OWNER_OK) {
            report->preflight.failure_flags |=
                MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_CANCEL;
            result = report->lease_result;
        }
        maia_arch_irq_restore(irq);
        return result;
    }

    result = maia_esp32p4_mipi_owner_state_begin_first_effect(
        &s_mipi_owner, MAIA_ESP32P4_MIPI_OWNER_CAMERA);
    if (result != MAIA_ESP32P4_MIPI_OWNER_OK) {
        report->lease_result = maia_esp32p4_mipi_owner_state_cancel(
            &s_mipi_owner, MAIA_ESP32P4_MIPI_OWNER_CAMERA);
        if (report->lease_result != MAIA_ESP32P4_MIPI_OWNER_OK) {
            report->preflight.failure_flags |=
                MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_CANCEL;
            result = report->lease_result;
        }
        maia_arch_irq_restore(irq);
        return result;
    }

    uint32_t release_expected =
        report->reset_before & ~OWNER_CSI_BRIDGE_RESET;
    report->write_attempted = 1U;
    owner_write(OWNER_CAMERA_RESET, release_expected);
    report->reset_release_readback = owner_read(OWNER_CAMERA_RESET);
    int released = report->reset_release_readback == release_expected;
    if (released) {
        report->stage =
            MAIA_ESP32P4_CAMERA_RESET_PROBE_STAGE_RESET_RELEASED;
    }
    int restored = camera_update_field_observed(
        OWNER_CAMERA_RESET, OWNER_CSI_BRIDGE_RESET,
        OWNER_CSI_BRIDGE_RESET, &report->reset_restore_readback);
    report->restore_verified = (uint8_t)restored;
    if (restored) {
        report->stage =
            MAIA_ESP32P4_CAMERA_RESET_PROBE_STAGE_RESET_RESTORED;
    }

    report->lease_result = maia_esp32p4_mipi_owner_state_quarantine(
        &s_mipi_owner, MAIA_ESP32P4_MIPI_OWNER_CAMERA);
    if (report->lease_result != MAIA_ESP32P4_MIPI_OWNER_OK) {
        report->stage = MAIA_ESP32P4_CAMERA_RESET_PROBE_STAGE_QUARANTINED;
        result = report->lease_result;
    } else {
        report->stage = MAIA_ESP32P4_CAMERA_RESET_PROBE_STAGE_QUARANTINED;
        result = released && restored ? MAIA_ESP32P4_MIPI_OWNER_OK
                                      : MAIA_ESP32P4_MIPI_OWNER_VERIFY;
    }
    if (result == MAIA_ESP32P4_MIPI_OWNER_OK) {
        report->stage = MAIA_ESP32P4_CAMERA_RESET_PROBE_STAGE_COMPLETE;
    }
    maia_arch_irq_restore(irq);
    return result;
}

maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_cancel(
    maia_esp32p4_mipi_owner_id_t owner) {
    return run_locked(maia_esp32p4_mipi_owner_state_cancel, owner);
}

maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_begin_effect(
    maia_esp32p4_mipi_owner_id_t owner) {
    return run_locked(maia_esp32p4_mipi_owner_state_begin_first_effect, owner);
}

maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_settle(
    maia_esp32p4_mipi_owner_id_t owner) {
    return run_locked(maia_esp32p4_mipi_owner_state_settle, owner);
}

maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_quarantine(
    maia_esp32p4_mipi_owner_id_t owner) {
    return run_locked(maia_esp32p4_mipi_owner_state_quarantine, owner);
}
