#pragma once
#include <stdint.h>
#include <stddef.h>

typedef struct {
    uint32_t flushes, ink, presses, releases, lost, clicks, rejected, peak;
} maia_lvgl_report_t;

/* Pure size query. The caller supplies 16-byte aligned temporary storage. */
size_t maia_lvgl_probe_bytes(void);
/* Private LVGL allocator hook. Only valid during the synchronous probe. */
void *maia_lvgl_probe_pool(void);

/* Exclusive task context only, before any other LVGL owner starts.
 * Returns zero after a complete render/input/close cycle, negative on failure.
 * Does not access the board display or input drivers. */
int maia_lvgl_probe(void *storage, size_t bytes, maia_lvgl_report_t *report);

enum { PROBE_WIDTH = 512, PROBE_HEIGHT = 256 };
/* Synchronous window-local I/O. A negative callback result aborts the
 * session. A zero poll result provides one sample in logical pixels. */
typedef struct {
    int (*draw)(int x, int y, int w, int h, const uint16_t *pixels, int last);
    int (*poll)(void *context, int *x, int *y, int *down);
    void *context;
} maia_probe_io_t;

/* Same ownership and alignment as maia_lvgl_probe. Returns click count
 * after X, negative on invalid parameters or I/O failure. */
int maia_probe_window(void *storage, size_t bytes, const maia_probe_io_t *io);
