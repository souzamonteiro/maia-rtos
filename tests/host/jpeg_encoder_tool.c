/* Host fixture tool for the native JPEG encoder: negative contract checks,
 * then writes <name>.rgb565 + <name>.jpg pairs for jpeg_encoder_test.py. */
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

static uint16_t rgb565(uint32_t r, uint32_t g, uint32_t b) {
    return (uint16_t)(((r >> 3U) << 11U) | ((g >> 2U) << 5U) | (b >> 3U));
}

/* Writes `expected` (or `pixels` when NULL) as the reference .rgb565 and the
 * encoding of `pixels` with `gain_q8` as the .jpg. */
static int emit_gain(const char *dir, const char *name, const uint8_t *pixels,
                     const uint8_t *expected, uint32_t width, uint32_t height,
                     uint32_t stride, uint32_t quality,
                     const uint16_t gain_q8[3]) {
    const uint8_t *reference = expected != NULL ? expected : pixels;
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.rgb565", dir, name);
    FILE *raw = fopen(path, "wb");
    if (raw == NULL) return 0;
    for (uint32_t y = 0U; y < height; ++y) {
        fwrite(reference + (size_t)y * stride, 1U, (size_t)width * 2U, raw);
    }
    fclose(raw);
    snprintf(path, sizeof(path), "%s/%s.jpg", dir, name);
    FILE *jpg = fopen(path, "wb");
    if (jpg == NULL) return 0;
    uint32_t bytes = 0U;
    maia_jpeg_result_t result = maia_jpeg_encode_rgb565_gain(
        &g_encoder, pixels, width, height, stride, quality, gain_q8,
        write_file, jpg, &bytes);
    long size = ftell(jpg);
    fclose(jpg);
    if (result != MAIA_JPEG_OK || size != (long)bytes) {
        fprintf(stderr, "%s: result=%d bytes=%u size=%ld\n", name,
                (int)result, bytes, size);
        return 0;
    }
    printf("%s %ux%u q%u %u bytes\n", name, width, height, quality, bytes);
    return 1;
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
