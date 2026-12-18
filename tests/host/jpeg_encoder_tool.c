/* Host fixture tool for the native JPEG encoder: negative contract checks,
 * then writes <name>.rgb565 + <name>.jpg pairs for jpeg_encoder_test.py. */
#include <maia/services/avi_mjpeg.h>
#include <maia/services/jpeg_encoder.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static maia_jpeg_encoder_t g_encoder;

static int write_file(void *context, const uint8_t *data, uint32_t length) {
    return fwrite(data, 1U, length, (FILE *)context) == length ? 0 : -1;
}

static int fail_after(void *context, const uint8_t *data, uint32_t length) {
    (void)data;
    uint32_t *budget = (uint32_t *)context;
    if (*budget < length) return -1;
    *budget -= length;
    return 0;
}

typedef struct memory_sink {
    uint8_t *data;
    uint32_t used;
    uint32_t capacity;
} memory_sink_t;

static int write_memory(void *context, const uint8_t *data, uint32_t length) {
    memory_sink_t *sink = (memory_sink_t *)context;
    if (sink->capacity - sink->used < length) return -1;
    memcpy(sink->data + sink->used, data, length);
    sink->used += length;
    return 0;
}

static uint16_t rgb565(uint32_t r, uint32_t g, uint32_t b) {
    return (uint16_t)(((r >> 3U) << 11U) | ((g >> 2U) << 5U) | (b >> 3U));
}

/* Writes `expected` (or `pixels` when NULL) as the reference .rgb565 and the
 * encoding of `pixels` with `gain_q8` as the .jpg. */
static int emit_scaled(const char *dir, const char *name,
                       const uint8_t *pixels, const uint8_t *expected,
                       uint32_t width, uint32_t height, uint32_t stride,
                       uint32_t shift, uint32_t quality,
                       const uint16_t gain_q8[3]) {
    const uint8_t *reference = expected != NULL ? expected : pixels;
    const uint32_t out_width = width >> shift;
    const uint32_t out_height = height >> shift;
    const uint32_t reference_stride = expected != NULL ? out_width * 2U : stride;
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.rgb565", dir, name);
    FILE *raw = fopen(path, "wb");
    if (raw == NULL) return 0;
    for (uint32_t y = 0U; y < out_height; ++y) {
        fwrite(reference + (size_t)y * reference_stride, 1U,
               (size_t)out_width * 2U, raw);
    }
    fclose(raw);
    snprintf(path, sizeof(path), "%s/%s.jpg", dir, name);
    FILE *jpg = fopen(path, "wb");
    if (jpg == NULL) return 0;
    uint32_t bytes = 0U;
    maia_jpeg_result_t result = maia_jpeg_encode_rgb565_scaled(
        &g_encoder, pixels, width, height, stride, shift, quality, gain_q8,
        write_file, jpg, &bytes);
    long size = ftell(jpg);
    fclose(jpg);
    if (result != MAIA_JPEG_OK || size != (long)bytes) {
        fprintf(stderr, "%s: result=%d bytes=%u size=%ld\n", name,
                (int)result, bytes, size);
        return 0;
    }
    printf("%s %ux%u q%u %u bytes\n", name, out_width, out_height, quality,
           bytes);
    return 1;
}

static int emit_gain(const char *dir, const char *name, const uint8_t *pixels,
                     const uint8_t *expected, uint32_t width, uint32_t height,
                     uint32_t stride, uint32_t quality,
                     const uint16_t gain_q8[3]) {
    return emit_scaled(dir, name, pixels, expected, width, height, stride, 0U,
                       quality, gain_q8);
}

static int emit(const char *dir, const char *name, const uint8_t *pixels,
                uint32_t width, uint32_t height, uint32_t stride,
                uint32_t quality) {
    return emit_gain(dir, name, pixels, NULL, width, height, stride, quality,
                     NULL);
}

static void fill(uint8_t *frame, uint32_t count, uint16_t value) {
    for (uint32_t i = 0U; i < count; ++i) {
        frame[i * 2U] = (uint8_t)value;
        frame[i * 2U + 1U] = (uint8_t)(value >> 8U);
    }
}

#define CLIP_FRAMES 6U

static int emit_clip(const char *dir, uint8_t *frame, uint32_t width,
                     uint32_t height, uint32_t stride) {
    char path[512];
    snprintf(path, sizeof(path), "%s/clip.avi", dir);
    FILE *avi = fopen(path, "wb");
    if (avi == NULL) return 0;
    static uint8_t jpeg[256U * 1024U];
    uint8_t header[MAIA_AVI_HEADER_BYTES];
    uint32_t sizes[CLIP_FRAMES];
    uint32_t movi = 0U, largest = 0U, odd = 0U;
    fwrite(header, 1U, sizeof(header), avi); /* rewritten below */
    for (uint32_t f = 0U; f < CLIP_FRAMES; ++f) {
        memory_sink_t sink = {jpeg, 0U, sizeof(jpeg)};
        /* Roll the frame one row of 2x2 blocks per step for visible motion. */
        if (f != 0U) {
            memmove(frame + stride * 2U * 4U, frame,
                    (size_t)stride * (height - 8U));
        }
        if (maia_jpeg_encode_rgb565_scaled(&g_encoder, frame, width, height,
                                           stride, 1U, 75U + f, NULL,
                                           write_memory, &sink, &sizes[f]) !=
            MAIA_JPEG_OK) {
            return 0;
        }
        uint8_t chunk[MAIA_AVI_CHUNK_HEADER_BYTES];
        maia_avi_chunk_header(chunk, sizes[f]);
        fwrite(chunk, 1U, sizeof(chunk), avi);
        fwrite(jpeg, 1U, sizes[f], avi);
        if (sizes[f] & 1U) {
            fputc(0, avi);
            ++odd;
        }
        movi += maia_avi_chunk_bytes(sizes[f]);
        if (sizes[f] > largest) largest = sizes[f];
    }
    uint8_t index[MAIA_AVI_INDEX_ENTRY_BYTES];
    maia_avi_index_header(index, CLIP_FRAMES);
    fwrite(index, 1U, MAIA_AVI_INDEX_HEADER_BYTES, avi);
    uint32_t offset = 4U;
    for (uint32_t f = 0U; f < CLIP_FRAMES; ++f) {
        maia_avi_index_entry(index, offset, sizes[f]);
        fwrite(index, 1U, sizeof(index), avi);
        offset += maia_avi_chunk_bytes(sizes[f]);
    }
    maia_avi_mjpeg_info_t info = {width / 2U, height / 2U, 200000U,
                                  CLIP_FRAMES, movi, largest};
    maia_avi_mjpeg_info_t bad = info;
    bad.us_per_frame = 0U;
    int header_ok = maia_avi_mjpeg_header(header, &bad) != 0 &&
                    maia_avi_mjpeg_header(header, &info) == 0;
    long end = ftell(avi);
    fseek(avi, 0L, SEEK_SET);
    fwrite(header, 1U, sizeof(header), avi);
    fclose(avi);
    printf("clip.avi %u frames %ld bytes odd=%u\n", CLIP_FRAMES, end, odd);
    return header_ok && odd != 0U;
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s <output-dir>\n", argv[0]);
        return 2;
    }
    const char *dir = argv[1];
    const uint32_t width = 1280U;
    const uint32_t height = 720U;
    const uint32_t stride = width * 2U;
    uint8_t *frame = calloc((size_t)stride, height);
    if (frame == NULL) return 1;

    /* Negative contract checks. */
    uint32_t bytes = 123U;
    if (maia_jpeg_encode_rgb565(&g_encoder, frame, 0U, 8U, 16U, 85U,
                                write_file, stdout, &bytes) !=
            MAIA_JPEG_INVALID ||
        bytes != 0U ||
        maia_jpeg_encode_rgb565(&g_encoder, frame, 8U, 8U, 14U, 85U,
                                write_file, stdout, NULL) !=
            MAIA_JPEG_INVALID ||
        maia_jpeg_encode_rgb565(&g_encoder, frame, 8U, 8U, 16U, 0U,
                                write_file, stdout, NULL) !=
            MAIA_JPEG_INVALID ||
        maia_jpeg_encode_rgb565(&g_encoder, frame, 8U, 8U, 16U, 101U,
                                write_file, stdout, NULL) !=
            MAIA_JPEG_INVALID ||
        maia_jpeg_encode_rgb565(&g_encoder, frame, 8U, 8U, 16U, 85U, NULL,
                                NULL, NULL) != MAIA_JPEG_INVALID) {
        fprintf(stderr, "invalid-argument contract failed\n");
        return 1;
    }
    static const uint16_t zero_gain[3] = {256U, 0U, 256U};
    static const uint16_t big_gain[3] = {256U, 256U,
                                         MAIA_JPEG_GAIN_MAX_Q8 + 1U};
    if (maia_jpeg_encode_rgb565_gain(&g_encoder, frame, 8U, 8U, 16U, 85U,
                                     zero_gain, write_file, stdout, NULL) !=
            MAIA_JPEG_INVALID ||
        maia_jpeg_encode_rgb565_gain(&g_encoder, frame, 8U, 8U, 16U, 85U,
                                     big_gain, write_file, stdout, NULL) !=
            MAIA_JPEG_INVALID) {
        fprintf(stderr, "invalid-gain contract failed\n");
        return 1;
    }
    if (maia_jpeg_encode_rgb565_scaled(&g_encoder, frame, 8U, 8U, 16U, 2U,
                                       85U, NULL, write_file, stdout, NULL) !=
            MAIA_JPEG_INVALID ||
        maia_jpeg_encode_rgb565_scaled(&g_encoder, frame, 1U, 8U, 16U, 1U,
                                       85U, NULL, write_file, stdout, NULL) !=
            MAIA_JPEG_INVALID) {
        fprintf(stderr, "invalid-scale contract failed\n");
        return 1;
    }
    uint32_t budget = 100U;
    bytes = 7U;
    if (maia_jpeg_encode_rgb565(&g_encoder, frame, width, height, stride, 85U,
                                fail_after, &budget, &bytes) !=
            MAIA_JPEG_WRITE_FAILED ||
        bytes != 0U) {
        fprintf(stderr, "write-failure contract failed\n");
        return 1;
    }

    /* Smooth gradients plus colour bars, as a camera-like 1280x720 frame. */
    for (uint32_t y = 0U; y < height; ++y) {
        for (uint32_t x = 0U; x < width; ++x) {
            uint16_t v;
            if (y < height / 2U) {
                v = rgb565(x * 255U / (width - 1U), y * 255U / (height / 2U),
                           255U - x * 255U / (width - 1U));
            } else {
                static const uint32_t bars[8][3] = {
                    {255, 255, 255}, {255, 255, 0}, {0, 255, 255},
                    {0, 255, 0},     {255, 0, 255}, {255, 0, 0},
                    {0, 0, 255},     {0, 0, 0},
                };
                const uint32_t *c = bars[x * 8U / width];
                v = rgb565(c[0], c[1], c[2]);
            }
            frame[(size_t)y * stride + x * 2U] = (uint8_t)v;
            frame[(size_t)y * stride + x * 2U + 1U] = (uint8_t)(v >> 8U);
        }
    }
    int ok = emit(dir, "bars_q85", frame, width, height, stride, 85U);

    /* Half scale must decode as the 2x2 box average of the source. */
    if (ok) {
        uint8_t *half = malloc((size_t)width * height / 2U);
        if (half == NULL) return 1;
        for (uint32_t y = 0U; y < height / 2U; ++y) {
            for (uint32_t x = 0U; x < width / 2U; ++x) {
                uint32_t sum[3] = {0U, 0U, 0U};
                for (uint32_t s = 0U; s < 4U; ++s) {
                    const uint8_t *p = frame +
                                       (size_t)(y * 2U + (s >> 1U)) * stride +
                                       (size_t)(x * 2U + (s & 1U)) * 2U;
                    uint32_t v = (uint32_t)p[0] | ((uint32_t)p[1] << 8U);
                    uint32_t r = (v >> 11U) & 31U, g = (v >> 5U) & 63U,
                             b = v & 31U;
                    sum[0] += (r << 3U) | (r >> 2U);
                    sum[1] += (g << 2U) | (g >> 4U);
                    sum[2] += (b << 3U) | (b >> 2U);
                }
                uint16_t v = rgb565((sum[0] + 2U) / 4U, (sum[1] + 2U) / 4U,
                                    (sum[2] + 2U) / 4U);
                half[(size_t)y * width + x * 2U] = (uint8_t)v;
                half[(size_t)y * width + x * 2U + 1U] = (uint8_t)(v >> 8U);
            }
        }
        ok = emit_scaled(dir, "half_q85", frame, half, width, height, stride,
                         1U, 85U, NULL);
        free(half);
    }

    /* Motion-JPEG AVI of shifting bars at half scale, with odd-length JPEGs
     * exercising the RIFF pad byte. */
    if (ok) ok = emit_clip(dir, frame, width, height, stride);

    /* Uniform primaries check channel order and packing. */
    static const struct {
        const char *name;
        uint16_t value;
    } solids[] = {{"red_q85", 0xF800U}, {"green_q85", 0x07E0U},
                  {"blue_q85", 0x001FU}};
    for (unsigned s = 0U; s < 3U && ok; ++s) {
        for (uint32_t i = 0U; i < 64U * 48U; ++i) {
            frame[i * 2U] = (uint8_t)solids[s].value;
            frame[i * 2U + 1U] = (uint8_t)(solids[s].value >> 8U);
        }
        ok = emit(dir, solids[s].name, frame, 64U, 48U, 128U, 85U);
    }

    /* Green-cast grey (R 49, G 101, B 57) with white-balance gains must
     * decode as neutral grey; the source frame stays unmodified. */
    if (ok) {
        static const uint16_t gains[3] = {528U, 256U, 454U};
        uint8_t *neutral = malloc(64U * 48U * 2U);
        if (neutral == NULL) return 1;
        fill(frame, 64U * 48U, rgb565(49U, 101U, 57U));
        fill(neutral, 64U * 48U, rgb565(101U, 101U, 101U));
        ok = emit_gain(dir, "awb_q85", frame, neutral, 64U, 48U, 128U, 85U,
                       gains) &&
             frame[0] == (uint8_t)rgb565(49U, 101U, 57U);
        free(neutral);
    }

    /* Odd size, padded stride and random noise at q100 exercise partial
     * MCUs and the large-magnitude Huffman categories. */
    uint32_t seed = 0x12345678U;
    for (size_t i = 0U; i < (size_t)stride * height; ++i) {
        seed = seed * 1664525U + 1013904223U;
        frame[i] = (uint8_t)(seed >> 24U);
    }
    if (ok) ok = emit(dir, "noise_q100", frame, 37U, 23U, 80U, 100U);
    if (ok) ok = emit(dir, "noise_q10", frame, 37U, 23U, 80U, 10U);
    free(frame);
    return ok ? 0 : 1;
}
