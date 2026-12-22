#ifndef MAIA_PREVIEW_OVERLAP_H
#define MAIA_PREVIEW_OVERLAP_H
#include <stdint.h>
#include <maia/services/image_awb.h>

/* Two guarded destinations, one serialized worker. A completed buffer stays
 * read-only until rendering and cache handoff finish. If still busy at the
 * next completion, reuse only the just-completed, unread destination. */
typedef struct {
    unsigned dma, reading, busy, dropped, rendered;
} preview_pair_t;

static inline int preview_pair_complete(preview_pair_t *p) {
    if (p->dma > 1 || (p->busy && p->dma == p->reading)) return 0;
    if (p->busy) ++p->dropped;
    else {
        p->reading = p->dma;
        p->dma ^= 1U;
        p->busy = 1;
    }
    return 1;
}

typedef struct {
    unsigned row;
    uint16_t red[32], green[64], blue[32];
} preview_strip_t;

static inline unsigned preview_scale(unsigned v, unsigned gain, unsigned limit) {
    unsigned q = (v * gain + 128U) >> 8;
    return q > limit ? limit : q;
}

/* Use the same gray-world samples and rotation as the packed CPU preview.
 * Read even coordinates only. The final sampled source row is 718. */
static inline void preview_colors(preview_strip_t *s, const uint16_t *src) {
    uint16_t gain[3] = {256, 256, 256};
    uint32_t samples;
    (void)maia_awb_grayworld_rgb565((const uint8_t *)src, 1280, 720, 2560, 4,
                                    gain, &samples);
    for (unsigned i = 0; i < 32; ++i) {
        s->red[i] = preview_scale(i, gain[0], 31) << 11;
        s->blue[i] = preview_scale(i, gain[2], 31);
    }
    for (unsigned i = 0; i < 64; ++i)
        s->green[i] = preview_scale(i, gain[1], 63) << 5;
}

static inline int preview_strip(preview_strip_t *s, const uint16_t *src, uint16_t *lcd) {
    unsigned end = s->row + 16;
    if (end > 360) end = 360;
    for (unsigned x = 0; x < 640; ++x) {
        uint16_t *dst = lcd + (959 - x) * 720 + 120;
        for (unsigned y = s->row; y < end; ++y) {
            uint16_t v = src[y * 2560 + x * 2];
            dst[y] = s->red[v >> 11] | s->green[(v >> 5) & 63] | s->blue[v & 31];
        }
    }
    s->row = end;
    return end == 360;
}
#endif
