#ifndef MAIA_PREVIEW_EXTENT_H
#define MAIA_PREVIEW_EXTENT_H
#include <stdint.h>

/* Diagnostic only. One changing marker per 64-bit item in the leased
 * RGB565 frame. An unchanged item is inconclusive (possible collision).
 * A change establishes a write somewhere in that item, not pixel validity. */
enum { PREVIEW_ITEMS = 1280 * 720 / 4, PREVIEW_DEPTH_SAMPLES = 5 };

static inline uint32_t preview_marker(uint32_t sequence, unsigned item) {
    return sequence * 0x9e3779b9U + item * 0x85ebca6bU;
}

static inline void preview_mark(uint16_t *pixels, uint32_t sequence) {
    for (unsigned i = 0; i < PREVIEW_ITEMS; ++i) {
        uint32_t m = preview_marker(sequence, i);
        pixels[4*i] = (uint16_t)m;
        pixels[4*i+1] = (uint16_t)(m >> 16);
        pixels[4*i+2] = (uint16_t)~m;
        pixels[4*i+3] = (uint16_t)(~m >> 16);
    }
}

static inline unsigned preview_unchanged(const uint16_t *pixels, uint32_t sequence) {
    unsigned matches = 0;
    for (unsigned i = 0; i < PREVIEW_ITEMS; ++i) {
        uint32_t m = preview_marker(sequence, i);
        if (pixels[4*i] == (uint16_t)m && pixels[4*i+1] == (uint16_t)(m >> 16) &&
            pixels[4*i+2] == (uint16_t)~m && pixels[4*i+3] == (uint16_t)(~m >> 16))
            ++matches;
    }
    return matches;
}

/* The diagnostic lease includes a separate cache line at either end. */
enum { PREVIEW_GUARD_WORDS = 64 };
static inline int preview_guards(volatile uint16_t *base, unsigned sequence, int init) {
    for (unsigned i = 0; i < PREVIEW_GUARD_WORDS; ++i) {
        uint16_t value = (uint16_t)preview_marker(sequence, i);
        uint16_t inverse = (uint16_t)~value;
        unsigned end = PREVIEW_GUARD_WORDS + PREVIEW_ITEMS * 4U + i;
        if (init) {
            base[i] = value;
            base[end] = inverse;
        } else if (base[i] != value || base[end] != inverse) {
            return 0;
        }
    }
    return 1;
}

/* No pixel samples leave the camera worker. Compare channel intensities
 * on a common scale, including the extra green bit. */
typedef struct {
    uint32_t high, red, high_red, max_red;
} preview_color_t;

static inline preview_color_t preview_color(const uint16_t *pixels, unsigned n) {
    preview_color_t c = {0};
    for (unsigned i = 0; i < n; ++i) {
        unsigned v = pixels[i], r = v >> 11, g = (v >> 5) & 63U, b = v & 31U;
        unsigned red = r > b && r * 63U > g * 31U;
        c.high += r >> 4;
        c.red += red;
        c.high_red += red && r >= 16U;
        if (r > c.max_red) c.max_red = r;
    }
    return c;
}
#endif
