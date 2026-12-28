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

/* Validated CSI input, separate output and immutable first-frame gains.
 * Each task owns disjoint rows. Join before handing the result to DMA. */
static inline void camera_pack_rows(const uint16_t *pixels, uint16_t *output,
                                    const preview_strip_t *colors, unsigned begin, unsigned end) {
    for (unsigned y = begin; y < end; ++y) {
        const uint16_t *row = pixels + y * 2560U;
        uint16_t *dst = output + y * CAMERA_PREVIEW_WIDTH;
        for (unsigned x = 0; x < CAMERA_PREVIEW_WIDTH; ++x) {
            uint16_t v = row[2U * x];
            dst[x] = colors->red[v >> 11] | colors->green[(v >> 5) & 63] |
                     colors->blue[v & 31];
        }
    }
}

/* Divide only the rows left after the previous JPEG write. */
static inline void camera_pack_part(const uint16_t *pixels, uint16_t *output,
                                    const preview_strip_t *colors, unsigned ready,
                                    unsigned foreground) {
    unsigned split = (ready + CAMERA_PREVIEW_HEIGHT) / 2;
    camera_pack_rows(pixels, output, colors, foreground ? split : ready,
                     foreground ? CAMERA_PREVIEW_HEIGHT : split);
}

static inline int camera_preview_sample(const uint16_t *src, unsigned pixels,
                                        uint16_t *dst) {
    return camera_preview_pack(src, pixels, dst, NULL, 0);
}
#endif
