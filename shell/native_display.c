#include <maia/console.h>
#include <maia/services/lcd_output.h>
#include <maia/services/native_display.h>
#include <maia/soc/esp32p4_display.h>

#include <limits.h>
#include <string.h>
#if defined(MAIA_PRODUCT_FATFS) || defined(MAIA_NATIVE_DISPLAY_TEST)
#include <maia/kernel.h>
#include <maia/services/vfs.h>
#endif

#define NATIVE_DISPLAY_WIDTH 1280
#define NATIVE_DISPLAY_HEIGHT 720
#define NATIVE_DISPLAY_PHYSICAL_WIDTH 720
#define NATIVE_DISPLAY_PHYSICAL_HEIGHT 1280
#define NATIVE_DISPLAY_MAX_SCOPES 16U

static uint16_t *leased_pixels;
static unsigned char wallpaper_edit;
static unsigned exclusive_depth;
static unsigned scope_depth;
static unsigned serial_child_depth;

void maia_native_display_serial_command(int active) {
    serial_child_depth = active ? scope_depth + 1U : 0U;
}

int maia_native_display_serial_child(void) {
    return scope_depth != 0U && serial_child_depth == scope_depth;
}

static unsigned scope_baselines[NATIVE_DISPLAY_MAX_SCOPES];
static maia_status_t graphics_error;
/* Direct drawing tracks a physical box for writeback (empty when x0>=x1).
 * A wallpaper edit replaces the complete backbuffer at the next sync. */
static int32_t dirty_x0, dirty_y0, dirty_x1, dirty_y1;

static void mark_dirty(int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    if (dirty_x0 >= dirty_x1) {
        dirty_x0 = x0; dirty_y0 = y0; dirty_x1 = x1; dirty_y1 = y1;
        return;
    }
    if (x0 < dirty_x0) dirty_x0 = x0;
    if (y0 < dirty_y0) dirty_y0 = y0;
    if (x1 > dirty_x1) dirty_x1 = x1;
    if (y1 > dirty_y1) dirty_y1 = y1;
}

#if defined(MAIA_PRODUCT_FATFS) || defined(MAIA_NATIVE_DISPLAY_TEST)
static void save_parent(void);
#endif

static int32_t ensure_lease(void) {
    if (exclusive_depth == 0U) return -1;
    if (leased_pixels) return 0;
    uint16_t *pixels = 0;
    maia_status_t status = maia_lcd_output_direct_begin(&pixels);
    if (status != MAIA_OK || !pixels) {
        graphics_error = status == MAIA_OK ? MAIA_ERR_INVALID : status;
        return -1;
    }
    leased_pixels = pixels;
#if defined(MAIA_PRODUCT_FATFS) || defined(MAIA_NATIVE_DISPLAY_TEST)
    save_parent();
#endif
    dirty_x0 = dirty_y0 = dirty_x1 = dirty_y1 = 0;
    graphics_error = MAIA_OK;
    return 0;
}

#if defined(MAIA_PRODUCT_FATFS) || defined(MAIA_NATIVE_DISPLAY_TEST)
enum { WALLPAPER_WORDS = NATIVE_DISPLAY_WIDTH * NATIVE_DISPLAY_HEIGHT / 2 };
#ifdef MAIA_NATIVE_DISPLAY_TEST
static uint32_t wallpaper_cache[WALLPAPER_WORDS];
#else
extern uint32_t __maia_wallpaper_cache[WALLPAPER_WORDS];
#define wallpaper_cache __maia_wallpaper_cache
#endif
static unsigned char wallpaper_valid;
static unsigned saved_depth;

/* The suspended module owns the original screen. Reuse the physical
 * wallpaper cache for one serial overlay instead of allocating another
 * full frame. Icon launches keep their warm wallpaper and repaint path. */
static void copy_frame(void *to, const void *from) {
    typedef uint32_t pixel_pair_t __attribute__((may_alias));
    pixel_pair_t *dst = (pixel_pair_t *)to;
    const pixel_pair_t *src = (const pixel_pair_t *)from;
    for (unsigned i = 0; i < WALLPAPER_WORDS; ++i) dst[i] = src[i];
}

static void save_parent(void) {
    if (saved_depth || !maia_native_display_serial_child() ||
        !scope_baselines[scope_depth - 1U]) return;
    wallpaper_valid = 0;
    copy_frame(wallpaper_cache, leased_pixels);
    saved_depth = scope_depth;
}

static int restore_parent(void) {
    uint16_t *back = NULL;
    saved_depth = 0;
    if (maia_lcd_output_replace_begin(&back) != MAIA_OK) return -1;
    copy_frame(back, wallpaper_cache);
    return maia_lcd_output_edit_publish() == MAIA_OK ? 0 : -1;
}

/* The nonblocking VFS lock is shared by SD and USB, including while
 * mounting a drive (about 2900 ticks on Tab5). Share one retry budget
 * across the entire image. */
enum { WALLPAPER_BUSY_TICKS = 5000 };
static int wallpaper_retry(maia_vfs_result_t result, unsigned *budget) {
    if (result != MAIA_VFS_BUSY || !*budget) return 0;
    --*budget;
    maia_task_delay_ticks(1U);
    return 1;
}

static maia_vfs_result_t load_wallpaper(const char *path) {
    const uint32_t bytes = sizeof wallpaper_cache;
    const int cacheable = strcmp(path, "/sd/wallpaper.raw") == 0;
    if (cacheable && wallpaper_valid) return MAIA_VFS_OK;
    maia_vfs_info_t info;
    maia_vfs_fd_t fd;
    unsigned budget = WALLPAPER_BUSY_TICKS;
    maia_vfs_result_t result;
    do {
        result = maia_vfs_stat(path, &info);
    } while (wallpaper_retry(result, &budget));
    if (result != MAIA_VFS_OK) return result;
    if (info.is_directory || info.size != bytes) return MAIA_VFS_INVALID;
    do {
        result = maia_vfs_open(path, MAIA_VFS_OPEN_READ, &fd);
    } while (wallpaper_retry(result, &budget));
    if (result != MAIA_VFS_OK) return result;

    wallpaper_valid = 0;
    uint32_t used = 0;
    unsigned chunks = 0;
    while (used < bytes) {
        uint32_t count = bytes - used;
        if (count > 32768U) count = 32768U;
        uint32_t got = 0;
        do {
            result = maia_vfs_read(fd, (uint8_t *)wallpaper_cache + used, count, &got);
        } while (wallpaper_retry(result, &budget));
        if (result != MAIA_VFS_OK || !got) break;
        used += got;
        /* The C6 shares the SD host and retries ownership once per tick.
         * Leave a complete tick between bursts during the cold load. */
        if (++chunks == 4U && used < bytes) {
            maia_task_delay_ticks(2U);
            chunks = 0;
        }
    }
    /* Cleanup has its own budget even if the read timed out. */
    budget = WALLPAPER_BUSY_TICKS;
    maia_vfs_result_t closed;
    do {
        closed = maia_vfs_close(fd);
    } while (wallpaper_retry(closed, &budget));
    if (closed != MAIA_VFS_OK) return closed;
    if (result != MAIA_VFS_OK) return result;
    if (used != bytes) return MAIA_VFS_INVALID;
    wallpaper_valid = cacheable;
    return MAIA_VFS_OK;
}

static int32_t publish_lease(void);

int maia_native_display_wallpaper(const char *path) {
    if (!exclusive_depth || saved_depth) return -1;
    if (!path || !*path) path = "/usb/wallpaper.raw";
    if (leased_pixels && publish_lease() != 0) return -1;
    /* Never hold the LCD edit lease across slow filesystem operations. */
    if (load_wallpaper(path) != MAIA_VFS_OK) return -1;
    uint16_t *back = NULL;
    if (maia_lcd_output_replace_begin(&back) != MAIA_OK) return -1;
    /* Both surfaces are word-aligned. Compose icons and chrome on this
     * same backbuffer until sync, so scanout never shows an incomplete row. */
    copy_frame(back, wallpaper_cache);
    leased_pixels = back;
    wallpaper_edit = 1;
    graphics_error = MAIA_OK;
    return 0;
}
#endif

static int32_t put_pixel(int32_t x, int32_t y, uint16_t color) {
    if (x < 0 || x >= NATIVE_DISPLAY_WIDTH || y < 0 || y >= NATIVE_DISPLAY_HEIGHT) return -1;
    if (ensure_lease() != 0) return -1;
    int32_t px = y;
    int32_t py = NATIVE_DISPLAY_PHYSICAL_HEIGHT - 1 - x;
    leased_pixels[py * NATIVE_DISPLAY_PHYSICAL_WIDTH + px] = color;
    mark_dirty(px, py, px + 1, py + 1);
    return 0;
}

static int32_t fill_rect(int32_t x, int32_t y, int32_t width, int32_t height, uint16_t color) {
    if (width < 0 || height < 0) return -1;
    if (width == 0 || height == 0) return 0;
    int64_t left = x;
    int64_t top = y;
    int64_t right = left + (int64_t)width;
    int64_t bottom = top + (int64_t)height;
    if (right <= 0 || bottom <= 0 || left >= NATIVE_DISPLAY_WIDTH || top >= NATIVE_DISPLAY_HEIGHT) return 0;
    if (left < 0) left = 0;
    if (top < 0) top = 0;
    if (right > NATIVE_DISPLAY_WIDTH) right = NATIVE_DISPLAY_WIDTH;
    if (bottom > NATIVE_DISPLAY_HEIGHT) bottom = NATIVE_DISPLAY_HEIGHT;
    if (ensure_lease() != 0) return -1;
    mark_dirty((int32_t)top, NATIVE_DISPLAY_PHYSICAL_HEIGHT - (int32_t)right,
               (int32_t)bottom, NATIVE_DISPLAY_PHYSICAL_HEIGHT - (int32_t)left);
    for (int64_t logical_x = left; logical_x < right; ++logical_x) {
        int32_t physical_y = NATIVE_DISPLAY_PHYSICAL_HEIGHT - 1 - (int32_t)logical_x;
        uint16_t *row = leased_pixels + physical_y * NATIVE_DISPLAY_PHYSICAL_WIDTH + (int32_t)top;
        for (int64_t logical_y = top; logical_y < bottom; ++logical_y) {
            *row++ = color;
        }
    }
    return 0;
}

static int32_t publish_lease(void) {
    if (!leased_pixels) return graphics_error == MAIA_OK ? 0 : -1;
    if (wallpaper_edit) {
        wallpaper_edit = 0;
        leased_pixels = NULL;
        graphics_error = maia_lcd_output_edit_publish();
        return graphics_error == MAIA_OK ? 0 : -1;
    }
    maia_status_t status = MAIA_OK;
    if (dirty_x0 < dirty_x1) {
        status = maia_lcd_output_direct_flush(
            (uint32_t)dirty_x0, (uint32_t)dirty_y0, (uint32_t)dirty_x1, (uint32_t)dirty_y1);
    }
    maia_status_t ended = maia_lcd_output_direct_end();
    if (status == MAIA_OK) status = ended;
    leased_pixels = 0;
    if (status != MAIA_OK) {
        graphics_error = status;
        return -1;
    }
    graphics_error = MAIA_OK;
    return 0;
}

static void sync_display(void) {
    if (publish_lease() != 0) {
        maia_console_puts("[DISPLAY] Native graphics transaction failed\n");
    }
}

static int32_t acquire_exclusive(void) {
    if (exclusive_depth == UINT_MAX) return -1;
    if (exclusive_depth == 0U) maia_display_set_exclusive(1);
    ++exclusive_depth;
    return 0;
}

static int32_t release_exclusive(void) {
    unsigned floor = scope_depth != 0U ? scope_baselines[scope_depth - 1U] : 0U;
    if (exclusive_depth <= floor) return -1;
    if (exclusive_depth == floor + 1U && publish_lease() != 0) return -1;
    if (--exclusive_depth == 0U) maia_display_set_exclusive(0);
    return 0;
}

static uint16_t *get_framebuffer(void) {
    return 0;
}

static const maia_display_api_t display_api = {
    .width = NATIVE_DISPLAY_WIDTH,
    .height = NATIVE_DISPLAY_HEIGHT,
    .put_pixel = put_pixel,
    .fill_rect = fill_rect,
    .sync = sync_display,
    .acquire_exclusive = acquire_exclusive,
    .release_exclusive = release_exclusive,
    .get_framebuffer = get_framebuffer
};

const maia_display_api_t *maia_native_display_api(void) {
    return &display_api;
}

int maia_native_display_scope_begin(void) {
    if (scope_depth >= NATIVE_DISPLAY_MAX_SCOPES) {
        maia_console_puts("[DISPLAY] Native graphics nesting limit reached\n");
        return -1;
    }
    scope_baselines[scope_depth++] = exclusive_depth;
    return 0;
}

int maia_native_display_scope_end(void) {
    if (scope_depth == 0U) return -1;
    unsigned baseline = scope_baselines[scope_depth - 1U];
    int result = publish_lease();
    if (exclusive_depth < baseline) result = -1;
#if defined(MAIA_PRODUCT_FATFS) || defined(MAIA_NATIVE_DISPLAY_TEST)
    if (saved_depth == scope_depth) {
        if (restore_parent() != 0) result = -1;
        else maia_console_puts("[DISPLAY] Serial overlay restored\n");
    }
#endif
    if (result != 0) maia_console_puts("[DISPLAY] Native graphics scope cleanup failed\n");
    unsigned was_exclusive = exclusive_depth != 0U;
    exclusive_depth = baseline;
    if (was_exclusive && exclusive_depth == 0U) maia_display_set_exclusive(0);
    --scope_depth;
#if defined(MAIA_PRODUCT_FATFS) || defined(MAIA_NATIVE_DISPLAY_TEST)
    if (!scope_depth) wallpaper_valid = 0;
#endif
    return result;
}

#ifdef MAIA_NATIVE_DISPLAY_TEST
void maia_native_display_test_reset(void) {
    leased_pixels = 0;
    wallpaper_edit = wallpaper_valid = 0;
    exclusive_depth = 0;
    serial_child_depth = saved_depth = scope_depth = 0;
    graphics_error = MAIA_OK;
}
#endif

#ifdef MAIA_DIAGNOSTIC_LVGL
#include "probe.h"
#include <maia/soc/esp32p4_board_io.h>

enum { LEFT = (NATIVE_DISPLAY_WIDTH - PROBE_WIDTH) / 2,
       TOP = (NATIVE_DISPLAY_HEIGHT - PROBE_HEIGHT) / 2 };
typedef struct {
    uint64_t start;
    unsigned step;
    int32_t tx, ty;
} window_input_t;

/* Only the serial child can borrow the wallpaper cache. Refuse to draw
 * if the suspended parent was not saved by the first lease. */
static int draw_strip(int x, int y, int w, int h, const uint16_t *pixels, int last) {
    if (x < 0 || y < 0 || w <= 0 || h <= 0 || w > PROBE_WIDTH - x ||
        h > PROBE_HEIGHT - y || ensure_lease() || saved_depth != scope_depth) return -1;
    int px = TOP + y;
    int py = NATIVE_DISPLAY_PHYSICAL_HEIGHT - LEFT - x - w;
    for (int col = 0; col < w; ++col) {
        uint16_t *dst = leased_pixels + (py + w - 1 - col) * NATIVE_DISPLAY_PHYSICAL_WIDTH + px;
        for (int row = 0; row < h; ++row) dst[row] = pixels[row * w + col];
    }
    mark_dirty(px, py, px + h, py + w);
    return last ? publish_lease() : 0;
}

static int sample_touch(void *context, int *x, int *y, int *down) {
    window_input_t *input = context;
    int32_t pressed;
    do {
        maia_task_delay_ticks(10);
        if (maia_time_us() - input->start >= 120000000ULL) return -1;
    } while (maia_tab5_touch_get(&input->tx, &input->ty, &pressed) < 0);
    /* Release frames carry no coordinates. Retain the last contact. */
    *x = input->tx - LEFT;
    *y = input->ty - TOP;
    *down = pressed;
    return 0;
}

static int sample_script(void *context, int *x, int *y, int *down) {
    static const int samples[][3] = {
        {256,128,1}, {256,128,0}, {256,128,1}, {32,128,1}, {32,128,0},
        {472,36,1}, {472,36,0}
    };
    window_input_t *input = context;
    if (input->step >= sizeof samples / sizeof samples[0]) return -1;
    maia_task_delay_ticks(160);
    const int *p = samples[input->step++];
    *x = p[0];
    *y = p[1];
    *down = p[2];
    return 0;
}

int maia_native_display_test_window(int scripted) {
    if (!scope_depth || !exclusive_depth || saved_depth || leased_pixels ||
        serial_child_depth != scope_depth + 1U || maia_native_display_scope_begin()) return -1;
    int rc = -1;
    size_t bytes = maia_lvgl_probe_bytes();
    void *storage = maia_mem_alloc_aligned(bytes, 16);
    if (storage && acquire_exclusive() == 0) {
        window_input_t input = {.start = maia_time_us()};
        maia_probe_io_t io = {draw_strip, scripted ? sample_script : sample_touch, &input};
        rc = maia_probe_window(storage, bytes, &io);
    }
    if (storage && maia_mem_free(storage) != MAIA_OK) rc = -1;
    if (maia_native_display_scope_end()) rc = -1;
    return rc;
}
#endif
