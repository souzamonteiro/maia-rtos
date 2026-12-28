/* Exercise the actual IRQ session against a synchronous fake core 0.
 * Hardware signal timing is verified separately on Tab5. */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stddef.h>
#define MAIA_CAMERA_STUDIO_PPA 1
#include "preview_burst.h"
#include "dw_dma_irq.h"

enum { CAMERA_DMA_SIGNAL, CAMERA_DMA_CHANNEL_INTSTATUS0, CAMERA_DMA_CHANNEL = 1 };
enum { CAMERA_DMA_EXPECTED_OUTPUT_ITEMS = 230400, CSI_BRIDGE_INT_CLR = 3,
       CSI_BRIDGE_INT_RAW, CSI_BRIDGE_DISCARD = 4 };
static unsigned clears, stuck, shorten;
static int recording(uint16_t *pixels, uint32_t front) {
    (void)pixels;
    (void)front;
    return 0;
}
enum { NORMAL, BUSY, LOST, BAD_FRAME, REARM_FAIL, DETACH_FAIL };
static unsigned scenario, masked, ticks, armed;
static maia_dw_irq_callback_t callback;
static camera_burst_t *interactive;

static uintptr_t maia_arch_irq_save_local(void) {
    unsigned old = masked;
    masked = 1;
    return old;
}
static void maia_arch_irq_restore_local(uintptr_t old) { masked = old; }
static uint64_t maia_time_us(void) { return ticks * 33000U; }
static void maia_task_delay_ticks(unsigned n) {
    assert(!masked && n == 1 && armed && callback);
    ++ticks;
    if (interactive && ticks == 5)
        __atomic_store_n(&interactive->stop_requested, 1U, __ATOMIC_RELEASE);
    if (scenario == LOST) return;
    masked = 1;
    callback(NULL);
    masked = 0;
}
int maia_dw_irq_attach(unsigned ch, maia_dw_irq_callback_t fn, void *arg) {
    assert(masked && ch == CAMERA_DMA_CHANNEL && !callback && !arg);
    if (scenario == BUSY) return 0;
    callback = fn;
    return 1;
}
int maia_dw_irq_detach(unsigned ch) {
    assert(masked && ch == CAMERA_DMA_CHANNEL && !armed && callback);
    if (scenario == DETACH_FAIL) return 0;
    callback = NULL;
    return 1;
}
static void camera_write(unsigned reg, unsigned val) {
    if (reg == CSI_BRIDGE_INT_CLR) {
        assert(masked && !armed && val == CSI_BRIDGE_DISCARD);
        ++clears;
        return;
    }
    assert(masked && reg == CAMERA_DMA_SIGNAL && val == 0);
    armed = 0;
}
static uint32_t camera_read(unsigned reg) {
    if (reg == CSI_BRIDGE_INT_RAW) return stuck ? 36 : 32;
    assert(masked && reg == CAMERA_DMA_CHANNEL_INTSTATUS0);
    return scenario == BAD_FRAME ? CAMERA_DMA_ERRORS : CAMERA_DMA_DONE;
}
static int camera_burst_check(camera_burst_t *b, uint64_t start, uint32_t status) {
    assert(masked && !armed && start == 0);
    b->status = status;
    unsigned partial = ticks && ticks <= shorten;
    b->raw = partial ? 230264 : 230399;
    b->bridge = partial ? 36 : 32;
    return burst_accept(b, ticks * 33000U + 1U, 230400, 0, 0, 0);
}
static int camera_burst_rearm(camera_burst_t *b, uint32_t destination) {
    assert(masked && !armed && destination == 128 && b->done == b->rearmed + 1);
    if (scenario == REARM_FAIL) return 0;
    ++b->rearmed;
    armed = 1;
    return 1;
}
#include "preview_irq_p4.h"

int main(void) {
    /* The first frame is polled. A deadline on that frame must never arm
     * the channel. Longer sessions cross the old 30-frame boundary. */
    const unsigned durations[] = {1, 990001, 5000000, 30000000};
    for (unsigned i = 0; i < sizeof durations / sizeof *durations; ++i) {
        camera_burst_t b = {.duration_us = durations[i]};
        preview_irq_t session = {.burst = &b, .destination = 128};
        ticks = 0;
        preview_irq_run(&session, CAMERA_DMA_DONE);
        assert(!masked && !active_preview && !armed && !callback && !b.fault);
        assert(b.elapsed_us >= durations[i] && b.elapsed_us - durations[i] < 33000U);
        assert(b.done == ticks + 1 && b.rearmed == ticks && b.dispatched == ticks);
        b.rearmed = b.done; /* Even a stray rearm cannot extend the session. */
        assert(!burst_accept(&b, b.elapsed_us + 1, 230400, 0, 0, 0));
    }
    /* Stop before the first interrupt and during a longer preview. The
     * channel always finishes the transaction that was already armed. */
    for (unsigned early = 0; early < 2; ++early) {
        camera_burst_t b = {.duration_us = 60000000, .stop_requested = early};
        preview_irq_t session = {.burst = &b, .destination = 128};
        ticks = 0;
        interactive = &b;
        preview_irq_run(&session, CAMERA_DMA_DONE);
        interactive = NULL;
        assert(!b.fault && !masked && !active_preview && !armed && !callback);
        assert(ticks == (early ? 1U : 6U) && b.done == ticks + 1);
        assert(b.rearmed == ticks && b.dispatched == ticks);
    }
    /* Stop on the first IRQ. A short frame requires one clean replacement.
     * Consecutive short frames, uncleared discard and preview stay fatal. */
    for (unsigned i = 0; i < 4; ++i) {
        camera_burst_t b = {.duration_us = 30000, .record = i == 3 ? NULL : recording};
        preview_irq_t s = {.burst = &b, .destination = 128};
        ticks = clears = 0;
        stuck = i == 2;
        shorten = i == 1 ? 2 : 1;
        preview_irq_run(&s, CAMERA_DMA_DONE);
        assert(b.fault == (i != 0) && clears == (i != 3));
        assert(b.incomplete == (i < 2) && !armed && !callback);
        if (!i) assert(b.done == 3 && b.rearmed == 2 && b.elapsed_us == 66001);
    }
    shorten = stuck = 0;
    for (unsigned i = 0; i < 9; ++i) {
        camera_burst_t b = {.record=recording, .status=10, .raw=230264, .bridge=36,
                            .done=1, .rearmed=1, .elapsed_us=100};
        if (i == 0) b.depth = 1;
        if (i == 1) b.bridge |= 8;
        if (i == 2) b.status |= CAMERA_DMA_ERRORS;
        if (i == 3) b.raw = 230399;
        if (i == 4) b.bridge = 32;
        assert(!burst_accept(&b, i == 5 ? 100 : 200, 230400, i == 6, i == 7, i == 8));
        assert(!preview_skip_incomplete(&b) && b.fault == 1 && !b.incomplete);
    }
    scenario = LOST;
    camera_burst_t stalled = {.duration_us = 30000000, .stop_requested = 1};
    preview_irq_t lost = {.burst = &stalled, .destination = 128};
    ticks = 0;
    preview_irq_run(&lost, CAMERA_DMA_DONE);
    assert(stalled.fault == 6 && ticks == 61 && !armed && !callback && !active_preview);

    const unsigned expected[] = {0, 5, 6, 1, 2, 7};
    for (scenario = NORMAL; scenario <= DETACH_FAIL; ++scenario) {
        camera_burst_t b = {0};
        preview_irq_t session = {.burst = &b, .destination = 128};
        ticks = 0;
        preview_irq_run(&session, CAMERA_DMA_DONE);
        assert(!masked && !active_preview && !armed && b.fault == expected[scenario]);
        if (scenario == NORMAL) assert(b.done == 30 && b.rearmed == 29 && b.dispatched == 29);
        if (scenario == BAD_FRAME) assert(b.done == 1 && b.dispatched == 1);
        if (scenario == LOST) assert(ticks == 61 && !b.dispatched);
        if (scenario == DETACH_FAIL) {
            masked = 1;
            callback(NULL);
            assert(!armed && b.dispatched == 29);
        } else assert(!callback);
    }
}
