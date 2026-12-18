#ifndef MAIA_SERVICES_AVI_MJPEG_H
#define MAIA_SERVICES_AVI_MJPEG_H

/* Byte builders for a single-stream Motion-JPEG AVI (RIFF AVI 1.0 + idx1).
 * Pure functions with no I/O or allocation; thread- and ISR-safe.
 *
 * File layout: header (MAIA_AVI_HEADER_BYTES, ends with the 'movi' FOURCC),
 * then per frame an 8-byte '00dc' chunk header, the JPEG and one pad byte
 * when the JPEG length is odd, then the idx1 header and one 16-byte entry
 * per frame. Writers emit a provisional header first and rewrite it once the
 * frame count and payload size are known. */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MAIA_AVI_HEADER_BYTES 224U
#define MAIA_AVI_CHUNK_HEADER_BYTES 8U
#define MAIA_AVI_INDEX_HEADER_BYTES 8U
#define MAIA_AVI_INDEX_ENTRY_BYTES 16U
/* Keeps the RIFF size, including the index, inside 32 bits. */
#define MAIA_AVI_MAX_FRAMES 100000U

typedef struct maia_avi_mjpeg_info {
    uint32_t width;
    uint32_t height;
    uint32_t us_per_frame;    /* > 0 */
    uint32_t frames;          /* <= MAIA_AVI_MAX_FRAMES */
    uint32_t movi_bytes;      /* sum of chunk headers, JPEGs and pad bytes */
    uint32_t max_frame_bytes; /* largest JPEG, as the suggested buffer size */
} maia_avi_mjpeg_info_t;

/* Fills the header. Returns 0, or -1 when a field is out of range or the
 * resulting file would not fit a 32-bit RIFF size. */
int maia_avi_mjpeg_header(uint8_t out[MAIA_AVI_HEADER_BYTES],
                          const maia_avi_mjpeg_info_t *info);

/* '00dc' chunk header for a JPEG of `jpeg_bytes` (pad byte not counted). */
void maia_avi_chunk_header(uint8_t out[MAIA_AVI_CHUNK_HEADER_BYTES],
                           uint32_t jpeg_bytes);

/* Bytes one frame occupies in 'movi': chunk header, JPEG and pad. */
uint32_t maia_avi_chunk_bytes(uint32_t jpeg_bytes);

void maia_avi_index_header(uint8_t out[MAIA_AVI_INDEX_HEADER_BYTES],
                           uint32_t frames);

/* `movi_offset` is the chunk header's offset from the 'movi' FOURCC; the
 * first frame is at 4. */
void maia_avi_index_entry(uint8_t out[MAIA_AVI_INDEX_ENTRY_BYTES],
                          uint32_t movi_offset, uint32_t jpeg_bytes);

#ifdef __cplusplus
}
#endif

#endif
