#include "maia/services/image_awb.h"

#include <stddef.h>

static uint16_t awb_gain(uint64_t reference, uint64_t channel) {
    uint64_t gain = channel == 0U ? MAIA_AWB_GAIN_MAX_Q8
                                  : (reference * 256U + channel / 2U) / channel;
    if (gain < MAIA_AWB_GAIN_MIN_Q8) gain = MAIA_AWB_GAIN_MIN_Q8;
    if (gain > MAIA_AWB_GAIN_MAX_Q8) gain = MAIA_AWB_GAIN_MAX_Q8;
    return (uint16_t)gain;
}

maia_awb_result_t maia_awb_grayworld_rgb565(const uint8_t *pixels,
                                            uint32_t width, uint32_t height,
                                            uint32_t stride_bytes,
                                            uint32_t step,
                                            uint16_t gain_q8[3],
                                            uint32_t *samples_out) {
    if (samples_out != NULL) *samples_out = 0U;
    if (pixels == NULL || gain_q8 == NULL || width == 0U || height == 0U ||
        stride_bytes / 2U < width || step == 0U) {
        return MAIA_AWB_INVALID;
    }
    uint64_t sum[3] = {0U, 0U, 0U};
    uint32_t samples = 0U;
    for (uint32_t y = 0U; y < height; y += step) {
        const uint8_t *row = pixels + (size_t)y * stride_bytes;
        for (uint32_t x = 0U; x < width; x += step) {
            uint32_t v = (uint32_t)row[x * 2U] | ((uint32_t)row[x * 2U + 1U] << 8U);
            uint32_t r5 = (v >> 11U) & 0x1FU;
            uint32_t g6 = (v >> 5U) & 0x3FU;
            uint32_t b5 = v & 0x1FU;
            uint32_t r = (r5 << 3U) | (r5 >> 2U);
            uint32_t g = (g6 << 2U) | (g6 >> 4U);
            uint32_t b = (b5 << 3U) | (b5 >> 2U);
            if (r >= 248U || g >= 248U || b >= 248U) continue;
            if (r < 8U && g < 8U && b < 8U) continue;
            sum[0] += r;
            sum[1] += g;
            sum[2] += b;
            ++samples;
        }
    }
    if (samples_out != NULL) *samples_out = samples;
    if (samples == 0U) {
        gain_q8[0] = gain_q8[1] = gain_q8[2] = 256U;
        return MAIA_AWB_NO_SAMPLES;
    }
    gain_q8[0] = awb_gain(sum[1], sum[0]);
    gain_q8[1] = 256U;
    gain_q8[2] = awb_gain(sum[1], sum[2]);
    return MAIA_AWB_OK;
}
