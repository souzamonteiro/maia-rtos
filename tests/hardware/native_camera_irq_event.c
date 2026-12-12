#include <maia/arch/irq.h>
#include <maia/kernel.h>
#include <maia/soc/esp32p4_cache.h>
#include <maia/soc/esp32p4_regs.h>

#include "dw_dma_irq.h"
#include "mipi_owner_runtime_internal.h"
#include "vdma_transfer_fixture.h"

#define CAMERA_DMA_CHANNEL 1U
#define CAMERA_DMA_CHANNEL_BIT (1U << CAMERA_DMA_CHANNEL)
#define CAMERA_DMA_CHANNEL_STATE_MASK \
    (CAMERA_DMA_CHANNEL_BIT | (CAMERA_DMA_CHANNEL_BIT << 16U))
#define CAMERA_DMA_CHANNEL_BASE \
    (MAIA_ESP32P4_GDMA_BASE + 0x200U)
#define DMA_CFG0 (MAIA_ESP32P4_GDMA_BASE + 0x10U)
#define DMA_CHEN0 (MAIA_ESP32P4_GDMA_BASE + 0x18U)
#define DMA_CHEN1 (MAIA_ESP32P4_GDMA_BASE + 0x1CU)
#define DMA_INTSTATUS0 (MAIA_ESP32P4_GDMA_BASE + 0x30U)
#define DMA_CH1_FIFO (CAMERA_DMA_CHANNEL_BASE + 0x34U)
#define DMA_CH1_STATUS_ENABLE (CAMERA_DMA_CHANNEL_BASE + 0x80U)
#define DMA_CH1_STATUS (CAMERA_DMA_CHANNEL_BASE + 0x88U)
#define DMA_CH1_STATUS1 (CAMERA_DMA_CHANNEL_BASE + 0x8CU)
#define DMA_CH1_SIGNAL (CAMERA_DMA_CHANNEL_BASE + 0x90U)
#define DMA_CH1_CLEAR (CAMERA_DMA_CHANNEL_BASE + 0x98U)
#define DMA_IRQ_DMA_TFR_DONE 0x00000002U
#define DMA_IRQ_CLEARABLE_STATUS 0x4000001BU
#define DMA_IRQ_TRANSFER_BYTES 256U
#define DMA_IRQ_WAIT_TICKS 100U
#define DMA_UNCACHED_ALIAS_OFFSET 0x40000000U

static const uint32_t channel_config_offsets[] = {
    0x00U, 0x04U, 0x08U, 0x0CU, 0x10U, 0x18U,
    0x1CU, 0x20U, 0x24U, 0x28U, 0x2CU,
};

enum {
    PREFLIGHT_GLOBAL_CFG = 1U << 0U,
    PREFLIGHT_LCD_CHANNEL = 1U << 1U,
    PREFLIGHT_CAMERA_CHANNEL = 1U << 2U,
    PREFLIGHT_ABORT = 1U << 3U,
    PREFLIGHT_IRQ_PENDING = 1U << 4U,
    PREFLIGHT_CHANNEL_STATUS = 1U << 5U,
    PREFLIGHT_CHANNEL_STATUS1 = 1U << 6U,
    PREFLIGHT_FIFO = 1U << 7U,
    PREFLIGHT_COMMON_STATUS = 1U << 8U,
    PREFLIGHT_SIGNAL = 1U << 9U,
    PREFLIGHT_CONFIGURATION = 1U << 10U
};

static uint8_t dma_source[DMA_IRQ_TRANSFER_BYTES]
    __attribute__((section(".maia_dma_irq_probe"), aligned(128), used));
static uint8_t dma_destination[DMA_IRQ_TRANSFER_BYTES]
    __attribute__((section(".maia_dma_irq_probe"), aligned(128), used));
static volatile uint32_t callback_count
    __attribute__((section(".maia_dma_irq_probe"), used));
static volatile uint32_t callback_intstatus
    __attribute__((section(".maia_dma_irq_probe"), used));
static volatile uint32_t callback_channel_status
    __attribute__((section(".maia_dma_irq_probe"), used));
static uint32_t saved_signal
    __attribute__((section(".maia_dma_irq_probe"), used));

extern unsigned char __maia_dma_irq_probe_start[];
extern unsigned char __maia_dma_irq_probe_end[];

static uint32_t dma_read(uintptr_t address) {
    return MAIA_MMIO32(address);
}

static int fail_at(uint32_t *stage_out, uint32_t stage) {
    *stage_out = stage;
    return 0;
}

static void dma_write(uintptr_t address, uint32_t value) {
    MAIA_MMIO32(address) = value;
    __asm__ volatile("fence iorw, iorw" ::: "memory");
}

static void camera_dma_completion_callback(void *arg) {
    (void)arg;
    callback_intstatus = dma_read(DMA_INTSTATUS0);
    callback_channel_status = dma_read(DMA_CH1_STATUS);
    dma_write(DMA_CH1_SIGNAL,
              saved_signal & ~DMA_FIXTURE_SIGNAL_RW);
    __asm__ volatile("fence rw, rw" ::: "memory");
    ++callback_count;
}

static uint32_t channel_configuration_snapshot(uint32_t values[11]) {
    uint32_t nonzero = 0U;
    for (unsigned i = 0U;
         i < sizeof(channel_config_offsets) / sizeof(channel_config_offsets[0]);
         ++i) {
        values[i] = dma_read(CAMERA_DMA_CHANNEL_BASE +
                             channel_config_offsets[i]);
        if (values[i] != 0U) {
            nonzero |= 1U << i;
        }
    }
    return nonzero;
}

static int channel_configurations_equal(const uint32_t left[11],
                                        const uint32_t right[11]) {
    for (unsigned i = 0U; i < 11U; ++i) {
        if (left[i] != right[i]) return 0;
    }
    return 1;
}

static int channel_idle(uint32_t *signal, uint32_t *status_enable,
                        uint32_t *global_cfg, uint32_t *chen0,
                        uint32_t *failures, uint32_t config_values[11],
                        uint32_t *config_mask) {
    *global_cfg = dma_read(DMA_CFG0);
    *chen0 = dma_read(DMA_CHEN0);
    *signal = dma_read(DMA_CH1_SIGNAL);
    *status_enable = dma_read(DMA_CH1_STATUS_ENABLE);
    uint32_t signal_rw = *signal & DMA_FIXTURE_SIGNAL_RW;
    uint32_t failed = 0U;
    if ((*global_cfg & 0x3U) != 0x3U) failed |= PREFLIGHT_GLOBAL_CFG;
    if ((*chen0 & 0x00010001U) != 0x00000001U) {
        failed |= PREFLIGHT_LCD_CHANNEL;
    }
    if ((*chen0 & CAMERA_DMA_CHANNEL_STATE_MASK) != 0U) {
        failed |= PREFLIGHT_CAMERA_CHANNEL;
    }
    if ((dma_read(DMA_CHEN1) & CAMERA_DMA_CHANNEL_BIT) != 0U) {
        failed |= PREFLIGHT_ABORT;
    }
    if ((dma_read(DMA_INTSTATUS0) & CAMERA_DMA_CHANNEL_BIT) != 0U) {
        failed |= PREFLIGHT_IRQ_PENDING;
    }
    if (dma_read(DMA_CH1_STATUS) != 0U) {
        failed |= PREFLIGHT_CHANNEL_STATUS;
    }
    if (dma_read(DMA_CH1_STATUS1) != 0U) {
        failed |= PREFLIGHT_CHANNEL_STATUS1;
    }
    if ((dma_read(DMA_CH1_FIFO) & 0x7FFFU) != 0U) {
        failed |= PREFLIGHT_FIFO;
    }
    if (dma_read(DMA_COMMON_STATUS) != 0U) {
        failed |= PREFLIGHT_COMMON_STATUS;
    }
    if (signal_rw != 0U && signal_rw != DMA_FIXTURE_SIGNAL_RW) {
        failed |= PREFLIGHT_SIGNAL;
    }
    *config_mask = channel_configuration_snapshot(config_values);
    if (!dma_fixture_ch2_configuration_matches_reset(config_values)) {
        failed |= PREFLIGHT_CONFIGURATION;
    }
    *failures = failed;
    return failed == 0U;
}

static int channel_idle_for_restore(uint32_t global_cfg_before,
                                    uint32_t chen0_before) {
    return dma_read(DMA_CFG0) == global_cfg_before &&
           (dma_read(DMA_CHEN0) & 0x00030003U) ==
               (chen0_before & 0x00030003U) &&
           (dma_read(DMA_CHEN0) & CAMERA_DMA_CHANNEL_STATE_MASK) == 0U &&
           (dma_read(DMA_CHEN1) & CAMERA_DMA_CHANNEL_BIT) == 0U &&
           (dma_read(DMA_INTSTATUS0) & CAMERA_DMA_CHANNEL_BIT) == 0U &&
           dma_read(DMA_CH1_STATUS) == 0U &&
           dma_read(DMA_CH1_STATUS1) == 0U &&
           (dma_read(DMA_CH1_FIFO) & 0x7FFFU) == 0U &&
           dma_read(DMA_COMMON_STATUS) == 0U;
}

static int restore_pre_enable_state(const uint32_t config_values[11],
                                    uint32_t signal_before,
                                    uint32_t status_enable_before,
                                    uint32_t global_cfg_before,
                                    uint32_t chen0_before) {
    uint32_t signal_rw = dma_read(DMA_CH1_SIGNAL) & DMA_FIXTURE_SIGNAL_RW;
    uint32_t saved_signal_rw = signal_before & DMA_FIXTURE_SIGNAL_RW;
    uint32_t status_rw =
        dma_read(DMA_CH1_STATUS_ENABLE) & DMA_FIXTURE_SIGNAL_RW;
    uint32_t saved_status_rw =
        status_enable_before & DMA_FIXTURE_SIGNAL_RW;
    if ((signal_rw != saved_signal_rw && signal_rw != 0U &&
         signal_rw != DMA_IRQ_DMA_TFR_DONE) ||
        (status_rw != saved_status_rw &&
         status_rw != (saved_status_rw | DMA_IRQ_DMA_TFR_DONE)) ||
        !channel_idle_for_restore(global_cfg_before, chen0_before)) {
        return 0;
    }

    dma_write(DMA_CH1_SIGNAL,
              signal_before & ~DMA_FIXTURE_SIGNAL_RW);
    if (!maia_dw_irq_detach(CAMERA_DMA_CHANNEL)) return 0;
    for (unsigned i = 0U;
         i < sizeof(channel_config_offsets) /
                 sizeof(channel_config_offsets[0]);
         ++i) {
        dma_write(CAMERA_DMA_CHANNEL_BASE + channel_config_offsets[i],
                  config_values[i]);
        if (dma_read(CAMERA_DMA_CHANNEL_BASE +
                     channel_config_offsets[i]) != config_values[i]) {
            return 0;
        }
    }
    dma_write(DMA_CH1_STATUS_ENABLE, status_enable_before);
    dma_write(DMA_CH1_SIGNAL, signal_before);
    return (dma_read(DMA_CH1_STATUS_ENABLE) & DMA_FIXTURE_SIGNAL_RW) ==
               saved_status_rw &&
           (dma_read(DMA_CH1_SIGNAL) & DMA_FIXTURE_SIGNAL_RW) ==
               saved_signal_rw &&
           channel_idle_for_restore(global_cfg_before, chen0_before);
}

int maia_camera_irq_event_probe(uint32_t *line_out,
                                uint32_t *intstatus_out,
                                uint32_t *channel_status_out,
uint32_t *status_enable_out,
uint32_t *signal_out,
uint32_t *callback_intstatus_out,
uint32_t *callback_channel_status_out,
                                uint32_t *callbacks_out,
                                uint32_t *matched_out,
                                uint32_t *source_out,
                                uint32_t *destination_out,
                                uint32_t *preflight_failures_out,
                                uint32_t *config_mask_out,
                                uint32_t config_values_out[11],
                                uint32_t *stage_out,
                                uint32_t *effect_started_out) {
    if (stage_out == 0) return 0;
    *stage_out = 1U;
    if (line_out == 0 || intstatus_out == 0 ||
        channel_status_out == 0 || status_enable_out == 0 ||
        signal_out == 0 || callback_intstatus_out == 0 ||
        callback_channel_status_out == 0 || callbacks_out == 0 ||
        matched_out == 0 ||
        source_out == 0 || destination_out == 0 ||
        preflight_failures_out == 0 || config_mask_out == 0 ||
        config_values_out == 0 || effect_started_out == 0 ||
        maia_arch_core_id() != 0U) {
        return 0;
    }

    *preflight_failures_out = 0U;
    *config_mask_out = 0U;
    for (unsigned i = 0U; i < 11U; ++i) config_values_out[i] = 0U;
    *effect_started_out = 0U;
    *line_out = 0U;
    *intstatus_out = 0U;
    *channel_status_out = 0U;
    *status_enable_out = 0U;
    *signal_out = 0U;
    *callback_intstatus_out = 0U;
    *callback_channel_status_out = 0U;
    *callbacks_out = 0U;
    *matched_out = 0U;
    *source_out = 0U;
    *destination_out = 0U;
    callback_count = 0U;
    callback_intstatus = 0U;
    callback_channel_status = 0U;

    uintptr_t source_phys_ptr = (uintptr_t)dma_source;
    uintptr_t destination_phys_ptr = (uintptr_t)dma_destination;
    uintptr_t section_start = (uintptr_t)__maia_dma_irq_probe_start;
    uintptr_t section_end = (uintptr_t)__maia_dma_irq_probe_end;
    if (source_phys_ptr > UINT32_MAX || destination_phys_ptr > UINT32_MAX ||
        section_end < section_start ||
        section_end - section_start < DMA_IRQ_TRANSFER_BYTES ||
        source_phys_ptr < section_start ||
        destination_phys_ptr < section_start ||
        source_phys_ptr > section_end - DMA_IRQ_TRANSFER_BYTES ||
        destination_phys_ptr > section_end - DMA_IRQ_TRANSFER_BYTES ||
        source_phys_ptr > UINT32_MAX - DMA_UNCACHED_ALIAS_OFFSET ||
        destination_phys_ptr > UINT32_MAX - DMA_UNCACHED_ALIAS_OFFSET ||
        (source_phys_ptr & 127U) != 0U ||
        (destination_phys_ptr & 127U) != 0U ||
        (source_phys_ptr < destination_phys_ptr
             ? destination_phys_ptr - source_phys_ptr < DMA_IRQ_TRANSFER_BYTES
             : source_phys_ptr - destination_phys_ptr < DMA_IRQ_TRANSFER_BYTES)) {
        return fail_at(stage_out, 2U);
    }

    uint32_t source = (uint32_t)source_phys_ptr;
    uint32_t destination = (uint32_t)destination_phys_ptr;
    *source_out = source;
    *destination_out = destination;
    if (maia_esp32p4_cache_writeback_invalidate(
            source, DMA_IRQ_TRANSFER_BYTES) != 0 ||
        maia_esp32p4_cache_writeback_invalidate(
            destination, DMA_IRQ_TRANSFER_BYTES) != 0) {
        return fail_at(stage_out, 3U);
    }

    volatile uint8_t *source_nc =
        (volatile uint8_t *)(uintptr_t)(source + DMA_UNCACHED_ALIAS_OFFSET);
    volatile uint8_t *destination_nc =
        (volatile uint8_t *)(uintptr_t)(destination + DMA_UNCACHED_ALIAS_OFFSET);
    for (unsigned i = 0U; i < DMA_IRQ_TRANSFER_BYTES; ++i) {
        source_nc[i] = (uint8_t)dma_fixture_pattern(i, 73U);
        destination_nc[i] = 0U;
    }
    __asm__ volatile("fence rw, rw" ::: "memory");

    uint32_t signal_before = 0U;
    uint32_t status_enable_before = 0U;
    uint32_t global_cfg_before = 0U;
    uint32_t chen0_before = 0U;
    uint32_t line = maia_dw_irq_line();
    *line_out = line;
    if (line < MAIA_DW_IRQ_FIRST || line >= MAIA_DW_IRQ_LIMIT ||
        !channel_idle(&signal_before, &status_enable_before,
                      &global_cfg_before, &chen0_before,
                      preflight_failures_out, config_values_out,
                      config_mask_out)) {
        return fail_at(stage_out, 4U);
    }
    if (maia_esp32p4_mipi_owner_begin_effect(
            MAIA_ESP32P4_MIPI_OWNER_CAMERA) !=
        MAIA_ESP32P4_MIPI_OWNER_OK) {
        return fail_at(stage_out, 5U);
    }
    *effect_started_out = 1U;

    uintptr_t irq = maia_arch_irq_save_local();
    uint32_t signal_confirm = 0U;
    uint32_t status_enable_confirm = 0U;
    uint32_t global_cfg_confirm = 0U;
    uint32_t chen0_confirm = 0U;
    uint32_t confirm_failures = 0U;
    uint32_t config_values_confirm[11];
    uint32_t config_mask_confirm = 0U;
    if (!channel_idle(&signal_confirm, &status_enable_confirm,
                      &global_cfg_confirm, &chen0_confirm,
                      &confirm_failures, config_values_confirm,
                      &config_mask_confirm) ||
        global_cfg_confirm != global_cfg_before ||
        (chen0_confirm & 0x00030003U) != (chen0_before & 0x00030003U) ||
        (signal_confirm & DMA_FIXTURE_SIGNAL_RW) !=
            (signal_before & DMA_FIXTURE_SIGNAL_RW) ||
        (status_enable_confirm & DMA_FIXTURE_SIGNAL_RW) !=
            (status_enable_before & DMA_FIXTURE_SIGNAL_RW) ||
        config_mask_confirm != *config_mask_out ||
        !channel_configurations_equal(config_values_out,
                                      config_values_confirm)) {
        *preflight_failures_out |= confirm_failures;
        *config_mask_out = config_mask_confirm;
        for (unsigned i = 0U; i < 11U; ++i) {
            config_values_out[i] = config_values_confirm[i];
        }
        maia_arch_irq_restore_local(irq);
        return fail_at(stage_out, 6U);
    }
    if (!maia_dw_irq_attach(CAMERA_DMA_CHANNEL,
                            camera_dma_completion_callback, 0)) {
        maia_arch_irq_restore_local(irq);
        return fail_at(stage_out, 6U);
    }
    saved_signal = signal_before;

    if (!dma_fixture_configure_channel(
            CAMERA_DMA_CHANNEL_BASE, source, destination,
            DMA_IRQ_TRANSFER_BYTES, dma_read, dma_write)) {
        if (!restore_pre_enable_state(
                config_values_out, signal_before, status_enable_before,
                global_cfg_before, chen0_before)) {
            maia_arch_irq_restore_local(irq);
            return fail_at(stage_out, 13U);
        }
        maia_arch_irq_restore_local(irq);
        return fail_at(stage_out, 7U);
    }

    uint32_t status_enable_programmed =
        (status_enable_before & ~DMA_FIXTURE_SIGNAL_RW) |
        ((status_enable_before & DMA_FIXTURE_SIGNAL_RW) |
         DMA_IRQ_DMA_TFR_DONE);
    if ((status_enable_before & DMA_IRQ_DMA_TFR_DONE) == 0U) {
        dma_write(DMA_CH1_STATUS_ENABLE, status_enable_programmed);
        if ((dma_read(DMA_CH1_STATUS_ENABLE) &
             DMA_FIXTURE_SIGNAL_RW) !=
            (status_enable_programmed & DMA_FIXTURE_SIGNAL_RW)) {
            if (!restore_pre_enable_state(
                    config_values_out, signal_before, status_enable_before,
                    global_cfg_before, chen0_before)) {
                maia_arch_irq_restore_local(irq);
                return fail_at(stage_out, 13U);
            }
            maia_arch_irq_restore_local(irq);
            return fail_at(stage_out, 8U);
        }
    }
    *status_enable_out = dma_read(DMA_CH1_STATUS_ENABLE);

    uint32_t signal_programmed =
        (signal_before & ~DMA_FIXTURE_SIGNAL_RW) | DMA_IRQ_DMA_TFR_DONE;
    dma_write(DMA_CH1_SIGNAL, signal_programmed);
    if ((dma_read(DMA_CH1_SIGNAL) & DMA_FIXTURE_SIGNAL_RW) !=
        DMA_IRQ_DMA_TFR_DONE ||
        dma_read(DMA_CFG0) != global_cfg_before ||
        (dma_read(DMA_CHEN0) & 0x00010001U) !=
            (chen0_before & 0x00010001U)) {
        if (!restore_pre_enable_state(
                config_values_out, signal_before, status_enable_before,
                global_cfg_before, chen0_before)) {
            maia_arch_irq_restore_local(irq);
            return fail_at(stage_out, 13U);
        }
        maia_arch_irq_restore_local(irq);
        return fail_at(stage_out, 9U);
    }
    *signal_out = dma_read(DMA_CH1_SIGNAL);

    __asm__ volatile("fence iorw, iorw" ::: "memory");
    dma_write(DMA_CHEN0, 0x101U << CAMERA_DMA_CHANNEL);
    if ((dma_read(DMA_CHEN0) & CAMERA_DMA_CHANNEL_BIT) == 0U) {
        dma_write(DMA_CH1_SIGNAL,
                  signal_before & ~DMA_FIXTURE_SIGNAL_RW);
        maia_arch_irq_restore_local(irq);
        return fail_at(stage_out, 10U);
    }
    maia_arch_irq_restore_local(irq);

    for (unsigned tick = 0U;
         tick < DMA_IRQ_WAIT_TICKS && callback_count == 0U;
         ++tick) {
        if ((dma_read(DMA_CH1_STATUS) & DMA_FIXTURE_ERRORS) != 0U) {
            break;
        }
        maia_task_delay_ticks(1U);
    }

    uint32_t channel_status = dma_read(DMA_CH1_STATUS);
    *intstatus_out = dma_read(DMA_INTSTATUS0);
    *channel_status_out = channel_status;
    *callback_intstatus_out = callback_intstatus;
    *callback_channel_status_out = callback_channel_status;
    *callbacks_out = callback_count;
    int channel_done =
        (dma_read(DMA_CHEN0) & CAMERA_DMA_CHANNEL_STATE_MASK) == 0U &&
        (dma_read(DMA_CHEN1) & CAMERA_DMA_CHANNEL_BIT) == 0U &&
        (dma_read(DMA_CH1_FIFO) & 0x7FFFU) == 0U;

    int data_ok = 0;
    if (channel_done &&
        maia_esp32p4_cache_writeback_invalidate(
            source, DMA_IRQ_TRANSFER_BYTES) == 0 &&
        maia_esp32p4_cache_writeback_invalidate(
            destination, DMA_IRQ_TRANSFER_BYTES) == 0) {
        __asm__ volatile("fence rw, rw" ::: "memory");
        unsigned matched = 0U;
        for (unsigned i = 0U; i < DMA_IRQ_TRANSFER_BYTES; ++i) {
            if (destination_nc[i] == dma_fixture_pattern(i, 73U)) {
                ++matched;
            }
        }
        *matched_out = matched;
        data_ok = matched == DMA_IRQ_TRANSFER_BYTES;
    }

    int irq_ok =
        callback_count == 1U &&
        (callback_intstatus & CAMERA_DMA_CHANNEL_BIT) != 0U &&
        (callback_channel_status & DMA_IRQ_DMA_TFR_DONE) != 0U &&
        (channel_status & DMA_IRQ_DMA_TFR_DONE) != 0U &&
        (channel_status & DMA_FIXTURE_ERRORS) == 0U &&
        (channel_status & ~DMA_IRQ_CLEARABLE_STATUS) == 0U;
    if (!channel_done) {
        uintptr_t cleanup_irq = maia_arch_irq_save_local();
        dma_write(DMA_CH1_SIGNAL,
                  signal_before & ~DMA_FIXTURE_SIGNAL_RW);
        maia_arch_irq_restore_local(cleanup_irq);
        return fail_at(stage_out, 11U);
    }

    uintptr_t cleanup_irq = maia_arch_irq_save_local();
    dma_write(DMA_CH1_SIGNAL,
              signal_before & ~DMA_FIXTURE_SIGNAL_RW);
    uint32_t clear = channel_status & DMA_IRQ_CLEARABLE_STATUS;
    if (clear != 0U) {
        dma_write(DMA_CH1_CLEAR, clear);
    }
    uint32_t status_after_clear = dma_read(DMA_CH1_STATUS);
    uint32_t intstatus_after_clear = dma_read(DMA_INTSTATUS0);
    if (status_after_clear != 0U) {
        maia_arch_irq_restore_local(cleanup_irq);
        return fail_at(stage_out, 12U);
    }
    if ((intstatus_after_clear & CAMERA_DMA_CHANNEL_BIT) != 0U) {
        maia_arch_irq_restore_local(cleanup_irq);
        return fail_at(stage_out, 16U);
    }
    if ((dma_read(DMA_CHEN0) & CAMERA_DMA_CHANNEL_STATE_MASK) != 0U ||
        (dma_read(DMA_CHEN1) & CAMERA_DMA_CHANNEL_BIT) != 0U) {
        maia_arch_irq_restore_local(cleanup_irq);
        return fail_at(stage_out, 17U);
    }
    if (!maia_dw_irq_detach(CAMERA_DMA_CHANNEL)) {
        maia_arch_irq_restore_local(cleanup_irq);
        return fail_at(stage_out, 18U);
    }

    for (unsigned i = 0U;
         i < sizeof(channel_config_offsets) /
                 sizeof(channel_config_offsets[0]);
         ++i) {
        dma_write(CAMERA_DMA_CHANNEL_BASE + channel_config_offsets[i],
                  config_values_out[i]);
        if (dma_read(CAMERA_DMA_CHANNEL_BASE +
                     channel_config_offsets[i]) != config_values_out[i]) {
            maia_arch_irq_restore_local(cleanup_irq);
            return fail_at(stage_out, 13U);
        }
    }
    dma_write(DMA_CH1_STATUS_ENABLE, status_enable_before);
    dma_write(DMA_CH1_SIGNAL, signal_before);

    int restored =
        (dma_read(DMA_CH1_STATUS_ENABLE) & DMA_FIXTURE_SIGNAL_RW) ==
            (status_enable_before & DMA_FIXTURE_SIGNAL_RW) &&
        (dma_read(DMA_CH1_SIGNAL) & DMA_FIXTURE_SIGNAL_RW) ==
            (signal_before & DMA_FIXTURE_SIGNAL_RW) &&
        dma_read(DMA_CFG0) == global_cfg_before &&
        (dma_read(DMA_CHEN0) & 0x00010001U) ==
            (chen0_before & 0x00010001U) &&
        dma_read(DMA_CH1_STATUS) == 0U &&
        dma_read(DMA_CH1_STATUS1) == 0U &&
        (dma_read(DMA_CH1_FIFO) & 0x7FFFU) == 0U &&
        dma_read(DMA_COMMON_STATUS) == 0U;
    maia_arch_irq_restore_local(cleanup_irq);
    if (!irq_ok || !data_ok) return fail_at(stage_out, 14U);
    if (!restored) return fail_at(stage_out, 15U);
    *stage_out = 0U;
    return 1;
}
