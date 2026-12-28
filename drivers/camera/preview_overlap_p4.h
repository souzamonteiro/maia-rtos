/* Included only by raw8_capture.c in the native Tab5 overlap diagnostic.
 * Only the worker performs cache operations. Studio coordinates CPU
 * pixel access with the foreground before releasing the reader. */
#include <stddef.h>
#include "preview_overlap.h"
#ifdef MAIA_CAMERA_PPA_OVERLAP
#include "ppa_rgb565.h"
#endif

typedef struct {
    preview_pair_t pair;
#ifdef MAIA_CAMERA_PPA_OVERLAP
    int ppa_error;
#ifdef MAIA_CAMERA_STUDIO_PPA
    uint32_t released_at, synced_source;
#endif
#else
    preview_strip_t strip;
#endif
    uint32_t address[2], front, sequence;
    unsigned phase, offset;
    volatile unsigned running;
    camera_burst_t *burst;
} overlap_t;

#define OVERLAP_RANGE (CAMERA_FRAME_BYTES + 2U * DSI_FB_GUARD)
static int overlap_chunk(overlap_t *o, uint32_t base, uint32_t size) {
    if (o->offset >= size) return 0;
    uint32_t n = size - o->offset;
    /* Keep each cache operation within a single MMU page. */
    uint32_t room = 65536U - ((base + o->offset) & 65535U);
    if (n > room) n = room;
    if (!maia_psram_window_preview_chunk(base, o->offset, n)) return 0;
    o->offset += n;
    if (o->offset == size) o->offset = 0;
    return 1;
}

static int overlap_begin(overlap_t *o, uint16_t *back, unsigned sequence) {
    uint16_t *front = maia_lcd_output_pinned_front(back);
    if (!front || front == back ||
        ((uintptr_t)front != DSI_FB_SOURCE && (uintptr_t)front != DSI_FB_BACK_SOURCE)) return 0;
    uintptr_t staging = (uintptr_t)__maia_camera_frame;
    if (staging != MAIA_PSRAM_WINDOW_VADDR + 0x600000U ||
        staging + OVERLAP_RANGE > MAIA_PSRAM_WINDOW_VADDR + MAIA_PSRAM_WINDOW_BYTES) return 0;
    o->front = (uint32_t)(uintptr_t)front;
    o->address[0] = (uint32_t)(uintptr_t)back;
    o->address[1] = (uint32_t)staging + DSI_FB_GUARD;
    o->sequence = sequence;
#ifdef MAIA_CAMERA_PPA_OVERLAP
    /* Hand the pinned front to DMA2D once. No CPU draws during the lease. */
    uint32_t base = o->front + 320U * 1440U;
    do {
        if (!overlap_chunk(o, base, 640U * 1440U)) return 0;
    } while (o->offset);
#endif
    preview_guards((uint16_t *)staging, sequence + 1U, 1);
    return maia_psram_window_edit_prepare_dma_write(staging, OVERLAP_RANGE);
}

static int overlap_sync(const overlap_t *o, unsigned slot) {
    uint32_t base = o->address[slot] - DSI_FB_GUARD;
    return maia_psram_window_edit_sync_dma_write(base, OVERLAP_RANGE) &&
           preview_guards((uint16_t *)(uintptr_t)base, o->sequence + slot, 0);
}

/* The pinned LCD front is independent of both capture targets. Finish
 * flushing it before drawing another frame, even if no reader is queued. */
static int overlap_pending(const overlap_t *o) {
    return o->phase == PREVIEW_FLUSH || o->pair.busy;
}

#ifdef MAIA_CAMERA_STUDIO_PPA
#include <maia/services/jpeg_encoder.h>
static int record_sync(overlap_t *o, unsigned slot) {
    uint32_t base = o->address[slot] - DSI_FB_GUARD;
    return maia_psram_window_preview_range(base, 0, OVERLAP_RANGE) &&
           preview_guards((uint16_t *)(uintptr_t)base, o->sequence + slot, 0);
}

/* The IRQ can reserve a reader, but only this worker can release it.
 * Snapshot ownership with local IRQs masked, then do cache work unmasked. */
static int record_pending(void *context, const uint16_t **reader) {
    overlap_t *o = context;
    uintptr_t irq = maia_arch_irq_save_local();
    unsigned slot = o->pair.reading;
    int ready = o->running && o->pair.busy;
    unsigned dma = o->pair.dma;
    maia_arch_irq_restore_local(irq);
    if (!ready) return 0;
    if (slot > 1 || slot == dma || !record_sync(o, slot)) return -1;
    o->synced_source = o->address[slot];
    *reader = (const uint16_t *)(uintptr_t)o->synced_source;
    return 1;
}

static int record_release(uint32_t base, int detached) {
    if (!detached) return maia_psram_window_preview_range(base, 0, OVERLAP_RANGE);
    /* Before JPEG starts, the codec flushes the entire packed input and
     * both scan guards. After that only encoder state and the JFIF prefix
     * can be CPU-dirty. PPA reads the input and the writer has a copy.
     * The next incoming handoff still invalidates the full reader. */
    unsigned state = (sizeof(maia_jpeg_encoder_t) + 127U) & ~127U;
    return maia_psram_window_preview_range(base, DSI_FB_GUARD + JPEG_ENCODER_OFFSET, state) &&
           maia_psram_window_preview_range(base, DSI_FB_GUARD + JPEG_INPUT, JPEG_SCAN - JPEG_INPUT);
}
#endif

static int overlap_advance(overlap_t *o) {
#ifdef MAIA_CAMERA_PPA_OVERLAP
    unsigned slot = o->pair.reading;
    if (!o->pair.busy || slot > 1 || slot == o->pair.dma) return 0;
    uint32_t src = o->address[slot], base = src - DSI_FB_GUARD;
#ifdef MAIA_CAMERA_STUDIO_PPA
    if (o->burst->record) {
        /* No new recording request exists for the last CSI completion
         * after Stop. It must never reach the foreground or the AVI. */
        if (!o->running) {
            ++o->pair.dropped;
            o->pair.busy = 0;
            return 1;
        }
        uint32_t begin = (uint32_t)maia_time_us();
        if (o->pair.rendered) o->burst->wait_us += begin - o->released_at;
        if (o->synced_source) {
            if (o->synced_source != src) return 0;
            o->synced_source = 0;
        } else if (!record_sync(o, slot)) return 0;
        o->burst->sync_us += (uint32_t)maia_time_us() - begin;
        int rc = o->burst->record((uint16_t *)(uintptr_t)src, o->front);
        begin = (uint32_t)maia_time_us();
        if (rc < 0 || !record_release(base, !rc && o->burst->after_release)) {
            /* Leave busy set until the channel ends. A failed JPEG or
             * PPA drain must not return either surface to the CPU. */
            o->ppa_error = -1;
            __atomic_store_n(&o->burst->stop_requested, 1U, __ATOMIC_RELEASE);
            return 1;
        }
        o->released_at = (uint32_t)maia_time_us();
        if (!rc) o->burst->release_us += o->released_at - begin;
        if (rc) __atomic_store_n(&o->burst->stop_requested, 1U, __ATOMIC_RELEASE);
    } else
#endif
    {
        if (o->phase == PREVIEW_SYNC) {
            /* CSI and DMA2D share the payload without any intervening CPU
             * access. Only the two guard lines return to the CPU during the
             * lease. Full cache synchronization brackets the entire burst. */
            if (!maia_psram_window_preview_chunk(base, 0, DSI_FB_GUARD) ||
                !maia_psram_window_preview_chunk(base, OVERLAP_RANGE - DSI_FB_GUARD, DSI_FB_GUARD) ||
                !preview_guards((uint16_t *)(uintptr_t)base, o->sequence + slot, 0)) return 0;
            o->phase = PREVIEW_DRAW;
            return 1;
        }
        if (o->phase != PREVIEW_DRAW) return 0;
        o->ppa_error = p4_ppa_preview_half(src, o->front, &o->burst->sleep_us);
        if (o->ppa_error) return 0;
    }
    uintptr_t irq = maia_arch_irq_save_local();
    ++o->pair.rendered;
    if (o->running) ++o->burst->concurrent;
    o->phase = PREVIEW_SYNC;
    o->pair.busy = 0;
    maia_arch_irq_restore_local(irq);
#ifdef MAIA_CAMERA_STUDIO_PPA
    if (o->burst->after_release) {
        /* CSI may reserve the next frame while the foreground writes the
         * detached JPEG. Only the guarded reader may be sampled early. */
        ++o->burst->detached;
        int rc = o->burst->after_release(o->front, record_pending, o);
        o->burst->after_release = NULL;
        /* SD time overlaps this interval. Charge only the remaining wait
         * after the foreground requests another frame. */
        o->released_at = (uint32_t)maia_time_us();
        if (rc < 0) o->ppa_error = -1;
        if (rc) __atomic_store_n(&o->burst->stop_requested, 1U, __ATOMIC_RELEASE);
    }
#endif
    return 1;
#else
    if (o->phase == PREVIEW_FLUSH) {
        if (!overlap_chunk(o, o->front + 320U * 1440U, 640U * 1440U)) return 0;
        if (!o->offset) {
            ++o->pair.rendered;
            if (o->running) ++o->burst->concurrent;
            o->phase = PREVIEW_SYNC;
        }
        return 1;
    }
    unsigned slot = o->pair.reading;
    if (!o->pair.busy || slot == o->pair.dma) return 0;
    const uint16_t *src = (const uint16_t *)(uintptr_t)o->address[slot];
    uint32_t base = o->address[slot] - DSI_FB_GUARD;
    if (o->phase == PREVIEW_SYNC || o->phase == PREVIEW_RELEASE) {
        if (!overlap_chunk(o, base, OVERLAP_RANGE)) return 0;
        if (o->offset) return 1;
    }
    switch (o->phase) {
    case PREVIEW_SYNC:
        if (!preview_guards((uint16_t *)(uintptr_t)base, o->sequence + slot, 0)) return 0;
        o->strip.column = 0;
        o->phase = o->pair.rendered ? PREVIEW_DRAW : PREVIEW_AWB;
        break;
    case PREVIEW_AWB:
        preview_colors(&o->strip, src);
        o->phase = PREVIEW_DRAW;
        break;
    case PREVIEW_DRAW:
        if (preview_strip(&o->strip, src, (uint16_t *)(uintptr_t)o->front)) o->phase = PREVIEW_RELEASE;
        break;
    case PREVIEW_RELEASE: {
#ifdef MAIA_CAMERA_IRQ_TEST
        uintptr_t irq = maia_arch_irq_save_local();
#endif
        /* No further source accesses after the cache handoff. */
        o->phase = PREVIEW_FLUSH;
        o->pair.busy = 0;
#ifdef MAIA_CAMERA_IRQ_TEST
        maia_arch_irq_restore_local(irq);
#endif
        break;
    }
    default: return 0;
    }
#endif
    return 1;
}

/* Charge each chunk to its entry phase. Exclude time waiting between
 * steps, including the sensor shutdown before finishing the last reader. */
static int overlap_step(overlap_t *o) {
    unsigned phase = o->phase;
    if (phase >= PREVIEW_PHASES) return 0;
    uint32_t start = (uint32_t)maia_time_us();
    int ok = overlap_advance(o);
    o->burst->phase_us[phase] += (uint32_t)maia_time_us() - start;
    return ok;
}

#ifndef MAIA_CAMERA_IRQ_TEST
static uint32_t overlap_run(overlap_t *o, camera_burst_t *b, uint64_t start) {
    o->burst = b;
    o->running = 1;
    uint32_t status = 0;
    for (unsigned step = 0; step < 10000; ++step) {
        status = camera_read(CAMERA_DMA_CHANNEL_INTSTATUS0);
        if (status & CAMERA_DMA_OBSERVED) {
            if (!camera_burst_check(b, start, status)) break;
            if (!preview_pair_complete(&o->pair)) { b->fault = 3; break; }
            if (b->done == BURST_LIMIT) break;
            if (!camera_burst_rearm(b, o->address[o->pair.dma])) { b->fault = 2; break; }
        } else if (maia_time_us() - start > 2000000U) break;
        else if (!overlap_pending(o) || b->done >= BURST_LIMIT - 1U) maia_task_delay_ticks(1);
        else if (!overlap_step(o)) { b->fault = 4; break; }
    }
    if (!b->fault && b->done != BURST_LIMIT) b->fault = 6;
    o->running = 0;
    return camera_read(CAMERA_DMA_CHANNEL_INTSTATUS0);
}
#endif
