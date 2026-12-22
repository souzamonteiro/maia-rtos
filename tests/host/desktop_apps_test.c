#include <assert.h>
#include <stdlib.h>
#include <string.h>

/* Exercise the actual module callbacks with a small allocation budget. */
#define maia_module_main desktop_entry
#include "../../examples/modules/desktop/desktop.c"
#undef maia_module_main
#define maia_module_main editor_entry
#include "../../examples/modules/editor/editor.c"
#undef maia_module_main
#define maia_module_main wifi_entry
#include "../../examples/modules/wifi/wifi.c"
#undef maia_module_main

static int short_write, writes, fail_read;
static char lines[ED_MAX_LINES][ED_LINE_LEN];

static void *limited_alloc(uint32_t size, uint32_t flags) {
    (void)flags;
    return size <= 4096 ? malloc(size) : NULL;
}

static int32_t read_text(const char *path, char *buf, uint32_t size) {
    if (fail_read) return -1;
    const char *data = strcmp(path, "/sd/notes.txt") == 0 ? "one\ntwo" : "{}";
    assert(strlen(data) < size);
    strcpy(buf, data);
    return (int32_t)strlen(data);
}

static int32_t write_text(const char *path, const char *buf, uint32_t len) {
    assert(strcmp(path, "/sd/notes.txt") == 0);
    assert(len == 8 && strcmp(buf, "one\ntwo\n") == 0);
    ++writes;
    return (int32_t)len - short_write;
}

static int32_t wifi_report(char *buf, uint32_t size) {
    const char report[] = "C6 link: ready; Wi-Fi RPC: initialized; STA: associated; "
                          "SSID: test; IPv4 192.0.2.1 mask 255.255.255.0 gw 192.0.2.2";
    if (sizeof report > size) return -1;
    memcpy(buf, report, sizeof report);
    return 0;
}

static int launches, repaints;

static int32_t start_app(const char *cmd, void (*output)(const char *, void *), void *data) {
    (void)output;
    (void)data;
    assert(!strcmp(cmd, "run /sd/apps/scicalc.mobj"));
    ++launches;
    return 0;
}

static int32_t repaint(const char *path) {
    (void)path;
    ++repaints;
    return 0;
}

static int acquired, released, synced, keys, slept;
static int32_t acquire(void) { ++acquired; return 0; }
static int32_t release(void) { ++released; return 0; }
static void sync_frame(void) { ++synced; }
static int32_t continuous_keys(void) {
    assert(synced == 1 && keys < 16);
    ++keys;
    return 27;
}
static int32_t end_frame(uint32_t delay) {
    assert(delay == 20 && keys == 16);
    ++slept;
    g_running = false;
    return 0;
}

int main(void) {
    const maia_host_api_v1 host = {
        .shell_exec = start_app, .apply_wallpaper = repaint,
        .alloc = limited_alloc, .dealloc = free, .read_text_file = read_text,
        .write_text_file = write_text, .wifi_status = wifi_report
    };
    const maia_module_context_t ctx = {.host = &host};
    gui_init(&ctx);
    for (int failure = 0; failure <= 1; ++failure) {
        fail_read = failure;
        scan_manifests();
        assert(g_app_count == 13);
        assert(strcmp(g_apps[11].exec_path, "/sd/apps/scicalc.mobj") == 0);
        assert(strcmp(g_apps[12].exec_path, "/sd/apps/alarm.mobj") == 0);
        assert(g_apps[11].hotkey == 'g' && g_apps[12].hotkey == 'l');
    }
    g_dirty_canvas = false;
    launch_app(11);
    assert(launches == 1 && !repaints && g_dirty_canvas);
    g_ed_buf = lines;
    fail_read = 0;
    ed_load_file(g_ed_filepath);
    assert(g_ed_line_count == 2);
    ed_save_file(g_ed_filepath);
    assert(writes == 1 && g_ed_status_col == COLOR_GREEN);
    short_write = 1;
    ed_save_file(g_ed_filepath);
    assert(writes == 2 && g_ed_status_col == COLOR_RED);
    fail_read = 1;
    ed_load_file(g_ed_filepath);
    ed_save_file(g_ed_filepath);
    assert(writes == 2 && g_ed_status_col == COLOR_RED);
    const maia_display_api_t display = {
        .acquire_exclusive = acquire, .release_exclusive = release, .sync = sync_frame
    };
    const maia_input_api_t input = {.read_key = continuous_keys};
    maia_host_api_v1 boot = host;
    boot.display = &display;
    boot.input = &input;
    boot.sleep_ms = end_frame;
    const maia_module_context_t startup = {.host = &boot};
    assert(desktop_entry(&startup) == 0);
    assert(acquired == 1 && released == 1 && synced == 1 && slept == 1);
    refresh_status(&ctx);
    assert(strstr(g_wifi_status_msg, "IPv4 192.0.2.1"));
    return 0;
}
