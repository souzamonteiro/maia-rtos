#include "probe.h"
#include <lvgl.h>
#include <src/core/lv_global.h>

#if LV_USE_OS != LV_OS_NONE || LV_USE_SDL || LV_COLOR_DEPTH != 16
#error "The native probe requires single-owner RGB565 rendering without SDL"
#endif

/* Reuse a small strip. LVGL never owns the desktop framebuffer. */
typedef struct {
    _Alignas(16) unsigned char pool[LV_MEM_SIZE];
    _Alignas(16) uint16_t pixels[128 * 8];
    lv_global_t globals;
} workspace_t;

static workspace_t *active;

size_t maia_lvgl_probe_bytes(void)
{
    return sizeof(workspace_t);
}

void *maia_lvgl_probe_pool(void)
{
    return active->pool;
}

lv_global_t *lv_global_default(void)
{
    return active ? &active->globals : NULL;
}

typedef struct {
    maia_lvgl_report_t *report;
    lv_indev_data_t sample;
    lv_obj_t *button;
    unsigned generation;
} session_t;

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *data)
{
    maia_lvgl_report_t *r = lv_display_get_user_data(display);
    const uint16_t *p = (const uint16_t *)data;
    int count = lv_area_get_width(area) * lv_area_get_height(area);
    ++r->flushes;
    for (int i = 0; i < count; ++i) {
        if (p[i] == 0xffffU) ++r->ink;
    }
    lv_display_flush_ready(display);
}

static void read_sample(lv_indev_t *device, lv_indev_data_t *sample)
{
    session_t *s = lv_indev_get_user_data(device);
    *sample = s->sample;
}

static void deliver(session_t *s, unsigned generation)
{
    if (!s->button || generation != s->generation) {
        ++s->report->rejected;
        return;
    }
    ++s->report->clicks;
    lv_label_set_text_static(lv_obj_get_child(s->button, 0), "Clicked");
}

static void on_event(lv_event_t *event)
{
    session_t *s = lv_event_get_user_data(event);
    switch (lv_event_get_code(event)) {
    case LV_EVENT_PRESSED: ++s->report->presses; break;
    case LV_EVENT_RELEASED: ++s->report->releases; break;
    case LV_EVENT_PRESS_LOST: ++s->report->lost; break;
    case LV_EVENT_CLICKED: deliver(s, s->generation); break;
    case LV_EVENT_DELETE: s->button = NULL; ++s->generation; break;
    default: break;
    }
}

static void feed(lv_indev_t *device, session_t *s, int x, bool down)
{
    s->sample.point.x = x;
    s->sample.point.y = 24;
    s->sample.state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    lv_tick_inc(20);
    lv_indev_read(device);
}

int maia_lvgl_probe(void *storage, size_t bytes, maia_lvgl_report_t *r)
{
    if (active || !r || !storage || bytes < sizeof(workspace_t) ||
        ((uintptr_t)storage & 15U)) return -1;
    active = storage;
    active->globals = (lv_global_t){0};
    *r = (maia_lvgl_report_t){0};
    session_t s = {.report = r, .generation = 1};
    int rc = -2;
    lv_init();
    lv_display_t *display = lv_display_create(128, 48);
    if (!display) goto done;
    lv_display_set_user_data(display, r);
    lv_display_set_buffers(display, active->pixels, NULL, sizeof active->pixels, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush);
    lv_obj_t *screen = lv_screen_active();
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    s.button = lv_button_create(screen);
    lv_obj_remove_flag(s.button, LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_set_pos(s.button, 8, 8);
    lv_obj_set_size(s.button, 88, 32);
    lv_obj_set_style_bg_color(s.button, lv_color_hex(0x005080), 0);
    lv_obj_set_style_bg_opa(s.button, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(s.button, on_event, LV_EVENT_ALL, &s);
    lv_obj_t *label = lv_label_create(s.button);
    lv_label_set_text_static(label, "Press");
    lv_obj_set_style_text_color(label, lv_color_white(), 0);
    lv_obj_center(label);
    lv_indev_t *device = lv_indev_create();
    lv_indev_set_type(device, LV_INDEV_TYPE_POINTER);
    lv_indev_set_mode(device, LV_INDEV_MODE_EVENT);
    lv_indev_set_user_data(device, &s);
    lv_indev_set_read_cb(device, read_sample);
    lv_refr_now(display);
    if (!r->ink) goto done;

    rc = -3;
    feed(device, &s, 32, true);
    if (r->presses != 1 || r->clicks) goto done;
    feed(device, &s, 32, false);
    if (r->releases != 1 || r->clicks != 1) goto done;
    lv_refr_now(display);
    feed(device, &s, 32, true);
    feed(device, &s, 120, true);
    feed(device, &s, 120, false);
    if (r->presses != 2 || r->releases != 1 || r->lost != 1 || r->clicks != 1) goto done;

    rc = -4;
    unsigned pending = s.generation;
    lv_obj_clean(screen);
    if (s.button) goto done;
    /* A queued callback must also fail after the slot has been reused. */
    s.button = lv_button_create(screen);
    lv_obj_set_pos(s.button, 104, 8);
    lv_obj_set_size(s.button, 16, 16);
    lv_label_create(s.button);
    lv_obj_add_event_cb(s.button, on_event, LV_EVENT_ALL, &s);
    deliver(&s, pending);
    feed(device, &s, 32, true);
    feed(device, &s, 32, false);
    lv_refr_now(display);
    if (r->presses == 2 && r->clicks == 1 && r->rejected == 1) rc = 0;
done:
    {
        lv_mem_monitor_t stats;
        lv_mem_monitor(&stats);
        r->peak = stats.max_used;
    }
    lv_deinit();
    active = NULL;
    return rc;
}

typedef struct {
    const maia_probe_io_t *io;
    lv_indev_data_t pointer;
    lv_obj_t *label;
    char text[16];
    int clicks;
    bool failed, closed;
} window_t;

static void window_flush(lv_display_t *display, const lv_area_t *area, uint8_t *data)
{
    window_t *w = lv_display_get_user_data(display);
    if (!w->failed && w->io->draw(area->x1, area->y1, lv_area_get_width(area),
                                  lv_area_get_height(area), (const uint16_t *)data,
                                  lv_display_flush_is_last(display)) < 0)
        w->failed = true;
    lv_display_flush_ready(display);
}

static void window_read(lv_indev_t *device, lv_indev_data_t *sample)
{
    window_t *w = lv_indev_get_user_data(device);
    *sample = w->pointer;
}

static void window_click(lv_event_t *event)
{
    window_t *w = lv_event_get_user_data(event);
    ++w->clicks;
    lv_snprintf(w->text, sizeof w->text, "Taps: %d", w->clicks);
    lv_label_set_text_static(w->label, w->text);
    lv_obj_set_style_bg_color(lv_event_get_target(event),
                              lv_color_hex(w->clicks % 2 ? 0x087765 : 0x165dc1), 0);
}

static void window_close(lv_event_t *event)
{
    window_t *w = lv_event_get_user_data(event);
    w->closed = true; /* Destroy only after the input callback returns. */
}

static lv_obj_t *caption(lv_obj_t *parent, const char *text)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text_static(label, text);
    lv_obj_set_style_text_color(label, lv_color_white(), 0);
    lv_obj_center(label);
    return label;
}

static lv_obj_t *control(window_t *w, int x, int y, int width, int height,
                         unsigned color, const char *text, lv_event_cb_t callback)
{
    lv_obj_t *button = lv_button_create(lv_screen_active());
    lv_obj_remove_flag(button, LV_OBJ_FLAG_PRESS_LOCK | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(button, x, y);
    lv_obj_set_size(button, width, height);
    lv_obj_set_style_bg_color(button, lv_color_hex(color), 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x334661), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, w);
    return caption(button, text);
}

int maia_probe_window(void *storage, size_t bytes, const maia_probe_io_t *io)
{
    if (active || !storage || bytes < sizeof(workspace_t) || ((uintptr_t)storage & 15U)
        || !io || !io->draw || !io->poll) return -1;
    active = storage;
    active->globals = (lv_global_t){0};
    window_t w = {.io = io};
    int rc = -2;
    lv_init();
    lv_display_t *display = lv_display_create(PROBE_WIDTH, PROBE_HEIGHT);
    if (!display) goto done;
    lv_display_set_user_data(display, &w);
    lv_display_set_buffers(display, active->pixels, NULL, sizeof active->pixels, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, window_flush);
    lv_obj_t *screen = lv_screen_active();
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x11223a), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_align(caption(screen, "MaiaRTOS   /   LVGL touch test"), LV_ALIGN_TOP_LEFT, 24, 26);
    control(&w, 440, 8, 64, 56, 0xb43348, "X", window_close);
    w.label = control(&w, 128, 88, 256, 84, 0x165dc1, "Tap here", window_click);
    lv_obj_align(caption(screen, "Drag outside to cancel a tap"), LV_ALIGN_BOTTOM_MID, 0, -30);

    lv_indev_t *device = lv_indev_create();
    lv_indev_set_type(device, LV_INDEV_TYPE_POINTER);
    lv_indev_set_mode(device, LV_INDEV_MODE_EVENT);
    lv_indev_set_user_data(device, &w);
    lv_indev_set_read_cb(device, window_read);
    lv_refr_now(display);
    while (!w.closed && !w.failed) {
        int x, y, down;
        if (io->poll(io->context, &x, &y, &down) < 0) goto done;
        lv_tick_inc(10);
        w.pointer.point.x = x;
        w.pointer.point.y = y;
        w.pointer.state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
        lv_indev_read(device);
        if (!w.closed) lv_refr_now(display);
    }
    if (w.closed && !w.failed) rc = w.clicks;
done:
    lv_deinit();
    active = NULL;
    return rc;
}
