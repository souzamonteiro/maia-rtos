#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <maia/services/vfs.h>
#include <maia/services/lcd_output.h>
#include "camera_media.h"
#include "preview_rgb565.h"
#include "preview_extent.h"
#include "preview_burst.h"
#include "preview_overlap.h"
#include <maia/services/image_awb.h>
#include <maia/services/avi_mjpeg.h>
#include <maia/services/jpeg_encoder.h>

static uint16_t frame[1280*720], lcd[1280*720];
#ifdef MAIA_TEST_FULL_AVI
static uint8_t file[32*1024*1024];
#else
static uint8_t file[1024*1024];
#endif
static unsigned pos, size, opened, shown, grabbed, fail_write, busy, fail_read_at;
static uint64_t now;
static const uint16_t *borrowed;
static unsigned overlap_writes, fail_overlap;

uint64_t maia_time_us(void) { return now; }
void maia_task_delay_ticks(uint32_t n) { now += 1000ULL*n; }

static const uint16_t *grab(void) {
    ++grabbed;
    now += 800000;
    return frame;
}
static uint16_t preview[640 * 360 + 1];
static const uint16_t *preview_grab(void) {
    assert(camera_preview_sample(grab(), 1280 * 720 - 4, preview));
    return preview;
}
static unsigned corrected(unsigned v, unsigned g, unsigned max) {
    unsigned q = (v * g + 128) / 256;
    return q < max ? q : max;
}
static void test_preview(void) {
    unsigned count = 1280 * 720;
    preview[640 * 360] = 0xabcd;
    memset(frame, 0, sizeof(frame));
    assert(!camera_preview_sample(frame, count, preview));
    for (unsigned i = 0; i < count; ++i) frame[i] = (i * 103U + i / 1280) & 0x7fff;
    assert(!camera_preview_sample(frame, count - 5, preview));
    assert(!camera_preview_sample(frame, count + 1, preview));
    assert(camera_preview_sample(frame, count, preview));
    uint16_t g[3];
    uint32_t samples;
    assert(maia_awb_grayworld_rgb565((const uint8_t *)frame, 1280, 720, 2560,
                                     4, g, &samples) == MAIA_AWB_OK);
    assert(camera_media_capture(NULL, 1, 0, preview_grab) == 2 && shown == 2);
    assert(preview[640 * 360] == 0xabcd);
    static uint16_t direct[1280*720];
    preview_strip_t strip = {0};
    preview_colors(&strip, frame);
    for (unsigned i = 0; i < PREVIEW_STRIPS; ++i)
        assert(preview_strip(&strip, frame, direct) == (i + 1 == PREVIEW_STRIPS));
    assert(!memcmp(direct, lcd, sizeof lcd));
    for (unsigned y = 0; y < 360; ++y) {
        for (unsigned x = 0; x < 640; ++x) {
            uint16_t v = frame[y * 2560 + x * 2];
            assert(preview[y * 640 + x] == v);
            unsigned expected = (corrected(v >> 11, g[0], 31) << 11) |
                (corrected((v >> 5) & 63, g[1], 63) << 5) | corrected(v & 31, g[2], 31);
            assert(lcd[(959 - x) * 720 + 120 + y] == expected);
        }
    }
    assert(!lcd[320 * 720 + 119] && !lcd[959 * 720 + 480]);

    preview_strip_t lut = {0};
    assert(!camera_preview_pack(frame, count - 5, preview, &lut, 1));
    assert(camera_preview_pack(frame, count - 4, preview, &lut, 1));
    for (unsigned y = 0; y < 360; ++y)
        for (unsigned x = 0; x < 640; ++x)
            assert(preview[y * 640 + x] == lcd[(959 - x) * 720 + 120 + y]);
    assert(preview[640 * 360] == 0xabcd);
    memcpy(direct, frame, sizeof direct);
    assert(camera_preview_pack(direct, count - 4, direct, &lut, 1));
    assert(!memcmp(direct, preview, 640 * 360 * sizeof *preview));
    /* Check disjoint output and leave the padding untouched until JPEG. */
    for (unsigned first = 0; first < 2; ++first) {
        memset(direct, 0xa5, sizeof direct);
        camera_pack_part(frame, direct, &lut, 0, first);
        assert(direct[(1 - first) * 640 * 180] == 0xa5a5);
        camera_pack_part(frame, direct, &lut, 0, 1 - first);
        assert(!memcmp(direct, preview, 640 * 360 * sizeof *preview));
        assert(direct[640 * 360] == 0xa5a5);
    }
    /* Cover every early packing boundary, including a fully hidden frame. */
    for (unsigned ready = 0; ready <= 360; ready += 8) {
        memset(direct, 0xa5, sizeof direct);
        camera_pack_rows(frame, direct, &lut, 0, ready);
        camera_pack_part(frame, direct, &lut, ready, 1);
        camera_pack_part(frame, direct, &lut, ready, 0);
        assert(!memcmp(direct, preview, 640 * 360 * sizeof *preview));
        assert(direct[640 * 360] == 0xa5a5);
    }
    frame[0] = 0xf81f;
    assert(camera_preview_pack(frame, count, preview, &lut, 0));
    assert(preview[0] == (strip.red[31] | strip.blue[31]));
    assert(!memcmp(&lut.red, &strip.red, sizeof lut.red));

    /* Reuse the strip and cover both red MSB values and both edges
     * of each output strip. Check every pixel outside the preview as well. */
    memset(direct, 0xa5, sizeof direct);
    for (unsigned i = 0; i < count; ++i) frame[i] = (uint16_t)(i * 103U + i / 1280);
    strip.column = 0;
    preview_colors(&strip, frame);
    assert(maia_awb_grayworld_rgb565((const uint8_t *)frame, 1280, 720, 2560,
                                     4, g, &samples) == MAIA_AWB_OK);
    for (unsigned i = 0; i < PREVIEW_STRIPS; ++i)
        assert(preview_strip(&strip, frame, direct) == (i + 1 == PREVIEW_STRIPS));
    for (unsigned r = 0; r < 1280; ++r) {
        for (unsigned c = 0; c < 720; ++c) {
            unsigned expected = 0xa5a5;
            if (r >= 320 && r < 960 && c >= 120 && c < 480) {
                uint16_t v = frame[(c - 120) * 2560 + (959 - r) * 2];
                expected = (corrected(v >> 11, g[0], 31) << 11) |
                    (corrected((v >> 5) & 63, g[1], 63) << 5) | corrected(v & 31, g[2], 31);
            }
            assert(direct[r * 720 + c] == expected);
        }
    }
}
static const uint16_t *fail(void) { return NULL; }
maia_status_t maia_lcd_output_direct_begin(uint16_t **pixels) {
    *pixels = lcd;
    return MAIA_OK;
}
static unsigned corrupt, ends;
maia_status_t maia_lcd_output_direct_flush(uint32_t l, uint32_t t, uint32_t r, uint32_t b) {
    assert(l == 120 && r == 480 && t == 320 && b == 960);
    ++shown;
    if (corrupt) lcd[959 * 720 + 479] ^= 1;
    return MAIA_OK;
}
maia_status_t maia_lcd_output_direct_end(void) { ++ends; return MAIA_OK; }

static void test_overlay(void) {
    static uint16_t first[CAMERA_OVERLAY_HALF], second[CAMERA_OVERLAY_HALF];
    for (unsigned i = 0; i < 1280 * 720; ++i)
        frame[i] = lcd[i] = (uint16_t)(i * 149 + i / 720);
    unsigned before = ends;
    assert(camera_media_overlay(first, first, 0) < 0 && ends == before);
    assert(!camera_media_overlay(first, second, 0) && ends == before + 1);
    memset(preview, 0, sizeof preview);
    assert(!camera_media_show(preview) && memcmp(frame, lcd, sizeof lcd));
    assert(!camera_media_overlay(first, second, 1) && !memcmp(frame, lcd, sizeof lcd));
    corrupt = 1;
    assert(camera_media_overlay(first, second, 1) < 0 && ends == before + 4);
}
maia_vfs_result_t maia_vfs_stat(const char *path, maia_vfs_info_t *info) {
    assert(path);
    *info = (maia_vfs_info_t){size,0};
    return size ? MAIA_VFS_OK : MAIA_VFS_NOT_FOUND;
}
maia_vfs_result_t maia_vfs_mkdir(const char *path) {
    assert(!strcmp(path,"/sd/DCIM"));
    return MAIA_VFS_EXISTS;
}
maia_vfs_result_t maia_vfs_open(const char *path,uint32_t flags,maia_vfs_fd_t *fd) {
    assert(path && !opened);
    if (flags != MAIA_VFS_OPEN_READ) {
        assert(flags == (MAIA_VFS_OPEN_WRITE | MAIA_VFS_OPEN_CREATE_NEW));
        if (size) return MAIA_VFS_EXISTS;
    }
    opened = *fd = 1;
    pos = 0;
    return MAIA_VFS_OK;
}
maia_vfs_result_t maia_vfs_read(maia_vfs_fd_t fd,void *p,uint32_t n,uint32_t *done) {
    assert(fd && opened && pos <= size);
    if (fail_read_at && pos >= fail_read_at) return MAIA_VFS_IO_ERROR;
    if (n > size-pos) n = size-pos;
    if (n > 100) n = 100;
    memcpy(p,file+pos,n);
    pos += n;
    *done = n;
    return MAIA_VFS_OK;
}
maia_vfs_result_t maia_vfs_write(maia_vfs_fd_t fd,const void *p,uint32_t n,uint32_t *done) {
    assert(fd && opened && pos+n <= sizeof(file));
    if (busy) { --busy; return MAIA_VFS_BUSY; }
    if (borrowed) {
        ++overlap_writes;
        if (fail_overlap) return MAIA_VFS_IO_ERROR;
    }
    if (fail_write) return MAIA_VFS_IO_ERROR;
    if (n > 123) n = 123;
    memcpy(file+pos,p,n);
    pos += n;
    if (size < pos) size = pos;
    *done = n;
    return MAIA_VFS_OK;
}
maia_vfs_result_t maia_vfs_seek(maia_vfs_fd_t fd,uint32_t at) {
    assert(fd && opened && at <= size);
    pos = at;
    return MAIA_VFS_OK;
}
maia_vfs_result_t maia_vfs_close(maia_vfs_fd_t fd) {
    assert(fd && opened);
    opened = 0;
    return MAIA_VFS_OK;
}
maia_vfs_result_t maia_vfs_unlink(const char *path) {
    assert(!opened && path);
    size = 0;
    return MAIA_VFS_OK;
}
static void save(const char *path) {
    FILE *f = fopen(path,"wb");
    assert(f && fwrite(file,1,size,f)==size && !fclose(f));
}
static void test_burst(void) {
    preview_pair_t pair = {0};
    assert(preview_pair_complete(&pair) && pair.busy && pair.reading == 0 && pair.dma == 1);
    for (unsigned i = 1; i < 30; ++i) {
        assert(preview_pair_complete(&pair));
        assert(pair.dropped == i && pair.reading == 0 && pair.dma == 1);
    }
    pair.busy = 0;
    assert(preview_pair_complete(&pair) && pair.reading == 1 && pair.dma == 0);
    pair.dma = pair.reading;
    assert(!preview_pair_complete(&pair));
    camera_burst_t ok = {.status = 10, .raw = 230399, .bridge = 32};
    for (unsigned i = 0; i < BURST_LIMIT; ++i) {
        ok.rearmed = i;
        assert(burst_accept(&ok, 54000 + 33000*i, 230400, 0, 0, 0));
        camera_burst_t stale = ok;
        assert(!burst_accept(&stale, 9999999, 230400, 0, 0, 0));
    }
    assert(ok.done == 30 && ok.min_us == 33000 && ok.max_us == 33000);
    ok.rearmed = ok.done;
    assert(!burst_accept(&ok, 9999999, 230400, 0, 0, 0));
    for (unsigned i = 0; i < 10; ++i) {
        camera_burst_t b = {.status = 2, .raw = 230399};
        if (i == 0) b.status = 0;
        if (i == 1) b.status |= CAMERA_DMA_DISABLED;
        if (i == 2) b.status |= CAMERA_DMA_ERRORS;
        if (i == 3) --b.raw;
        if (i == 4) b.bridge = 8;
        if (i == 5) b.depth = 961;
        assert(!burst_accept(&b, i == 6 ? 0 : 1, 230400, i == 7, i == 8, i == 9));
        assert(b.fault && !b.done);
    }
}

static void test_preview_extent(void) {
    test_burst();
    const uint16_t colors[] = {0, 0xffff, 0xf800, 0x7800, 0x8000, 0x001f, 0x07e0, 0x8410};
    preview_color_t c = preview_color(colors, sizeof colors / sizeof colors[0]);
    assert(c.red == 3 && c.high == 4 && c.high_red == 2 && c.max_red == 31);
    static uint16_t region[1280 * 720 + 2 * PREVIEW_GUARD_WORDS];
    preview_guards(region, 1, 1);
    preview_mark(region + PREVIEW_GUARD_WORDS, 1);
    assert(preview_guards(region, 1, 0));
    assert(!preview_guards(region, 2, 0));
    for (unsigned i = 0; i < 2 * PREVIEW_GUARD_WORDS; ++i) {
        unsigned j = i < PREVIEW_GUARD_WORDS ? i : i + 1280 * 720;
        region[j] ^= 1;
        assert(!preview_guards(region, 1, 0));
        region[j] ^= 1;
    }
    static uint16_t guarded[1280 * 720 + 2];
    uint16_t *p = guarded + 1;
    guarded[0] = guarded[1280 * 720 + 1] = 0xabcd;
    preview_mark(p, UINT32_MAX);
    assert(preview_unchanged(p, UINT32_MAX) == PREVIEW_ITEMS);
    assert(preview_unchanged(p, 0) == 0);
    for (unsigned i = 0; i < PREVIEW_ITEMS - 1; ++i) p[4*i+3] ^= 1;
    assert(preview_unchanged(p, UINT32_MAX) == 1);
    p[4*(PREVIEW_ITEMS/2)+3] ^= 1;
    assert(preview_unchanged(p, UINT32_MAX) == 2);
    memset(p, 0, sizeof(frame));
    assert(preview_unchanged(p, UINT32_MAX) == 0);
    assert(guarded[0] == 0xabcd && guarded[1280 * 720 + 1] == 0xabcd);
}

static unsigned sent, drained, reject_submit, reject_finish;
static const uint16_t *packed_grab(void) {
    assert(!borrowed);
    now += 400000;
    ++grabbed;
    for (unsigned i = 0; i < 640 * 360; ++i)
        preview[i] = (grabbed & 1) ? 0xf800 : 0x001f;
    return preview;
}
static int submit(const uint16_t *pixels) {
    assert(!borrowed && pixels == frame + (sent & 1) * 640 * 368);
    if (reject_submit) return -1;
    borrowed = pixels;
    ++sent;
    return 0;
}
static int finish(unsigned *elapsed) {
    assert(borrowed);
    /* The next decode must not overwrite a frame still held by the LCD. */
    unsigned v = borrowed[640 * 360 - 1];
    if (sent & 1) assert((v >> 11) > (v & 31));
    else assert((v >> 11) < (v & 31));
    borrowed = NULL;
    ++drained;
    *elapsed = 42;
    return reject_finish ? -1 : 0;
}
static int decode_mode;
static int decode_frame(const uint8_t *src, unsigned bytes, uint16_t *pixels) {
    assert(!borrowed && src == (uint8_t *)frame+2*640*368*2);
    assert(bytes > 609 && src[0] == 255 && src[1] == 216);
    if (!decode_mode) pixels[640*360-1] = sent & 1 ? 0x001f : 0xf800;
    return decode_mode;
}
static void test_video(const char *clip) {
    const camera_present_t display = {submit, finish, NULL, NULL};
    size = grabbed = 0;
    assert(camera_media_record_packed(NULL, 2, 0, packed_grab) < 0);
    assert(camera_media_record_packed(clip, 0, 0, packed_grab) < 0);
    assert(camera_media_record_packed(clip, 2, 0, packed_grab) == 5);
    const camera_video_stats_t *v = camera_media_stats();
    assert(v->frames == 5 && !v->playback && v->source_us == 400000 && v->grab_us == 2000000);
    assert(camera_media_play(clip, 0, frame, sizeof frame, &display) == 5);
    assert(!borrowed && sent == 5 && drained == 5 && !opened);
    assert(v->playback && v->source_us == 400000 && v->wait_us == 1600000 && v->show_us == 210);
    sent = drained = 0;
    assert(camera_media_play(clip, 10, frame, sizeof frame, &display) == 5);
    assert(v->wait_us == 400000 && v->source_us == 400000);
    sent = drained = 0;
    assert(camera_media_play(clip, 0, frame, 640*368*2-1, &display) < 0 && !opened);
    assert(camera_media_play(clip, 0, frame, 640*368*2, &display) < 0 && !opened);
    assert(camera_media_play(clip, 0, frame, 640*368*4, &display) == 5 && !sent);
    reject_submit = 1;
    assert(camera_media_play(clip, 0, frame, sizeof frame, &display) == -8 && !borrowed && !opened);
    reject_submit = 0;
    reject_finish = 1;
    assert(camera_media_play(clip, 0, frame, sizeof frame, &display) == -8 && !borrowed && !opened);
    assert(sent == 1 && drained == 1 && !v->frames);
    sent = drained = reject_finish = 0;
    const camera_present_t accelerated = {submit, finish, decode_frame, NULL};
    for (decode_mode=0; decode_mode<=1; ++decode_mode) {
        assert(camera_media_play(clip, 30, frame, sizeof frame, &accelerated) == 5);
        assert(!borrowed && !opened && sent==5 && drained==5);
        sent = drained = 0;
    }
    decode_mode = -1;
    assert(camera_media_play(clip, 30, frame, sizeof frame, &accelerated) == -40);
    assert(!borrowed && !opened && !sent && !drained);
    unsigned n = file[228] | ((unsigned)file[229] << 8);
    unsigned second = 232 + n + (n & 1U);
    assert(second < size && !memcmp(file + second, "00dc", 4));
    fail_read_at = second + 8;
    assert(camera_media_play(clip, 0, frame, sizeof frame, &display) == -6);
    assert(sent == 1 && drained == 1 && !borrowed && !opened);
    sent = drained = fail_read_at = 0;
    /* The second compressed frame fails after the first submit. */
    memset(file + second + 8, 0, n);
    assert(camera_media_play(clip, 0, frame, sizeof frame, &display) < -20);
    assert(sent == 1 && drained == 1 && !borrowed && !opened);
    sent = drained = 0;
    file[second] = 'X';
    assert(camera_media_play(clip, 0, frame, sizeof frame, &display) < 0);
    assert(sent == 1 && drained == 1 && !borrowed && !opened && !v->frames);
}

static unsigned remaining;
static int stop_after(void) { assert(remaining); return --remaining == 0; }
static const uint16_t *lost_camera(void) { return remaining == 1 ? NULL : packed_grab(); }

static int submit_preview(const uint16_t *pixels) {
    assert(!borrowed && pixels == preview);
    if (reject_submit) return -1;
    borrowed = pixels;
    ++sent;
    return 0;
}

static uint8_t encoded[65536];
static unsigned encoded_size;
static int encode_mode;
static int collect_scan(void *ctx, const uint8_t *data, uint32_t len) {
    (void)ctx;
    assert(len <= sizeof encoded - encoded_size);
    memcpy(encoded+encoded_size,data,len);
    encoded_size += len;
    return 0;
}
static int encode_frame(const uint16_t *pixels, const uint8_t **data, uint32_t *bytes) {
    static maia_jpeg_encoder_t enc;
    assert(pixels==preview && !borrowed);
    if (encode_mode==2) return grabbed==3 ? -1 : 1;
    if (encode_mode) return encode_mode;
    encoded_size=0;
    assert(!maia_jpeg_encode_rgb565(&enc,(const uint8_t *)pixels,640,360,1280,
                                     80,collect_scan,NULL,NULL));
    *data=encoded;
    *bytes=encoded_size;
    return 0;
}

static void test_balanced_record(const char *clip) {
    const camera_present_t recorder = {submit_preview,finish,NULL,encode_frame};
    for (encode_mode=0; encode_mode<2; ++encode_mode) {
        size=sent=drained=grabbed=0;
        remaining=3;
        overlap_writes=0;
        assert(camera_media_record_balanced(clip,1,0,packed_grab,stop_after,&recorder)==3);
        assert(!borrowed && !opened && sent==3 && drained==3);
        assert(encode_mode ? !overlap_writes : overlap_writes >= 3);
        assert(camera_media_stats()->source_us==400000);
        assert(camera_media_play(clip,30,frame,sizeof frame,NULL)==3 && !opened);
    }
    encode_mode = 0;
    for (unsigned failure = 0; failure < 3; ++failure) {
        size = sent = drained = grabbed = 0;
        remaining = 3;
        fail_overlap = failure == 0;
        reject_submit = failure == 1;
        reject_finish = failure == 2;
        int rc = camera_media_record_balanced(clip,1,0,packed_grab,stop_after,&recorder);
        assert(rc == (fail_overlap ? -10 : -9));
        assert(!borrowed && !opened && grabbed == 1 && drained == sent);
        assert(sent == !reject_submit);
        if (fail_overlap) assert(!size);
        else assert(camera_media_play(clip,30,frame,sizeof frame,NULL)==1);
    }
    fail_overlap = reject_submit = reject_finish = 0;
    encode_mode=2;
    size=sent=drained=grabbed=0;
    remaining=4;
    assert(camera_media_record_balanced(clip,1,0,packed_grab,stop_after,&recorder)==-10);
    assert(!opened && sent==2 && drained==2 && camera_media_stats()->source_us==400000);
    assert(camera_media_play(clip,30,frame,sizeof frame,NULL)==2);
    encode_mode=-1;
    size=sent=drained=grabbed=0;
    assert(camera_media_record_balanced(clip,1,0,packed_grab,NULL,&recorder)<0);
    assert(!opened && !size && grabbed==1 && !sent);
}

static void test_stream(const char *clip) {
    const camera_present_t display = {submit_preview, finish, NULL, NULL};
    sent = drained = grabbed = 0;
    assert(camera_media_preview(0, packed_grab, NULL, &display) < 0 && !grabbed);
    remaining = 80;
    assert(camera_media_preview(0, packed_grab, stop_after, &display) == 80);
    assert(!borrowed && sent == 80 && drained == 80 && !remaining);
    reject_submit = 1;
    assert(camera_media_preview(1, packed_grab, NULL, &display) == -9);
    assert(!borrowed && drained == 80);
    reject_submit = 0;
    reject_finish = 1;
    grabbed = 0;
    assert(camera_media_preview(1, packed_grab, NULL, &display) == -9);
    assert(!borrowed && drained == 81 && grabbed == 1);
    sent = drained = reject_finish = 0;
    size = grabbed = shown = 0;
    assert(camera_media_stream(NULL, packed_grab, NULL) < 0 && !grabbed);
    remaining = 80;
    assert(camera_media_stream(NULL, packed_grab, stop_after) == 80 && shown == 80);
    remaining = 85;
    assert(camera_media_stream(clip, packed_grab, stop_after) == 85 && shown == 165);
    assert(!opened && camera_media_stats()->source_us == 400000);
    assert(camera_media_stream(clip, packed_grab, stop_after) == -17);
    assert(camera_media_play(clip, 0, frame, sizeof frame, NULL) == 85);
    assert(!opened && shown == 250);
    remaining = 3;
    assert(camera_media_play_until(clip, 0, frame, sizeof frame, NULL, stop_after) == 3);
    assert(!opened && shown == 253);
    size = 0;
    remaining = 4;
    assert(camera_media_stream(clip, lost_camera, stop_after) == -7 && !opened);
    assert(camera_media_play(clip, 0, frame, sizeof frame, NULL) == 3);
#ifdef MAIA_TEST_FULL_AVI
    size = 0;
    remaining = CAMERA_SEGMENT_FRAMES + 1;
    assert(camera_media_stream(clip, packed_grab, stop_after) == 0);
    assert(!opened && remaining == 1);
    assert(camera_media_play(clip, 0, frame, sizeof frame, NULL) == CAMERA_SEGMENT_FRAMES);
    printf("Full segment passed (%u frames, %u bytes)\n", CAMERA_SEGMENT_FRAMES, size);
#endif
}

/* Reproduce the device test with hardware, software, hardware transitions.
 * APP1 in the second frame is skipped by TJpgDec and declines the fixed
 * JFIF profile. The first scan spans several SD reads and DMA length words. */
static int emit_mixed(void *ctx, const uint8_t *data, uint32_t n) {
    (void)ctx;
    assert(n <= sizeof file - size);
    memcpy(file+size,data,n);
    size += n;
    return 0;
}
static void test_mixed(const char *clip, const char *path) {
    static maia_jpeg_encoder_t enc;
    maia_avi_mjpeg_info_t info = {640,360,33333,3,0,0};
    uint32_t lengths[3];
    size = MAIA_AVI_HEADER_BYTES;
    for (unsigned i=0; i<3; ++i) {
        for (unsigned k=0; k<640*360; ++k) {
            unsigned x=k%640, y=k/640;
            preview[k] = i ? (i==1 ? 0xf800 : 0x001f) :
                ((x/16+y/16)%2 ? 0x07e0 : 0x001f) ^ ((x+y*3)&31);
        }
        unsigned start = size;
        size += MAIA_AVI_CHUNK_HEADER_BYTES;
        uint8_t *p = file+size;
        assert(!maia_jpeg_encode_rgb565(&enc,(uint8_t *)preview,640,360,1280,82,
                                         emit_mixed,NULL,&lengths[i]));
        if (i==1) p[3] = 0xe1;
        uint8_t quant[2][64];
        assert(maia_jpeg_video_tables(p,lengths[i],quant) == (i!=1));
        if (i==0) assert(lengths[i] > 16384);
        maia_avi_chunk_header(file+start,lengths[i]);
        if (size & 1) file[size++] = 0;
        info.movi_bytes += size-start;
        if (lengths[i] > info.max_frame_bytes) info.max_frame_bytes = lengths[i];
    }
    assert(!maia_avi_mjpeg_header(file,&info));
    maia_avi_index_header(file+size,3);
    size += MAIA_AVI_INDEX_HEADER_BYTES;
    unsigned offset=4;
    for (unsigned i=0; i<3; ++i) {
        maia_avi_index_entry(file+size,offset,lengths[i]);
        size += MAIA_AVI_INDEX_ENTRY_BYTES;
        offset += maia_avi_chunk_bytes(lengths[i]);
    }
    assert(camera_media_play(clip,30,frame,sizeof frame,NULL)==3 && !opened);
    if (path) save(path);
}

int main(int argc,char **argv) {
    test_preview_extent();
    const char *photo = "/sd/DCIM/photo.jpg", *clip = "/sd/DCIM/video.avi";
    for (unsigned i=0;i<1280*720;++i) frame[i] = i%1280<640 ? 0xf800 : 0x001f;
    assert(camera_media_capture(clip,0,0,grab)<0 && !grabbed);
    assert(camera_media_capture(clip,31,0,grab)<0 && !grabbed);
    assert(camera_media_capture(photo,0,0,fail)<0 && !opened && !size);
    fail_write = 1;
    assert(camera_media_capture(photo,0,0,grab)<0 && !opened && !size);
    fail_write = 0;
    busy = 2;
    assert(camera_media_capture(photo,0,0,grab)==0 && !opened && !busy);
    assert(size>4 && file[0]==255 && file[1]==216 && file[size-1]==217);
    if (argc==3 || argc==4) save(argv[1]);
    assert(camera_media_capture(photo,0,0,grab)==-17 && size);
    size = 0;
    test_preview();
    for (unsigned i=0;i<1280*720;++i) frame[i] = i%1280<640 ? 0xf800 : 0x001f;
    assert(camera_media_capture(clip,5,0,grab)==7 && !opened);
    if (argc==3 || argc==4) save(argv[2]);
    assert(camera_media_play(clip,0,frame,sizeof frame,NULL)==7 && shown==9 && !opened);
    assert((frame[0] & 0xf800) > (frame[639] & 0xf800));
    file[228]=file[229]=file[230]=file[231]=255;
    assert(camera_media_play(clip,0,frame,sizeof frame,NULL)<0 && !opened && shown==9);
    --size;
    assert(camera_media_play(clip,0,frame,sizeof frame,NULL)<0 && !opened);
    test_video(clip);
    test_balanced_record(clip);
    test_stream(clip);
    test_overlay();
    test_mixed(clip,argc==4 ? argv[3] : NULL);
    return 0;
}
