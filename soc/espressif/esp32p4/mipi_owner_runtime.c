#include <maia/arch/irq.h>
#include <maia/kernel.h>
#include <maia/soc/esp32p4_regs.h>

#include "mipi_clock_fields_internal.h"
#include "mipi_owner_runtime_internal.h"

#ifdef MAIA_MIPI_OWNER_RUNTIME_TEST
int maia_mipi_owner_test_scheduler_started(void);
uint32_t maia_mipi_owner_test_read(uintptr_t address);
#define owner_scheduler_started maia_mipi_owner_test_scheduler_started
#define owner_read maia_mipi_owner_test_read
#else
#define owner_scheduler_started maia_sched_started
#define owner_read(address) MAIA_MMIO32(address)
#endif

#define OWNER_CAMERA_SYS_CLK MAIA_ESP32P4_HP_MIPI_SYS_CLK_REG
#define OWNER_CAMERA_PHY_CLK MAIA_ESP32P4_HP_MIPI_PHY_CLK_REG
#define OWNER_CAMERA_ISP_CLK (MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xA8U)
#define OWNER_CAMERA_RESET (MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xC0U)
#define OWNER_CAMERA_NORST (MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xCCU)
#define OWNER_CPU_CLK (MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0x14U)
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

static maia_esp32p4_mipi_owner_result_t camera_parked_readback(
    maia_esp32p4_camera_preflight_report_t *report) {
    uint32_t cpu = owner_read(OWNER_CPU_CLK);
    uint32_t sys = owner_read(OWNER_CAMERA_SYS_CLK);
    uint32_t phy = owner_read(OWNER_CAMERA_PHY_CLK);
    uint32_t isp = owner_read(OWNER_CAMERA_ISP_CLK);
    uint32_t reset = owner_read(OWNER_CAMERA_RESET);
    uint32_t norst = owner_read(OWNER_CAMERA_NORST);

    if ((sys & MAIA_MIPI_CAMERA_SYS_FIELDS) != 0U ||
        (phy & MAIA_MIPI_CAMERA_PHY_FIELDS) != 0U ||
        (reset & MAIA_MIPI_CAMERA_RESET_FIELDS) !=
            MAIA_MIPI_CAMERA_RESET_FIELDS ||
        (norst & MAIA_MIPI_CAMERA_NORST_FIELDS) != 0U) {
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
        result = camera_parked_readback(report);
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
