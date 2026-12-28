#include <maia/boards/tab5_camera_service.h>
#include <maia/boards/tab5_audio.h>
#include <maia/boards/tab5_camera.h>
#include <maia/kernel.h>
#include <maia/services/lcd_output.h>
#include <maia/services/touch_input.h>
#include <maia/soc/esp32p4_board_io.h>
#include "camera_frame.h"
#ifdef MAIA_CAMERA_STUDIO_PPA
#include "preview_rgb565.h"
#endif
#include "media_clock_snapshot.h"
#include "ppa_rgb565.h"
#include <maia/services/jpeg_encoder.h>
#include "camera_media.h"
#include <maia/console.h>
#include <stdio.h>
#include <string.h>

/* The boot task creates this worker with core 0 affinity. It owns MIPI
 * for its lifetime. Requests use semaphores, separate from LCD notifications.
 * A failed transaction never authorizes a reset of the shared display PHY. */
/* Keep CPU-only state in high SRAM to fit the extended diagnostic reports. */
#ifdef MAIA_CAMERA_OVERLAP_TEST
#include <maia/soc/esp32p4_sram.h>
#define CAMERA_DATA MAIA_SRAM_HIGH_BSS
#else
#define CAMERA_DATA
#endif
static maia_sem_t request, response;
static unsigned busy, response_lost;
static int running, initialized, failed, result;

/* Losing the response leaves ownership of staging uncertain. Retain busy
 * until reset so no subsequent capture can overwrite a live reader. */
static int await_response(void) {
    if (maia_sem_wait(&response, MAIA_TASK_WAIT_FOREVER) == MAIA_OK) return 0;
    response_lost = 1;
    return -1;
}
enum request_kind { INIT, GRAB_FULL, GRAB_PREVIEW, GRAB_BALANCED, PRESENT, DECODE, ENCODE, TEST_ENCODE, TEST_JPEG, TEST_PPA, END_RECORD, PACKED };
static enum request_kind capture;
static p4_ppa_report_t ppa_report CAMERA_DATA;
static unsigned ppa_frames, jpeg_frames;
#ifdef MAIA_PRODUCT_SMP
/* Media service holds busy until the last response. The request and
 * response semaphores publish the pointer and completion across cores. */
static const uint16_t *display_pixels;
static unsigned display_us;
static int display_rc;

static int present_frame(const uint16_t *pixels) {
    uint16_t *front;
    if (maia_lcd_output_direct_begin(&front) != MAIA_OK) return -1;
    int rc = p4_ppa_present(pixels, front);
    if (rc == P4_PPA_UNDRAINED) {
        response_lost = 1;
        return -1;
    }
    /* Invalidate the video rows and mark the inactive surface stale. */
    if (!rc && maia_lcd_output_direct_flush(120, 320, 480, 960) != MAIA_OK) rc = -1;
    if (maia_lcd_output_direct_end() != MAIA_OK) return -1;
    if (rc > 0) return camera_media_show(pixels);
    if (!rc) ++ppa_frames;
    return rc;
}

#ifdef MAIA_CAMERA_STUDIO_PPA
/* Timing hint only. Request and response still carry ownership. */
static unsigned writer_busy CAMERA_DATA;
#endif
static int submit(const uint16_t *pixels) {
    if (!running || !pixels) return -1;
#ifdef MAIA_CAMERA_STUDIO_PPA
    __atomic_store_n(&writer_busy, 1U, __ATOMIC_RELEASE);
#endif
    display_pixels = pixels;
    capture = PRESENT;
    return maia_sem_post(&request) == MAIA_OK ? 0 : -1;
}
static int finish(unsigned *elapsed) {
#ifdef MAIA_CAMERA_STUDIO_PPA
    __atomic_store_n(&writer_busy, 0U, __ATOMIC_RELEASE);
#endif
    if (await_response()) return -1;
    *elapsed = display_us;
    return display_rc;
}
static int send_request(enum request_kind take_frame);
static const uint8_t *decode_src;
static uint16_t *decode_dst;
static unsigned decode_size;
static int decode(const uint8_t *src, unsigned size, uint16_t *dst) {
    decode_src = src;
    decode_dst = dst;
    decode_size = size;
    return send_request(DECODE);
}
#ifdef MAIA_CAMERA_STUDIO_PPA
static uint16_t *record_pixels CAMERA_DATA;
/* The service lock excludes console overlay save/restore during Studio
 * recording. Only the CPU touches this gap between wallpaper and CSI. */
extern uint16_t __maia_overlay_first[CAMERA_OVERLAY_HALF];
static const uint8_t *record_scan(const uint8_t *data, unsigned bytes) {
    if (bytes > sizeof __maia_overlay_first) return data;
    return memcpy(__maia_overlay_first, data, bytes);
}
#endif
static unsigned scan_bytes;
static int encode_video(const uint16_t *pixels, const uint8_t **data, uint32_t *size) {
#ifdef MAIA_CAMERA_STUDIO_PPA
    if (record_pixels) {
        if (pixels != p4_record_surface()) return -1;
        /* The scan goes into the guarded CSI reader, separate from RGB. */
        pixels = record_pixels;
    } else
#endif
    if (pixels != __maia_camera_frame) return 1;
    int rc = send_request(ENCODE);
    if (rc) return rc;
    *data = (const uint8_t *)pixels + JPEG_SCAN - MAIA_VIDEO_JPEG_HEADER;
    *size = scan_bytes + MAIA_VIDEO_JPEG_HEADER;
#ifdef MAIA_CAMERA_STUDIO_PPA
    if (record_pixels) *data = record_scan(*data, *size);
#endif
    return 0;
}
static const camera_present_t presenter = {submit, finish, decode, encode_video};
#endif
static tab5_camera_sample_t sample CAMERA_DATA;
static uint32_t stage;
static maia_esp32p4_camera_csi_report_t dphy CAMERA_DATA;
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

/* The test uses only the serialized camera staging area. The encoder's
 * working state is separate from both guarded DMA ranges. */
struct jpeg_sink { uint8_t *data; unsigned used; };
static int jpeg_write(void *ctx, const uint8_t *data, uint32_t n) {
    struct jpeg_sink *sink = ctx;
    if (n > JPEG_MAX - sink->used) return -1;
    memcpy(sink->data + sink->used, data, n);
    sink->used += n;
    return 0;
}

static unsigned channel_delta(unsigned a, unsigned b) {
    return a > b ? a-b : b-a;
}

/* One aligned entropy scan. Prepend the JFIF header only after the DMA
 * guard has been checked. Keep the 640x360 view available for the PPA. */
static int encode_frame(unsigned *length) {
    uint8_t *base = (uint8_t *)__maia_camera_frame;
    maia_jpeg_encoder_t *enc = (void *)(base + JPEG_ENCODER_OFFSET);
    if (maia_jpeg_video_header(enc)) return -21;
    int rc = p4_jpeg_encode(__maia_camera_frame,enc->quant,length,&ppa_report);
    if (!rc) memcpy(base+JPEG_SCAN-MAIA_VIDEO_JPEG_HEADER,enc->out,MAIA_VIDEO_JPEG_HEADER);
    return rc;
}

#ifdef MAIA_CAMERA_STUDIO_PPA
/* Publish one completion, then accept the next operation on the same
 * reader. CSI interrupts can keep filling the other slot throughout. */
static int record_exchange(void) {
    return maia_sem_post(&response) == MAIA_OK &&
           maia_sem_wait(&request, MAIA_TASK_WAIT_FOREVER) == MAIA_OK;
}

/* The completion acknowledges PRESENT. Keep the session token until
 * the writer signals GRAB or END. After PPA drains, use remaining SD time
 * to prepare at most one held reader. Never touch the detached JPEG. */
static int record_next(uint32_t front, camera_pending_fn pending, void *context) {
    uint64_t start = maia_time_us();
    display_rc = p4_ppa_record(front);
    display_us = (unsigned)(maia_time_us() - start);
    if (display_rc) {
        record_pixels = NULL;
        return -1;
    }
    ++ppa_frames;
    unsigned rows = 0;
    if (pending && __atomic_load_n(&writer_busy, __ATOMIC_ACQUIRE)) {
        const uint16_t *reader = NULL;
        int rc = pending(context, &reader);
        if (rc < 0) {
            record_pixels = NULL;
            display_rc = -1;
            return -1;
        }
        enum { ROW_BATCH = 8 };
        _Static_assert(CAMERA_PREVIEW_HEIGHT % ROW_BATCH == 0, "Whole row batches");
        while (rc && rows < CAMERA_PREVIEW_HEIGHT &&
               __atomic_load_n(&writer_busy, __ATOMIC_ACQUIRE)) {
            /* Eight rows bound work after the writer reaches finish. */
            camera_pack_rows(reader, p4_record_surface(), sample.colors, rows, rows + ROW_BATCH);
            rows += ROW_BATCH;
        }
    }
    sample.burst.ready_rows = rows;
    int ok = record_exchange();
    record_pixels = NULL;
    if (!ok || (capture != GRAB_BALANCED && capture != END_RECORD)) return -1;
    if (capture == GRAB_BALANCED) sample.burst.packed_ahead += rows;
    return capture == END_RECORD;
}

static int record_reader(uint16_t *pixels, uint32_t front) {
    if (capture != GRAB_BALANCED || !sample.colors) return -1;
    /* CSI has validated the extent and both guards. A uniform scene
     * still produces a complete frame, including when the lens is dark. */
    uint32_t pack_start = (uint32_t)maia_time_us();
    if (sample.first_frame) preview_colors(sample.colors, pixels);
    sample.first_frame = 0;
    record_pixels = pixels;
    result = 0;
    /* Publish immutable gains and the guarded reader to the foreground.
     * Its PACKED request joins the two disjoint sets of rows. */
    if (maia_sem_post(&response) != MAIA_OK) goto fault;
    camera_pack_part(pixels, p4_record_surface(), sample.colors, sample.burst.ready_rows, 0);
    if (maia_sem_wait(&request, MAIA_TASK_WAIT_FOREVER) != MAIA_OK ||
        capture != PACKED) goto fault;
    sample.burst.pack_us += (uint32_t)maia_time_us() - pack_start;
    if (!record_exchange()) goto fault;
    if (capture == END_RECORD) goto stop;
    if (capture != ENCODE) goto fault;
    uint8_t *base = (uint8_t *)pixels;
    maia_jpeg_encoder_t *enc = (void *)(base + JPEG_ENCODER_OFFSET);
    if (maia_jpeg_video_header(enc) ||
        p4_record_encode(pixels,front,enc->quant,&scan_bytes,&ppa_report)) goto fault;
    memcpy(base+JPEG_SCAN-MAIA_VIDEO_JPEG_HEADER,enc->out,MAIA_VIDEO_JPEG_HEADER);
    ++jpeg_frames;
    if (!record_exchange()) goto fault;
    if (capture == END_RECORD) goto stop;
    if (capture != PRESENT || display_pixels != p4_record_surface()) goto fault;
    if (scan_bytes <= sizeof __maia_overlay_first - MAIA_VIDEO_JPEG_HEADER) {
        sample.burst.after_release = record_next;
        return 0;
    }
    /* An oversized JPEG still resides in the CSI reader. Hold that
     * reader until the foreground has finished the SD transfer. */
    return record_next(front, NULL, NULL);
stop:
    record_pixels = NULL;
    return 1;
fault:
    record_pixels = NULL;
    display_rc = -1;
    return -1;
}
#endif

static int jpeg_test(void) {
    static const uint16_t bars[] = {0xf800,0x07e0,0x001f,0xffff,0x0000};
    uint8_t *base = (uint8_t *)__maia_camera_frame;
    maia_jpeg_encoder_t *enc = (void *)(base + JPEG_ENCODER_OFFSET);
    _Static_assert(640*368*2 + 2*JPEG_GUARD <= JPEG_ENCODER_OFFSET &&
                   JPEG_ENCODER_OFFSET + sizeof(*enc) <= JPEG_INPUT &&
                   JPEG_INPUT + MAIA_VIDEO_JPEG_HEADER <= JPEG_SCAN &&
                   JPEG_INPUT + JPEG_MAX + 2*JPEG_GUARD <= sizeof __maia_camera_frame,
                   "Keep both guarded buffers disjoint from encoder state");
    struct jpeg_sink sink = {base + JPEG_INPUT + JPEG_GUARD, 0};
    for (unsigned i=0; i<640*360; ++i) __maia_camera_frame[i] = bars[(i%640)/128];
    int rc;
    if (capture == TEST_ENCODE) {
        unsigned length;
        rc = encode_frame(&length);
        if (rc) return rc;
        if (length > JPEG_MAX-MAIA_VIDEO_JPEG_HEADER) return -23;
        sink.used = MAIA_VIDEO_JPEG_HEADER+length;
        memmove(sink.data,base+JPEG_SCAN-MAIA_VIDEO_JPEG_HEADER,sink.used);
        p4_ppa_report_t decoded = {0};
        rc = p4_jpeg_probe(__maia_camera_frame,sink.used,enc->quant,&decoded);
    } else {
        if (maia_jpeg_encode_rgb565(enc,base,640,360,1280,90,jpeg_write,&sink,NULL)) return -21;
        rc = p4_jpeg_probe(__maia_camera_frame,sink.used,enc->quant,&ppa_report);
    }
    if (rc) return rc;
    const uint16_t *pixels = __maia_camera_frame + JPEG_GUARD/2;
    ppa_report.prep = pixels[64] | ((unsigned)pixels[320]<<16);
    for (unsigned i=0; i<640*368; ++i) {
        unsigned v = pixels[i], expected = bars[(i%640)/128];
        /* Allow one RGB565 level for JPEG rounding in each channel. */
        if (channel_delta(v>>11, expected>>11) > 1 ||
            channel_delta((v>>5)&63, (expected>>5)&63) > 1 ||
            channel_delta(v&31, expected&31) > 1) ++ppa_report.mismatch;
    }
    return ppa_report.mismatch ? -13 : 0;
}

static void worker(void *arg) {
    (void)arg;
#if defined(MAIA_PRODUCT_SMP) && (!defined(MAIA_CAMERA_BURST_TEST) || defined(MAIA_CAMERA_STUDIO_PPA))
    /* Lifetime spans the worker, including a lost response. */
    preview_strip_t preview_colors_lut = {0};
#endif
    for (;;) {
        if (maia_sem_wait(&request, MAIA_TASK_WAIT_FOREVER) != MAIA_OK) continue;
#ifdef MAIA_PRODUCT_SMP
        if (capture == ENCODE) {
            result = encode_frame(&scan_bytes);
            if (result == P4_PPA_UNDRAINED || result == -12) response_lost = 1;
            if (!result) ++jpeg_frames;
            (void)maia_sem_post(&response);
            continue;
        }
        if (capture == DECODE) {
            uint8_t quant[2][64];
            result = maia_jpeg_video_tables(decode_src,decode_size,quant)
                ? p4_jpeg_play(decode_src,decode_size,decode_dst,quant) : 1;
            if (result == P4_PPA_UNDRAINED) response_lost = 1;
            if (!result) ++jpeg_frames;
            (void)maia_sem_post(&response);
            continue;
        }
        if (capture == PRESENT) {
            uint64_t start = maia_time_us();
            display_rc = present_frame(display_pixels);
            display_us = (unsigned)(maia_time_us() - start);
            (void)maia_sem_post(&response);
            continue;
        }
#endif
        if (capture == TEST_JPEG || capture == TEST_ENCODE) {
            result = jpeg_test();
            if (result == P4_PPA_UNDRAINED || result == -12) response_lost = 1;
            (void)maia_sem_post(&response);
            continue;
        }
        if (capture == TEST_PPA) {
            uint16_t *back;
            result = -14;
            if (maia_lcd_output_direct_begin(&back) == MAIA_OK) {
                result = p4_ppa_test(__maia_camera_frame, &ppa_report);
                if (maia_lcd_output_direct_end() != MAIA_OK) result = -15;
                if (result) response_lost = 1;
            }
            (void)maia_sem_post(&response);
            continue;
        }
#if defined(MAIA_PRODUCT_SMP) && (!defined(MAIA_CAMERA_BURST_TEST) || defined(MAIA_CAMERA_STUDIO_PPA))
        sample.colors = capture == GRAB_BALANCED ? &preview_colors_lut : NULL;
#endif
        result = prepare();
        if (!result && capture != INIT &&
            !tab5_capture_frame(&dphy, &stage, capture == GRAB_FULL ? NULL : &sample))
            result = -7;
        if (result <= -5) {
#ifdef MAIA_CAMERA_STUDIO_PPA
            /* A cache fault can prevent the deferred acknowledgement. */
            record_pixels = NULL;
            display_rc = -1;
#endif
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

static int send_request(enum request_kind take_frame) {
    if (!running || failed) return -1;
    capture = take_frame;
    if (maia_sem_post(&request) != MAIA_OK ||
        await_response()) return -1;
    return result;
}
/* Record only the last successful preview. No per-frame console traffic. */
static struct preview_stats {
    unsigned presented, lcd_us;
    unsigned frames, elapsed_ms, grab_us, wait_us, copy_us, short_count, all_changed, bridge_busy;
#ifdef MAIA_CAMERA_PREVIEW_EXTENT
    preview_color_t color;
    unsigned high_frames;
    unsigned max_unchanged, peak[PREVIEW_DEPTH_SAMPLES];
#endif
} preview CAMERA_DATA;
#ifndef MAIA_CAMERA_OVERLAP_TEST
static const uint16_t *preview_grab(void) {
    uint64_t start = maia_time_us();
#ifdef MAIA_CAMERA_BURST_TEST
    sample = (tab5_camera_sample_t){0};
#endif
#if defined(MAIA_PRODUCT_SMP) && !defined(MAIA_CAMERA_BURST_TEST)
    if (send_request(GRAB_BALANCED) != 0) return NULL;
#else
    if (send_request(GRAB_PREVIEW) != 0) return NULL;
#endif
    sample.first_frame = 0;
    preview.grab_us += (unsigned)(maia_time_us() - start);
    preview.wait_us += sample.wait_us;
    preview.copy_us += sample.copy_us;
    preview.short_count += sample.short_count;
    preview.all_changed += sample.all_changed;
    preview.bridge_busy += sample.bridge_busy;
#ifdef MAIA_CAMERA_PREVIEW_EXTENT
    preview.color.high += sample.color.high;
    preview.color.red += sample.color.red;
    preview.color.high_red += sample.color.high_red;
    preview.high_frames += sample.color.high != 0;
    if (sample.color.max_red > preview.color.max_red) preview.color.max_red = sample.color.max_red;
    if (sample.unchanged > preview.max_unchanged) preview.max_unchanged = sample.unchanged;
    for (unsigned i = 0; i < PREVIEW_DEPTH_SAMPLES; ++i)
        if (sample.depth[i] > preview.peak[i]) preview.peak[i] = sample.depth[i];
#endif
    return __maia_camera_frame;
}
#endif
#if defined(MAIA_PRODUCT_SMP) && !defined(MAIA_CAMERA_BURST_TEST)
static int run_preview(unsigned seconds, camera_stop_fn stop) {
    ppa_frames = 0;
    sample.first_frame = 1;
    int rc = camera_media_preview(seconds, preview_grab, stop, &presenter);
    preview.presented = ppa_frames;
    preview.lcd_us = camera_media_stats()->show_us;
    return rc;
}
#endif
static const uint16_t *grab(void) {
    return send_request(GRAB_FULL) == 0 ? __maia_camera_frame : NULL;
}
static int enter(void) { return !__atomic_exchange_n(&busy, 1U, __ATOMIC_ACQUIRE); }
static int leave(int rc) {
    if (!response_lost) __atomic_store_n(&busy, 0U, __ATOMIC_RELEASE);
    return rc;
}

int32_t host_camera_status(char *buf, size_t len) {
    if (!buf || !len) return -1;
    if (!enter()) { snprintf(buf, len, "Camera busy"); return -1; }
    int used = snprintf(buf, len, "Camera %s (result %d, stage %u)", !running ? "unavailable" :
             failed ? "faulted until reset" : initialized ? "ready" : "idle", result, (unsigned)stage);
    const camera_video_stats_t *v = camera_media_stats();
#ifdef MAIA_CAMERA_STUDIO_PPA
    const camera_burst_t *burst = &sample.burst;
    if (!v->playback && burst->record && burst->fault == 1 && used > 0 && (size_t)used < len) {
        /* Keep the failure snapshot within the shell's 288-byte buffer. */
        snprintf(buf + used, len - used,
                 "\nRecord n=%u ms=%u src_us=%u"
                 "\nCSI done=%u rearm=%u dropped=%u fault=1"
                 "\nDMA status=%u raw=%u bridge=%u depth=%u active=%u fifo=%u high=%u dt=%u",
                 v->frames, v->total_ms, v->source_us, burst->done, burst->rearmed,
                 burst->dropped, burst->status, burst->raw, burst->bridge, burst->depth,
                 burst->rejected_active, burst->rejected_fifo, burst->rejected_status1,
                 burst->rejected_us - burst->elapsed_us);
        return leave(-1);
    }
#endif
    if (v->frames && used > 0 && (size_t)used < len) {
        unsigned n = v->frames;
        int written = snprintf(buf + used, len - used,
                 "\n%s n=%u ms=%u src_us=%u avg_us grab=%u jpeg=%u io=%u lcd=%u wait=%u ppa=%u hwjpeg=%u",
                 v->playback ? "Play" : "Record", n, v->total_ms, v->source_us,
                 v->grab_us / n, v->codec_us / n, v->io_us / n, v->show_us / n, v->wait_us / n, ppa_frames, jpeg_frames);
#ifdef MAIA_CAMERA_STUDIO_PPA
        if (!v->playback && sample.burst.record && written > 0 && (size_t)written < len - used) {
            const camera_burst_t *b = &sample.burst;
            snprintf(buf + used + written, len - used - written,
                     "\nCSI done=%u rearm=%u dropped=%u us=%u fault=%u early=%u short=%u ahead=%u"
                     "\ngrab_us wait=%u sync=%u pack=%u release=%u",
                     b->done,b->rearmed,b->dropped,b->elapsed_us,b->fault,b->detached,b->incomplete,b->packed_ahead,
                     b->wait_us/n,b->sync_us/n,b->pack_us/n,b->release_us/n);
        }
#else
        (void)written;
#endif
        return leave(running && !failed ? 0 : -1);
    }
    unsigned n = preview.frames;
    if (!n && used > 0 && (size_t)used < len) {
        maia_media_clocks_t m = maia_media_clocks();
        snprintf(buf + used, len - used, "\nP4 JPEG/DMA2D/PPA clk=%u reset=%u force=%u",
                 m.clock, m.reset, m.force);
    }
#ifdef MAIA_CAMERA_BURST_TEST
    if (capture == GRAB_PREVIEW && used > 0 && (size_t)used < len) {
        const camera_burst_t *b = &sample.burst;
        snprintf(buf + used, len - used,
#ifdef MAIA_CAMERA_IRQ_TEST
                 "\nIRQ done=%u rearm=%u irq=%u us=%u fault=%u status=%u raw=%u bridge=%u depth=%u"
                 " views=%u ms=%u"
#ifdef MAIA_CAMERA_OVERLAP_TEST
                 " rendered=%u during=%u dropped=%u"
#endif
                 , b->done, b->rearmed, b->dispatched, b->elapsed_us, b->fault, b->status,
                 b->raw, b->bridge, b->depth, n, preview.elapsed_ms
#ifdef MAIA_CAMERA_OVERLAP_TEST
                 , b->rendered, b->concurrent, b->dropped
#endif
                 );
#elif defined(MAIA_CAMERA_OVERLAP_TEST)
                 "\nPreview views=%u ms=%u last done=%u rearm=%u us=%u rendered=%u during=%u dropped=%u"
                 " fault=%u status=%u raw=%u bridge=%u depth=%u",
                 n, preview.elapsed_ms, b->done, b->rearmed, b->elapsed_us, b->rendered,
                 b->concurrent, b->dropped, b->fault, b->status, b->raw, b->bridge, b->depth);
#else
                 "\nLast burst done=%u rearm=%u us=%u first=%u min=%u max=%u fault=%u"
                 " status=%u raw=%u bridge=%u depth=%u views=%u unchanged=%u",
                 b->done, b->rearmed, b->elapsed_us, b->first_us, b->min_us, b->max_us,
                 b->fault, b->status, b->raw, b->bridge, b->depth, n, preview.max_unchanged);
#endif
#ifdef MAIA_CAMERA_OVERLAP_TEST
        used = (int)strlen(buf);
        if ((size_t)used < len)
            snprintf(buf + used, len - used,
#ifdef MAIA_CAMERA_PPA_OVERLAP
                     "\nPPA us sync=%u draw=%u sleep=%u",
                     b->phase_us[PREVIEW_SYNC], b->phase_us[PREVIEW_DRAW], b->sleep_us);
#else
                     "\nBurst us sync=%u awb=%u draw=%u flush=%u release=%u",
                     b->phase_us[PREVIEW_SYNC], b->phase_us[PREVIEW_AWB], b->phase_us[PREVIEW_DRAW],
                     b->phase_us[PREVIEW_FLUSH], b->phase_us[PREVIEW_RELEASE]);
#endif
#endif
    }
#else
    if (n && used > 0 && (size_t)used < len) {
#ifdef MAIA_CAMERA_PREVIEW_EXTENT
        snprintf(buf + used, len - used, "\nRGB red=%u high=%u both=%u maxR=%u frames=%u/%u",
                 (unsigned)preview.color.red, (unsigned)preview.color.high, (unsigned)preview.color.high_red,
                 (unsigned)preview.color.max_red, preview.high_frames, n);
        used = (int)strlen(buf);
        snprintf(buf + used, len - used,
                 "\nCSI n=%u N-1=%u tail8=%u maxUnchanged=%u guards=ok peak=%u/%u/%u/%u/%u",
                 n, preview.short_count, preview.all_changed, preview.max_unchanged,
                 preview.peak[0], preview.peak[1], preview.peak[2], preview.peak[3], preview.peak[4]);
#else
        snprintf(buf + used, len - used,
                 "\nPreview %u frames/%u ms, avg us: grab=%u wait=%u copy=%u lcd=%u ppa=%u\nN-1=%u tail8=%u bridgeBusy=%u",
                 n, preview.elapsed_ms, preview.grab_us / n, preview.wait_us / n,
                 preview.copy_us / n, preview.lcd_us / n, preview.presented,
                 preview.short_count, preview.all_changed, preview.bridge_busy);
#endif
    }
#endif
    return leave(running && !failed ? 0 : -1);
}
int32_t host_camera_init(void) {
    if (!enter()) return -8;
    return leave(send_request(INIT));
}
int32_t host_camera_snap(const char *path) {
    if (!path || !enter()) return -8;
    return leave(camera_media_capture(path, 0, 0, grab));
}
#ifdef MAIA_CAMERA_STUDIO_PPA
static int stream_stop(void);
static void stream_begin(uint32_t limit_ms);

/* Keep the caller responsive to Stop while core 0 owns the LCD and CSI.
 * Bound each session to avoid wrapping per-burst microsecond counters. */
static int studio_preview(void) {
    camera_media_clear_stats();
    unsigned frames = 0;
    do {
        if (!running || failed) return -7;
        sample = (tab5_camera_sample_t){0};
        sample.burst.duration_us = 60000000U;
        capture = GRAB_PREVIEW;
        if (maia_sem_post(&request) != MAIA_OK) return -7;
        for (;;) {
            maia_status_t status = maia_sem_wait(&response, 10);
            if (status == MAIA_OK) break;
            if (status != MAIA_ERR_TIMEOUT || stream_stop()) {
                __atomic_store_n(&sample.burst.stop_requested, 1U, __ATOMIC_RELEASE);
                if (await_response() || status != MAIA_ERR_TIMEOUT) return -7;
                break;
            }
        }
        if (result) return result;
        frames += sample.burst.rendered;
    } while (!sample.burst.stop_requested && !stream_stop());
    return (int)frames;
}
#endif
static int view_locked(uint32_t seconds) {
    camera_media_clear_stats();
    preview = (struct preview_stats){0};
    uint64_t start = maia_time_us();
#ifdef MAIA_CAMERA_STUDIO_PPA
    if (seconds > 30) return -1;
    stream_begin(seconds * 1000U);
    int rc = studio_preview();
#elif defined(MAIA_CAMERA_OVERLAP_TEST)
    if (seconds > 30) return -1;
    int rc = 0;
    do {
        sample = (tab5_camera_sample_t){0};
#ifdef MAIA_CAMERA_IRQ_TEST
        sample.burst.duration_us = seconds * 1000000U;
#endif
        if (send_request(GRAB_PREVIEW)) {
            const camera_burst_t *b = &sample.burst;
            char line[224];
            snprintf(line, sizeof line,
                     "Preview stopped stage=%u done=%u rearm=%u fault=%u status=%u raw=%u"
                     " bridge=%u depth=%u during=%u us=%u\n",
                     (unsigned)stage, b->done, b->rearmed, b->fault, b->status, b->raw,
                     b->bridge, b->depth, b->concurrent, b->elapsed_us);
            maia_console_puts(line);
            return -7;
        }
        rc += (int)sample.burst.rendered;
    } while (maia_time_us() - start < (uint64_t)seconds * 1000000U);
#elif defined(MAIA_PRODUCT_SMP) && !defined(MAIA_CAMERA_BURST_TEST)
    int rc = run_preview(seconds, NULL);
#else
    int rc = camera_media_capture(NULL, seconds, 0, preview_grab);
#endif
    if (rc > 0) {
        preview.frames = (unsigned)rc;
        preview.elapsed_ms = (unsigned)((maia_time_us() - start) / 1000U);
    }
    return rc;
}
int32_t host_camera_view(uint32_t seconds) {
    if (!seconds || !enter()) return -8;
    return leave(view_locked(seconds));
}
#if !defined(MAIA_CAMERA_BURST_TEST) || defined(MAIA_CAMERA_STUDIO_PPA)
static const uint16_t *grab_video(void) {
#ifdef MAIA_PRODUCT_SMP
    int rc = send_request(GRAB_BALANCED);
#ifdef MAIA_CAMERA_STUDIO_PPA
    if (sample.burst.record) {
        if (rc || !record_pixels) return NULL;
        camera_pack_part(record_pixels, p4_record_surface(), sample.colors, sample.burst.ready_rows, 1);
        return send_request(PACKED) ? NULL : p4_record_surface();
    }
#endif
    if (!rc) sample.first_frame = 0;
    return rc ? NULL : __maia_camera_frame;
#else
    return send_request(GRAB_PREVIEW) == 0 ? __maia_camera_frame : NULL;
#endif
}
#ifdef MAIA_PRODUCT_SMP
static int record_locked(const char *path, unsigned seconds, unsigned fps, camera_stop_fn stop) {
    ppa_frames = jpeg_frames = 0;
#ifdef MAIA_CAMERA_STUDIO_PPA
    /* Drop the previous preview's burst deadline before borrowing staging. */
    sample = (tab5_camera_sample_t){.first_frame = 1};
    if (stop) {
        /* Bound the 32-bit IRQ clock even if segment rollover stalls. */
        sample.burst.duration_us = 3600000000U;
        sample.burst.record = record_reader;
    }
#else
    sample.first_frame = 1;
#endif
    int rc = camera_media_record_balanced(path,seconds,fps,grab_video,stop,&presenter);
#ifdef MAIA_CAMERA_STUDIO_PPA
    if (!response_lost && record_pixels && send_request(END_RECORD)) {
        if (record_pixels) response_lost = 1;
        return -7;
    }
#endif
    return rc;
}
#endif
#endif
int32_t host_video_record(const char *path, uint32_t seconds, uint32_t fps) {
    if (!path || !seconds || !enter()) return -8;
#if defined(MAIA_CAMERA_BURST_TEST) && !defined(MAIA_CAMERA_STUDIO_PPA)
    /* A burst owns the staging buffer until all consumers have drained. */
    return leave(camera_media_capture(path, seconds, fps, grab));
#elif defined(MAIA_PRODUCT_SMP)
    return leave(record_locked(path,seconds,fps,NULL));
#else
    return leave(camera_media_record_packed(path, seconds, fps, grab_video));
#endif
}
static int play_locked(const char *path, uint32_t fps, camera_stop_fn stop) {
    ppa_frames = jpeg_frames = 0;
    const camera_present_t *display = NULL;
#ifdef MAIA_PRODUCT_SMP
    if (running) display = &presenter;
#endif
    return camera_media_play_until(path, fps, __maia_camera_frame, sizeof __maia_camera_frame, display, stop);
}
int32_t host_video_play(const char *path, uint32_t fps) {
    if (!path || !enter()) return -8;
    return leave(play_locked(path, fps, NULL));
}

int32_t tab5_console_video(const char *path, uint32_t value) {
    extern uint16_t __maia_overlay_first[CAMERA_OVERLAY_HALF];
    extern uint16_t __maia_overlay_second[CAMERA_OVERLAY_HALF];
    if ((!path && !value) || !enter()) return -8;
    if (camera_media_overlay(__maia_overlay_first, __maia_overlay_second, 0))
        return leave(-9);
    int rc = path ? play_locked(path, value, NULL) : view_locked(value);
    if (response_lost || camera_media_overlay(__maia_overlay_first, __maia_overlay_second, 1))
        rc = -9;
    return leave(rc);
}

#if !defined(MAIA_CAMERA_BURST_TEST) || defined(MAIA_CAMERA_STUDIO_PPA)
/* The touch task counts contact starts even if a tap ends during encoding.
 * The launch contact is already included in the initial count. */
static uint32_t initial_downs CAMERA_DATA;
static uint64_t stop_at CAMERA_DATA;
static int stream_stop(void) {
    if (stop_at && maia_time_us() >= stop_at) return 1;
    maia_touch_snapshot_t touch;
    (void)maia_touch_input_snapshot(&touch);
    if (touch.downs != initial_downs) return 1;
    int key = maia_tab5_keyboard_getc_nonblocking();
    return key == 27 || key == ' ';
}

static void stream_begin(uint32_t limit_ms) {
    maia_touch_snapshot_t touch;
    (void)maia_touch_input_snapshot(&touch);
    initial_downs = touch.downs;
    stop_at = limit_ms ? maia_time_us() + (uint64_t)limit_ms * 1000 : 0;
}

int32_t host_camera_stream(const char *path, uint32_t playback, uint32_t limit_ms) {
    if (playback > 1 || (playback && !path) || !enter()) return -8;
    stream_begin(limit_ms);
    if (playback) return leave(play_locked(path, 0, stream_stop));
#ifdef MAIA_PRODUCT_SMP
    if (path) return leave(record_locked(path,1,0,stream_stop));
#else
    if (path) return leave(camera_media_stream(path, grab_video, stream_stop));
#endif
    preview = (struct preview_stats){0};
    uint64_t start = maia_time_us();
#ifdef MAIA_CAMERA_STUDIO_PPA
    int rc = studio_preview();
#elif defined(MAIA_PRODUCT_SMP)
    int rc = run_preview(0, stream_stop);
#else
    int rc = camera_media_stream(NULL, preview_grab, stream_stop);
#endif
    if (rc > 0) {
        preview.frames = (unsigned)rc;
        preview.elapsed_ms = (unsigned)((maia_time_us() - start) / 1000U);
    }
    return leave(rc);
}
#endif

int32_t tab5_ppa_test(char *buf, size_t len) {
    if (!buf || !len || !enter()) return -1;
    ppa_report = (p4_ppa_report_t){0};
    int rc = send_request(TEST_PPA);
    const p4_ppa_report_t *r = &ppa_report;
    snprintf(buf, len, "PPA rc=%d tx=%x rx=%x sr=%x ts=%x rs=%x desc=%x mismatch=%u total_us=%u prep=%u dma_us=%u",
             rc, (unsigned)r->tx, (unsigned)r->rx, (unsigned)r->sr, (unsigned)r->ts, (unsigned)r->rs,
             (unsigned)r->desc, (unsigned)r->mismatch, (unsigned)r->elapsed, (unsigned)r->prep, (unsigned)r->dma_us);
    return leave(rc);
}

int32_t tab5_jpeg_test(char *buf, size_t len, int encode) {
    if (!buf || !len || !enter()) return -1;
    ppa_report = (p4_ppa_report_t){0};
    int rc = send_request(encode ? TEST_ENCODE : TEST_JPEG);
    const p4_ppa_report_t *r = &ppa_report;
    snprintf(buf,len,"JPEG rc=%d tx=%x rx=%x raw=%x ts=%x rs=%x desc=%x mismatch=%u total_us=%u br=%x dma_us=%u",
             rc,(unsigned)r->tx,(unsigned)r->rx,(unsigned)r->sr,(unsigned)r->ts,(unsigned)r->rs,
             (unsigned)r->desc,(unsigned)r->mismatch,(unsigned)r->elapsed,(unsigned)r->prep,(unsigned)r->dma_us);
    return leave(rc);
}
