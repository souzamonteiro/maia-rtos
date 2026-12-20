#include <maia/boards/tab5_camera_service.h>
#include <maia/boards/tab5_audio.h>
#include <maia/boards/tab5_camera.h>
#include <maia/kernel.h>
#include <maia/services/lcd_output.h>
#include "camera_frame.h"
#include "camera_media.h"
#include <stdio.h>

/* The boot task creates this worker with core 0 affinity. It owns MIPI
 * for its lifetime. Requests use semaphores, separate from LCD notifications.
 * A failed transaction never authorizes a reset of the shared display PHY. */
static maia_sem_t request, response;
static unsigned busy;
static int running, initialized, failed, capture, result;
static uint32_t stage;
static maia_esp32p4_camera_csi_report_t dphy;
static uint8_t stack[8192] __attribute__((aligned(16)));

static int prepare(void) {
    if (failed) return -1;
    if (initialized) return 0;
    maia_lcd_output_stats_t lcd;
    maia_esp32p4_camera_preflight_report_t preflight = {0};
    maia_tab5_camera_standby_report_t sensor = {0};
    const maia_esp32p4_mipi_owner_id_t owner = MAIA_ESP32P4_MIPI_OWNER_CAMERA;
    if (!maia_tab5_audio_startup_complete() || maia_lcd_output_stats(&lcd) != MAIA_OK ||
        !lcd.frames || lcd.errors || lcd.timeouts || lcd.stop_requested || lcd.stopped) return -2;
    if (maia_esp32p4_mipi_owner_camera_reserve_parked(&preflight) != MAIA_ESP32P4_MIPI_OWNER_OK)
        return -3;
    if (maia_esp32p4_mipi_owner_begin_effect(owner) != MAIA_ESP32P4_MIPI_OWNER_OK) {
        (void)maia_esp32p4_mipi_owner_cancel(owner);
        return -4;
    }
    if (maia_tab5_camera_standby_test(maia_task_delay_ticks, &sensor) != MAIA_TAB5_CAMERA_STANDBY_OK) {
        stage = sensor.stage;
        return -5;
    }
    if (maia_esp32p4_mipi_owner_camera_dphy_ready(&dphy) != MAIA_ESP32P4_MIPI_OWNER_OK) {
        stage = dphy.stage;
        return -6;
    }
    initialized = 1;
    return 0;
}

static void worker(void *arg) {
    (void)arg;
    for (;;) {
        if (maia_sem_wait(&request, MAIA_TASK_WAIT_FOREVER) != MAIA_OK) continue;
        result = prepare();
        if (!result && capture && !tab5_capture_frame(&dphy, &stage)) result = -7;
        if (result <= -5) {
            failed = 1;
            (void)maia_esp32p4_mipi_owner_quarantine(MAIA_ESP32P4_MIPI_OWNER_CAMERA);
        }
        (void)maia_sem_post(&response);
    }
}

int tab5_camera_service_start(void) {
    maia_task_id_t id;
    if (maia_sem_init(&request, 0, 1) != MAIA_OK ||
        maia_sem_init(&response, 0, 1) != MAIA_OK ||
        maia_task_create("camera", worker, NULL, MAIA_PRIO_NORMAL,
                         stack, sizeof(stack), &id) != MAIA_OK) return -1;
    running = 1;
    return 0;
}

static int send_request(int take_frame) {
    if (!running || failed) return -1;
    capture = take_frame;
    if (maia_sem_post(&request) != MAIA_OK ||
        maia_sem_wait(&response, MAIA_TASK_WAIT_FOREVER) != MAIA_OK) return -1;
    return result;
}
static const uint16_t *grab(void) {
    return send_request(1) == 0 ? __maia_camera_frame : NULL;
}
static int enter(void) { return !__atomic_exchange_n(&busy, 1U, __ATOMIC_ACQUIRE); }
static int leave(int rc) { __atomic_store_n(&busy, 0U, __ATOMIC_RELEASE); return rc; }

int32_t host_camera_status(char *buf, size_t len) {
    if (!buf || !len) return -1;
    if (!enter()) { snprintf(buf, len, "Camera busy"); return -1; }
    snprintf(buf, len, "Camera %s (result %d, stage %u)", !running ? "unavailable" :
             failed ? "faulted until reset" : initialized ? "ready" : "idle", result, (unsigned)stage);
    return leave(running && !failed ? 0 : -1);
}
int32_t host_camera_init(void) {
    if (!enter()) return -8;
    return leave(send_request(0));
}
int32_t host_camera_snap(const char *path) {
    if (!path || !enter()) return -8;
    return leave(camera_media_capture(path, 0, 0, grab));
}
int32_t host_camera_view(uint32_t seconds) {
    if (!seconds || !enter()) return -8;
    return leave(camera_media_capture(NULL, seconds, 0, grab));
}
int32_t host_video_record(const char *path, uint32_t seconds, uint32_t fps) {
    if (!path || !seconds || !enter()) return -8;
    return leave(camera_media_capture(path, seconds, fps, grab));
}
int32_t host_video_play(const char *path, uint32_t fps) {
    if (!path || !enter()) return -8;
    return leave(camera_media_play(path, fps, __maia_camera_frame));
}
