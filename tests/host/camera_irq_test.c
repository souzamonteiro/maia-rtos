/* Exercise the actual IRQ session against a synchronous fake core 0.
 * Hardware signal timing is verified separately on Tab5. */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stddef.h>
#include "preview_burst.h"
#include "dw_dma_irq.h"

enum { CAMERA_DMA_SIGNAL, CAMERA_DMA_CHANNEL_INTSTATUS0, CAMERA_DMA_CHANNEL = 1 };
enum { NORMAL, BUSY, LOST, BAD_FRAME, REARM_FAIL, DETACH_FAIL };
static unsigned scenario, masked, ticks, armed;
static maia_dw_irq_callback_t callback;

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
    assert(masked && reg == CAMERA_DMA_SIGNAL && val == 0);
    armed = 0;
}
static uint32_t camera_read(unsigned reg) {
    assert(masked && reg == CAMERA_DMA_CHANNEL_INTSTATUS0);
    return scenario == BAD_FRAME ? CAMERA_DMA_ERRORS : CAMERA_DMA_DONE;
}
static int camera_burst_check(camera_burst_t *b, uint64_t start, uint32_t status) {
    assert(masked && !armed && start == 0);
    b->status = status;
    b->raw = 230399;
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
