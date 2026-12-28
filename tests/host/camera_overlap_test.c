/* Exercise the worker's actual handoff and timing with synthetic addresses.
 * camera_media_test checks the pixel transform separately. */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include "preview_burst.h"
#include "ppa_rgb565.h"
#include "preview_overlap.h"
#include "lcd_frame_layout.h"

#define CAMERA_FRAME_BYTES DSI_FB_BYTES
#define __maia_camera_frame (MAIA_PSRAM_WINDOW_VADDR + 0x600000U)
static unsigned fail, draws;
#ifdef MAIA_CAMERA_PPA_OVERLAP
static unsigned guard_calls, fail_guard, recording, state_sync, prefix_sync;
#endif
static uint32_t clock_us = UINT32_MAX;
static uint32_t maia_time_us(void) { return clock_us++; }
static uintptr_t maia_arch_irq_save_local(void) { return 1; }
static void maia_arch_irq_restore_local(uintptr_t prev) { assert(prev == 1); }
static uint16_t *maia_lcd_output_pinned_front(uint16_t *back) {
    assert((uintptr_t)back == DSI_FB_BACK_SOURCE);
    return (uint16_t *)(uintptr_t)DSI_FB_SOURCE;
}
static int preview_guards(uint16_t *base, unsigned sequence, int write) {
    assert((uintptr_t)base == (sequence == 1 ? DSI_FB_BACK_SOURCE - DSI_FB_GUARD
                                            : __maia_camera_frame));
    assert(!write || sequence == 2);
    return 1;
}
#include "psram_dma_owner.h"
int maia_psram_window_edit_prepare_dma_write(uint32_t base, uint32_t bytes) {
    return (base == __maia_camera_frame || base == DSI_FB_BACK_SOURCE - DSI_FB_GUARD) && bytes == CAMERA_FRAME_BYTES + 2 * DSI_FB_GUARD;
}
#define maia_psram_window_edit_sync_dma_write maia_psram_window_edit_prepare_dma_write
int maia_psram_window_preview_chunk(uint32_t base, uint32_t offset, uint32_t bytes) {
    assert(bytes && !((base | offset | bytes) & 127U));
    assert(((base + offset) & 65535U) + bytes <= 65536U);
#ifdef MAIA_CAMERA_PPA_OVERLAP
    if (recording && offset == JPEG_ENCODER_OFFSET + DSI_FB_GUARD) ++state_sync;
    if (recording && offset == JPEG_INPUT + DSI_FB_GUARD && bytes == JPEG_SCAN - JPEG_INPUT) ++prefix_sync;
    if (!recording && base != DSI_FB_SOURCE + 320U * 1440U) {
        assert(bytes == DSI_FB_GUARD);
        assert(offset == (guard_calls % 2 ? CAMERA_FRAME_BYTES + DSI_FB_GUARD : 0));
        if (++guard_calls == fail_guard) return 0;
    }
#endif
    return !fail;
}
#ifdef MAIA_CAMERA_PPA_OVERLAP
static int dma_error;
int p4_ppa_preview_half(uint32_t src, uint32_t front, unsigned *sleep_us) {
    assert(front == DSI_FB_SOURCE);
    assert(src == (draws ? __maia_camera_frame + DSI_FB_GUARD : DSI_FB_BACK_SOURCE));
    ++draws;
    *sleep_us += 1000;
    return dma_error;
}
#else
static unsigned awb;
#define preview_colors(s, src) (++awb)
#define preview_strip(s, src, lcd) fake_draw(src)
static int fake_draw(const uint16_t *src) {
    assert((uintptr_t)src == (draws < PREVIEW_STRIPS ? DSI_FB_BACK_SOURCE
                                                    : __maia_camera_frame + DSI_FB_GUARD));
    return ++draws % PREVIEW_STRIPS == 0;
}
#endif
#include "preview_overlap_p4.h"

#ifdef MAIA_CAMERA_STUDIO_PPA
static overlap_t *held;
static int refuse_release(uint16_t *pixels, uint32_t front) {
    assert(pixels && front);
    fail = 1;
    return 0;
}
static int acknowledge(uint32_t front, camera_pending_fn pending, void *ctx) {
    const uint16_t *reader = NULL;
    assert(ctx == held && !pending(ctx, &reader) && !reader);
    assert(front == held->front);
    assert(!held->pair.busy && held->pair.rendered == 1);
    unsigned completed = held->pair.dma;
    assert(preview_pair_complete(&held->pair));
    assert(pending(ctx, &reader) == 1 && (uintptr_t)reader == held->address[completed]);
    assert(preview_pair_complete(&held->pair));
    assert(held->pair.busy && held->pair.reading == completed && held->pair.dma != completed);
    return 1;
}
static int consume(uint16_t *pixels, uint32_t front) {
    unsigned slot = held->pair.reading;
    assert(front == held->front && (uintptr_t)pixels == held->address[slot]);
    /* Simulate three more IRQ completions during a slow SD write. */
    for (unsigned i = 0; i < 3; ++i) {
        assert(preview_pair_complete(&held->pair));
        assert(held->pair.busy && held->pair.dma != slot && held->pair.reading == slot);
    }
    return dma_error;
}
#endif
int main(void) {
    camera_burst_t b = {0};
    overlap_t o = {.burst = &b, .running = 1};
    assert(overlap_begin(&o, (uint16_t *)(uintptr_t)DSI_FB_BACK_SOURCE, 1));
    assert(preview_pair_complete(&o.pair));
#ifdef MAIA_CAMERA_PPA_OVERLAP
    camera_burst_t session = {.record = consume};
    overlap_t rec = o;
    recording = 1;
    camera_burst_t detached = {.record = consume, .after_release = acknowledge};
    overlap_t early = o;
    held = &early;
    early.burst = &detached;
    assert(overlap_step(&early) && detached.stop_requested && detached.detached == 1);
    assert(state_sync == 1 && prefix_sync == 1);
    assert(!detached.after_release && early.pair.busy && early.pair.dropped == 4);
    early.running = 0;
    assert(overlap_step(&early) && !early.pair.busy && early.pair.dropped == 5);
    assert(early.pair.rendered == 1 && detached.detached == 1);
    /* On GRAB the worker consumes exactly the reserved slot. An IRQ
     * between the early sync and GRAB cannot change the source. */
    camera_burst_t resumed = {.record = consume};
    overlap_t ready = o;
    ready.burst = &resumed;
    held = &ready;
    const uint16_t *prepared = NULL;
    assert(record_pending(&ready, &prepared) == 1);
    assert((uintptr_t)prepared == ready.address[ready.pair.reading]);
    assert(preview_pair_complete(&ready.pair) && ready.pair.dropped == 1);
    assert(overlap_step(&ready) && !ready.synced_source && !ready.pair.busy);
    assert(ready.pair.rendered == 1 && ready.pair.dropped == 4);
    /* Invalid ownership and failed cache handoffs cannot publish a reader. */
    overlap_t bad = o;
    const uint16_t *reader = NULL;
    bad.pair.dma = bad.pair.reading;
    assert(record_pending(&bad, &reader) < 0 && !reader);
    bad = o;
    fail = 1;
    assert(record_pending(&bad, &reader) < 0 && !reader && !bad.synced_source);
    fail = 0;
    bad.synced_source = bad.address[bad.pair.dma];
    bad.burst = &session;
    assert(!overlap_step(&bad) && bad.pair.busy);
    /* A failed outgoing cache pass must not report an early completion. */
    camera_burst_t rejected = {.record = refuse_release, .after_release = acknowledge};
    overlap_t blocked = o;
    held = &blocked;
    blocked.burst = &rejected;
    assert(overlap_step(&blocked) && blocked.ppa_error && blocked.pair.busy);
    assert(rejected.stop_requested && !rejected.detached && !blocked.pair.rendered);
    fail = 0;
    held = &rec;
    rec.burst = &session;
    assert(overlap_step(&rec) && !rec.pair.busy && rec.pair.dropped == 3);
    assert(!session.wait_us && session.sync_us == 1 && session.release_us == 1);
    /* Cross the low clock word between reader release and next frame. */
    rec.released_at = UINT32_MAX - 7;
    clock_us = 3;
    assert(preview_pair_complete(&rec.pair));
    dma_error = 1;
    assert(overlap_step(&rec) && session.stop_requested && !rec.ppa_error);
    assert(preview_pair_complete(&rec.pair));
    assert(session.wait_us == 12 && session.sync_us == 2 && session.release_us == 1);
    rec.running = 0;
    assert(overlap_step(&rec) && !rec.pair.busy && rec.pair.dropped == 7);
    assert(session.wait_us == 12 && session.sync_us == 2 && session.release_us == 1);
    rec.running = 1;
    session.stop_requested = 0;
    dma_error = -1;
    assert(preview_pair_complete(&rec.pair));
    assert(overlap_step(&rec) && rec.ppa_error && rec.pair.busy && session.stop_requested);
    assert(session.release_us == 1);
    dma_error = recording = 0;
    assert(overlap_sync(&o, 1));
    for (fail_guard = 1; fail_guard <= 2; ++fail_guard) {
        overlap_t failed = o;
        guard_calls = 0;
        assert(!overlap_step(&failed) && failed.pair.busy && !draws);
        assert(guard_calls == fail_guard);
    }
    guard_calls = fail_guard = 0;
    for (unsigned i = 0; i < 32 && o.phase == PREVIEW_SYNC; ++i) assert(overlap_step(&o));
    assert(o.phase == PREVIEW_DRAW && o.pair.busy && !draws && guard_calls == 2);
    assert(preview_pair_complete(&o.pair) && o.pair.dropped == 1);
    assert(overlap_step(&o) && !overlap_pending(&o) && o.pair.rendered == 1);
    assert(b.concurrent == 1 && b.sleep_us == 1000);
    assert(preview_pair_complete(&o.pair) && o.pair.reading == 1);
    for (unsigned i = 0; i < 32 && o.phase == PREVIEW_SYNC; ++i) assert(overlap_step(&o));
    dma_error = P4_PPA_UNDRAINED;
    assert(!overlap_step(&o) && o.ppa_error == P4_PPA_UNDRAINED);
    assert(o.pair.busy && o.pair.rendered == 1 && draws == 2);
    assert(preview_pair_complete(&o.pair) && o.pair.dropped == 2 && !o.pair.dma);
    fail = 1;
    assert(!overlap_begin(&o, (uint16_t *)(uintptr_t)DSI_FB_BACK_SOURCE, 1));
#else
    for (unsigned i = 0; i < 100 && o.phase != PREVIEW_RELEASE; ++i)
        assert(overlap_step(&o));
    assert(o.phase == PREVIEW_RELEASE && o.pair.busy);
    overlap_t failed = o;
    fail = 1;
    assert(!overlap_step(&failed) && failed.pair.busy && !failed.pair.rendered);
    fail = 0;
    for (unsigned i = 0; i < 30 && o.pair.busy; ++i) assert(overlap_step(&o));
    assert(!o.pair.busy && overlap_pending(&o) && !o.pair.rendered);
    assert(overlap_step(&o) && o.offset && o.phase == PREVIEW_FLUSH);
    assert(preview_pair_complete(&o.pair) && o.pair.reading == 1);
    assert(preview_pair_complete(&o.pair) && o.pair.dropped == 1);
    fail = 1;
    failed = o;
    assert(!overlap_step(&failed) && !failed.pair.rendered && failed.pair.busy);
    fail = 0;
    assert(overlap_sync(&o, 1));
    o.running = 0;
    for (unsigned i = 0; i < 93 + PREVIEW_STRIPS && overlap_pending(&o); ++i)
        assert(overlap_step(&o));
    assert(!overlap_pending(&o) && o.pair.rendered == 2 && awb == 1);
    assert(b.phase_us[PREVIEW_AWB] == 1 && b.phase_us[PREVIEW_DRAW] == 2 * PREVIEW_STRIPS);
    assert(b.phase_us[PREVIEW_SYNC] && b.phase_us[PREVIEW_RELEASE] && b.phase_us[PREVIEW_FLUSH]);
#endif
    return 0;
}
