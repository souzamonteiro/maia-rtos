#ifndef MAIA_SERVICES_JPEG_ENCODER_H
#define MAIA_SERVICES_JPEG_ENCODER_H

/* Baseline (ITU-T T.81 sequential, Huffman) JPEG encoder for RGB565 frames.
 * Pure integer code, no heap and no FPU use, so it may run in any task.
 * Output is JFIF, YCbCr 4:2:0, standard Annex K tables scaled by quality. */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Check the fixed MaiaRTOS JFIF profile for accelerated 640x360 playback.
 * On success return 1 and copy both quantization tables in natural order.
 * This does not decode or authenticate entropy data. */
int maia_jpeg_video_tables(const uint8_t *p, unsigned size, uint8_t quant[2][64]);

typedef enum maia_jpeg_result {
    MAIA_JPEG_OK = 0,
    MAIA_JPEG_INVALID = -1,
    MAIA_JPEG_WRITE_FAILED = -2
} maia_jpeg_result_t;

/* Returns 0 when all `length` bytes were accepted; anything else aborts. */
typedef int (*maia_jpeg_write_fn)(void *context, const uint8_t *data,
                                  uint32_t length);

#define MAIA_JPEG_OUTPUT_BUFFER_BYTES 4096U

/* Opaque working state (~9 KiB); callers provide storage, e.g. static. */
typedef struct maia_jpeg_encoder {
    uint16_t huff_code[4][256];
    uint8_t huff_size[4][256];
    uint8_t quant[2][64];          /* natural (row-major) order */
    uint32_t quant_reciprocal[2][64];
    uint8_t lut_r[32];
    uint8_t lut_g[64];
    uint8_t lut_b[32];
    int16_t y[4][64];
    int16_t cb[64];
    int16_t cr[64];
    int32_t work[64];
    uint8_t out[MAIA_JPEG_OUTPUT_BUFFER_BYTES];
    uint32_t out_used;
    uint32_t bit_buffer;
    uint32_t bit_count;
    uint32_t bytes_written;
    int32_t failed;
    maia_jpeg_write_fn write;
    void *context;
} maia_jpeg_encoder_t;

/* Emit the normal 640x360 quality-80 JFIF prefix through SOS into out.
 * quant holds the corresponding natural-order tables for a native codec. */
enum { MAIA_VIDEO_JPEG_HEADER = 607 };
int maia_jpeg_video_header(maia_jpeg_encoder_t *encoder);

/*
 * Encodes one frame of little-endian RGB565 pixels (`stride_bytes` per row,
 * >= 2 * width). Width/height 1..65535; partial MCUs replicate edge pixels.
 * Quality 1..100 uses the IJG scaling of the T.81 Annex K tables.
 * `bytes_out` (optional) receives the encoded size. Thread context; the
 * encoder struct must not be shared between concurrent calls. Errors:
 * MAIA_JPEG_INVALID for bad arguments, MAIA_JPEG_WRITE_FAILED when `write`
 * reports failure (output is then truncated).
 */
maia_jpeg_result_t maia_jpeg_encode_rgb565(maia_jpeg_encoder_t *encoder,
                                           const uint8_t *pixels,
                                           uint32_t width, uint32_t height,
                                           uint32_t stride_bytes,
                                           uint32_t quality,
                                           maia_jpeg_write_fn write,
                                           void *context,
                                           uint32_t *bytes_out);

/* Per-channel gains are Q8 (256 = 1.0), applied to 8-bit R, G, B with
 * saturation before colour conversion; valid range 1..MAIA_JPEG_GAIN_MAX_Q8. */
#define MAIA_JPEG_GAIN_MAX_Q8 1024U

/*
 * As maia_jpeg_encode_rgb565, applying `gain_q8` (R, G, B) to every pixel
 * read; the source frame is never modified. NULL means unity gains. Gains of
 * zero or above MAIA_JPEG_GAIN_MAX_Q8 return MAIA_JPEG_INVALID. Same thread
 * contract as maia_jpeg_encode_rgb565.
 */
maia_jpeg_result_t maia_jpeg_encode_rgb565_gain(
    maia_jpeg_encoder_t *encoder, const uint8_t *pixels, uint32_t width,
    uint32_t height, uint32_t stride_bytes, uint32_t quality,
    const uint16_t gain_q8[3], maia_jpeg_write_fn write, void *context,
    uint32_t *bytes_out);

/*
 * As maia_jpeg_encode_rgb565_gain, encoding the source downscaled by
 * 2^`scale_shift` (0 or 1): each output pixel is the box average of the
 * gained 2x2 source pixels. `width`/`height` describe the source; the JPEG
 * is (width >> shift) x (height >> shift), both of which must be >= 1.
 * Shift 0 produces exactly the maia_jpeg_encode_rgb565_gain output.
 */
maia_jpeg_result_t maia_jpeg_encode_rgb565_scaled(
    maia_jpeg_encoder_t *encoder, const uint8_t *pixels, uint32_t width,
    uint32_t height, uint32_t stride_bytes, uint32_t scale_shift,
    uint32_t quality, const uint16_t gain_q8[3], maia_jpeg_write_fn write,
    void *context, uint32_t *bytes_out);

#ifdef __cplusplus
}
#endif

#endif
