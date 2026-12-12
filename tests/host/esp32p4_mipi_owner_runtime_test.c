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
    TEST_REG_CSI_ENABLE,
    TEST_REG_CSI_HOST_CTRL,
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
    0x5009F804U,
    0x5009F840U,
};
static uint32_t registers[TEST_REG_COUNT];
static struct {
    unsigned index;
    uint32_t value;
} writes[6];
static unsigned write_count;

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
    if (index >= TEST_REG_CSI_VERSION && index <= TEST_REG_CSI_PHY_RSTZ) {
        assert((registers[TEST_REG_SYS] & (1U << 11U)) != 0U);
        assert((registers[TEST_REG_RESET] & (1U << 27U)) == 0U);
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
        registers[index] = value;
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
    set_register(MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xA8U, 1U << 25U);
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
        assert(access.stage == MAIA_ESP32P4_CAMERA_CSI_PARKED_ACCESS);
        assert(access.host_version == 0x3135302AU);
        assert(write_count == 6U);
        assert(writes[0].index == TEST_REG_SYS && writes[0].value == 0x1820U);
        assert(writes[1].index == TEST_REG_RESET && writes[1].value == 0x30000040U);
        assert(writes[2].index == TEST_REG_SYS && writes[2].value == 0x1C20U);
        assert(writes[3].index == TEST_REG_RESET && writes[3].value == 0x20000040U);
        assert(writes[4].index == TEST_REG_CSI_HOST_CTRL && writes[4].value == 3U);
        assert(writes[5].index == TEST_REG_PHY && writes[5].value == 0x13U);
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

int main(int argc, char **argv) {
    if (argc == 2) {
        assert(strcmp(argv[1], "csi-access") == 0 ||
               strcmp(argv[1], "csi-fault") == 0);
        test_csi_access(strcmp(argv[1], "csi-fault") == 0);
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
