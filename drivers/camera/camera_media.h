#ifndef MAIA_CAMERA_MEDIA_H
#define MAIA_CAMERA_MEDIA_H
#include <stdint.h>
/* Synchronous, serialized by the board service. Frame pointer remains
 * valid until the next grab. Preview (NULL path) takes packed 640x360
 * RGB565. Photo and recording take 1280x720 RGB565. NULL indicates a hardware failure. */
typedef const uint16_t *(*camera_grab_fn)(void);
int camera_media_capture(const char *path, unsigned seconds, unsigned fps, camera_grab_fn grab);
int camera_media_play(const char *path, unsigned fps, uint16_t *scratch);
#endif
