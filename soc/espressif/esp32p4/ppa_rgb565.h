#ifndef MAIA_P4_PPA_RGB565_H
#define MAIA_P4_PPA_RGB565_H
#include <stdint.h>
/* The DSI guard reads this under the same kernel lock as clock changes. */
uint32_t p4_media_owned_clocks(void);
/* Private camera worker, core 0 only, serialized by camera_service.
 * DMA requires a direct lease or the pinned preview lease below. Negative failure, zero success.
 * A fault quarantines camera staging until restart. */
typedef struct {
    uint32_t tx, rx, sr, ts, rs, desc, mismatch, elapsed, prep, dma_us;
#ifdef MAIA_CAMERA_PPA_OVERLAP
    unsigned sleep_us;
#endif
} p4_ppa_report_t;
/* Call only while holding a direct LCD lease. Zero succeeds, positive
 * means untouched and safe for CPU fallback. On P4_PPA_UNDRAINED keep
 * both the lease and staging until hardware reset. */
enum { P4_PPA_UNDRAINED = -6 };
int p4_ppa_present(const uint16_t *pixels, uint16_t *front);
#ifdef MAIA_CAMERA_PPA_OVERLAP
/* Core 0 only. Caller holds the pinned edit lease and has synchronized
 * both surfaces. Retain both on any error until reset. */
enum { P4_PREVIEW_TIMEOUT_US = 70000 };
int p4_ppa_preview_half(uint32_t src, uint32_t front, unsigned *sleep_us);
#endif
#ifdef MAIA_CAMERA_STUDIO_PPA
/* CPU-only write access under the Studio lease until both halves join.
 * The worker flushes this surface for JPEG and then PPA. Only the JPEG
 * output needs the original reader. Negative errors quarantine the lease. */
uint16_t *p4_record_surface(void);
int p4_ppa_record(uint32_t front);
int p4_record_encode(uint16_t *pixels, uint32_t front, const uint8_t quant[2][64],
                     unsigned *length, p4_ppa_report_t *report);
#endif
int p4_ppa_test(uint16_t *staging, p4_ppa_report_t *report);
/* Only two-slot playback buffers. A positive result permits software
 * decoding. A negative result stops playback, including on DMA faults. */
int p4_jpeg_play(const uint8_t *src, unsigned size, uint16_t *pixels,
                 const uint8_t quant[2][64]);
/* Generated 640x360 bars only, never file input. Offsets in bytes. */
enum { JPEG_INPUT = 0x100000, JPEG_MAX = 65536, JPEG_GUARD = 128 };
int p4_jpeg_probe(uint16_t *staging, unsigned size, const uint8_t quant[2][64],
                  p4_ppa_report_t *report);
/* The worker owns staging until the output has been consumed. */
enum { JPEG_ENCODER_OFFSET = 0x80000, JPEG_SCAN = JPEG_INPUT + 768 };
int p4_jpeg_encode(uint16_t *pixels, const uint8_t quant[2][64],
                   unsigned *length, p4_ppa_report_t *report);
#endif
