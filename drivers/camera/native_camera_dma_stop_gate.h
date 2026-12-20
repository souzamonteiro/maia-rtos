#ifndef MAIA_TESTS_HARDWARE_NATIVE_CAMERA_DMA_STOP_GATE_H
#define MAIA_TESTS_HARDWARE_NATIVE_CAMERA_DMA_STOP_GATE_H

#include <stdint.h>

#define CAMERA_DMA_DONE (1U << 1U)
#define CAMERA_DMA_DISABLED (1U << 30U)
#define CAMERA_DMA_ERRORS 0x00003FE0U

static inline int camera_dma_natural_completion(uint32_t status,
                                                int channel_active) {
    return !channel_active && (status & CAMERA_DMA_DONE) != 0U &&
           (status & CAMERA_DMA_ERRORS) == 0U;
}

static inline int camera_dma_stop_acknowledged(uint32_t status,
                                               int channel_active) {
    return !channel_active && (status & CAMERA_DMA_DISABLED) != 0U;
}

static inline int camera_dma_destination_stable(uint32_t status,
                                                int channel_active) {
    return camera_dma_stop_acknowledged(status, channel_active) ||
           camera_dma_natural_completion(status, channel_active);
}

static inline int camera_dma_active_partial_transfer(
    uint32_t status, int channel_active, uint32_t completed_items,
    uint32_t expected_items) {
    return channel_active && completed_items != 0U &&
           completed_items < expected_items &&
           (status & (CAMERA_DMA_DONE | CAMERA_DMA_ERRORS)) == 0U;
}

#endif
