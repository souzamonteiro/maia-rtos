#include "probe.h"
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    maia_lvgl_report_t report;
    size_t bytes = maia_lvgl_probe_bytes();
    void *storage = aligned_alloc(16, bytes);
    if (!storage || maia_lvgl_probe(storage, bytes, NULL) >= 0 ||
        maia_lvgl_probe(storage, bytes - 1, &report) >= 0 ||
        maia_lvgl_probe((char *)storage + 1, bytes, &report) >= 0) return 1;
    for (unsigned i = 0; i < 4; ++i) {
        int rc = maia_lvgl_probe(storage, bytes, &report);
        printf("cycle=%u rc=%d flush=%u ink=%u press=%u release=%u lost=%u click=%u stale=%u peak=%u\n",
               i, rc, report.flushes, report.ink, report.presses, report.releases, report.lost,
               report.clicks, report.rejected, report.peak);
        if (rc || !report.flushes || !report.ink || report.presses != 2 ||
            report.releases != 1 || report.lost != 1 || report.clicks != 1 || report.rejected != 1 ||
            !report.peak) return 2;
    }
    free(storage);
    return 0;
}
