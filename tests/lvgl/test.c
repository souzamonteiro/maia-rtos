#include "probe.h"
#include <stdio.h>
#include <stdlib.h>

static int step, frames, fail_draw, fail_poll;
static uint16_t canvas[PROBE_HEIGHT][PROBE_WIDTH];

static int draw(int x, int y, int w, int h, const uint16_t *pixels, int last)
{
    if (fail_draw || x < 0 || y < 0 || w <= 0 || h <= 0 ||
        x + w > PROBE_WIDTH || y + h > PROBE_HEIGHT || w*h > 1024) return -1;
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) canvas[y+j][x+i] = pixels[j*w+i];
    frames += last;
    return 0;
}

static int poll_sample(void *context, int *x, int *y, int *down)
{
    (void)context;
    static const int samples[][3] = {
        {256,128,1}, {256,128,1}, {256,128,0},
        {256,128,1}, {-10,128,1}, {-10,128,0},
        {472,36,1}, {400,40,1}, {400,40,0},
        {256,128,1}, {256,128,0}, {472,36,1}, {472,36,0}
    };
    static uint16_t initial;
    if (fail_poll || step >= (int)(sizeof samples / sizeof samples[0])) return -1;
    if (step == 0) {
        initial = canvas[100][140];
        if (!frames || initial == canvas[0][0] || initial == canvas[30][450]) return -1;
    }
    if (step == 3 && initial == canvas[100][140]) return -1;
    if (step == 11 && initial != canvas[100][140]) return -1;
    const int *p = samples[step++];
    *x = p[0];
    *y = p[1];
    *down = p[2];
    return 0;
}

/* Hold each press past the long-press threshold. Repeated snapshots must
 * still count only one click, including across the transition from 9 to 10. */
static int held_samples(void *context, int *x, int *y, int *down)
{
    int *sample = context;
    int cycle = *sample / 64;
    int phase = *sample % 64;
    if (cycle > 14) return -1;
    *x = cycle == 14 ? 472 : 256;
    *y = cycle == 14 ? 36 : 128;
    *down = phase < 60;
    ++*sample;
    return 0;
}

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
    const maia_probe_io_t io = {draw, poll_sample, NULL};
    fail_draw = 1;
    if (maia_probe_window(storage, bytes, &io) >= 0 || step) return 3;
    fail_draw = 0;
    fail_poll = 1;
    if (maia_probe_window(storage, bytes, &io) >= 0) return 4;
    fail_poll = 0;
    for (int i = 0; i < 2; ++i) {
        frames = step = 0;
        int clicks = maia_probe_window(storage, bytes, &io);
        printf("window clicks=%d samples=%d frames=%d\n", clicks, step, frames);
        if (clicks != 2 || step != 13 || frames < 3) return 5;
    }
    int sample = 0;
    const maia_probe_io_t held = {draw, held_samples, &sample};
    if (maia_probe_window(storage, bytes, &held) != 14) return 6;
    free(storage);
    return 0;
}
