/* Drive the real foreground service with synchronous worker completions. */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include "../../boards/m5stack/tab5/camera_service.c"

uint16_t __maia_camera_frame[1280 * 720 + 128];
uint16_t __maia_overlay_first[CAMERA_OVERLAY_HALF];
static unsigned test_scan = 123;
static unsigned posts, waits, downs, renew, lose, taps;
static uint64_t now;
static int key, codec_error, draw_error, skip_join;
static enum request_kind next;
int p4_record_encode(uint16_t *pixels, uint32_t front, const uint8_t quant[2][64],
                     unsigned *length, p4_ppa_report_t *report) {
    assert(pixels == record_pixels && front == 42 && quant && report);
    *length = test_scan;
    return codec_error;
}
uint16_t *p4_record_surface(void) {
    static uint16_t rgb[640 * 368];
    return rgb;
}
int p4_ppa_record(uint32_t front) {
    assert(front == 42);
    return draw_error;
}

uint64_t maia_time_us(void) { return now; }
static camera_video_stats_t video;
const camera_video_stats_t *camera_media_stats(void) { return &video; }
void camera_media_clear_stats(void) { video = (camera_video_stats_t){0}; }
int maia_tab5_keyboard_getc_nonblocking(void) { return key; }
maia_status_t maia_touch_input_snapshot(maia_touch_snapshot_t *s) {
    s->downs = downs;
    return MAIA_OK;
}
maia_status_t maia_sem_post(maia_sem_t *sem) {
    if (sem == &response) return MAIA_OK;
    assert(sem == &request && busy);
    ++posts;
    if (capture == GRAB_PREVIEW) {
        assert(!sample.burst.stop_requested && !sample.burst.rendered);
        assert(sample.burst.duration_us == 60000000U);
    } else if (capture == END_RECORD || capture == PACKED) {
        assert(record_pixels);
        if (capture == END_RECORD) record_pixels = NULL;
    } else {
        assert(capture == GRAB_BALANCED && sample.first_frame);
        assert(sample.burst.duration_us && sample.burst.record == record_reader);
        static preview_strip_t gains;
        sample.colors = &gains;
        record_pixels = __maia_camera_frame + 64;
        sample.first_frame = 0;
    }
    return MAIA_OK;
}
maia_status_t maia_sem_wait(maia_sem_t *sem, uint32_t timeout) {
    if (sem == &request) {
        if (capture == GRAB_BALANCED) capture = skip_join ? ENCODE : PACKED;
        else if (capture == PACKED) capture = ENCODE;
        else if (capture == ENCODE) {
            display_pixels = p4_record_surface();
            capture = PRESENT;
        } else capture = next;
        return MAIA_OK;
    }
    assert(sem == &response && busy);
    if (capture == GRAB_BALANCED || capture == PACKED || capture == END_RECORD) return MAIA_OK;
    if (timeout == MAIA_TASK_WAIT_FOREVER) {
        assert(sample.burst.stop_requested);
        sample.burst.rendered = 12;
        return lose ? MAIA_ERR_INVALID : MAIA_OK;
    }
    assert(timeout == 10 && ++waits < 20);
    if (renew) {
        renew = 0;
        now += 60000000U;
        sample.burst.rendered = 1700;
        return MAIA_OK;
    }
    now += 10000;
    if (taps) { ++downs; taps = 0; }
    return MAIA_ERR_TIMEOUT;
}
int camera_media_record_balanced(const char *path, unsigned seconds, unsigned fps,
                                 camera_grab_fn get, camera_stop_fn stop,
                                 const camera_present_t *display) {
    assert(path && seconds == 1 && !fps && stop && display == &presenter);
    assert(get() == p4_record_surface() && !sample.first_frame);
    assert(encode_video(record_pixels, NULL, NULL) < 0);
    return 1;
}
int camera_media_play_until(const char *path, unsigned fps, uint16_t *scratch, unsigned bytes,
                            const camera_present_t *display, camera_stop_fn stop) {
    assert(path && !fps && scratch == __maia_camera_frame && bytes == sizeof __maia_camera_frame);
    assert(stop && display == &presenter);
    return 1;
}
static int pending(void *context, const uint16_t **reader) {
    assert(context == &sample && writer_busy);
    *reader = __maia_camera_frame;
    return 1;
}
static int bad_reader(void *context, const uint16_t **reader) {
    (void)context;
    (void)reader;
    return -1;
}
int main(void) {
    unsigned capacity = sizeof __maia_overlay_first;
    uint8_t *source = (uint8_t *)__maia_camera_frame;
    memset(source, 0x56, capacity + 1);
    const uint8_t *copy = record_scan(source, capacity);
    assert(copy != source && !memcmp(source, copy, capacity));
    memset(source, 0x77, capacity + 1);
    assert(record_scan(source, capacity + 1) == source);
    for (unsigned i = 0; i < capacity; ++i) assert(copy[i] == 0x56);
    preview_strip_t gains = {0};
    capture = GRAB_BALANCED;
    assert(record_reader(__maia_camera_frame,42) < 0 && !record_pixels);
    sample.colors = &gains;
    skip_join = 1;
    assert(record_reader(__maia_camera_frame,42) < 0 && !record_pixels && !jpeg_frames);
    skip_join = 0;
    capture = GRAB_BALANCED;
    next = GRAB_BALANCED;
    assert(record_reader(__maia_camera_frame,42) == 0 && record_pixels);
    assert(sample.burst.after_release == record_next);
    writer_busy = 1;
    assert(!sample.burst.after_release(42, pending, &sample) && !record_pixels);
    assert(sample.burst.ready_rows == 360 && sample.burst.packed_ahead == 360);
    assert(copy[0] == 0x56 && copy[capacity-1] == 0x56);
    sample.burst.after_release = NULL;
    test_scan = capacity - MAIA_VIDEO_JPEG_HEADER;
    next = END_RECORD;
    assert(record_reader(__maia_camera_frame,42) == 0 && record_pixels);
    assert(sample.burst.after_release == record_next);
    assert(sample.burst.after_release(42, pending, &sample) == 1 && !record_pixels);
    assert(sample.burst.packed_ahead == 360);
    capture = PRESENT;
    assert(record_next(42, bad_reader, NULL) < 0 && display_rc);
    writer_busy = 0;
    capture = PRESENT;
    assert(record_next(42, pending, NULL) == 1 && !sample.burst.ready_rows);
    sample.burst.after_release = NULL;
    capture = GRAB_BALANCED;
    test_scan = capacity - MAIA_VIDEO_JPEG_HEADER + 1;
    next = END_RECORD;
    assert(record_reader(__maia_camera_frame,42) == 1 && !record_pixels);
    assert(!sample.burst.after_release);
    test_scan = 123;
    capture = GRAB_BALANCED;
    codec_error = 1;
    assert(record_reader(__maia_camera_frame,42) < 0 && !record_pixels);
    capture = GRAB_BALANCED;
    codec_error = 0;
    draw_error = -6;
    assert(record_reader(__maia_camera_frame,42) == 0 && record_pixels);
    assert(sample.burst.after_release(42, pending, NULL) < 0 && !record_pixels && display_rc);
    running = 1;
    downs = 4;
    assert(host_camera_stream(NULL, 0, 25) == 12 && waits == 3 && !busy);
    renew = taps = 1;
    assert(host_camera_stream(NULL, 0, 0) == 1712 && posts == 3 && !busy);
    assert(host_camera_stream("clip", 0, 0) == 1 && posts == 6 && !record_pixels);
    char status[288];
    video = (camera_video_stats_t){.frames=51, .source_us=132995, .total_ms=7062,
        .grab_us=4348005, .codec_us=796620, .io_us=1886439, .show_us=1347624};
    sample.burst = (camera_burst_t){.record=record_reader, .done=205, .rearmed=204,
        .dropped=154, .detached=51, .elapsed_us=6853794, .wait_us=510000, .sync_us=1020000,
        .pack_us=1530000, .release_us=1275000};
    assert(!host_camera_status(status, sizeof status));
    assert(strstr(status, "early=51 short=0 ahead=0"));
    assert(strstr(status, "grab_us wait=10000 sync=20000 pack=30000 release=25000"));
    sample.burst.status = 10;
    sample.burst.raw = 230399;
    sample.burst.rearmed = sample.burst.done;
    assert(!burst_accept(&sample.burst, 6886794, 230400, 1, 2, 3));
    assert(host_camera_status(status, sizeof status) < 0 && !busy);
    assert(strstr(status, "dropped=154 fault=1"));
    assert(strstr(status, "status=10 raw=230399 bridge=0 depth=0 active=1 fifo=2 high=3 dt=33000"));
    video.playback = 1;
    assert(!host_camera_status(status, sizeof status) && !strstr(status, "grab_us"));
    assert(host_camera_stream("clip", 1, 0) == 1 && !busy);
    key = 27;
    assert(host_camera_stream(NULL, 0, 0) == 12 && !busy);
    key = ' ';
    lose = 1;
    assert(host_camera_stream(NULL, 0, 0) < 0 && busy && response_lost);
    assert(host_camera_stream("clip", 0, 0) == -8);
    return 0;
}
