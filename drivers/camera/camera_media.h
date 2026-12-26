#ifndef MAIA_CAMERA_MEDIA_H
#define MAIA_CAMERA_MEDIA_H
#include <stdint.h>
/* Synchronous, serialized by the board service. Frame pointer remains
 * valid until the next grab. Preview (NULL path) takes packed 640x360
 * RGB565. Photo and recording take 1280x720 RGB565. NULL indicates a hardware failure. */
typedef const uint16_t *(*camera_grab_fn)(void);
/* Last successful video operation. Same serialization as capture/play.
 * Per-stage totals exclude file I/O charged to io_us. */
typedef struct {
    unsigned frames, playback, source_us, total_ms;
    unsigned grab_us, codec_us, io_us, show_us, wait_us;
} camera_video_stats_t;
const camera_video_stats_t *camera_media_stats(void);
void camera_media_clear_stats(void);
/* The packed recorder consumes the same 640x360 samples as preview. */
int camera_media_record_packed(const char *path, unsigned seconds, unsigned fps, camera_grab_fn grab);
int camera_media_capture(const char *path, unsigned seconds, unsigned fps, camera_grab_fn grab);
/* Synchronous UI sessions. Poll stop between frames. A zero recording
 * result means the segment was finalized and the caller should roll over. */
typedef int (*camera_stop_fn)(void);
enum { CAMERA_SEGMENT_FRAMES = 4096 };
int camera_media_stream(const char *path, camera_grab_fn grab, camera_stop_fn stop);
/* Single outstanding presentation. A successful submit borrows the pixels
 * until finish returns, including on a display error. No callbacks in ISRs. */
typedef struct {
    int (*submit)(const uint16_t *pixels);
    int (*finish)(unsigned *elapsed_us);
    /* Optional synchronous decode after draining the previous frame.
     * Positive declines before submission, negative terminates playback. */
    int (*decode)(const uint8_t *src, unsigned size, uint16_t *pixels);
    /* Pre-balanced packed recording only. A successful call returns one
     * complete JPEG borrowed until the next grab. It must remain readable
     * during presentation of the RGB565 source. Positive declines before
     * submission. Negative terminates recording. */
    int (*encode)(const uint16_t *pixels, const uint8_t **data, uint32_t *size);
} camera_present_t;
int camera_media_record_balanced(const char *path, unsigned seconds, unsigned fps,
                                 camera_grab_fn grab, camera_stop_fn stop,
                                 const camera_present_t *present);
/* Pre-balanced preview only. Finish each frame before Stop or the next grab. */
int camera_media_preview(unsigned seconds, camera_grab_fn grab, camera_stop_fn stop,
                         const camera_present_t *present);
/* Save or restore the physical video rectangle in two disjoint halves.
 * Thread only, under the camera service lock. Zero on success. */
enum { CAMERA_OVERLAY_HALF = 640 * 360 / 2 };
int camera_media_overlay(uint16_t *first, uint16_t *second, int restore);
int camera_media_show(const uint16_t *pixels);
int camera_media_play_until(const char *path, unsigned fps, uint16_t *scratch, unsigned bytes,
                            const camera_present_t *present, camera_stop_fn stop);
int camera_media_play(const char *path, unsigned fps, uint16_t *scratch, unsigned bytes,
                      const camera_present_t *present);
#endif
