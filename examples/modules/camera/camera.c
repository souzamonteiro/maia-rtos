#include "gui_kit.h"
#include <string.h>

/* The native camera service draws its 640 x 360 image at (320,120). */
enum { VIEW, PHOTO, RECORD, PLAY, ACTIONS };
enum { LEFT = 320, TOP = 120, BUTTON_Y = 546, STEP = 163, BUTTON_W = 151 };
static const char *labels[ACTIONS] = {"PREVIEW", "PHOTO", "FILM 5s", "PLAY"};
static const char *progress[ACTIONS] = {
    "Previewing for 5 seconds...", "Capturing JPEG...",
    "Recording MJPEG to SD...", "Playing the last clip..."
};
static unsigned photo_index, clip_index;
static char last_clip[32];

static void status(const char *message, uint16_t color) {
    gui_fill_rect(LEFT, 492, 640, 42, 0x10a2);
    if (strlen(message) <= 38) gui_draw_str_2x(LEFT + 12, 497, message, color, 0x10a2, true);
    else gui_draw_str_1_5x(LEFT + 12, 501, message, color, 0x10a2, true);
    gui_sync();
}

static void window(void) {
    gui_draw_window_frame(280, 70, 720, 558, "Camera Studio", COLOR_MAGENTA);
    gui_fill_rect(LEFT, TOP, 640, 360, COLOR_BLACK);
    gui_draw_rect(LEFT - 1, TOP - 1, 642, 362, COLOR_WIN_BD);
    gui_draw_str_2x(432, 249, "SC2356  /  1280 x 720 JPEG", COLOR_WHITE, 0, true);
    gui_draw_str_2x(472, 303, "640 x 360 MJPEG AVI", COLOR_CYAN, 0, true);
    for (int i = 0; i < ACTIONS; ++i)
        gui_draw_button(LEFT + STEP*i, BUTTON_Y, BUTTON_W, 46, labels[i],
                        0x1946, COLOR_WHITE, COLOR_CYAN, false);
    gui_draw_str(LEFT, 603, "V  Preview      P  Photo      R  Record      L  Play      Esc  Close",
                 COLOR_WHITE, COLOR_WIN_BG, true);
    status("Ready   /sd/DCIM", COLOR_WHITE);
}

static void path_for(char path[32], int video, unsigned index) {
    const char *base = video ? "/sd/DCIM/VID000.AVI" : "/sd/DCIM/IMG000.JPG";
    memcpy(path, base, 20);
    for (int i = 14; i >= 12; --i) {
        path[i] = (char)('0' + index % 10);
        index /= 10;
    }
}

/* Seed numbering from the directory. Exclusive creation handles entries
 * beyond this bounded listing and files added after the scan. */
static void scan(const maia_host_api_v1 *host) {
    photo_index = clip_index = 0;
    last_clip[0] = 0;
    if (!host->list_dir || !host->alloc || !host->dealloc) return;
    maia_dir_entry_t *list = host->alloc(128 * sizeof(*list), 0);
    if (!list) return;
    int n = host->list_dir("/sd/DCIM", list, 128);
    for (int i = 0; i < n && i < 128; ++i) {
        char *name = list[i].name;
        if (list[i].is_dir || strlen(name) != 10) continue;
        for (int j = 0; j < 10; ++j)
            if (name[j] >= 'a' && name[j] <= 'z') name[j] -= 'a' - 'A';
        int video = !strncmp(name, "VID", 3) && !strcmp(name + 6, ".AVI");
        if (!video && (strncmp(name, "IMG", 3) || strcmp(name + 6, ".JPG"))) continue;
        unsigned index = 0;
        for (int j = 3; j <= 5; ++j) {
            if (name[j] < '0' || name[j] > '9') { index = 1000; break; }
            index = index * 10 + (unsigned)(name[j] - '0');
        }
        if (index >= 1000) continue;
        if (video && index >= clip_index) {
            clip_index = index + 1;
            path_for(last_clip, 1, index);
        }
        if (!video && index >= photo_index) photo_index = index + 1;
    }
    host->dealloc(list);
}

static int action(const maia_host_api_v1 *host, int which) {
    if (which < 0 || which >= ACTIONS) return -1;
    status(progress[which], COLOR_CYAN);
    int result = -1;
    if (which == VIEW || which == PLAY) {
        if (which == VIEW && host->camera_view) result = host->camera_view(5);
        if (which == PLAY && last_clip[0] && host->video_play)
            result = host->video_play(last_clip, 0);
        if (result > 0) status(which == VIEW ? "Preview finished" : last_clip, COLOR_GREEN);
        else status(which == VIEW ? "Preview failed. Check camera status." :
                    last_clip[0] ? "Cannot play clip" : "Record a clip first", COLOR_RED);
        return result;
    }
    int video = which == RECORD;
    unsigned *index = video ? &clip_index : &photo_index;
    char path[32];
    for (unsigned attempt = 0; attempt < 1000; ++attempt) {
        path_for(path, video, *index % 1000);
        if (video && host->video_record) result = host->video_record(path, 5, 0);
        if (!video && host->camera_snap) result = host->camera_snap(path);
        if (result != -17) break;
        ++*index;
    }
    if (video ? result > 0 : result == 0) {
        ++*index;
        if (video) memcpy(last_clip, path, 20);
        status(path, COLOR_GREEN);
    } else if (result == -17) status("No free file numbers", COLOR_RED);
    else if (result == -10) status("Check SD card and free space", COLOR_RED);
    else status("Capture failed. Check camera status.", COLOR_RED);
    return result;
}

int maia_module_main(const maia_module_context_t *ctx) {
    if (!ctx || !ctx->host || !ctx->host->input || !ctx->host->sleep_ms) return 1;
    const maia_host_api_v1 *host = ctx->host;
    gui_init(ctx);
    scan(host);
    window();
    bool held = true;
    for (;;) {
        int which = -1;
        int k = gui_poll_key();
        if (k == 27 || k == 'q' || k == 'Q') break;
        if (k == 'p' || k == 'P') which = PHOTO;
        if (k == 'v' || k == 'V') which = VIEW;
        if (k == 'r' || k == 'R') which = RECORD;
        if (k == 'l' || k == 'L') which = PLAY;
        int32_t x, y;
        bool pressed;
        if (gui_poll_touch(&x, &y, &pressed)) {
            if (pressed && !held) {
                if (gui_is_close_clicked(280, 70, 720, x, y)) break;
                if (y >= BUTTON_Y && y < BUTTON_Y + 46 && x >= LEFT &&
                    x < LEFT + 640 && (x - LEFT) % STEP < BUTTON_W)
                    which = (x - LEFT) / STEP;
            }
            held = pressed;
        }
        if (which >= 0) action(host, which);
        if (host->sleep_ms(20) < 0) break;
    }
    return 0;
}
