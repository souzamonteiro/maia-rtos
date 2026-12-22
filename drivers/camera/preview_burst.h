#ifndef MAIA_CAMERA_PREVIEW_BURST_H
#define MAIA_CAMERA_PREVIEW_BURST_H
#include <stdint.h>
#include "native_camera_dma_stop_gate.h"

/* Single-target mode discards intermediate transfers under one cache
 * handoff. Overlap mode synchronizes each reader separately. */
enum { BURST_LIMIT = 30 };
typedef struct {
    unsigned done, rearmed, elapsed_us, first_us, min_us, max_us;
    unsigned status, raw, bridge, depth, fault;
#ifdef MAIA_CAMERA_IRQ_TEST
    unsigned dispatched;
#endif
#ifdef MAIA_CAMERA_OVERLAP_TEST
    unsigned rendered, dropped, concurrent;
#endif
} camera_burst_t;

/* The observed completion includes DONE and optionally SRC_TRAN.
 * The bridge may report configuration updated (bit 5). */
static inline int burst_accept(camera_burst_t *b, unsigned elapsed,
                               unsigned expected, int active, unsigned fifo,
                               unsigned status1) {
    if (b->fault || b->done != b->rearmed || b->done >= BURST_LIMIT ||
        !camera_dma_natural_completion(b->status, active) ||
        (b->status & ~0xAU) || fifo || status1 || !expected ||
        b->raw != expected - 1U || (b->bridge & ~0x20U) || b->depth ||
        elapsed <= b->elapsed_us) {
        b->fault = 1;
        return 0;
    }
    unsigned delta = elapsed - b->elapsed_us;
    if (!b->done) b->first_us = elapsed;
    else {
        if (!b->min_us || delta < b->min_us) b->min_us = delta;
        if (delta > b->max_us) b->max_us = delta;
    }
    b->elapsed_us = elapsed;
    ++b->done;
    return 1;
}
#endif
