/* Included only by raw8_capture.c in the native Tab5 overlap diagnostic.
 * Only the worker touches pixels and performs cache operations. */
#include "preview_overlap.h"

typedef struct {
    preview_pair_t pair;
    preview_strip_t strip;
    uint32_t address[2], front, sequence;
    unsigned phase, offset, running;
    camera_burst_t *burst;
} overlap_t;

#define OVERLAP_RANGE (CAMERA_FRAME_BYTES + 2U * DSI_FB_GUARD)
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
    preview_guards((uint16_t *)staging, sequence + 1U, 1);
    return maia_psram_window_edit_prepare_dma_write(staging, OVERLAP_RANGE);
}

static int overlap_sync(const overlap_t *o, unsigned slot) {
    uint32_t base = o->address[slot] - DSI_FB_GUARD;
    return maia_psram_window_edit_sync_dma_write(base, OVERLAP_RANGE) &&
           preview_guards((uint16_t *)(uintptr_t)base, o->sequence + slot, 0);
}

/* One step between completion polls. Keep the CPU reader reserved until
 * its final flush and return to DMA ownership have both succeeded. */
static int overlap_step(overlap_t *o) {
    unsigned slot = o->pair.reading;
    if (!o->pair.busy || slot == o->pair.dma) return 0;
    const uint16_t *src = (const uint16_t *)(uintptr_t)o->address[slot];
    uint32_t base = o->address[slot] - DSI_FB_GUARD;
    if (o->phase == 0 || o->phase == 3 || o->phase == 4) {
        uint32_t size = OVERLAP_RANGE;
        if (o->phase == 3) {
            base = o->front + 320U * 1440U;
            size = 640U * 1440U;
        }
        uint32_t n = size - o->offset;
        if (n > 65536U) n = 65536U;
        if (!maia_psram_window_preview_chunk(base, o->offset, n)) return 0;
        o->offset += n;
        if (o->offset < size) return 1;
        o->offset = 0;
    }
    switch (o->phase) {
    case 0:
        if (!preview_guards((uint16_t *)(uintptr_t)base, o->sequence + slot, 0)) return 0;
        o->strip.row = 0;
        o->phase = o->pair.rendered ? 2 : 1;
        break;
    case 1:
        preview_colors(&o->strip, src);
        o->phase = 2;
        break;
    case 2:
        if (preview_strip(&o->strip, src, (uint16_t *)(uintptr_t)o->front)) o->phase = 3;
        break;
    case 3:
        o->phase = 4;
        break;
    case 4: {
#ifdef MAIA_CAMERA_IRQ_TEST
        uintptr_t irq = maia_arch_irq_save_local();
#endif
        ++o->pair.rendered;
        if (o->running) ++o->burst->concurrent;
        o->phase = 0;
        o->pair.busy = 0;
#ifdef MAIA_CAMERA_IRQ_TEST
        maia_arch_irq_restore_local(irq);
#endif
        break;
    }
    default: return 0;
    }
    return 1;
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
        else if (!o->pair.busy || b->done >= BURST_LIMIT - 1U) maia_task_delay_ticks(1);
        else if (!overlap_step(o)) { b->fault = 4; break; }
    }
    if (!b->fault && b->done != BURST_LIMIT) b->fault = 6;
    o->running = 0;
    return camera_read(CAMERA_DMA_CHANNEL_INTSTATUS0);
}
#endif
