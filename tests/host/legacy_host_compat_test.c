#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

#include <maia/exec/legacy_host_compat.h>

typedef void (*draw_rect_fn)(int32_t, int32_t, int32_t, int32_t, int32_t);
typedef void (*draw_line_fn)(int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);
typedef void (*draw_text_fn)(int32_t, int32_t, const char *, int32_t, int32_t);
typedef void (*draw_window_fn)(int32_t, int32_t, int32_t, int32_t,
                               const char *, int32_t);
typedef void (*draw_button_fn)(int32_t, int32_t, int32_t, int32_t,
                               const char *, int32_t, int32_t, int32_t);
typedef void (*bind_button_fn)(int32_t, int32_t, uintptr_t);
typedef void (*bind_callback_fn)(uintptr_t);
typedef int32_t (*app_run_fn)(void);
typedef void (*app_quit_fn)(int32_t);
typedef float (*powf_fn)(float, float);

static unsigned fill_calls;
static unsigned pixel_calls;
static unsigned sync_calls;
static unsigned acquire_calls;
static unsigned sleep_calls;
static unsigned button_calls;
static unsigned key_calls;
static unsigned touch_error_writes;
static unsigned graphics_error_writes;
static int fail_next_fill;
static uint64_t now_us;
static int32_t touch_index;
static unsigned pointer_test, pointer_count;
static unsigned ticks, expected_ms, serial_test;
static uint64_t prior_tick;

static void tick_callback(void) {
    assert(now_us - prior_tick == expected_ms * 1000U);
    prior_tick = now_us;
    if (++ticks == 3)
        ((app_quit_fn)maia_legacy_host_resolve_symbol("host_app_quit"))(21);
}

static int32_t fake_put_pixel(int32_t x, int32_t y, uint16_t color) {
    assert(x >= 0 && x < 1280 && y >= 0 && y < 720);
    (void)color;
    ++pixel_calls;
    return 0;
}

static int32_t fake_fill_rect(int32_t x, int32_t y, int32_t width,
                              int32_t height, uint16_t color) {
    assert(x >= 0 && x < 1280 && y >= 0 && y < 720);
    assert(width > 0 && height > 0);
    (void)color;
    if (fail_next_fill) {
        fail_next_fill = 0;
        return -1;
    }
    ++fill_calls;
    return 0;
}

static void fake_sync(void) {
    ++sync_calls;
}

static int32_t fake_acquire(void) {
    ++acquire_calls;
    return 0;
}

static int32_t fake_release(void) {
    return 0;
}

static int32_t fake_read_key(void) {
    return -1;
}

static int32_t fake_get_touch(int32_t *x, int32_t *y, int32_t *pressed) {
    int32_t sample = touch_index++;
    if (serial_test) {
        assert(sample < 6);
        if (sample == 0) return -1;
        *x = sample == 1 ? 100 : 188;
        *y = sample == 1 ? 70 : 22;
        *pressed = sample != 2;
        return 0;
    }
    if (pointer_test) {
        /* Ignore the launch contact, repeat a point and lose a sample
         * during the drag. Release reports no useful coordinates. */
        assert(sample < 9);
        if (sample == 5) return -1;
        *pressed = sample != 2 && sample != 8;
        *x = *pressed ? (sample < 6 ? 100 : 250) : 0;
        *y = *pressed ? 70 : 0;
        return 0;
    }
    if (sample == 0) return -1;
    if (sample == 1) {
        *x = 0;
        *y = 0;
        *pressed = 0;
    } else {
        *x = 30;
        *y = 30;
        *pressed = 1;
    }
    return 0;
}

static int32_t fake_write_fd(maia_handle_t fd, const void *buf, uint32_t size) {
    static const char touch_message[] =
        "Legacy touch input unavailable; retaining prior state\n";
    static const char graphics_message[] =
        "Legacy graphics rectangle failed\n";
    if (fd == 2U && size == sizeof(touch_message) - 1U &&
        memcmp(buf, touch_message, sizeof(touch_message) - 1U) == 0) {
        ++touch_error_writes;
    } else if (fd == 2U && size == sizeof(graphics_message) - 1U &&
               memcmp(buf, graphics_message, sizeof(graphics_message) - 1U) == 0) {
        ++graphics_error_writes;
    }
    return (int32_t)size;
}

static int32_t fake_sleep_ms(uint32_t duration) {
    assert(sleep_calls < 200);
    ++sleep_calls;
    now_us += (uint64_t)duration * 1000U;
    return 0;
}

static uint64_t fake_get_time_us(void) {
    return now_us;
}

static void button_callback(void) {
    ++button_calls;
    fail_next_fill = 1;
    ((draw_rect_fn)maia_legacy_host_resolve_symbol("draw_rect"))(
        5, 6, 20, 10, 0x07E0);
    ((app_quit_fn)maia_legacy_host_resolve_symbol("host_app_quit"))(7);
}

static void pointer_callback(int32_t phase, int32_t x, int32_t y) {
    if (serial_test) {
        assert(phase == (pointer_count ? 2 : 1) && x == 100 && y == 70);
        ++pointer_count;
        return;
    }
    static const int phases[] = {1, 3, 2};
    assert(pointer_test && pointer_count < 3);
    assert(phase == phases[pointer_count]);
    assert(x == (pointer_count ? 250 : 100) && y == 70);
    if (++pointer_count == 3)
        ((app_quit_fn)maia_legacy_host_resolve_symbol("host_app_quit"))(42);
}

static void key_callback(int32_t key) {
    (void)key;
    ++key_calls;
}

int main(void) {
    static const maia_display_api_t display = {
        .width = 1280,
        .height = 720,
        .put_pixel = fake_put_pixel,
        .fill_rect = fake_fill_rect,
        .sync = fake_sync,
        .acquire_exclusive = fake_acquire,
        .release_exclusive = fake_release,
    };
    static const maia_input_api_t input = {
        .get_touch = fake_get_touch,
        .read_key = fake_read_key,
    };
    static const maia_host_api_v1 host = {
        .struct_size = sizeof(maia_host_api_v1),
        .abi_major = MAIA_HOST_ABI_MAJOR,
        .abi_minor = MAIA_HOST_ABI_MINOR,
        .write_fd = fake_write_fd,
        .sleep_ms = fake_sleep_ms,
        .get_time_us = fake_get_time_us,
        .display = &display,
        .input = &input,
    };
    maia_legacy_host_scope_t scope;
    assert(maia_legacy_host_scope_begin(&scope, &host) == 0);

    typedef int32_t (*query_fn)(void);
    query_fn poll = (query_fn)maia_legacy_host_resolve_symbol("touch_poll");
    query_fn x = (query_fn)maia_legacy_host_resolve_symbol("touch_x");
    query_fn y = (query_fn)maia_legacy_host_resolve_symbol("touch_y");
    assert(poll && x && y);
    assert(poll() == -1 && x() == 0 && y() == 0);
    assert(poll() == 0 && x() == 0 && y() == 0);
    assert(poll() == 1 && x() == 30 && y() == 30);
    assert(touch_index == 3);
    assert(maia_legacy_host_scope_end(&scope) == 0);
    assert(poll() == -1 && x() == 0 && y() == 0);
    touch_index = 0;
    assert(maia_legacy_host_scope_begin(&scope, &host) == 0);

    uintptr_t draw_rect_address = maia_legacy_host_resolve_symbol("draw_rect");
    uintptr_t fill_rect_address = maia_legacy_host_resolve_symbol("fill_rect");
    uintptr_t display_sync_address = maia_legacy_host_resolve_symbol("display_sync");
    uintptr_t draw_line_address = maia_legacy_host_resolve_symbol("draw_line");
    uintptr_t draw_text_address = maia_legacy_host_resolve_symbol("draw_text");
    uintptr_t draw_window_address = maia_legacy_host_resolve_symbol("draw_window");
    uintptr_t draw_button_address = maia_legacy_host_resolve_symbol("draw_button");
    uintptr_t bind_button_address = maia_legacy_host_resolve_symbol("host_bind_button");
    uintptr_t bind_key_address = maia_legacy_host_resolve_symbol("host_bind_key");
    uintptr_t app_run_address = maia_legacy_host_resolve_symbol("host_app_run");
    uintptr_t powf_address = maia_legacy_host_resolve_symbol("powf");
    assert(draw_rect_address != 0U && fill_rect_address != 0U);
    assert(display_sync_address != 0U && draw_line_address != 0U);
    assert(draw_text_address != 0U && draw_window_address != 0U);
    assert(draw_button_address != 0U && bind_button_address != 0U);
    assert(bind_key_address != 0U && app_run_address != 0U && powf_address != 0U);
    assert(maia_legacy_host_resolve_symbol("unknown_legacy_symbol") == 0U);

    /* Each opaque empty glyph row needs one fill, transparent rows none. */
    ((draw_text_fn)draw_text_address)(0, 0, " ", 0xffff, 0x0841);
    assert(fill_calls == 16U);
    ((draw_text_fn)draw_text_address)(0, 0, " ", 0xffff, 0);
    assert(fill_calls == 16U);
    ((draw_rect_fn)fill_rect_address)(1, 2, 3, 4, 0x1234);
    ((void (*)(void))display_sync_address)();
    ((draw_rect_fn)draw_rect_address)(5, 6, 20, 10, 0x07E0);
    ((draw_line_fn)draw_line_address)(-10, 12, 12, 12, 0xFFFF, 1);
    ((draw_text_fn)draw_text_address)(10, 30, "MNM", 0xFFFF, 0);
    ((draw_window_fn)draw_window_address)(10, 10, 200, 120, "Test", 0x07FF);
    ((bind_button_fn)bind_button_address)(20, 20, (uintptr_t)button_callback);
    ((draw_button_fn)draw_button_address)(20, 20, 40, 20, "OK",
                                            0x2169, 0xFFFF, 0);
    bind_callback_fn bind_pointer =
        (bind_callback_fn)maia_legacy_host_resolve_symbol("host_bind_pointer");
    assert(bind_pointer);
    bind_pointer((uintptr_t)pointer_callback);
    ((bind_callback_fn)bind_key_address)((uintptr_t)key_callback);
    assert(((powf_fn)powf_address)(2.0f, 3.0f) == 8.0f);
    assert(fill_calls > 0U && acquire_calls == 1U);

    assert(((app_run_fn)app_run_address)() == 7);
    assert(button_calls == 1U && sync_calls == 3U);
    assert(sleep_calls == 2U && now_us == 40000U && pixel_calls == 0U && key_calls == 0U);
    assert(touch_error_writes == 1U);
    assert(graphics_error_writes == 1U);
    assert(maia_legacy_host_scope_end(&scope) == -1);

    assert(!pointer_count && !scope.pointer_callback);
    pointer_test = 1;
    touch_index = 0;
    assert(maia_legacy_host_scope_begin(&scope, &host) == 0);
    bind_pointer((uintptr_t)pointer_callback);
    assert(((app_run_fn)app_run_address)() == 42);
    assert(pointer_count == 3 && !scope.pointer_callback);
    assert(maia_legacy_host_scope_end(&scope) == 0);

    pointer_test = 0;
    /* First valid report after a serial launch is a press. The next
     * press is on X and must exit without dispatching a control event. */
    serial_test = 1;
    touch_index = pointer_count = 0;
    assert(maia_legacy_host_scope_begin(&scope, &host) == 0);
    scope.serial_launch = 1;
    ((draw_window_fn)draw_window_address)(10, 10, 200, 120, "Test", 0x07FF);
    bind_pointer((uintptr_t)pointer_callback);
    assert(((app_run_fn)app_run_address)() == 0);
    assert(pointer_count == 2 && touch_index == 4 && !scope.pointer_callback);
    assert(maia_legacy_host_scope_end(&scope) == 0);
    serial_test = 0;

    typedef void (*interval_fn)(uintptr_t, int32_t);
    interval_fn interval = (interval_fn)maia_legacy_host_resolve_symbol("host_bind_interval");
    assert(interval);
    for (unsigned mode = 0; mode < 3; ++mode) {
        maia_host_api_v1 test_host = host;
        if (mode == 1) test_host.get_time_us = NULL;
        assert(maia_legacy_host_scope_begin(&scope, &test_host) == 0);
        ticks = 0;
        prior_tick = now_us;
        expected_ms = mode == 0 ? 20 : mode == 1 ? 80 : 500;
        interval((uintptr_t)tick_callback, mode == 0 ? -1 : 80);
        if (mode == 2)
            ((bind_callback_fn)maia_legacy_host_resolve_symbol("host_bind_tick"))(
                (uintptr_t)tick_callback);
        assert(((app_run_fn)app_run_address)() == 21);
        assert(ticks == 3 && !scope.tick_callback);
        assert(maia_legacy_host_scope_end(&scope) == 0);
    }

    maia_legacy_host_scope_t parent;
    maia_legacy_host_scope_t child;
    assert(maia_legacy_host_scope_begin(&parent, &host) == 0);
    assert(maia_legacy_host_scope_begin(&child, NULL) == 0);
    assert(maia_legacy_host_scope_end(&child) == 0);
    ((bind_callback_fn)maia_legacy_host_resolve_symbol("host_bind_key"))(
        (uintptr_t)key_callback);
    assert(maia_legacy_host_scope_end(&parent) == 0);
    return 0;
}
