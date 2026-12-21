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

static int transfer(maia_vfs_fd_t fd, void *buf, uint32_t n, int writing) {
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

typedef struct clip {
    maia_avi_mjpeg_info_t info;
    uint32_t sizes[MAX_FRAMES];
} clip_t;

static int header(maia_vfs_fd_t fd, const clip_t *clip) {
    uint8_t data[MAIA_AVI_HEADER_BYTES];
    return maia_avi_mjpeg_header(data, &clip->info) || seek_to(fd, 0) ||
           transfer(fd, data, sizeof(data), 1);
}

static int finish_clip(maia_vfs_fd_t fd, clip_t *clip) {
    uint8_t entry[MAIA_AVI_INDEX_ENTRY_BYTES];
    maia_avi_index_header(entry, clip->info.frames);
    if (transfer(fd, entry, MAIA_AVI_INDEX_HEADER_BYTES, 1)) return -1;
    uint32_t offset = 4;
    for (unsigned i = 0; i < clip->info.frames; ++i) {
        maia_avi_index_entry(entry, offset, clip->sizes[i]);
        if (transfer(fd, entry, sizeof(entry), 1)) return -1;
        offset += maia_avi_chunk_bytes(clip->sizes[i]);
    }
    return header(fd, clip);
}

static int encode(maia_vfs_fd_t fd, maia_jpeg_encoder_t *encoder,
                  const uint16_t *frame, uint16_t gains[3], clip_t *clip) {
    uint8_t chunk[MAIA_AVI_CHUNK_HEADER_BYTES] = {0};
    if (clip && transfer(fd, chunk, sizeof(chunk), 1)) return -1;
    uint32_t size = 0;
    if (maia_jpeg_encode_rgb565_scaled(encoder, (const uint8_t *)frame, 1280, 720,
        2560, clip ? 1 : 0, clip ? 80 : 85, gains, write_jpeg, &fd, &size) != MAIA_JPEG_OK ||
        !size) return -1;
    if (!clip) return 0;
    if (size > MAX_JPEG) return -1;
    uint32_t start = MAIA_AVI_HEADER_BYTES + clip->info.movi_bytes;
    maia_avi_chunk_header(chunk, size);
    uint8_t pad = 0;
    if (seek_to(fd, start) || transfer(fd, chunk, sizeof(chunk), 1) ||
        seek_to(fd, start + sizeof(chunk) + size) ||
        ((size & 1U) && transfer(fd, &pad, 1, 1))) return -1;
    clip->sizes[clip->info.frames++] = size;
    clip->info.movi_bytes += maia_avi_chunk_bytes(size);
    if (size > clip->info.max_frame_bytes) clip->info.max_frame_bytes = size;
    return 0;
}

static void wait_until(uint64_t deadline) {
    uint64_t now = maia_time_us();
    if (deadline > now) maia_task_delay_ticks((uint32_t)((deadline - now + 999) / 1000));
}

int camera_media_capture(const char *path, unsigned seconds, unsigned fps, camera_grab_fn grab) {
    if (!grab || seconds > MAX_SECONDS || fps > 30 || (!path && !seconds) ||
        (path && !suffix(path, seconds ? ".avi" : ".jpg"))) return -1;
    maia_vfs_fd_t fd = 0;
    maia_jpeg_encoder_t *encoder = NULL;
    clip_t clip = {.info = {WIDTH, HEIGHT, 1000000, 0, 0, 0}};
    int rc = -10;
    if (path) {
        if (!strncmp(path, "/sd/DCIM/", 9)) {
            maia_vfs_result_t mk = maia_vfs_mkdir("/sd/DCIM");
            if (mk != MAIA_VFS_OK && mk != MAIA_VFS_EXISTS) return -10;
        }
        maia_vfs_result_t opened = maia_vfs_open(path, MAIA_VFS_OPEN_CREATE_NEW |
                                                   MAIA_VFS_OPEN_WRITE, &fd);
        if (opened != MAIA_VFS_OK) return opened == MAIA_VFS_EXISTS ? -17 : -10;
        encoder = malloc(sizeof(*encoder));
        if (!encoder || (seconds && header(fd, &clip))) goto done;
    }
    uint64_t start = maia_time_us(), first = 0, last = 0;
    unsigned count = 0;
    uint16_t gains[3] = {256, 256, 256};
    do {
        const uint16_t *frame = grab();
        if (!frame) { rc = -7; goto done; }
        last = maia_time_us();
        if (!count) {
            first = last;
            uint32_t samples;
            unsigned scale = path ? 2 : 1;
            (void)maia_awb_grayworld_rgb565((const uint8_t *)frame,
                WIDTH * scale, HEIGHT * scale, WIDTH * scale * 2,
                2 * scale, gains, &samples);
        }
        if (path && encode(fd, encoder, frame, gains, seconds ? &clip : NULL)) goto done;
        if (!path && show(frame, gains)) { rc = -9; goto done; }
        ++count;
        if (fps && seconds) wait_until(start + (uint64_t)count * 1000000 / fps);
    } while (seconds && count < MAX_FRAMES &&
             maia_time_us() - start < (uint64_t)seconds * 1000000);
    if (path && seconds) {
        if (count > 1) clip.info.us_per_frame = (uint32_t)((last - first) / (count - 1));
        if (finish_clip(fd, &clip)) goto done;
    }
    rc = seconds ? (int)count : 0;
done:
    free(encoder);
    if (path) {
        if (close_file(fd)) return -10;
        if (rc < 0) (void)maia_vfs_unlink(path);
    }
    return rc;
}

typedef struct decoder {
    JDEC jpeg;
    uint32_t pool[2048];
    uint16_t *pixels;
    maia_vfs_fd_t fd;
    uint32_t left;
} decoder_t;

static size_t input(JDEC *jd, uint8_t *dst, size_t n) {
    decoder_t *d = jd->device;
    if (n > d->left) n = d->left;
    uint8_t skip[64];
    size_t used = 0;
    while (used < n) {
        size_t len = n - used;
        if (!dst && len > sizeof(skip)) len = sizeof(skip);
        if (transfer(d->fd, dst ? dst + used : skip, (uint32_t)len, 0)) return 0;
        used += len;
    }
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
int camera_media_play(const char *path, unsigned fps, uint16_t *scratch) {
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
    uint8_t h[MAIA_AVI_HEADER_BYTES];
    if (transfer(d->fd, h, sizeof(h), 0) || memcmp(h, "RIFF", 4) ||
        le32(h + 4) != info.size - 8 || memcmp(h + 8, "AVI ", 4) ||
        memcmp(h + 220, "movi", 4) || le32(h + 64) != WIDTH || le32(h + 68) != HEIGHT)
        goto done;
    rc = -5;
    uint32_t count = le32(h + 48), period = fps ? 1000000 / fps : le32(h + 32);
    if (!count || count > MAX_FRAMES || !period || period > 5000000) goto done;
    uint32_t offset = sizeof(h);
    uint64_t start = maia_time_us();
    d->pixels = scratch;
    for (unsigned i = 0; i < count; ++i) {
        rc = -6;
        if (seek_to(d->fd, offset) || transfer(d->fd, h, 8, 0) || memcmp(h, "00dc", 4)) goto done;
        d->left = le32(h + 4);
        if (!d->left || d->left > MAX_JPEG) goto done;
        offset += maia_avi_chunk_bytes(d->left);
        if (offset > info.size) goto done;
        JRESULT decoded = jd_prepare(&d->jpeg, input, d->pool, sizeof(d->pool), d);
        if (decoded != JDR_OK) { rc = -20 - (int)decoded; goto done; }
        if (d->jpeg.width != WIDTH || d->jpeg.height != HEIGHT) { rc = -7; goto done; }
        decoded = jd_decomp(&d->jpeg, output, 0);
        if (decoded != JDR_OK) { rc = -30 - (int)decoded; goto done; }
        rc = -8;
        wait_until(start + (uint64_t)i * period);
        if (show(scratch, NULL)) goto done;
    }
    rc = -9;
    if (offset + 8 + count * 16 != info.size || seek_to(d->fd, offset) ||
        transfer(d->fd, h, 8, 0) || memcmp(h, "idx1", 4) || le32(h + 4) != count * 16) goto done;
    rc = (int)count;
done:
    if (close_file(d->fd)) rc = -1;
    free(d);
    return rc;
}
