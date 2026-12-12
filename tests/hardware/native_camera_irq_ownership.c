#include <maia/arch/irq.h>
#include <maia/soc/esp32p4_regs.h>

#include "dw_dma_irq.h"

#define CAMERA_DMA_CHANNEL 1U
#define DMA_CHEN0 (MAIA_ESP32P4_GDMA_BASE + 0x18U)
#define DMA_CHEN1 (MAIA_ESP32P4_GDMA_BASE + 0x1CU)
#define DMA_INTSTATUS (MAIA_ESP32P4_GDMA_BASE + 0x30U)
#define DMA_CH1_FIFO (MAIA_ESP32P4_GDMA_BASE + 0x234U)
#define DMA_CH1_STATUS (MAIA_ESP32P4_GDMA_BASE + 0x288U)
#define DMA_CH1_SIGNAL (MAIA_ESP32P4_GDMA_BASE + 0x290U)
#define DMA_SIGNAL_WRITABLE_MASK UINT32_C(0xF83F7FFB)

static volatile uint32_t callback_count;

static void camera_irq_probe_callback(void *arg) {
    (void)arg;
    ++callback_count;
    MAIA_MMIO32(DMA_CH1_SIGNAL) = 0U;
}

int maia_camera_irq_ownership_probe(uint32_t *line_out,
                                    uint32_t *signal_out,
                                    uint32_t *callbacks_out) {
    if (line_out == 0 || signal_out == 0 || callbacks_out == 0) {
        return 0;
    }

    *line_out = 0U;
    *signal_out = 0U;
    *callbacks_out = 0U;
    callback_count = 0U;

    uintptr_t irq = maia_arch_irq_save_local();
    uint32_t line = maia_dw_irq_line();
    uint32_t channel_bit = 1U << CAMERA_DMA_CHANNEL;
    uint32_t channel_state_mask = channel_bit | (channel_bit << 16U);
    uint32_t signal_before = MAIA_MMIO32(DMA_CH1_SIGNAL);
    uint32_t signal_writable =
        signal_before & DMA_SIGNAL_WRITABLE_MASK;

    *line_out = line;
    *signal_out = signal_before;
    if (line < MAIA_DW_IRQ_FIRST || line >= MAIA_DW_IRQ_LIMIT ||
        (signal_writable != 0U &&
         signal_writable != DMA_SIGNAL_WRITABLE_MASK) ||
        (MAIA_MMIO32(DMA_CHEN0) & channel_state_mask) != 0U ||
        (MAIA_MMIO32(DMA_CHEN1) & channel_bit) != 0U ||
        (MAIA_MMIO32(DMA_INTSTATUS) & channel_bit) != 0U ||
        MAIA_MMIO32(DMA_CH1_STATUS) != 0U ||
        (MAIA_MMIO32(DMA_CH1_FIFO) & 0x7FFFU) != 0U) {
        maia_arch_irq_restore_local(irq);
        return 0;
    }

    if (!maia_dw_irq_attach(CAMERA_DMA_CHANNEL,
                            camera_irq_probe_callback, 0)) {
        maia_arch_irq_restore_local(irq);
        return 0;
    }

    /* A default-enabled signal must not detach before it is explicitly masked. */
    if (signal_writable != 0U &&
        maia_dw_irq_detach(CAMERA_DMA_CHANNEL)) {
        maia_arch_irq_restore_local(irq);
        return 0;
    }

    MAIA_MMIO32(DMA_CH1_SIGNAL) = signal_before & ~DMA_SIGNAL_WRITABLE_MASK;
    if ((MAIA_MMIO32(DMA_CH1_SIGNAL) & DMA_SIGNAL_WRITABLE_MASK) != 0U ||
        !maia_dw_irq_detach(CAMERA_DMA_CHANNEL)) {
        maia_arch_irq_restore_local(irq);
        *callbacks_out = callback_count;
        return 0;
    }

    MAIA_MMIO32(DMA_CH1_SIGNAL) = signal_writable;
    uint32_t signal_after =
        MAIA_MMIO32(DMA_CH1_SIGNAL) & DMA_SIGNAL_WRITABLE_MASK;
    *callbacks_out = callback_count;
    maia_arch_irq_restore_local(irq);

    return signal_after == signal_writable && callback_count == 0U;
}
