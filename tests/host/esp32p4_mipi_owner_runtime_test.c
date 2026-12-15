#include <stddef.h>
#include <assert.h>
#include <stdint.h>
#include <string.h>

#include <maia/arch/irq.h>
#include <maia/soc/esp32p4_regs.h>

#include "mipi_clock_fields_internal.h"
#include "mipi_owner_runtime_internal.h"

static uint32_t lock_acquires;
static uint32_t lock_releases;
static int scheduler_started;
static uint32_t current_core;
static uintptr_t irq_state = 8U;
static uint32_t mmio_reads;
static uint32_t change_read;
static uintptr_t change_address;
static uint32_t change_mask;
static unsigned drop_write;

enum {
    TEST_REG_CPU,
    TEST_REG_SYS,
    TEST_REG_PHY,
    TEST_REG_ISP,
    TEST_REG_RESET,
    TEST_REG_NORST,
    TEST_REG_DMA_RESET,
    TEST_REG_CHEN0,
    TEST_REG_CHEN1,
    TEST_REG_INTSTATUS0,
    TEST_REG_CH1_FIFO,
    TEST_REG_CH1_STATUS,
    TEST_REG_CH1_SIGNAL,
    TEST_REG_REF20_DIV,
    TEST_REG_REF20_GATE,
    TEST_REG_CSI_VERSION,
    TEST_REG_CSI_RESETN,
    TEST_REG_CSI_SHUTDOWNZ,
    TEST_REG_CSI_PHY_RSTZ,
    TEST_REG_CSI_N_LANES,
    TEST_REG_CSI_STOPSTATE,
    TEST_REG_CSI_ENABLE,
    TEST_REG_CSI_HOST_CTRL,
    TEST_REG_CSI_PHY_TEST_CTRL0,
    TEST_REG_CSI_PHY_TEST_CTRL1,
    TEST_REG_COUNT
};

static const uintptr_t test_addresses[TEST_REG_COUNT] = {
    MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0x14U,
    MAIA_ESP32P4_HP_MIPI_SYS_CLK_REG,
    MAIA_ESP32P4_HP_MIPI_PHY_CLK_REG,
    MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xA8U,
    MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xC0U,
    MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xCCU,
    MAIA_ESP32P4_GDMA_BASE + 0x58U,
    MAIA_ESP32P4_GDMA_BASE + 0x18U,
    MAIA_ESP32P4_GDMA_BASE + 0x1CU,
    MAIA_ESP32P4_GDMA_BASE + 0x30U,
    MAIA_ESP32P4_GDMA_BASE + 0x234U,
    MAIA_ESP32P4_GDMA_BASE + 0x288U,
    MAIA_ESP32P4_GDMA_BASE + 0x290U,
    MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0x28U,
    MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0x2CU,
    0x5009F000U,
    0x5009F008U,
    0x5009F040U,
    0x5009F044U,
    0x5009F004U,
    0x5009F04CU,
    0x5009F804U,
    0x5009F840U,
    0x5009F050U,
    0x5009F054U,
};
static uint32_t registers[TEST_REG_COUNT];
static struct {
    unsigned index;
    uint32_t value;
} writes[32];
static unsigned write_count;
static uint32_t dphy_test_code;
static int dphy_testout_mismatch;
static uint64_t fake_time_us;
static uint64_t time_step_us;
static unsigned time_calls;
static uint64_t fake_ticks;
static uint64_t tick_step;
static unsigned stopstate_reads;
static unsigned stopstate_ready_after_reads;
static int stopstate_enabled;

static unsigned register_index(uintptr_t address) {
    for (unsigned index = 0U; index < TEST_REG_COUNT; ++index) {
        if (test_addresses[index] == address) {
            return index;
        }
    }
    assert(!"unknown test register");
    return 0U;
}

static void assert_register_accessible(unsigned index) {
    if ((index >= TEST_REG_CSI_VERSION &&
         index <= TEST_REG_CSI_PHY_TEST_CTRL1) ||
        index == TEST_REG_CSI_N_LANES || index == TEST_REG_CSI_STOPSTATE) {
        assert((registers[TEST_REG_SYS] & (1U << 11U)) != 0U);
        assert((registers[TEST_REG_RESET] & (1U << 27U)) == 0U);
        if (index == TEST_REG_CSI_PHY_TEST_CTRL0 ||
            index == TEST_REG_CSI_PHY_TEST_CTRL1) {
            uint32_t resets = registers[TEST_REG_RESET] & (7U << 27U);
            assert(resets == (1U << 29U) ||
                   resets == ((1U << 28U) | (1U << 29U)));
            assert((registers[TEST_REG_CSI_RESETN] & 1U) == 0U);
            assert((registers[TEST_REG_CSI_SHUTDOWNZ] & 1U) == 0U);
            assert((registers[TEST_REG_CSI_PHY_RSTZ] & 1U) == 0U);
            assert((registers[TEST_REG_CSI_ENABLE] & 1U) == 0U);
        }
    } else if (index == TEST_REG_CSI_ENABLE || index == TEST_REG_CSI_HOST_CTRL) {
        assert((registers[TEST_REG_SYS] & (1U << 10U)) != 0U);
        assert((registers[TEST_REG_RESET] & (1U << 28U)) == 0U);
    }
}

uintptr_t maia_arch_irq_save(void) {
    ++lock_acquires;
    return irq_state;
}

void maia_arch_irq_restore(uintptr_t previous) {
    assert(previous == irq_state);
    ++lock_releases;
}

uint32_t maia_arch_core_id(void) {
    return current_core;
}

int maia_mipi_owner_test_scheduler_started(void) {
    return scheduler_started;
}

uint32_t maia_mipi_owner_test_read(uintptr_t address) {
    unsigned index = register_index(address);
    assert_register_accessible(index);
    ++mmio_reads;
    if (change_read == mmio_reads && change_address == address) {
        registers[index] ^= change_mask;
    }
    if (index == TEST_REG_CSI_STOPSTATE) {
        unsigned read = stopstate_reads++;
        if (stopstate_enabled && read >= stopstate_ready_after_reads) {
            return (1U << 16U) | 1U;
        }
    }
    return registers[index];
}

void maia_mipi_owner_test_write(uintptr_t address, uint32_t value) {
    unsigned index = register_index(address);
    assert(lock_acquires == lock_releases + 1U);
    assert_register_accessible(index);
    assert(write_count < sizeof writes / sizeof writes[0]);
    writes[write_count].index = index;
    writes[write_count++].value = value;
    if (write_count != drop_write) {
        uint32_t before = registers[index];
        registers[index] = value;
        if (index == TEST_REG_CSI_PHY_TEST_CTRL0) {
            uint32_t test_ctrl1 = registers[TEST_REG_CSI_PHY_TEST_CTRL1];
            uint32_t old_clock = before & 2U;
            uint32_t new_clock = value & 2U;
            if (old_clock != 0U && new_clock == 0U &&
                (test_ctrl1 & (1U << 16U)) != 0U) {
                dphy_test_code = test_ctrl1 & 0xFFU;
            } else if (old_clock == 0U && new_clock != 0U &&
                       (test_ctrl1 & (1U << 16U)) == 0U &&
                       dphy_test_code == 0x44U) {
                uint32_t dout = dphy_testout_mismatch ? 0x0CU : 0x0EU;
                registers[TEST_REG_CSI_PHY_TEST_CTRL1] =
                    (test_ctrl1 & 0x000100FFU) | (dout << 8U);
            }
        }
    }
}

static void set_register(uintptr_t address, uint32_t value) {
    registers[register_index(address)] = value;
}

static uint32_t get_register(uintptr_t address) {
    return registers[register_index(address)];
}

static void set_parked_camera_registers(void) {
    for (unsigned i = 0U; i < TEST_REG_COUNT; ++i) {
        registers[i] = 0U;
    }
    set_register(MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0x14U, 1U << 13U);
    set_register(MAIA_ESP32P4_HP_MIPI_SYS_CLK_REG, 1U << 5U);
    set_register(MAIA_ESP32P4_HP_MIPI_PHY_CLK_REG, 3U);
    set_register(MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xA8U, 0U);
    set_register(MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xC0U,
                 MAIA_MIPI_CAMERA_RESET_FIELDS);
    set_register(MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xCCU, 0U);
    set_register(MAIA_ESP32P4_GDMA_BASE + 0x18U, 1U | (1U << 2U));
    set_register(MAIA_ESP32P4_GDMA_BASE + 0x1CU, 1U << 2U);
    set_register(MAIA_ESP32P4_GDMA_BASE + 0x30U, 1U | (1U << 2U));
    set_register(MAIA_ESP32P4_GDMA_BASE + 0x290U, UINT32_MAX);
    mmio_reads = 0U;
    change_read = 0U;
    change_address = 0U;
    change_mask = 0U;
    dphy_test_code = 0U;
    dphy_testout_mismatch = 0;
    fake_time_us = 0U;
    time_step_us = 0U;
    time_calls = 0U;
    fake_ticks = 0U;
    tick_step = 0U;
    stopstate_reads = 0U;
    stopstate_ready_after_reads = 0U;
    stopstate_enabled = 0;
}

uint64_t maia_time_us(void) {
    ++time_calls;
    fake_time_us += time_step_us;
    return fake_time_us;
}

uint64_t maia_tick_get(void) {
    fake_ticks += tick_step;
    return fake_ticks;
}

void maia_task_delay_ticks(uint32_t ticks) {
    fake_time_us += (uint64_t)ticks * 1000U;
    fake_ticks += ticks;
}

static void test_csi_access(int fault) {
    const maia_esp32p4_mipi_owner_id_t display = MAIA_ESP32P4_MIPI_OWNER_DISPLAY;
    const maia_esp32p4_mipi_owner_id_t camera = MAIA_ESP32P4_MIPI_OWNER_CAMERA;
    maia_esp32p4_camera_csi_report_t access = {0};
    maia_esp32p4_camera_preflight_report_t preflight = {0};
    scheduler_started = 1;
    assert(maia_esp32p4_mipi_owner_camera_prepare_csi(&access) ==
           MAIA_ESP32P4_MIPI_OWNER_STATE);
    assert(mmio_reads == 0U && write_count == 0U);
    assert(maia_esp32p4_mipi_owner_reserve(display) == MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(maia_esp32p4_mipi_owner_begin_effect(display) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(maia_esp32p4_mipi_owner_settle(display) == MAIA_ESP32P4_MIPI_OWNER_OK);
    set_parked_camera_registers();
    registers[TEST_REG_SYS] |= 1U << 12U;
    registers[TEST_REG_RESET] |= 1U << 6U;
    registers[TEST_REG_CSI_VERSION] = 0x3135302AU;
    registers[TEST_REG_CSI_HOST_CTRL] = 2U;
    assert(maia_esp32p4_mipi_owner_camera_reserve_parked(&preflight) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(maia_esp32p4_mipi_owner_camera_prepare_csi(&access) ==
           MAIA_ESP32P4_MIPI_OWNER_BUSY);
    assert(access.stage == MAIA_ESP32P4_CAMERA_CSI_NOT_STARTED && write_count == 0U);
    assert(maia_esp32p4_mipi_owner_cancel(camera) == MAIA_ESP32P4_MIPI_OWNER_OK);

    registers[TEST_REG_REF20_DIV] = 23U << 16U;
    registers[TEST_REG_REF20_GATE] = 1U << 8U;
    assert(maia_esp32p4_mipi_owner_camera_reserve_parked(&preflight) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    if (fault) {
        drop_write = 4U; /* Bridge reset never releases. */
        assert(maia_esp32p4_mipi_owner_camera_prepare_csi(&access) ==
               MAIA_ESP32P4_MIPI_OWNER_VERIFY);
        assert(access.stage == MAIA_ESP32P4_CAMERA_CSI_HOST_ACCESS);
        assert(write_count == 4U);
        assert(maia_esp32p4_mipi_owner_quarantine(camera) ==
               MAIA_ESP32P4_MIPI_OWNER_STATE);
    } else {
        assert(maia_esp32p4_mipi_owner_camera_prepare_csi(&access) ==
               MAIA_ESP32P4_MIPI_OWNER_OK);
        assert(access.stage == MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_VERIFIED);
        assert(access.host_version == 0x3135302AU);
        assert(access.dphy_test_dout == 0x0EU);
        assert(write_count == 16U);
        assert(writes[0].index == TEST_REG_SYS && writes[0].value == 0x1820U);
        assert(writes[1].index == TEST_REG_RESET && writes[1].value == 0x30000040U);
        assert(writes[2].index == TEST_REG_SYS && writes[2].value == 0x1C20U);
        assert(writes[3].index == TEST_REG_RESET && writes[3].value == 0x20000040U);
        assert(writes[4].index == TEST_REG_CSI_HOST_CTRL && writes[4].value == 3U);
        assert(writes[5].index == TEST_REG_PHY && writes[5].value == 0x13U);
        static const unsigned dphy_indices[10] = {
            TEST_REG_CSI_PHY_TEST_CTRL1,
            TEST_REG_CSI_PHY_TEST_CTRL0,
            TEST_REG_CSI_PHY_TEST_CTRL0,
            TEST_REG_CSI_PHY_TEST_CTRL0,
            TEST_REG_CSI_PHY_TEST_CTRL1,
            TEST_REG_CSI_PHY_TEST_CTRL0,
            TEST_REG_CSI_PHY_TEST_CTRL0,
            TEST_REG_CSI_PHY_TEST_CTRL1,
            TEST_REG_CSI_PHY_TEST_CTRL0,
            TEST_REG_CSI_PHY_TEST_CTRL0,
        };
        static const uint32_t dphy_values[10] = {
            0x10000U, 1U, 0U, 0U, 0x10044U, 2U, 0U, 0x0EU, 2U, 0U,
        };
        for (unsigned i = 0U; i < 10U; ++i) {
            assert(writes[i + 6U].index == dphy_indices[i]);
            assert(writes[i + 6U].value == dphy_values[i]);
        }
        assert(dphy_test_code == 0x44U);
        assert((registers[TEST_REG_RESET] & (7U << 27U)) == (1U << 29U));
        assert((registers[TEST_REG_CSI_RESETN] & 1U) == 0U);
        assert((registers[TEST_REG_CSI_SHUTDOWNZ] & 1U) == 0U);
        assert((registers[TEST_REG_CSI_PHY_RSTZ] & 1U) == 0U);
        assert((registers[TEST_REG_CSI_ENABLE] & 1U) == 0U);
    }
    assert(maia_esp32p4_mipi_owner_cancel(camera) == MAIA_ESP32P4_MIPI_OWNER_STATE);
    assert(maia_esp32p4_mipi_owner_camera_reserve_parked(&preflight) ==
           MAIA_ESP32P4_MIPI_OWNER_BUSY);
    unsigned writes_before_retry = write_count;
    assert(maia_esp32p4_mipi_owner_camera_prepare_csi(&access) ==
           MAIA_ESP32P4_MIPI_OWNER_STATE);
    assert(write_count == writes_before_retry);
    assert(lock_releases == lock_acquires);
}

static void test_csi_dphy_fault(int fault) {
    const maia_esp32p4_mipi_owner_id_t display = MAIA_ESP32P4_MIPI_OWNER_DISPLAY;
    const maia_esp32p4_mipi_owner_id_t camera = MAIA_ESP32P4_MIPI_OWNER_CAMERA;
    maia_esp32p4_camera_csi_report_t access = {0};
    maia_esp32p4_camera_preflight_report_t preflight = {0};
    scheduler_started = 1;
    assert(maia_esp32p4_mipi_owner_reserve(display) == MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(maia_esp32p4_mipi_owner_begin_effect(display) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(maia_esp32p4_mipi_owner_settle(display) == MAIA_ESP32P4_MIPI_OWNER_OK);
    set_parked_camera_registers();
    registers[TEST_REG_SYS] |= 1U << 12U;
    registers[TEST_REG_RESET] |= 1U << 6U;
    registers[TEST_REG_CSI_VERSION] = 0x3135302AU;
    registers[TEST_REG_CSI_HOST_CTRL] = 2U;
    registers[TEST_REG_REF20_DIV] = 23U << 16U;
    registers[TEST_REG_REF20_GATE] = 1U << 8U;
    assert(maia_esp32p4_mipi_owner_camera_reserve_parked(&preflight) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    if (fault == 1) {
        drop_write = 14U;
    } else {
        dphy_testout_mismatch = 1;
    }
    assert(maia_esp32p4_mipi_owner_camera_prepare_csi(&access) ==
           MAIA_ESP32P4_MIPI_OWNER_VERIFY);
    if (fault == 1) {
        assert(access.stage ==
               MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_CODE_LATCHED);
        assert(write_count == 14U);
    } else {
        assert(access.stage ==
               MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_DATA_WRITTEN);
        assert(access.dphy_test_dout == 0x0CU);
        assert(write_count == 16U);
    }
    assert((registers[TEST_REG_RESET] & (7U << 27U)) == (1U << 29U));
    assert((registers[TEST_REG_CSI_RESETN] & 1U) == 0U);
    assert((registers[TEST_REG_CSI_SHUTDOWNZ] & 1U) == 0U);
    assert((registers[TEST_REG_CSI_PHY_RSTZ] & 1U) == 0U);
    assert((registers[TEST_REG_CSI_ENABLE] & 1U) == 0U);
    assert(maia_esp32p4_mipi_owner_cancel(camera) ==
           MAIA_ESP32P4_MIPI_OWNER_STATE);
    assert(maia_esp32p4_mipi_owner_camera_reserve_parked(&preflight) ==
           MAIA_ESP32P4_MIPI_OWNER_BUSY);
    assert(lock_releases == lock_acquires);
}

static void set_dphy_ready_fixture(void) {
    const maia_esp32p4_mipi_owner_id_t display =
        MAIA_ESP32P4_MIPI_OWNER_DISPLAY;
    const maia_esp32p4_mipi_owner_id_t camera =
        MAIA_ESP32P4_MIPI_OWNER_CAMERA;
    maia_esp32p4_camera_preflight_report_t preflight = {0};
    scheduler_started = 1;
    current_core = 0U;
    irq_state = 8U;
    write_count = 0U;
    drop_write = 0U;
    assert(maia_esp32p4_mipi_owner_reserve(display) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(maia_esp32p4_mipi_owner_begin_effect(display) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(maia_esp32p4_mipi_owner_settle(display) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    set_parked_camera_registers();
    registers[TEST_REG_SYS] |= 1U << 12U;
    registers[TEST_REG_RESET] |= 1U << 6U;
    registers[TEST_REG_CSI_VERSION] = 0x3135302AU;
    registers[TEST_REG_CSI_N_LANES] = 1U;
    registers[TEST_REG_REF20_DIV] = 23U << 16U;
    registers[TEST_REG_REF20_GATE] = 1U << 8U;
    assert(maia_esp32p4_mipi_owner_camera_reserve_parked(&preflight) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(maia_esp32p4_mipi_owner_begin_effect(camera) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
}

static void test_dphy_ready(int mode) {
    const maia_esp32p4_mipi_owner_id_t camera =
        MAIA_ESP32P4_MIPI_OWNER_CAMERA;
    maia_esp32p4_camera_csi_report_t report = {0};
    set_dphy_ready_fixture();
    time_step_us = mode == 2 ? 100000U : 1000U;
    tick_step = mode == 2 ? 50U : 0U;
    if (mode == 0 || mode == 3) {
        stopstate_enabled = 1;
        stopstate_ready_after_reads = 0U;
    } else if (mode == 1) {
        drop_write = 17U;
    }

    maia_esp32p4_mipi_owner_result_t result;
    if (mode == 3) {
        const maia_esp32p4_camera_csi_stage_t expected_stages[] = {
            MAIA_ESP32P4_CAMERA_CSI_PREFLIGHT_VERIFIED,
            MAIA_ESP32P4_CAMERA_CSI_HOST_ACCESS,
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK,
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_RESET_ASSERTED,
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_RESET_RELEASED,
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_ACCESS,
            MAIA_ESP32P4_CAMERA_CSI_PHY_CLOCK,
            MAIA_ESP32P4_CAMERA_CSI_SYSTEM_CLOCK_VERIFIED,
            MAIA_ESP32P4_CAMERA_CSI_SYSTEM_RESET_VERIFIED,
            MAIA_ESP32P4_CAMERA_CSI_PHY_CONFIG_CLOCK_VERIFIED,
            MAIA_ESP32P4_CAMERA_CSI_HOST_VERSION_VERIFIED,
            MAIA_ESP32P4_CAMERA_CSI_HOST_RESET_VERIFIED,
            MAIA_ESP32P4_CAMERA_CSI_HOST_ENABLE_VERIFIED,
            MAIA_ESP32P4_CAMERA_CSI_HOST_SHUTDOWN_VERIFIED,
            MAIA_ESP32P4_CAMERA_CSI_PARKED_ACCESS,
            MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_ACCESS_VERIFIED,
            MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_RESET,
            MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_RESET_ASSERTED,
            MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_RESET_RELEASED,
            MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_IDLE,
            MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_CODE,
            MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_CODE_LATCH_ASSERTED,
            MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_CODE_LATCHED,
            MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_DATA_REGISTER_WRITTEN,
            MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_DATA_LATCH_ASSERTED,
            MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_DATA_WRITTEN,
            MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_VERIFIED,
            MAIA_ESP32P4_CAMERA_CSI_DPHY_STOPSTATE_WAIT,
        };
        for (size_t index = 0U;
             index < sizeof expected_stages / sizeof expected_stages[0];
             ++index) {
            result =
                maia_esp32p4_mipi_owner_camera_dphy_setup_advance(&report);
            assert(result == MAIA_ESP32P4_MIPI_OWNER_OK);
            assert(report.stage == expected_stages[index]);
            if (report.stage ==
                MAIA_ESP32P4_CAMERA_CSI_BRIDGE_RESET_ASSERTED) {
                assert((registers[TEST_REG_RESET] & (1U << 28U)) != 0U);
            } else if (report.stage ==
                       MAIA_ESP32P4_CAMERA_CSI_BRIDGE_RESET_RELEASED) {
                assert((registers[TEST_REG_RESET] & (1U << 28U)) == 0U);
            }
        }
        assert(report.stage == MAIA_ESP32P4_CAMERA_CSI_DPHY_STOPSTATE_WAIT);
        assert((report.system_clock & ((1U << 11U) | (1U << 10U))) ==
               ((1U << 11U) | (1U << 10U)));
        assert((report.system_reset & (7U << 27U)) ==
               (1U << 29U));
        assert((report.phy_clock & (1U << 4U)) != 0U);
        assert(report.dphy_poll_count == 0U);
        result =
            maia_esp32p4_mipi_owner_camera_dphy_wait_stopstate(&report);
    } else {
        result = maia_esp32p4_mipi_owner_camera_dphy_ready(&report);
    }
    if (mode == 0 || mode == 3) {
        assert(result == MAIA_ESP32P4_MIPI_OWNER_OK);
        assert(report.stage ==
               MAIA_ESP32P4_CAMERA_CSI_DPHY_STOPSTATE_READY);
        assert(report.active_lanes == 1U);
        assert(report.dphy_stopstate == ((1U << 16U) | 1U));
        assert(report.dphy_elapsed_us == 1000U);
        assert(report.dphy_poll_count == 1U);
        assert(time_calls == 2U);
        assert(write_count == 20U);
        assert(writes[2].index == TEST_REG_SYS &&
               (writes[2].value & (1U << 10U)) != 0U);
        assert(writes[3].index == TEST_REG_RESET &&
               (writes[3].value & (1U << 28U)) == 0U);
        assert(writes[4].index == TEST_REG_CSI_HOST_CTRL &&
               (writes[4].value & 1U) != 0U);
        assert(writes[5].index == TEST_REG_PHY &&
               (writes[5].value & (1U << 4U)) != 0U);
        assert(writes[16].index == TEST_REG_CSI_N_LANES &&
               (writes[16].value & 7U) == 0U);
        assert(writes[17].index == TEST_REG_CSI_SHUTDOWNZ &&
               (writes[17].value & 1U) == 1U);
        assert(writes[18].index == TEST_REG_CSI_PHY_RSTZ &&
               (writes[18].value & 1U) == 1U);
        assert(writes[19].index == TEST_REG_CSI_RESETN &&
               (writes[19].value & 1U) == 1U);
        assert((registers[TEST_REG_RESET] & (7U << 27U)) ==
               (1U << 29U));
        assert(maia_esp32p4_mipi_owner_quarantine(camera) ==
               MAIA_ESP32P4_MIPI_OWNER_OK);
    } else if (mode == 1) {
        assert(result == MAIA_ESP32P4_MIPI_OWNER_VERIFY);
        assert(report.stage ==
               MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_VERIFIED);
        assert(write_count == 17U);
        assert(maia_esp32p4_mipi_owner_quarantine(camera) ==
               MAIA_ESP32P4_MIPI_OWNER_STATE);
    } else {
        assert(result == MAIA_ESP32P4_MIPI_OWNER_VERIFY);
        assert(report.stage == MAIA_ESP32P4_CAMERA_CSI_DPHY_STOPSTATE_WAIT);
        assert(report.dphy_elapsed_us == 100000U);
        assert(report.dphy_poll_count == 1025U);
        assert(time_calls == 2U);
        assert((report.dphy_stopstate & ((1U << 16U) | 1U)) !=
               ((1U << 16U) | 1U));
        assert(maia_esp32p4_mipi_owner_quarantine(camera) ==
               MAIA_ESP32P4_MIPI_OWNER_STATE);
    }
    assert((registers[TEST_REG_RESET] & (7U << 27U)) ==
           (1U << 29U));
    assert(lock_releases == lock_acquires);
}

static void test_dphy_clock_stall(void) {
    const maia_esp32p4_mipi_owner_id_t camera =
        MAIA_ESP32P4_MIPI_OWNER_CAMERA;
    maia_esp32p4_camera_csi_report_t report = {0};
    set_dphy_ready_fixture();
    assert(maia_esp32p4_mipi_owner_camera_dphy_ready(&report) ==
           MAIA_ESP32P4_MIPI_OWNER_VERIFY);
    assert(report.dphy_poll_count == 100000U);
    assert(report.dphy_elapsed_us == 0U);
    assert(time_calls == 2U);
    assert(maia_esp32p4_mipi_owner_quarantine(camera) ==
           MAIA_ESP32P4_MIPI_OWNER_STATE);
    assert(lock_releases == lock_acquires);
}

static void test_dphy_system_readback_fault(void) {
    maia_esp32p4_camera_csi_report_t report = {0};
    set_dphy_ready_fixture();
    for (unsigned step = 0U; step < 7U; ++step) {
        assert(maia_esp32p4_mipi_owner_camera_dphy_setup_advance(&report) ==
               MAIA_ESP32P4_MIPI_OWNER_OK);
    }
    assert(report.stage == MAIA_ESP32P4_CAMERA_CSI_PHY_CLOCK);
    change_read = mmio_reads + 1U;
    change_address = MAIA_ESP32P4_HP_MIPI_SYS_CLK_REG;
    change_mask = 1U << 11U;
    assert(maia_esp32p4_mipi_owner_camera_dphy_setup_advance(&report) ==
           MAIA_ESP32P4_MIPI_OWNER_VERIFY);
    assert(report.stage == MAIA_ESP32P4_CAMERA_CSI_PHY_CLOCK);
    assert((report.system_clock & (1U << 11U)) == 0U);
    assert(maia_esp32p4_mipi_owner_quarantine(
               MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_STATE);
    assert(lock_releases == lock_acquires);
}

static void test_dphy_bridge_clock_probe(int version_fault) {
    const maia_esp32p4_mipi_owner_id_t camera =
        MAIA_ESP32P4_MIPI_OWNER_CAMERA;
    maia_esp32p4_camera_csi_report_t report = {0};
    set_dphy_ready_fixture();
    const maia_esp32p4_camera_csi_stage_t expected_stages[] = {
        MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_PREFLIGHT_VERIFIED,
        MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_HOST_ACCESS,
        MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_BRIDGE_CLOCK,
        MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_PHY_CLOCK,
        MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_READBACK_VERIFIED,
        MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_HOST_VERSION_PENDING,
    };
    for (size_t index = 0U;
         index < sizeof expected_stages / sizeof expected_stages[0];
         ++index) {
        unsigned reads_before = mmio_reads;
        assert(maia_esp32p4_mipi_owner_camera_bridge_clock_probe_advance(
                   &report) == MAIA_ESP32P4_MIPI_OWNER_OK);
        assert(report.stage == expected_stages[index]);
        if (report.stage ==
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_BRIDGE_CLOCK) {
            assert((registers[TEST_REG_RESET] & (7U << 27U)) ==
                   ((1U << 28U) | (1U << 29U)));
            assert((registers[TEST_REG_SYS] & (1U << 10U)) != 0U);
        } else if (report.stage ==
                   MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_READBACK_VERIFIED) {
            assert((report.system_reset & (7U << 27U)) ==
                   ((1U << 28U) | (1U << 29U)));
            assert((report.system_clock & ((1U << 11U) | (1U << 10U))) ==
                   ((1U << 11U) | (1U << 10U)));
            assert((report.phy_clock & (1U << 4U)) != 0U);
        } else if (report.stage ==
                   MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_HOST_VERSION_PENDING) {
            assert(mmio_reads == reads_before);
            assert(report.host_version == 0U);
        }
    }

    if (version_fault) {
        registers[TEST_REG_CSI_VERSION] = 0U;
        assert(maia_esp32p4_mipi_owner_camera_bridge_clock_probe_advance(
                   &report) == MAIA_ESP32P4_MIPI_OWNER_VERIFY);
        assert(report.stage ==
               MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_HOST_VERSION_PENDING);
        assert(report.host_version == 0U);
        assert(maia_esp32p4_mipi_owner_quarantine(camera) ==
               MAIA_ESP32P4_MIPI_OWNER_STATE);
    } else {
        assert(maia_esp32p4_mipi_owner_camera_bridge_clock_probe_advance(
                   &report) == MAIA_ESP32P4_MIPI_OWNER_OK);
        assert(report.stage ==
               MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_HOST_VERSION_VERIFIED);
        assert(report.host_version == 0x3135302AU);
        assert(maia_esp32p4_mipi_owner_quarantine(camera) ==
               MAIA_ESP32P4_MIPI_OWNER_OK);
    }

    assert(write_count == 4U);
    assert(writes[0].index == TEST_REG_SYS &&
           (writes[0].value & (1U << 11U)) != 0U);
    assert(writes[1].index == TEST_REG_RESET &&
           (writes[1].value & (7U << 27U)) ==
               ((1U << 28U) | (1U << 29U)));
    assert(writes[2].index == TEST_REG_SYS &&
           (writes[2].value & (1U << 10U)) != 0U);
    assert(writes[3].index == TEST_REG_PHY &&
           (writes[3].value & (1U << 4U)) != 0U);
    assert((registers[TEST_REG_CSI_ENABLE] & 1U) == 0U);
    assert((registers[TEST_REG_CSI_HOST_CTRL] & 1U) == 0U);
    assert((registers[TEST_REG_CSI_RESETN] & 1U) == 0U);
    assert((registers[TEST_REG_CSI_SHUTDOWNZ] & 1U) == 0U);
    assert((registers[TEST_REG_CSI_PHY_RSTZ] & 1U) == 0U);
    assert((registers[TEST_REG_RESET] & (7U << 27U)) ==
           ((1U << 28U) | (1U << 29U)));
    assert(lock_releases == lock_acquires);
}

static void test_dphy_bridge_clock_lane_off_probe(int write_fault) {
    const maia_esp32p4_mipi_owner_id_t camera =
        MAIA_ESP32P4_MIPI_OWNER_CAMERA;
    maia_esp32p4_camera_csi_report_t report = {0};
    set_dphy_ready_fixture();
    registers[TEST_REG_CSI_HOST_CTRL] = (1U << 0U) | (1U << 1U);

    const maia_esp32p4_camera_csi_stage_t initial_stages[] = {
        MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_PREFLIGHT_VERIFIED,
        MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_HOST_ACCESS,
        MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_MODULE_CLOCK,
        MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_RESET_ASSERTED,
        MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_RESET_RELEASED,
    };
    for (size_t index = 0U;
         index < sizeof initial_stages / sizeof initial_stages[0];
         ++index) {
        assert(maia_esp32p4_mipi_owner_camera_bridge_clock_lane_off_probe_advance(
                   &report) == MAIA_ESP32P4_MIPI_OWNER_OK);
        assert(report.stage == initial_stages[index]);
        if (report.stage ==
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_RESET_ASSERTED) {
            assert((report.system_reset & (7U << 27U)) ==
                   ((1U << 28U) | (1U << 29U)));
            assert(writes[3].index == TEST_REG_RESET);
            assert((writes[3].value & (7U << 27U)) ==
                   ((1U << 28U) | (1U << 29U)));
        } else if (report.stage ==
                   MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_RESET_RELEASED) {
            assert((report.system_reset & (7U << 27U)) == (1U << 29U));
            assert((registers[TEST_REG_CSI_ENABLE] & 1U) == 0U);
            assert((registers[TEST_REG_CSI_RESETN] & 1U) == 0U);
            assert((registers[TEST_REG_CSI_SHUTDOWNZ] & 1U) == 0U);
            assert((registers[TEST_REG_CSI_PHY_RSTZ] & 1U) == 0U);
        }
    }

    if (write_fault) {
        drop_write = 6U;
        assert(maia_esp32p4_mipi_owner_camera_bridge_clock_lane_off_probe_advance(
                   &report) == MAIA_ESP32P4_MIPI_OWNER_VERIFY);
        assert(report.stage ==
               MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_RESET_RELEASED);
        assert(report.bridge_host_control == 3U);
        assert(write_count == 6U);
        assert(maia_esp32p4_mipi_owner_quarantine(camera) ==
               MAIA_ESP32P4_MIPI_OWNER_STATE);
    } else {
        const maia_esp32p4_camera_csi_stage_t remaining_stages[] = {
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_CLOCK_LANE_OFF,
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_PHY_CLOCK,
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_READBACK_VERIFIED,
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_HOST_VERSION_PENDING,
        };
        for (size_t index = 0U;
             index < sizeof remaining_stages / sizeof remaining_stages[0];
             ++index) {
            unsigned reads_before = mmio_reads;
            assert(maia_esp32p4_mipi_owner_camera_bridge_clock_lane_off_probe_advance(
                       &report) == MAIA_ESP32P4_MIPI_OWNER_OK);
            assert(report.stage == remaining_stages[index]);
            if (report.stage ==
                MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_CLOCK_LANE_OFF) {
                assert(report.bridge_host_control == 2U);
                assert((registers[TEST_REG_CSI_ENABLE] & 1U) == 0U);
                assert(writes[5].index == TEST_REG_CSI_HOST_CTRL);
                assert(writes[5].value == 2U);
            } else if (report.stage ==
                       MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_READBACK_VERIFIED) {
                assert((report.system_reset & (7U << 27U)) == (1U << 29U));
                assert((report.system_clock &
                        ((1U << 11U) | (1U << 10U))) ==
                       ((1U << 11U) | (1U << 10U)));
                assert((report.phy_clock & (1U << 4U)) != 0U);
                assert(report.bridge_host_control == 2U);
                assert((registers[TEST_REG_CSI_ENABLE] & 1U) == 0U);
            } else if (report.stage ==
                       MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_HOST_VERSION_PENDING) {
                assert(mmio_reads == reads_before);
                assert(report.host_version == 0U);
            }
        }

        assert(maia_esp32p4_mipi_owner_camera_bridge_clock_lane_off_probe_advance(
                   &report) == MAIA_ESP32P4_MIPI_OWNER_OK);
        assert(report.stage ==
               MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_HOST_VERSION_VERIFIED);
        assert(report.host_version == 0x3135302AU);
        assert(write_count == 7U);
        assert(writes[6].index == TEST_REG_PHY);
        assert((registers[TEST_REG_CSI_HOST_CTRL] & 3U) == 2U);
        assert(maia_esp32p4_mipi_owner_quarantine(camera) ==
               MAIA_ESP32P4_MIPI_OWNER_OK);
    }

    assert((registers[TEST_REG_CSI_HOST_CTRL] & 1U) ==
           (write_fault ? 1U : 0U));
    assert((registers[TEST_REG_CSI_ENABLE] & 1U) == 0U);
    assert((registers[TEST_REG_CSI_RESETN] & 1U) == 0U);
    assert((registers[TEST_REG_CSI_SHUTDOWNZ] & 1U) == 0U);
    assert((registers[TEST_REG_CSI_PHY_RSTZ] & 1U) == 0U);
    assert((registers[TEST_REG_RESET] & (7U << 27U)) ==
           (1U << 29U));
    assert(lock_releases == lock_acquires);
}

static void test_dphy_bridge_config_clock_off_probe(int write_fault) {
    const maia_esp32p4_mipi_owner_id_t camera =
        MAIA_ESP32P4_MIPI_OWNER_CAMERA;
    maia_esp32p4_camera_csi_report_t report = {0};
    set_dphy_ready_fixture();
    registers[TEST_REG_CSI_HOST_CTRL] = (1U << 0U) | (1U << 1U);

    const maia_esp32p4_camera_csi_stage_t initial_stages[] = {
        MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_PREFLIGHT_VERIFIED,
        MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_HOST_ACCESS,
        MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_MODULE_CLOCK,
        MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_RESET_ASSERTED,
        MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_RESET_RELEASED,
    };
    for (size_t index = 0U;
         index < sizeof initial_stages / sizeof initial_stages[0];
         ++index) {
        assert(maia_esp32p4_mipi_owner_camera_bridge_config_clock_off_probe_advance(
                   &report) == MAIA_ESP32P4_MIPI_OWNER_OK);
        assert(report.stage == initial_stages[index]);
        if (report.stage ==
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_RESET_ASSERTED) {
            assert((report.system_reset & (7U << 27U)) ==
                   ((1U << 28U) | (1U << 29U)));
            assert(writes[3].index == TEST_REG_RESET);
            assert((writes[3].value & (7U << 27U)) ==
                   ((1U << 28U) | (1U << 29U)));
        } else if (report.stage ==
                   MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_RESET_RELEASED) {
            assert((report.system_reset & (7U << 27U)) == (1U << 29U));
            assert((registers[TEST_REG_CSI_ENABLE] & 1U) == 0U);
            assert((registers[TEST_REG_CSI_RESETN] & 1U) == 0U);
            assert((registers[TEST_REG_CSI_SHUTDOWNZ] & 1U) == 0U);
            assert((registers[TEST_REG_CSI_PHY_RSTZ] & 1U) == 0U);
        }
    }

    if (write_fault) {
        drop_write = 6U;
        assert(maia_esp32p4_mipi_owner_camera_bridge_config_clock_off_probe_advance(
                   &report) == MAIA_ESP32P4_MIPI_OWNER_VERIFY);
        assert(report.stage ==
               MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_RESET_RELEASED);
        assert(report.bridge_host_control == 3U);
        assert(write_count == 6U);
        assert(maia_esp32p4_mipi_owner_quarantine(camera) ==
               MAIA_ESP32P4_MIPI_OWNER_STATE);
    } else {
        const maia_esp32p4_camera_csi_stage_t remaining_stages[] = {
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_CLOCK_CONFIG_OFF,
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_PHY_CLOCK,
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_READBACK_VERIFIED,
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_HOST_VERSION_PENDING,
        };
        for (size_t index = 0U;
             index < sizeof remaining_stages / sizeof remaining_stages[0];
             ++index) {
            unsigned reads_before = mmio_reads;
            assert(maia_esp32p4_mipi_owner_camera_bridge_config_clock_off_probe_advance(
                       &report) == MAIA_ESP32P4_MIPI_OWNER_OK);
            assert(report.stage == remaining_stages[index]);
            if (report.stage ==
                MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_CLOCK_CONFIG_OFF) {
                assert(report.bridge_host_control == 1U);
                assert((registers[TEST_REG_CSI_HOST_CTRL] & 3U) == 1U);
                assert(writes[5].index == TEST_REG_CSI_HOST_CTRL);
                assert(writes[5].value == 1U);
            } else if (report.stage ==
                       MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_READBACK_VERIFIED) {
                assert((report.system_reset & (7U << 27U)) == (1U << 29U));
                assert((report.system_clock &
                        ((1U << 11U) | (1U << 10U))) ==
                       ((1U << 11U) | (1U << 10U)));
                assert((report.phy_clock & (1U << 4U)) != 0U);
                assert(report.bridge_host_control == 1U);
                assert((registers[TEST_REG_CSI_ENABLE] & 1U) == 0U);
            } else if (report.stage ==
                       MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_HOST_VERSION_PENDING) {
                assert(mmio_reads == reads_before);
                assert(report.host_version == 0U);
            }
        }

        assert(maia_esp32p4_mipi_owner_camera_bridge_config_clock_off_probe_advance(
                   &report) == MAIA_ESP32P4_MIPI_OWNER_OK);
        assert(report.stage ==
               MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_HOST_VERSION_VERIFIED);
        assert(report.host_version == 0x3135302AU);
        assert(write_count == 7U);
        assert(writes[6].index == TEST_REG_PHY);
        assert((registers[TEST_REG_CSI_HOST_CTRL] & 3U) == 1U);
        assert(maia_esp32p4_mipi_owner_quarantine(camera) ==
               MAIA_ESP32P4_MIPI_OWNER_OK);
    }

    assert((registers[TEST_REG_CSI_HOST_CTRL] & 3U) ==
           (write_fault ? 3U : 1U));
    assert((registers[TEST_REG_CSI_ENABLE] & 1U) == 0U);
    assert((registers[TEST_REG_CSI_RESETN] & 1U) == 0U);
    assert((registers[TEST_REG_CSI_SHUTDOWNZ] & 1U) == 0U);
    assert((registers[TEST_REG_CSI_PHY_RSTZ] & 1U) == 0U);
    assert((registers[TEST_REG_RESET] & (7U << 27U)) == (1U << 29U));
    assert(lock_releases == lock_acquires);
}

static void test_dphy_bridge_both_clocks_off_probe(int write_fault) {
    const maia_esp32p4_mipi_owner_id_t camera =
        MAIA_ESP32P4_MIPI_OWNER_CAMERA;
    maia_esp32p4_camera_csi_report_t report = {0};
    set_dphy_ready_fixture();
    registers[TEST_REG_CSI_HOST_CTRL] = (1U << 0U) | (1U << 1U);

    size_t steps = 0U;
    while (report.stage !=
           MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_HOST_VERSION_VERIFIED) {
        assert(steps++ < 10U);
        assert(maia_esp32p4_mipi_owner_camera_bridge_both_clocks_off_probe_advance(
                   &report) == MAIA_ESP32P4_MIPI_OWNER_OK);
    }
    assert(report.host_version == 0x3135302AU);
    assert((registers[TEST_REG_CSI_HOST_CTRL] & 3U) == 1U);

    assert(maia_esp32p4_mipi_owner_camera_bridge_both_clocks_off_probe_advance(
               &report) == MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(report.stage ==
           MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_CONFIG_CLOCK_OFF_CONFIRMED);
    if (write_fault) {
        drop_write = 8U;
        assert(maia_esp32p4_mipi_owner_camera_bridge_both_clocks_off_probe_advance(
                   &report) == MAIA_ESP32P4_MIPI_OWNER_VERIFY);
        assert(report.stage ==
               MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_CONFIG_CLOCK_OFF_CONFIRMED);
        assert(report.bridge_host_control == 1U);
        assert(write_count == 8U);
        assert(maia_esp32p4_mipi_owner_quarantine(camera) ==
               MAIA_ESP32P4_MIPI_OWNER_STATE);
    } else {
        const maia_esp32p4_camera_csi_stage_t remaining_stages[] = {
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_CLOCKS_OFF,
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_READBACK_VERIFIED,
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_HOST_VERSION_PENDING,
        };
        for (size_t index = 0U;
             index < sizeof remaining_stages / sizeof remaining_stages[0];
             ++index) {
            unsigned reads_before = mmio_reads;
            assert(maia_esp32p4_mipi_owner_camera_bridge_both_clocks_off_probe_advance(
                       &report) == MAIA_ESP32P4_MIPI_OWNER_OK);
            assert(report.stage == remaining_stages[index]);
            if (report.stage ==
                MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_CLOCKS_OFF) {
                assert(report.bridge_host_control == 0U);
                assert((registers[TEST_REG_CSI_HOST_CTRL] & 3U) == 0U);
                assert(writes[7].index == TEST_REG_CSI_HOST_CTRL);
                assert(writes[7].value == 0U);
            } else if (report.stage ==
                       MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_READBACK_VERIFIED) {
                assert((report.system_reset & (7U << 27U)) == (1U << 29U));
                assert((report.system_clock &
                        ((1U << 11U) | (1U << 10U))) ==
                       ((1U << 11U) | (1U << 10U)));
                assert((report.phy_clock & (1U << 4U)) != 0U);
                assert(report.bridge_host_control == 0U);
                assert((registers[TEST_REG_CSI_ENABLE] & 1U) == 0U);
            } else if (report.stage ==
                       MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_HOST_VERSION_PENDING) {
                assert(mmio_reads == reads_before);
                assert(report.host_version == 0x3135302AU);
            }
        }

        assert(maia_esp32p4_mipi_owner_camera_bridge_both_clocks_off_probe_advance(
                   &report) == MAIA_ESP32P4_MIPI_OWNER_OK);
        assert(report.stage ==
               MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_HOST_VERSION_VERIFIED);
        assert(report.host_version == 0x3135302AU);
        assert(write_count == 8U);
        assert(maia_esp32p4_mipi_owner_quarantine(camera) ==
               MAIA_ESP32P4_MIPI_OWNER_OK);
    }

    assert((registers[TEST_REG_CSI_HOST_CTRL] & 3U) ==
           (write_fault ? 1U : 0U));
    assert((registers[TEST_REG_CSI_ENABLE] & 1U) == 0U);
    assert((registers[TEST_REG_CSI_RESETN] & 1U) == 0U);
    assert((registers[TEST_REG_CSI_SHUTDOWNZ] & 1U) == 0U);
    assert((registers[TEST_REG_CSI_PHY_RSTZ] & 1U) == 0U);
    assert((registers[TEST_REG_RESET] & (7U << 27U)) == (1U << 29U));
    assert(lock_releases == lock_acquires);
}

static void test_dphy_bridge_and_phy_config_clocks_off_probe(int write_fault) {
    const maia_esp32p4_mipi_owner_id_t camera =
        MAIA_ESP32P4_MIPI_OWNER_CAMERA;
    maia_esp32p4_camera_csi_report_t report = {0};
    set_dphy_ready_fixture();
    registers[TEST_REG_CSI_HOST_CTRL] = (1U << 0U) | (1U << 1U);

    size_t steps = 0U;
    while (report.stage !=
           MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_HOST_VERSION_VERIFIED) {
        assert(steps++ < 15U);
        assert(maia_esp32p4_mipi_owner_camera_bridge_and_phy_config_clocks_off_probe_advance(
                   &report) == MAIA_ESP32P4_MIPI_OWNER_OK);
    }
    assert(report.host_version == 0x3135302AU);
    assert((registers[TEST_REG_CSI_HOST_CTRL] & 3U) == 0U);
    if (write_fault) {
        drop_write = 9U;
        assert(maia_esp32p4_mipi_owner_camera_bridge_and_phy_config_clocks_off_probe_advance(
                   &report) == MAIA_ESP32P4_MIPI_OWNER_VERIFY);
        assert(report.stage ==
               MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_HOST_VERSION_VERIFIED);
        assert((registers[TEST_REG_PHY] & (1U << 4U)) != 0U);
        assert(write_count == 9U);
        assert(maia_esp32p4_mipi_owner_quarantine(camera) ==
               MAIA_ESP32P4_MIPI_OWNER_STATE);
    } else {
        assert(maia_esp32p4_mipi_owner_camera_bridge_and_phy_config_clocks_off_probe_advance(
                   &report) == MAIA_ESP32P4_MIPI_OWNER_OK);
        assert(report.stage ==
               MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_DPHY_CONFIG_CLOCK_OFF);
        assert((report.phy_clock & ((1U << 4U) | 0x3U)) == 0x3U);
        assert(writes[8].index == TEST_REG_PHY);
        assert(writes[8].value == (writes[6].value & ~(1U << 4U)));

        const maia_esp32p4_camera_csi_stage_t remaining_stages[] = {
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_DPHY_READBACK_VERIFIED,
            MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_DPHY_HOST_VERSION_PENDING,
        };
        for (size_t index = 0U;
             index < sizeof remaining_stages / sizeof remaining_stages[0];
             ++index) {
            unsigned reads_before = mmio_reads;
            assert(maia_esp32p4_mipi_owner_camera_bridge_and_phy_config_clocks_off_probe_advance(
                       &report) == MAIA_ESP32P4_MIPI_OWNER_OK);
            assert(report.stage == remaining_stages[index]);
            if (report.stage ==
                MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_DPHY_HOST_VERSION_PENDING) {
                assert(mmio_reads == reads_before);
                assert(report.host_version == 0x3135302AU);
                assert((report.phy_clock & ((1U << 4U) | 0x3U)) == 0x3U);
                assert((report.bridge_host_control & 3U) == 0U);
            }
        }

        assert(maia_esp32p4_mipi_owner_camera_bridge_and_phy_config_clocks_off_probe_advance(
                   &report) == MAIA_ESP32P4_MIPI_OWNER_OK);
        assert(report.stage ==
               MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_DPHY_HOST_VERSION_VERIFIED);
        assert(report.host_version == 0x3135302AU);
        assert(write_count == 9U);
        assert(maia_esp32p4_mipi_owner_quarantine(camera) ==
               MAIA_ESP32P4_MIPI_OWNER_OK);
    }

    assert((registers[TEST_REG_CSI_HOST_CTRL] & 3U) == 0U);
    assert((registers[TEST_REG_PHY] & ((1U << 4U) | 0x3U)) ==
           (write_fault ? ((1U << 4U) | 0x3U) : 0x3U));
    assert((registers[TEST_REG_CSI_ENABLE] & 1U) == 0U);
    assert((registers[TEST_REG_CSI_RESETN] & 1U) == 0U);
    assert((registers[TEST_REG_CSI_SHUTDOWNZ] & 1U) == 0U);
    assert((registers[TEST_REG_CSI_PHY_RSTZ] & 1U) == 0U);
    assert((registers[TEST_REG_RESET] & (7U << 27U)) == (1U << 29U));
    assert(lock_releases == lock_acquires);
}

static void test_reset_field_probe(unsigned dropped_write) {
    scheduler_started = 1;
    current_core = 0U;
    irq_state = 8U;
    set_parked_camera_registers();
    uint32_t reset_before =
        get_register(MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xC0U) |
        (1U << 6U) | (1U << 4U);
    set_register(MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xC0U, reset_before);
    write_count = 0U;
    drop_write = dropped_write;

    maia_esp32p4_camera_preflight_report_t preflight = {0};
    maia_esp32p4_camera_reset_probe_report_t report = {0};
    assert(maia_esp32p4_mipi_owner_camera_reserve_parked(&preflight) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    maia_esp32p4_mipi_owner_result_t result =
        maia_esp32p4_mipi_owner_camera_reset_field_probe(&report);
    assert(result == (dropped_write == 0U ? MAIA_ESP32P4_MIPI_OWNER_OK
                                         : MAIA_ESP32P4_MIPI_OWNER_VERIFY));
    assert(report.reset_before == reset_before);
    assert(report.write_attempted == 1U);
    assert(report.stage ==
           (dropped_write == 0U
                ? MAIA_ESP32P4_CAMERA_RESET_PROBE_STAGE_COMPLETE
                : MAIA_ESP32P4_CAMERA_RESET_PROBE_STAGE_QUARANTINED));
    assert(writes[0].index == TEST_REG_RESET);
    assert(writes[0].value == (reset_before & ~(1U << 28U)));
    if (dropped_write == 1U) {
        assert(write_count == 1U);
        assert(report.reset_release_readback == reset_before);
        assert(report.restore_verified == 1U);
        assert(report.reset_restore_readback == reset_before);
    } else {
        assert(write_count == 2U);
        assert(report.reset_release_readback ==
               (reset_before & ~(1U << 28U)));
        assert(writes[1].index == TEST_REG_RESET);
        assert(writes[1].value == reset_before);
        assert(report.restore_verified == (dropped_write == 0U));
        assert(report.reset_restore_readback ==
               (dropped_write == 0U
                    ? reset_before
                    : (reset_before & ~(1U << 28U))));
    }
    uint32_t expected_final =
        dropped_write == 2U ? reset_before & ~(1U << 28U) : reset_before;
    assert(get_register(MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xC0U) ==
           expected_final);
    assert(maia_esp32p4_mipi_owner_cancel(
               MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_STATE);
    assert(maia_esp32p4_mipi_owner_camera_reserve_parked(&preflight) ==
           MAIA_ESP32P4_MIPI_OWNER_BUSY);
    assert(preflight.failure_flags ==
           MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_OWNER);
    assert(lock_releases == lock_acquires);
}

static void test_reset_field_probe_preflight_fault(void) {
    scheduler_started = 1;
    current_core = 0U;
    irq_state = 8U;
    set_parked_camera_registers();
    write_count = 0U;
    drop_write = 0U;

    maia_esp32p4_camera_preflight_report_t preflight = {0};
    maia_esp32p4_camera_reset_probe_report_t report = {0};
    assert(maia_esp32p4_mipi_owner_camera_reserve_parked(&preflight) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    set_register(MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xA8U, 1U << 25U);
    assert(maia_esp32p4_mipi_owner_camera_reset_field_probe(&report) ==
           MAIA_ESP32P4_MIPI_OWNER_VERIFY);
    assert(report.stage == MAIA_ESP32P4_CAMERA_RESET_PROBE_STAGE_PREFLIGHT);
    assert(report.preflight.failure_flags ==
           MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_PARKED_FIELDS);
    assert(report.preflight.sys_fields == 0U);
    assert(report.preflight.phy_fields == 0U);
    assert(report.preflight.isp_fields == (1U << 25U));
    assert(report.preflight.reset_fields == MAIA_MIPI_CAMERA_RESET_FIELDS);
    assert(report.preflight.norst_fields == 0U);
    assert(report.lease_result == MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(report.write_attempted == 0U && write_count == 0U);
    assert(maia_esp32p4_mipi_owner_cancel(
               MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_BUSY);
    assert(lock_releases == lock_acquires);
}

int main(int argc, char **argv) {
    if (argc == 2) {
        assert(strcmp(argv[1], "csi-access") == 0 ||
               strcmp(argv[1], "csi-fault") == 0 ||
               strcmp(argv[1], "reset-probe") == 0 ||
               strcmp(argv[1], "reset-probe-release-fault") == 0 ||
               strcmp(argv[1], "reset-probe-restore-fault") == 0 ||
               strcmp(argv[1], "reset-probe-preflight-fault") == 0 ||
               strcmp(argv[1], "csi-dphy-write-fault") == 0 ||
               strcmp(argv[1], "csi-dphy-readback-fault") == 0 ||
               strcmp(argv[1], "dphy-ready") == 0 ||
               strcmp(argv[1], "dphy-split") == 0 ||
               strcmp(argv[1], "dphy-system-readback-fault") == 0 ||
               strcmp(argv[1], "dphy-bridge-clock-probe") == 0 ||
               strcmp(argv[1], "dphy-bridge-clock-probe-version-fault") == 0 ||
               strcmp(argv[1], "dphy-bridge-clock-lane-off-probe") == 0 ||
               strcmp(argv[1],
                      "dphy-bridge-clock-lane-off-probe-write-fault") == 0 ||
               strcmp(argv[1], "dphy-bridge-config-clock-off-probe") == 0 ||
               strcmp(argv[1],
                      "dphy-bridge-config-clock-off-probe-write-fault") == 0 ||
               strcmp(argv[1], "dphy-bridge-both-clocks-off-probe") == 0 ||
               strcmp(argv[1],
                      "dphy-bridge-both-clocks-off-probe-write-fault") == 0 ||
               strcmp(argv[1],
                      "dphy-bridge-and-phy-config-clocks-off-probe") == 0 ||
               strcmp(argv[1],
                      "dphy-bridge-and-phy-config-clocks-off-probe-write-fault") == 0 ||
               strcmp(argv[1], "dphy-timeout") == 0 ||
               strcmp(argv[1], "dphy-write-fault") == 0 ||
               strcmp(argv[1], "dphy-clock-stall") == 0);
        if (strcmp(argv[1], "csi-dphy-write-fault") == 0) {
            test_csi_dphy_fault(1);
        } else if (strcmp(argv[1], "csi-dphy-readback-fault") == 0) {
            test_csi_dphy_fault(2);
        } else if (strcmp(argv[1], "reset-probe") == 0) {
            test_reset_field_probe(0U);
        } else if (strcmp(argv[1], "reset-probe-release-fault") == 0) {
            test_reset_field_probe(1U);
        } else if (strcmp(argv[1], "reset-probe-restore-fault") == 0) {
            test_reset_field_probe(2U);
        } else if (strcmp(argv[1], "reset-probe-preflight-fault") == 0) {
            test_reset_field_probe_preflight_fault();
        } else if (strcmp(argv[1], "dphy-ready") == 0) {
            test_dphy_ready(0);
        } else if (strcmp(argv[1], "dphy-split") == 0) {
            test_dphy_ready(3);
        } else if (strcmp(argv[1], "dphy-timeout") == 0) {
            test_dphy_ready(2);
        } else if (strcmp(argv[1], "dphy-write-fault") == 0) {
            test_dphy_ready(1);
        } else if (strcmp(argv[1], "dphy-clock-stall") == 0) {
            test_dphy_clock_stall();
        } else if (strcmp(argv[1], "dphy-system-readback-fault") == 0) {
            test_dphy_system_readback_fault();
        } else if (strcmp(argv[1], "dphy-bridge-clock-probe") == 0) {
            test_dphy_bridge_clock_probe(0);
        } else if (strcmp(argv[1], "dphy-bridge-clock-probe-version-fault") ==
                   0) {
            test_dphy_bridge_clock_probe(1);
        } else if (strcmp(argv[1], "dphy-bridge-clock-lane-off-probe") == 0) {
            test_dphy_bridge_clock_lane_off_probe(0);
        } else if (strcmp(argv[1],
                          "dphy-bridge-clock-lane-off-probe-write-fault") ==
                   0) {
            test_dphy_bridge_clock_lane_off_probe(1);
        } else if (strcmp(argv[1], "dphy-bridge-config-clock-off-probe") ==
                   0) {
            test_dphy_bridge_config_clock_off_probe(0);
        } else if (strcmp(argv[1],
                          "dphy-bridge-config-clock-off-probe-write-fault") ==
                   0) {
            test_dphy_bridge_config_clock_off_probe(1);
        } else if (strcmp(argv[1], "dphy-bridge-both-clocks-off-probe") ==
                   0) {
            test_dphy_bridge_both_clocks_off_probe(0);
        } else if (strcmp(argv[1],
                          "dphy-bridge-both-clocks-off-probe-write-fault") ==
                   0) {
            test_dphy_bridge_both_clocks_off_probe(1);
        } else if (strcmp(argv[1],
                          "dphy-bridge-and-phy-config-clocks-off-probe") == 0) {
            test_dphy_bridge_and_phy_config_clocks_off_probe(0);
        } else if (strcmp(argv[1],
                          "dphy-bridge-and-phy-config-clocks-off-probe-write-fault") ==
                   0) {
            test_dphy_bridge_and_phy_config_clocks_off_probe(1);
        } else {
            test_csi_access(strcmp(argv[1], "csi-fault") == 0);
        }
        return 0;
    }
    assert(argc == 1);
    maia_esp32p4_camera_preflight_report_t report = {0};
    assert(maia_esp32p4_mipi_owner_reserve(MAIA_ESP32P4_MIPI_OWNER_NONE) ==
           MAIA_ESP32P4_MIPI_OWNER_INVALID);
    assert(maia_esp32p4_mipi_owner_settle(MAIA_ESP32P4_MIPI_OWNER_NONE) ==
           MAIA_ESP32P4_MIPI_OWNER_INVALID);
    assert(lock_acquires == 0U && lock_releases == 0U);

    scheduler_started = 0;
    assert(maia_esp32p4_mipi_owner_camera_reserve_parked(NULL) ==
           MAIA_ESP32P4_MIPI_OWNER_INVALID);
    assert(maia_esp32p4_mipi_owner_camera_reserve_parked(&report) ==
           MAIA_ESP32P4_MIPI_OWNER_CONTEXT);
    assert(report.failure_flags == MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_CONTEXT);
    assert(mmio_reads == 0U);
    scheduler_started = 1;
    current_core = 1U;
    assert(maia_esp32p4_mipi_owner_camera_reserve_parked(&report) ==
           MAIA_ESP32P4_MIPI_OWNER_CONTEXT);
    assert(report.failure_flags == MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_CONTEXT);
    assert(mmio_reads == 0U);
    current_core = 0U;
    irq_state = 0U;
    assert(maia_esp32p4_mipi_owner_camera_reserve_parked(&report) ==
           MAIA_ESP32P4_MIPI_OWNER_CONTEXT);
    assert(report.failure_flags == MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_CONTEXT);
    assert(mmio_reads == 0U);
    irq_state = 8U;

    assert(maia_esp32p4_mipi_owner_reserve(MAIA_ESP32P4_MIPI_OWNER_DISPLAY) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(maia_esp32p4_mipi_owner_reserve(MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_STATE);
    assert(maia_esp32p4_mipi_owner_begin_effect(MAIA_ESP32P4_MIPI_OWNER_DISPLAY) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(maia_esp32p4_mipi_owner_camera_reserve_parked(&report) ==
           MAIA_ESP32P4_MIPI_OWNER_BUSY);
    assert(report.failure_flags == MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_OWNER);
    assert(mmio_reads == 0U);
    assert(maia_esp32p4_mipi_owner_settle(MAIA_ESP32P4_MIPI_OWNER_DISPLAY) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);

    const struct {
        uintptr_t address;
        uint32_t mask;
        int clear;
    } unparked_cases[] = {
        {MAIA_ESP32P4_HP_MIPI_SYS_CLK_REG, MAIA_MIPI_CAMERA_SYS_FIELDS, 0},
        {MAIA_ESP32P4_HP_MIPI_PHY_CLK_REG, MAIA_MIPI_CAMERA_PHY_FIELDS, 0},
        {MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xA8U,
         MAIA_MIPI_CAMERA_ISP_FIELDS, 0},
        {MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xC0U, 1U << 27U, 1},
        {MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xC0U, 1U << 29U, 1},
        {MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xCCU, 1U << 12U, 0},
    };
    for (unsigned i = 0U; i < sizeof unparked_cases / sizeof unparked_cases[0];
         ++i) {
        set_parked_camera_registers();
        uint32_t value = get_register(unparked_cases[i].address);
        value = unparked_cases[i].clear
                    ? value & ~unparked_cases[i].mask
                    : value | unparked_cases[i].mask;
        set_register(unparked_cases[i].address, value);
        assert(maia_esp32p4_mipi_owner_camera_reserve_parked(&report) ==
               MAIA_ESP32P4_MIPI_OWNER_VERIFY);
        assert(report.failure_flags ==
               MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_PARKED_FIELDS);
        assert(report.sys_fields ==
               (get_register(MAIA_ESP32P4_HP_MIPI_SYS_CLK_REG) &
                MAIA_MIPI_CAMERA_SYS_FIELDS));
        assert(report.phy_fields ==
               (get_register(MAIA_ESP32P4_HP_MIPI_PHY_CLK_REG) &
                MAIA_MIPI_CAMERA_PHY_FIELDS));
        assert(report.isp_fields ==
               (get_register(MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xA8U) &
                MAIA_MIPI_CAMERA_ISP_FIELDS));
        assert(report.reset_fields ==
               (get_register(MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xC0U) &
                MAIA_MIPI_CAMERA_RESET_FIELDS));
        assert(report.norst_fields ==
               (get_register(MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xCCU) &
                MAIA_MIPI_CAMERA_NORST_FIELDS));
        assert(maia_esp32p4_mipi_owner_cancel(
                   MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
               MAIA_ESP32P4_MIPI_OWNER_BUSY);
    }

    const struct {
        uintptr_t address;
        uint32_t mask;
        uint32_t failure_flag;
    } busy_channels[] = {
        {MAIA_ESP32P4_GDMA_BASE + 0x58U, 1U,
         MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_DMA_RESET},
        {MAIA_ESP32P4_GDMA_BASE + 0x18U, 1U << 1U,
         MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_DMA_ENABLE},
        {MAIA_ESP32P4_GDMA_BASE + 0x18U, 1U << 17U,
         MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_DMA_ENABLE},
        {MAIA_ESP32P4_GDMA_BASE + 0x1CU, 1U << 1U,
         MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_DMA_ABORT},
        {MAIA_ESP32P4_GDMA_BASE + 0x30U, 1U << 1U,
         MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_DMA_PENDING},
        {MAIA_ESP32P4_GDMA_BASE + 0x234U, 1U,
         MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_DMA_FIFO},
        {MAIA_ESP32P4_GDMA_BASE + 0x288U, 1U,
         MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_DMA_STATUS},
        {MAIA_ESP32P4_GDMA_BASE + 0x290U, 1U,
         MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_DMA_SIGNAL},
    };
    for (unsigned i = 0U; i < sizeof busy_channels / sizeof busy_channels[0];
         ++i) {
        set_parked_camera_registers();
        if (busy_channels[i].address == MAIA_ESP32P4_GDMA_BASE + 0x290U) {
            set_register(busy_channels[i].address, busy_channels[i].mask);
        } else {
            set_register(busy_channels[i].address,
                         get_register(busy_channels[i].address) |
                             busy_channels[i].mask);
        }
        assert(maia_esp32p4_mipi_owner_camera_reserve_parked(&report) ==
               MAIA_ESP32P4_MIPI_OWNER_BUSY);
        assert(report.failure_flags == busy_channels[i].failure_flag);
        if (busy_channels[i].address == MAIA_ESP32P4_GDMA_BASE + 0x290U) {
            assert(report.dma_ch1_signal == 1U);
        }
        assert(maia_esp32p4_mipi_owner_cancel(
                   MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
               MAIA_ESP32P4_MIPI_OWNER_BUSY);
    }

    set_parked_camera_registers();
    set_register(MAIA_ESP32P4_GDMA_BASE + 0x290U,
                 ~MAIA_ESP32P4_MIPI_OWNER_DMA_CH1_SIGNAL_WRITABLE_MASK);
    assert(maia_esp32p4_mipi_owner_camera_reserve_parked(&report) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(report.failure_flags == 0U);
    assert(report.dma_ch1_signal ==
           ~MAIA_ESP32P4_MIPI_OWNER_DMA_CH1_SIGNAL_WRITABLE_MASK);
    assert(maia_esp32p4_mipi_owner_cancel(MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);

    set_parked_camera_registers();
    set_register(MAIA_ESP32P4_HP_MIPI_SYS_CLK_REG, 0U);
    assert(maia_esp32p4_mipi_owner_camera_reserve_parked(&report) ==
           MAIA_ESP32P4_MIPI_OWNER_BUSY);
    assert(report.failure_flags ==
           MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_DMA_BUS_CLOCK);
    assert(mmio_reads == 6U);
    assert(maia_esp32p4_mipi_owner_cancel(MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_BUSY);

    set_parked_camera_registers();
    change_read = 21U;
    change_address = MAIA_ESP32P4_GDMA_BASE + 0x18U;
    change_mask = 1U;
    assert(maia_esp32p4_mipi_owner_camera_reserve_parked(&report) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(report.failure_flags == 0U);
    assert(report.dma_ch1_signal == UINT32_MAX);
    assert(maia_esp32p4_mipi_owner_cancel(MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);

    set_parked_camera_registers();
    change_read = 14U;
    change_address = MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0x14U;
    change_mask = 1U << 13U;
    assert(maia_esp32p4_mipi_owner_camera_reserve_parked(&report) ==
           MAIA_ESP32P4_MIPI_OWNER_VERIFY);
    assert(report.failure_flags == MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_READBACK);
    assert(maia_esp32p4_mipi_owner_cancel(MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_BUSY);

    set_parked_camera_registers();
    assert(maia_esp32p4_mipi_owner_camera_reserve_parked(&report) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(report.failure_flags == 0U);
    assert(maia_esp32p4_mipi_owner_camera_reserve_parked(&report) ==
           MAIA_ESP32P4_MIPI_OWNER_BUSY);
    assert(report.failure_flags == MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_OWNER);
    assert(maia_esp32p4_mipi_owner_reserve(MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_STATE);
    assert(maia_esp32p4_mipi_owner_cancel(MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(maia_esp32p4_mipi_owner_cancel(MAIA_ESP32P4_MIPI_OWNER_DISPLAY) ==
           MAIA_ESP32P4_MIPI_OWNER_STATE);
    assert(maia_esp32p4_mipi_owner_quarantine(MAIA_ESP32P4_MIPI_OWNER_DISPLAY) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(maia_esp32p4_mipi_owner_reserve(MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_STATE);
    assert(maia_esp32p4_mipi_owner_quarantine(MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_BUSY);
    assert(write_count == 0U);
    assert(lock_releases == lock_acquires);
    return 0;
}
