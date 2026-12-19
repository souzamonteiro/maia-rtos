#ifndef MAIA_TESTS_HARDWARE_NATIVE_CAMERA_DMA_STOP_GATE_H
#define MAIA_TESTS_HARDWARE_NATIVE_CAMERA_DMA_STOP_GATE_H

#include <stdint.h>

#define CAMERA_DMA_DONE (1U << 1U)
#define CAMERA_DMA_DISABLED (1U << 30U)
#define CAMERA_DMA_ERRORS 0x00003FE0U

static inline int camera_dma_destination_stable(uint32_t status,
                                                int channel_active) {
    if (channel_active) return 0;
    if (status & CAMERA_DMA_DISABLED) return 1;
    return (status & CAMERA_DMA_DONE) != 0U &&
           (status & CAMERA_DMA_ERRORS) == 0U;
}

#endif
