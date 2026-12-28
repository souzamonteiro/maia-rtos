#ifndef MAIA_CAMERA_PREVIEW_RGB565_H
#define MAIA_CAMERA_PREVIEW_RGB565_H

#include <stdint.h>
#include <stddef.h>
#include "preview_overlap.h"

enum { CAMERA_PREVIEW_WIDTH = 640, CAMERA_PREVIEW_HEIGHT = 360 };

/* Thread only. The caller owns the 1280x720 DMA source after cache sync
 * and a separate 640x360 destination or dst == src. In the latter
 * case each forward store is at or behind the pixel just read.
 * Sample even coordinates, as Camera Studio does. The last sampled row is 718, before the DMA tail.
 * Reject shorter transfers and flat previews. */
static inline int camera_preview_pack(const uint16_t *src, unsigned pixels,
                                      uint16_t *dst, preview_strip_t *colors, int first_frame) {
    const unsigned capacity = 1280U * 720U;
    if (!src || !dst || pixels > capacity || pixels < capacity - 4U) return 0;
    /* Sample the same even coordinates as packed gray-world AWB.
     * Keep the first frame's gains until the next preview session. */
    if (colors && first_frame) preview_colors(colors, src);
    unsigned different = 0;
    uint16_t first = src[0];
    for (unsigned y = 0; y < CAMERA_PREVIEW_HEIGHT; ++y) {
        const uint16_t *row = src + 2U * y * 1280U;
        for (unsigned x = 0; x < CAMERA_PREVIEW_WIDTH; ++x) {
            uint16_t v = row[2U * x];
            different |= first ^ v;
            *dst++ = colors ? colors->red[v >> 11] | colors->green[(v >> 5) & 63] |
                              colors->blue[v & 31] : v;
        }
    }
    return different != 0;
}

/* For in-place packing, source row 2*y spans destination rows 4*y
 * and 4*y+1. Give those rows to the same task as y by looking at the
 * leading base-four digit. Both tasks advance in increasing row order,
 * so a write can only replace samples already consumed by that task.
 * Row zero reads left to right before overwriting its own input. */
static inline unsigned camera_pack_foreground(unsigned y) {
    while (y >= 4) y /= 4;
    return y <= 1;
}

/* Validated full CSI reader only, with first-frame gains already frozen.
 * Both tasks must join before handing any part of the frame to DMA. */
static inline void camera_pack_part(uint16_t *pixels, const preview_strip_t *colors,
                                    unsigned foreground) {
    for (unsigned y = 0; y < CAMERA_PREVIEW_HEIGHT; ++y) {
        if (camera_pack_foreground(y) != foreground) continue;
        const uint16_t *row = pixels + y * 2560U;
        uint16_t *dst = pixels + y * CAMERA_PREVIEW_WIDTH;
        for (unsigned x = 0; x < CAMERA_PREVIEW_WIDTH; ++x) {
            uint16_t v = row[2U * x];
            dst[x] = colors->red[v >> 11] | colors->green[(v >> 5) & 63] |
                     colors->blue[v & 31];
        }
    }
}

static inline int camera_preview_sample(const uint16_t *src, unsigned pixels,
                                        uint16_t *dst) {
    return camera_preview_pack(src, pixels, dst, NULL, 0);
}
#endif
