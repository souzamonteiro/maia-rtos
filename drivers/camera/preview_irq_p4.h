/* Core 0 only. The shared LCD IRQ route stays claimed throughout.
 * Only the worker can release a reader. The callback can reserve a new
 * reader or drop a completion, but never touches pixels or cache state. */
#include "dw_dma_irq.h"

typedef struct {
    camera_burst_t *burst;
    uint64_t start;
    uint32_t destination;
#ifdef MAIA_CAMERA_OVERLAP_TEST
    overlap_t *overlap;
#endif
} preview_irq_t;

/* Published and revoked with local IRQs off, even on detach failure. */
static preview_irq_t *active_preview;

#ifdef MAIA_CAMERA_STUDIO_PPA
/* Only an isolated short transfer with a matching bridge discard and
 * a clean, idle DMA can be skipped. Never publish or switch its slot.
 * Keep elapsed_us at the last valid frame so Stop waits for a clean DONE. */
static int preview_skip_incomplete(camera_burst_t *b) {
    if (!b->record || b->fault != 1 || b->done == b->last_incomplete ||
        b->done != b->rearmed || burst_finished(b) ||
        b->rejected_us <= b->elapsed_us || b->rejected_fifo || b->rejected_status1 ||
        !camera_dma_natural_completion(b->status, b->rejected_active) ||
        (b->status & ~0xAU) || !b->raw || b->raw >= CAMERA_DMA_EXPECTED_OUTPUT_ITEMS - 1U ||
        b->bridge != (0x20U | CSI_BRIDGE_DISCARD) || b->depth) return 0;
    camera_write(CSI_BRIDGE_INT_CLR, CSI_BRIDGE_DISCARD);
    if (camera_read(CSI_BRIDGE_INT_RAW) & ~0x20U) return 0;
    b->fault = 0;
    b->last_incomplete = ++b->done;
    ++b->incomplete;
    return 1;
}
#endif

static void preview_irq_complete(preview_irq_t *s, uint32_t status) {
    camera_burst_t *b = s->burst;
    if (!camera_burst_check(b, s->start, status)) {
#ifdef MAIA_CAMERA_STUDIO_PPA
        if (preview_skip_incomplete(b)) {
#ifdef MAIA_CAMERA_OVERLAP_TEST
            ++s->overlap->pair.dropped;
#endif
            if (!camera_burst_rearm(b, s->destination)) b->fault = 2;
        }
#endif
        return;
    }
#ifdef MAIA_CAMERA_OVERLAP_TEST
    overlap_t *o = s->overlap;
    if (!preview_pair_complete(&o->pair)) { b->fault = 3; return; }
    s->destination = o->address[o->pair.dma];
#endif
    if (!burst_finished(b) && !camera_burst_rearm(b, s->destination)) b->fault = 2;
}

static void preview_irq_callback(void *arg) {
    (void)arg;
    camera_write(CAMERA_DMA_SIGNAL, 0);
    preview_irq_t *s = active_preview;
    if (!s || s->burst->fault || burst_finished(s->burst)) return;
    ++s->burst->dispatched;
    preview_irq_complete(s, camera_read(CAMERA_DMA_CHANNEL_INTSTATUS0));
#ifdef MAIA_CAMERA_OVERLAP_TEST
    if (s->burst->fault || burst_finished(s->burst)) s->overlap->running = 0;
#endif
}

static uint32_t preview_irq_run(preview_irq_t *s, uint32_t first) {
    camera_burst_t *b = s->burst;
    uintptr_t irq = maia_arch_irq_save_local();
    camera_write(CAMERA_DMA_SIGNAL, 0);
    if (!maia_dw_irq_attach(CAMERA_DMA_CHANNEL, preview_irq_callback, NULL)) {
        b->fault = 5;
        maia_arch_irq_restore_local(irq);
        return first;
    }
#ifdef MAIA_CAMERA_OVERLAP_TEST
    overlap_t *o = s->overlap;
    o->burst = b;
    o->running = 1;
#endif
    active_preview = s;
    preview_irq_complete(s, first);
    maia_arch_irq_restore_local(irq);

    unsigned fault = 0;
    for (unsigned step = 0; step < 10000U + b->duration_us / 100U; ++step) {
        irq = maia_arch_irq_save_local();
        unsigned last = b->elapsed_us;
        int stop = b->fault || burst_finished(b);
#ifdef MAIA_CAMERA_STUDIO_PPA
        /* The worker is between PPA transactions. Request the next natural
         * completion with IRQs masked so the ISR cannot rearm past it. */
        if (!stop && __atomic_load_n(&b->stop_requested, __ATOMIC_ACQUIRE))
            b->duration_us = last + 1U;
#endif
#ifdef MAIA_CAMERA_OVERLAP_TEST
#ifdef MAIA_CAMERA_PPA_OVERLAP
        /* Leave the worker free for immediate CSI shutdown. A reserved
         * final reader can still finish after the sensor is parked. */
        int render = overlap_pending(o) && maia_time_us() - s->start + P4_PREVIEW_TIMEOUT_US < b->duration_us;
#else
        int render = overlap_pending(o) && (b->duration_us || b->done < BURST_LIMIT - 1U);
#endif
#endif
        maia_arch_irq_restore_local(irq);
        uint64_t elapsed = maia_time_us() - s->start;
        if (stop || elapsed > b->duration_us + 2000000U || elapsed > last + 2000000U) break;
#ifdef MAIA_CAMERA_OVERLAP_TEST
        if (render) {
            if (!overlap_step(o)) { fault = 4; break; }
            continue;
        }
#endif
        maia_task_delay_ticks(1);
    }

    irq = maia_arch_irq_save_local();
    active_preview = NULL;
    camera_write(CAMERA_DMA_SIGNAL, 0);
#ifdef MAIA_CAMERA_OVERLAP_TEST
    o->running = 0;
    /* Preserve the IRQ counts even if shutdown cannot drain the reader. */
    b->dropped = o->pair.dropped;
#endif
    if (fault) b->fault = fault;
    if (!b->fault && (!burst_finished(b) || b->dispatched + 1U != b->done))
        b->fault = 6;
    if (!maia_dw_irq_detach(CAMERA_DMA_CHANNEL)) b->fault = 7;
    uint32_t status = camera_read(CAMERA_DMA_CHANNEL_INTSTATUS0);
    maia_arch_irq_restore_local(irq);
    return status;
}
