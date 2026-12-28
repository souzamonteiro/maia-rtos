#ifndef MAIA_CAMERA_PREVIEW_BURST_H
#define MAIA_CAMERA_PREVIEW_BURST_H
#include <stdint.h>
#include "native_camera_dma_stop_gate.h"

/* Single-target mode discards intermediate transfers under one cache
 * handoff. Overlap mode synchronizes each reader separately. */
enum { BURST_LIMIT = 30 };
#ifdef MAIA_CAMERA_STUDIO_PPA
/* Worker only. Negative on handoff failure, zero if no reader is ready,
 * positive for the guarded reader held until the next record or Stop. */
typedef int (*camera_pending_fn)(void *context, const uint16_t **reader);
#endif
#ifdef MAIA_CAMERA_OVERLAP_TEST
enum preview_phase {
    PREVIEW_SYNC, PREVIEW_AWB, PREVIEW_DRAW, PREVIEW_FLUSH, PREVIEW_RELEASE, PREVIEW_PHASES
};
#endif
typedef struct {
    unsigned done, rearmed, elapsed_us, first_us, min_us, max_us;
    unsigned status, raw, bridge, depth, fault;
#ifdef MAIA_CAMERA_IRQ_TEST
    unsigned dispatched, duration_us;
#ifdef MAIA_CAMERA_STUDIO_PPA
    unsigned stop_requested, incomplete, last_incomplete;
    unsigned rejected_active, rejected_fifo, rejected_status1, rejected_us;
    /* Recording worker wall times. Exclude sensor startup from wait and
     * exclude the final release from the next grab's cache cost. */
    unsigned wait_us, sync_us, pack_us, release_us;
    /* Core 0 worker only. Zero releases a consumed reader, positive
     * requests Stop and negative quarantines the lease. */
    int (*record)(uint16_t *pixels, uint32_t front);
    /* Optional one-shot acknowledgement after the reader is reusable.
     * Worker only, IRQs enabled. Same return convention as record. */
    int (*after_release)(uint32_t front, camera_pending_fn pending, void *context);
    unsigned ready_rows, packed_ahead;
    unsigned detached;
#endif
#endif
#ifdef MAIA_CAMERA_OVERLAP_TEST
    unsigned rendered, dropped, concurrent;
#ifdef MAIA_CAMERA_PPA_OVERLAP
    unsigned sleep_us;
#endif
    /* Worker wall time per phase, summed over the current burst. */
    unsigned phase_us[PREVIEW_PHASES];
#endif
} camera_burst_t;

/* Timed IRQ sessions stop at the first validated completion at or after
 * the deadline. Zero retains the original fixed-count diagnostic. */
static inline int burst_finished(const camera_burst_t *b) {
#ifdef MAIA_CAMERA_IRQ_TEST
    if (b->duration_us) return b->elapsed_us >= b->duration_us;
#endif
    return b->done >= BURST_LIMIT;
}

/* The observed completion includes DONE and optionally SRC_TRAN.
 * The bridge may report configuration updated (bit 5). */
static inline int burst_accept(camera_burst_t *b, unsigned elapsed,
                               unsigned expected, int active, unsigned fifo,
                               unsigned status1) {
    if (b->fault || b->done != b->rearmed || burst_finished(b) ||
        !camera_dma_natural_completion(b->status, active) ||
        (b->status & ~0xAU) || fifo || status1 || !expected ||
        b->raw != expected - 1U || (b->bridge & ~0x20U) || b->depth ||
        elapsed <= b->elapsed_us) {
#ifdef MAIA_CAMERA_STUDIO_PPA
        b->rejected_active = active;
        b->rejected_fifo = fifo;
        b->rejected_status1 = status1;
        b->rejected_us = elapsed;
#endif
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
