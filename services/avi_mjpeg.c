/* Motion-JPEG AVI byte builders. Layout per Microsoft "AVI RIFF File
 * Reference" (AVIMAINHEADER, AVISTREAMHEADER, BITMAPINFOHEADER, idx1). */
#include <maia/services/avi_mjpeg.h>

#include <stddef.h>

#define AVIF_HASINDEX 0x00000010U
#define AVIIF_KEYFRAME 0x00000010U

static uint8_t *put32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8U);
    p[2] = (uint8_t)(v >> 16U);
    p[3] = (uint8_t)(v >> 24U);
    return p + 4;
}

static uint8_t *put16(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8U);
    return p + 2;
}

static uint8_t *fourcc(uint8_t *p, const char *s) {
    for (unsigned i = 0U; i < 4U; ++i) p[i] = (uint8_t)s[i];
    return p + 4;
}

uint32_t maia_avi_chunk_bytes(uint32_t jpeg_bytes) {
    return MAIA_AVI_CHUNK_HEADER_BYTES + jpeg_bytes + (jpeg_bytes & 1U);
}

int maia_avi_mjpeg_header(uint8_t out[MAIA_AVI_HEADER_BYTES],
                          const maia_avi_mjpeg_info_t *info) {
    if (out == NULL || info == NULL || info->width == 0U ||
        info->width > 65535U || info->height == 0U ||
        info->height > 65535U || info->us_per_frame == 0U ||
        info->frames > MAIA_AVI_MAX_FRAMES) {
        return -1;
    }
    uint64_t file = (uint64_t)MAIA_AVI_HEADER_BYTES + info->movi_bytes +
                    MAIA_AVI_INDEX_HEADER_BYTES +
                    (uint64_t)info->frames * MAIA_AVI_INDEX_ENTRY_BYTES;
    if (file - 8U > UINT32_MAX) return -1;
    uint32_t image = info->width * info->height * 3U;
    uint32_t rate = (uint32_t)(((uint64_t)info->max_frame_bytes * 1000000U +
                                info->us_per_frame - 1U) /
                               info->us_per_frame);
    uint8_t *p = out;
    p = fourcc(p, "RIFF");
    p = put32(p, (uint32_t)(file - 8U));
    p = fourcc(p, "AVI ");
    p = fourcc(p, "LIST");
    p = put32(p, 192U);
    p = fourcc(p, "hdrl");
    p = fourcc(p, "avih");
    p = put32(p, 56U);
    p = put32(p, info->us_per_frame);
    p = put32(p, rate);
    p = put32(p, 0U);              /* padding granularity */
    p = put32(p, AVIF_HASINDEX);
    p = put32(p, info->frames);
    p = put32(p, 0U);              /* initial frames */
    p = put32(p, 1U);              /* streams */
    p = put32(p, info->max_frame_bytes);
    p = put32(p, info->width);
    p = put32(p, info->height);
    for (unsigned i = 0U; i < 4U; ++i) p = put32(p, 0U);
    p = fourcc(p, "LIST");
    p = put32(p, 116U);
    p = fourcc(p, "strl");
    p = fourcc(p, "strh");
    p = put32(p, 56U);
    p = fourcc(p, "vids");
    p = fourcc(p, "MJPG");
    p = put32(p, 0U);              /* flags */
    p = put16(p, 0U);              /* priority */
    p = put16(p, 0U);              /* language */
    p = put32(p, 0U);              /* initial frames */
    p = put32(p, info->us_per_frame); /* scale: rate/scale = frames/s */
    p = put32(p, 1000000U);        /* rate */
    p = put32(p, 0U);              /* start */
    p = put32(p, info->frames);    /* length */
    p = put32(p, info->max_frame_bytes);
    p = put32(p, 0xFFFFFFFFU);     /* quality: default */
    p = put32(p, 0U);              /* sample size: variable */
    p = put16(p, 0U);
    p = put16(p, 0U);
    p = put16(p, info->width);
    p = put16(p, info->height);
    p = fourcc(p, "strf");
    p = put32(p, 40U);
    p = put32(p, 40U);             /* biSize */
    p = put32(p, info->width);
    p = put32(p, info->height);
    p = put16(p, 1U);              /* planes */
    p = put16(p, 24U);             /* bit count */
    p = fourcc(p, "MJPG");
    p = put32(p, image);
    for (unsigned i = 0U; i < 4U; ++i) p = put32(p, 0U);
    p = fourcc(p, "LIST");
    p = put32(p, 4U + info->movi_bytes);
    p = fourcc(p, "movi");
    return p == out + MAIA_AVI_HEADER_BYTES ? 0 : -1;
}

void maia_avi_chunk_header(uint8_t out[MAIA_AVI_CHUNK_HEADER_BYTES],
                           uint32_t jpeg_bytes) {
    put32(fourcc(out, "00dc"), jpeg_bytes);
}

void maia_avi_index_header(uint8_t out[MAIA_AVI_INDEX_HEADER_BYTES],
                           uint32_t frames) {
    put32(fourcc(out, "idx1"), frames * MAIA_AVI_INDEX_ENTRY_BYTES);
}

void maia_avi_index_entry(uint8_t out[MAIA_AVI_INDEX_ENTRY_BYTES],
                          uint32_t movi_offset, uint32_t jpeg_bytes) {
    uint8_t *p = fourcc(out, "00dc");
    p = put32(p, AVIIF_KEYFRAME);
    p = put32(p, movi_offset);
    put32(p, jpeg_bytes);
}
