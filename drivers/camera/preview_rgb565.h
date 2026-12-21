#ifndef MAIA_CAMERA_PREVIEW_RGB565_H
#define MAIA_CAMERA_PREVIEW_RGB565_H

#include <stdint.h>

enum { CAMERA_PREVIEW_WIDTH = 640, CAMERA_PREVIEW_HEIGHT = 360 };

/* Thread only. The caller owns the 1280x720 DMA source after cache sync
 * and an independent 640x360 staging buffer. Sample even coordinates, as
 * Camera Studio does. The last sampled row is 718, before the DMA tail.
 * Reject shorter transfers and flat previews. */
static inline int camera_preview_sample(const uint16_t *src, unsigned pixels,
                                        uint16_t *dst) {
    const unsigned capacity = 1280U * 720U;
    if (!src || !dst || pixels > capacity || pixels < capacity - 4U) return 0;
    unsigned different = 0;
    uint16_t first = src[0];
    for (unsigned y = 0; y < CAMERA_PREVIEW_HEIGHT; ++y) {
        const uint16_t *row = src + 2U * y * 1280U;
        for (unsigned x = 0; x < CAMERA_PREVIEW_WIDTH; ++x) {
            uint16_t v = row[2U * x];
            different |= first ^ v;
            *dst++ = v;
        }
    }
    return different != 0;
}
#endif
