#ifndef MAIA_CAMERA_FRAME_H
#define MAIA_CAMERA_FRAME_H
#include <stdint.h>
#include "mipi_owner_runtime_internal.h"

/* Private CPU staging area. The media service serializes all access. */
extern uint16_t __maia_camera_frame[1280 * 720];
/* Core 0 camera owner only. Zero means stop using this session. */
int tab5_capture_frame(maia_esp32p4_camera_csi_report_t *dphy, uint32_t *stage);
#endif
