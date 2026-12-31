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
