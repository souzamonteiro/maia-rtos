/* Native Tab5 media path. One serialized caller, thread context only.
 * Preview and playback use the same 640 x 360 region inside Camera Studio. */
#include "camera_media.h"
#include "preview_rgb565.h"
#include <maia/kernel.h>
#include <maia/services/avi_mjpeg.h>
#include <maia/services/image_awb.h>
#include <maia/services/jpeg_encoder.h>
#include <maia/services/lcd_output.h>
#include <maia/services/vfs.h>
#include <stdlib.h>
#include <string.h>
#include "tjpgd.h"

enum { WIDTH = CAMERA_PREVIEW_WIDTH, HEIGHT = CAMERA_PREVIEW_HEIGHT, MAX_FRAMES = 64, MAX_SECONDS = 30,
       MAX_JPEG = 1024 * 1024, PREVIEW_X = 320, PREVIEW_Y = 120 };

static camera_video_stats_t stats;
const camera_video_stats_t *camera_media_stats(void) { return &stats; }
void camera_media_clear_stats(void) { stats = (camera_video_stats_t){0}; }

static int suffix(const char *path, const char *extension) {
    size_t len = strlen(path);
    if (len <= 4) return 0;
    for (unsigned i = 0; i < 4; ++i) {
        char c = path[len - 4 + i];
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (c != extension[i]) return 0;
    }
    return 1;
}

/* VFS calls can return BUSY while USB storage shares the filesystem. */
static int retry(maia_vfs_result_t rc, unsigned *left) {
    if (rc != MAIA_VFS_BUSY || !*left) return 0;
    --*left;
    maia_task_delay_ticks(1);
    return 1;
}

static int transfer_bytes(maia_vfs_fd_t fd, void *buf, uint32_t n, int writing) {
    unsigned budget = 1000;
    uint8_t *p = buf;
    while (n) {
        uint32_t done = 0;
        maia_vfs_result_t rc = writing ? maia_vfs_write(fd, p, n, &done)
                                       : maia_vfs_read(fd, p, n, &done);
        if (retry(rc, &budget)) continue;
        if (rc != MAIA_VFS_OK || !done || done > n) return -1;
        n -= done;
        p += done;
    }
    return 0;
}

static int transfer(maia_vfs_fd_t fd, void *buf, uint32_t n, int writing) {
    uint64_t start = maia_time_us();
    int rc = transfer_bytes(fd, buf, n, writing);
    stats.io_us += (unsigned)(maia_time_us() - start);
    return rc;
}

static int write_jpeg(void *ctx, const uint8_t *bytes, uint32_t length) {
    return transfer(*(maia_vfs_fd_t *)ctx, (void *)bytes, length, 1);
}

static int seek_to(maia_vfs_fd_t fd, uint32_t offset) {
    unsigned budget = 1000;
    maia_vfs_result_t rc;
    do { rc = maia_vfs_seek(fd, offset); } while (retry(rc, &budget));
    return rc != MAIA_VFS_OK;
}

static int close_file(maia_vfs_fd_t fd) {
    unsigned budget = 1000;
    maia_vfs_result_t rc;
    do { rc = maia_vfs_close(fd); } while (retry(rc, &budget));
    return rc != MAIA_VFS_OK;
}

static unsigned gain(unsigned value, unsigned q8, unsigned limit) {
    unsigned v = (value * q8 + 128U) >> 8;
    return v > limit ? limit : v;
}

static int show(const uint16_t *frame, const uint16_t *gains) {
    uint16_t *lcd;
    if (maia_lcd_output_direct_begin(&lcd) != MAIA_OK) return -1;
    /* Rotate in strips so adjacent columns share cached source lines.
     * The full-height column walk evicts those lines before reuse. */
    uint16_t red[32], green[64], blue[32];
    if (gains) {
        for (unsigned i = 0; i < 32; ++i) {
            red[i] = gain(i, gains[0], 31) << 11;
            blue[i] = gain(i, gains[2], 31);
        }
        for (unsigned i = 0; i < 64; ++i) green[i] = gain(i, gains[1], 63) << 5;
    }
    for (unsigned y0 = 0; y0 < HEIGHT; y0 += 16) {
        unsigned end = y0 + 16 < HEIGHT ? y0 + 16 : HEIGHT;
        for (unsigned x = 0; x < WIDTH; ++x) {
            uint16_t *dst = lcd + (1279 - PREVIEW_X - x) * 720 + PREVIEW_Y;
            for (unsigned y = y0; y < end; ++y) {
                uint16_t v = frame[y * WIDTH + x];
                dst[y] = gains ? red[v >> 11] | green[(v >> 5) & 63] | blue[v & 31] : v;
            }
        }
    }
    maia_status_t rc = maia_lcd_output_direct_flush(PREVIEW_Y,
        1280 - PREVIEW_X - WIDTH, PREVIEW_Y + HEIGHT, 1280 - PREVIEW_X);
    return maia_lcd_output_direct_end() == MAIA_OK && rc == MAIA_OK ? 0 : -1;
}

int camera_media_overlay(uint16_t *first, uint16_t *second, int restore) {
    _Static_assert(CAMERA_OVERLAY_HALF == WIDTH * HEIGHT / 2, "overlay size");
    uint16_t *lcd;
    if (!first || !second || first == second ||
        maia_lcd_output_direct_begin(&lcd) != MAIA_OK) return -1;
    const unsigned top = 1280 - PREVIEW_X - WIDTH;
    for (unsigned row = 0; row < WIDTH; ++row) {
        uint16_t *line = lcd + (top + row) * 720 + PREVIEW_Y;
        uint16_t *saved = (row < WIDTH / 2 ? first : second) + (row % (WIDTH / 2)) * HEIGHT;
        if (restore) memcpy(line, saved, HEIGHT * sizeof(*line));
        else memcpy(saved, line, HEIGHT * sizeof(*line));
    }
    maia_status_t rc = MAIA_OK;
    if (restore) {
        rc = maia_lcd_output_direct_flush(PREVIEW_Y, top, PREVIEW_Y + HEIGHT, top + WIDTH);
        for (unsigned row = 0; rc == MAIA_OK && row < WIDTH; ++row) {
            const uint16_t *line = lcd + (top + row) * 720 + PREVIEW_Y;
            const uint16_t *saved = (row < WIDTH / 2 ? first : second) +
                                    (row % (WIDTH / 2)) * HEIGHT;
            if (memcmp(line, saved, HEIGHT * sizeof(*line))) rc = MAIA_ERR_INVALID;
        }
    }
    return maia_lcd_output_direct_end() == MAIA_OK && rc == MAIA_OK ? 0 : -1;
}

int camera_media_show(const uint16_t *pixels) {
    return pixels ? show(pixels, NULL) : -1;
}

typedef struct clip {
    maia_avi_mjpeg_info_t info;
    uint32_t *sizes;
} clip_t;

static int header(maia_vfs_fd_t fd, const clip_t *clip) {
    uint8_t data[MAIA_AVI_HEADER_BYTES];
    return maia_avi_mjpeg_header(data, &clip->info) || seek_to(fd, 0) ||
           transfer(fd, data, sizeof(data), 1);
}

static int finish_clip(maia_vfs_fd_t fd, clip_t *clip) {
    uint8_t entry[32 * MAIA_AVI_INDEX_ENTRY_BYTES];
    maia_avi_index_header(entry, clip->info.frames);
    if (transfer(fd, entry, MAIA_AVI_INDEX_HEADER_BYTES, 1)) return -1;
    uint32_t offset = 4;
    for (unsigned i = 0; i < clip->info.frames; ++i) {
        unsigned slot = i % 32;
        maia_avi_index_entry(entry + slot * MAIA_AVI_INDEX_ENTRY_BYTES, offset, clip->sizes[i]);
        if ((slot == 31 || i + 1 == clip->info.frames) &&
            transfer(fd, entry, (slot + 1) * MAIA_AVI_INDEX_ENTRY_BYTES, 1)) return -1;
        offset += maia_avi_chunk_bytes(clip->sizes[i]);
    }
    return header(fd, clip);
}

static int finish_display(const camera_present_t *present, int *pending) {
    if (!*pending) return 0;
    unsigned elapsed = 0;
    *pending = 0;
    int rc = present->finish(&elapsed);
    stats.show_us += elapsed;
    return rc;
}

enum record_display { DISPLAY_DEFERRED, DISPLAY_PENDING, DISPLAY_REJECTED };

static int encode(maia_vfs_fd_t fd, maia_jpeg_encoder_t *encoder,
                  const uint16_t *frame, uint16_t gains[3], clip_t *clip, unsigned packed,
                  const camera_present_t *present, enum record_display *display) {
    uint8_t chunk[MAIA_AVI_CHUNK_HEADER_BYTES] = {0};
    uint32_t size = 0;
    unsigned scale = packed ? 1 : 2;
    const uint8_t *data = NULL;
    int software = present ? present->encode(frame,&data,&size) : 1;
    /* The native scan is complete before any bytes of this chunk are
     * committed, so a codec fault still permits indexing prior frames. */
    if (software < 0 || (!software && (!data || !size || size > MAX_JPEG))) return -2;
    if (!software) {
        maia_avi_chunk_header(chunk,size);
        /* DMA2D has finished encoding. The LCD worker borrows RGB565
         * while this task writes the separate, immutable JPEG scan. */
        if (display) *display = present->submit(frame) ? DISPLAY_REJECTED : DISPLAY_PENDING;
    }
    if (clip && transfer(fd,chunk,sizeof(chunk),1)) return -1;
    if (!software) {
        for (unsigned pos=0; pos<size;) {
            unsigned n = size-pos > 16384 ? 16384 : size-pos;
            if (write_jpeg(&fd,data+pos,n)) return -1;
            pos += n;
        }
    } else if (maia_jpeg_encode_rgb565_scaled(encoder, (const uint8_t *)frame, WIDTH * scale, HEIGHT * scale,
        WIDTH * scale * 2, clip && !packed, clip ? 80 : 85, gains, write_jpeg, &fd, &size) != MAIA_JPEG_OK ||
        !size) return -1;
    if (!clip) return 0;
    if (size > MAX_JPEG) return -1;
    if (software) {
        uint32_t start = MAIA_AVI_HEADER_BYTES + clip->info.movi_bytes;
        maia_avi_chunk_header(chunk,size);
        if (seek_to(fd,start) || transfer(fd,chunk,sizeof(chunk),1) ||
            seek_to(fd,start+sizeof(chunk)+size)) return -1;
    }
    uint8_t pad = 0;
    if ((size & 1U) && transfer(fd,&pad,1,1)) return -1;
    clip->sizes[clip->info.frames++] = size;
    clip->info.movi_bytes += maia_avi_chunk_bytes(size);
    if (size > clip->info.max_frame_bytes) clip->info.max_frame_bytes = size;
    return 0;
}

static void wait_until(uint64_t deadline) {
    uint64_t now = maia_time_us();
    if (deadline > now) maia_task_delay_ticks((uint32_t)((deadline - now + 999) / 1000));
}

static int capture(const char *path, unsigned seconds, unsigned fps, camera_grab_fn grab,
                   unsigned packed, camera_stop_fn stop, const camera_present_t *present) {
    if (!grab || seconds > MAX_SECONDS || fps > 30 || (!path && !seconds) ||
        (path && !suffix(path, seconds ? ".avi" : ".jpg"))) return -1;
    stats = (camera_video_stats_t){0};
    maia_vfs_fd_t fd = 0;
    maia_jpeg_encoder_t *encoder = NULL;
    uint32_t short_index[MAX_FRAMES];
    clip_t clip = {.info = {WIDTH, HEIGHT, 1000000, 0, 0, 0}, .sizes = short_index};
    int rollover = 0, interrupted = 0;
    int rc = -10;
    if (path) {
        if (!strncmp(path, "/sd/DCIM/", 9)) {
            maia_vfs_result_t mk = maia_vfs_mkdir("/sd/DCIM");
            if (mk != MAIA_VFS_OK && mk != MAIA_VFS_EXISTS) return -10;
        }
        maia_vfs_result_t opened = maia_vfs_open(path, MAIA_VFS_OPEN_CREATE_NEW |
                                                   MAIA_VFS_OPEN_WRITE, &fd);
        if (opened != MAIA_VFS_OK) return opened == MAIA_VFS_EXISTS ? -17 : -10;
        if (stop) {
            clip.sizes = malloc(CAMERA_SEGMENT_FRAMES * sizeof(*clip.sizes));
            if (!clip.sizes) { rc = -2; goto done; }
        }
        encoder = malloc(sizeof(*encoder));
        if (!encoder || (seconds && header(fd, &clip))) goto done;
    }
    uint64_t start = maia_time_us(), first = 0, last = 0;
    unsigned count = 0;
    uint16_t gains[3] = {256, 256, 256};
    do {
        uint64_t before = maia_time_us();
        const uint16_t *frame = grab();
        if (!frame) {
            if (stop && path && count) { interrupted = -7; break; }
            rc = -7;
            goto done;
        }
        last = maia_time_us();
        stats.grab_us += (unsigned)(last - before);
        unsigned prior_io = stats.io_us;
        if (!count) first = last;
        if (!count && !present) {
            uint32_t samples;
            unsigned scale = path && !packed ? 2 : 1;
            (void)maia_awb_grayworld_rgb565((const uint8_t *)frame,
                WIDTH * scale, HEIGHT * scale, WIDTH * scale * 2,
                2 * scale, gains, &samples);
        }
        enum record_display display = DISPLAY_DEFERRED;
        int display_failed = 0;
        if (path) {
            int encoded = encode(fd, encoder, frame, gains, seconds ? &clip : NULL,
                                 packed, present, stop && present ? &display : NULL);
            stats.codec_us += (unsigned)(maia_time_us() - last) - (stats.io_us - prior_io);
            /* Drain even on short or failed writes before returning staging.
             * A display error still permits finalizing the current JPEG. */
            int pending = display == DISPLAY_PENDING;
            display_failed = display == DISPLAY_REJECTED || finish_display(present, &pending);
            if (encoded == -2 && count) {
                interrupted = -10;
                break;
            }
            if (encoded) goto done;
            if (count) clip.info.us_per_frame = (uint32_t)((last-first)/count);
        } else {
            stats.codec_us += (unsigned)(maia_time_us() - last);
        }
        ++count;
        if (display_failed) { interrupted = -9; break; }
        if (!path || (stop && display == DISPLAY_DEFERRED)) {
            before = maia_time_us();
            unsigned elapsed;
            if (present ? (present->submit(frame) || present->finish(&elapsed))
                        : show(frame, gains)) {
                if (path) { interrupted = -9; break; }
                rc = -9;
                goto done;
            }
            stats.show_us += (unsigned)(maia_time_us() - before);
        }
        if (stop) {
            if (stop()) break;
            /* Keep the index bounded and leave room below the signed seek limit. */
            if (path && (count == CAMERA_SEGMENT_FRAMES || clip.info.movi_bytes >= (1U << 30))) {
                rollover = 1;
                break;
            }
            if (!path && count == 0x7fffffffU) break;
        }
        if (fps && seconds) {
            before = maia_time_us();
            wait_until(start + (uint64_t)count * 1000000 / fps);
            stats.wait_us += (unsigned)(maia_time_us() - before);
        }
    } while (stop || (seconds && count < MAX_FRAMES &&
             maia_time_us() - start < (uint64_t)seconds * 1000000));
    if (path && seconds) {
        if (finish_clip(fd, &clip)) goto done;
    }
    rc = seconds ? (int)count : 0;
done:
    if (clip.sizes != short_index) free(clip.sizes);
    free(encoder);
    if (path) {
        if (close_file(fd)) return -10;
        if (rc < 0) (void)maia_vfs_unlink(path);
    }
    if (rc > 0 && path) {
        stats.frames = count;
        stats.source_us = clip.info.us_per_frame;
        stats.total_ms = (unsigned)((maia_time_us() - start) / 1000);
    }
    if (rc > 0 && interrupted) return interrupted;
    return rc > 0 && rollover ? 0 : rc;
}

int camera_media_record_balanced(const char *path, unsigned seconds, unsigned fps,
                                 camera_grab_fn grab, camera_stop_fn stop,
                                 const camera_present_t *present) {
    if (!path || !seconds || !present || !present->encode ||
        !present->submit || !present->finish) return -1;
    return capture(path,seconds,fps,grab,1,stop,present);
}

int camera_media_preview(unsigned seconds, camera_grab_fn grab, camera_stop_fn stop,
                         const camera_present_t *present) {
    if (!present || !present->submit || !present->finish) return -1;
    return capture(NULL, stop ? 1 : seconds, 0, grab, 1, stop, present);
}

int camera_media_stream(const char *path, camera_grab_fn grab, camera_stop_fn stop) {
    if (!stop) return -1;
    return capture(path, 1, 0, grab, 1, stop, NULL);
}

int camera_media_capture(const char *path, unsigned seconds, unsigned fps, camera_grab_fn grab) {
    return capture(path, seconds, fps, grab, 0, NULL, NULL);
}

int camera_media_record_packed(const char *path, unsigned seconds, unsigned fps, camera_grab_fn grab) {
    if (!path || !seconds) return -1;
    return capture(path, seconds, fps, grab, 1, NULL, NULL);
}

typedef struct decoder {
    JDEC jpeg;
    uint32_t pool[2048];
    uint16_t *pixels;
    maia_vfs_fd_t fd;
    uint32_t left;
    const uint8_t *cursor;
} decoder_t;

static size_t input(JDEC *jd, uint8_t *dst, size_t n) {
    decoder_t *d = jd->device;
    if (n > d->left) n = d->left;
    if (dst) memcpy(dst, d->cursor, n);
    d->cursor += n;
    d->left -= (uint32_t)n;
    return n;
}

static int output(JDEC *jd, void *bitmap, JRECT *rect) {
    decoder_t *d = jd->device;
    const uint8_t *p = bitmap; /* LVGL's TJpgDec emits BGR888. */
    if (rect->right >= WIDTH || rect->bottom >= HEIGHT) return 0;
    for (unsigned y = rect->top; y <= rect->bottom; ++y)
        for (unsigned x = rect->left; x <= rect->right; ++x, p += 3)
            d->pixels[y * WIDTH + x] = (uint16_t)(((p[2] & 248U) << 8) |
                ((p[1] & 252U) << 3) | (p[0] >> 3));
    return 1;
}

static uint32_t le32(const uint8_t *p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* Accept the single stream layout written by this service. Bound every
 * decoder read by its chunk, including the final partial input block. */
int camera_media_play_until(const char *path, unsigned fps, uint16_t *scratch, unsigned bytes,
                            const camera_present_t *present, camera_stop_fn stop) {
    /* Reserve whole 16-line MCU rows for 4:2:0. The software decoder
     * writes only the visible 360 lines. Keep the compressed frame separate. */
    const unsigned offset_bytes = WIDTH * ((HEIGHT + 15U) & ~15U) * 2U;
    stats = (camera_video_stats_t){.playback = 1};
    if (bytes < offset_bytes || (present && (!present->submit || !present->finish))) return -1;
    int pending = 0;
    maia_vfs_info_t info;
    if (!path || !scratch || fps > 30 || !suffix(path, ".avi") ||
        maia_vfs_stat(path, &info) != MAIA_VFS_OK || info.is_directory) return -1;
    decoder_t *d = malloc(sizeof(*d));
    if (!d) return -2;
    if (maia_vfs_open(path, MAIA_VFS_OPEN_READ, &d->fd) != MAIA_VFS_OK) {
        free(d);
        return -3;
    }
    int rc = -4;
    uint64_t start = 0;
    uint8_t h[MAIA_AVI_HEADER_BYTES];
    if (transfer(d->fd, h, sizeof(h), 0) || memcmp(h, "RIFF", 4) ||
        le32(h + 4) != info.size - 8 || memcmp(h + 8, "AVI ", 4) ||
        memcmp(h + 220, "movi", 4) || le32(h + 64) != WIDTH || le32(h + 68) != HEIGHT)
        goto done;
    rc = -5;
    uint32_t count = le32(h + 48), period = fps ? 1000000 / fps : le32(h + 32);
    if (!count || count > CAMERA_SEGMENT_FRAMES || !period || period > 5000000) goto done;
    stats.source_us = le32(h + 32);
    uint32_t offset = sizeof(h);
    start = maia_time_us();
    for (unsigned i = 0; i < count; ++i) {
        rc = -6;
        if (seek_to(d->fd, offset) || transfer(d->fd, h, 8, 0) || memcmp(h, "00dc", 4)) goto done;
        d->left = le32(h + 4);
        if (!d->left || d->left > MAX_JPEG || d->left > bytes - offset_bytes) goto done;
        if (maia_avi_chunk_bytes(d->left) > info.size - offset) goto done;
        offset += maia_avi_chunk_bytes(d->left);
        if (offset > info.size) goto done;
        /* Large frames still fit the one-buffer path. Drain before changing
         * the layout, since the compressed input can overlap slot one. */
        if (present && bytes - offset_bytes - d->left < offset_bytes) {
            if (finish_display(present, &pending)) { rc = -8; goto done; }
            present = NULL;
        }
        unsigned slot = present ? i & 1U : 0;
        d->pixels = scratch + slot * (offset_bytes / sizeof(*scratch));
        uint8_t *compressed = (uint8_t *)scratch + (present ? 2U : 1U) * offset_bytes;
        d->cursor = compressed;
        for (unsigned pos = 0; pos < d->left;) {
            unsigned n = d->left - pos;
            if (n > 16384U) n = 16384U;
            if (transfer(d->fd, compressed + pos, n, 0)) goto done;
            pos += n;
        }
        uint64_t before = maia_time_us();
        int software = 1;
        if (present && present->decode) {
            /* Reading SD may overlap presentation. The JPEG engine and
             * display accelerator must never use DMA2D concurrently. */
            if (finish_display(present, &pending)) { rc = -8; goto done; }
            before = maia_time_us();
            software = present->decode(compressed,d->left,d->pixels);
            if (software < 0) { rc = -40; goto done; }
        }
        if (software) {
            JRESULT decoded = jd_prepare(&d->jpeg, input, d->pool, sizeof(d->pool), d);
            if (decoded != JDR_OK) { rc = -20 - (int)decoded; goto done; }
            if (d->jpeg.width != WIDTH || d->jpeg.height != HEIGHT) { rc = -7; goto done; }
            decoded = jd_decomp(&d->jpeg, output, 0);
            if (decoded != JDR_OK) { rc = -30 - (int)decoded; goto done; }
        }
        rc = -8;
        stats.codec_us += (unsigned)(maia_time_us() - before);
        if (finish_display(present, &pending)) goto done;
        before = maia_time_us();
        wait_until(start + (uint64_t)i * period);
        stats.wait_us += (unsigned)(maia_time_us() - before);
        if (present) {
            if (present->submit(d->pixels)) goto done;
            pending = 1;
        } else {
            before = maia_time_us();
            if (camera_media_show(d->pixels)) goto done;
            stats.show_us += (unsigned)(maia_time_us() - before);
        }
        if (stop && stop()) { rc = (int)i + 1; goto done; }
    }
    rc = -9;
    if ((uint64_t)offset + 8 + count * 16 != info.size || seek_to(d->fd, offset) ||
        transfer(d->fd, h, 8, 0) || memcmp(h, "idx1", 4) || le32(h + 4) != count * 16) goto done;
    rc = (int)count;
done:
    if (finish_display(present, &pending)) rc = -8;
    if (close_file(d->fd)) rc = -1;
    free(d);
    if (rc > 0) {
        stats.frames = (unsigned)rc;
        stats.total_ms = (unsigned)((maia_time_us() - start) / 1000);
    }
    return rc;
}

int camera_media_play(const char *path, unsigned fps, uint16_t *scratch, unsigned bytes,
                      const camera_present_t *present) {
    return camera_media_play_until(path, fps, scratch, bytes, present, NULL);
}
