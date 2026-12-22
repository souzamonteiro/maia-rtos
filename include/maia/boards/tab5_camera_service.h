#ifndef MAIA_TAB5_CAMERA_SERVICE_H
#define MAIA_TAB5_CAMERA_SERVICE_H
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif

/* Boot core, before scheduling. Creates an idle worker without touching the
 * sensor. Returns zero on success. */
int tab5_camera_service_start(void);
/* Thread context. One request at a time. init and snap return zero,
 * view/record/play return a frame count. Negative values indicate errors.
 * Recording uses measured frame timing. Existing files return -17.
 * status writes a bounded diagnostic line. */
int32_t host_camera_init(void);
int32_t host_camera_status(char *buf, size_t len);
int32_t host_camera_snap(const char *path);
int32_t host_camera_view(uint32_t seconds);
int32_t host_video_record(const char *path, uint32_t seconds, uint32_t fps);
/* Console only. NULL selects timed live view in seconds. Otherwise value
 * is the playback fps override. Restore the foreground pixels before return. */
int32_t tab5_console_video(const char *path, uint32_t value);
int32_t host_video_play(const char *path, uint32_t fps);
#ifdef __cplusplus
}
#endif
#endif
