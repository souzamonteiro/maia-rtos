#ifndef MAIA_SERVICES_IMAGE_AWB_H
#define MAIA_SERVICES_IMAGE_AWB_H

/* Gray-world automatic white balance estimate for RGB565 frames. */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MAIA_AWB_GAIN_MIN_Q8 64U    /* 0.25 */
#define MAIA_AWB_GAIN_MAX_Q8 1024U  /* 4.0, equals MAIA_JPEG_GAIN_MAX_Q8 */

typedef enum maia_awb_result {
    MAIA_AWB_OK = 0,
    MAIA_AWB_INVALID = -1,
    MAIA_AWB_NO_SAMPLES = -2
} maia_awb_result_t;

/*
 * Estimates Q8 (256 = 1.0) R, G, B gains that equalise the mean of each
 * channel to the green mean, sampling every `step`-th pixel in x and y of
 * little-endian RGB565 data. Pixels with any channel >= 248 (clipped) or
 * all channels < 8 (noise floor) are ignored. Gains are clamped to
 * [MAIA_AWB_GAIN_MIN_Q8, MAIA_AWB_GAIN_MAX_Q8]; green is always 256.
 * `samples_out` (optional) receives the number of pixels used. Reads only;
 * any thread, reentrant. Errors: MAIA_AWB_INVALID for bad arguments
 * (gain_q8 is then unchanged), MAIA_AWB_NO_SAMPLES when no pixel qualified
 * (gain_q8 is set to unity).
 */
maia_awb_result_t maia_awb_grayworld_rgb565(const uint8_t *pixels,
                                            uint32_t width, uint32_t height,
                                            uint32_t stride_bytes,
                                            uint32_t step,
                                            uint16_t gain_q8[3],
                                            uint32_t *samples_out);

#ifdef __cplusplus
}
#endif

#endif
