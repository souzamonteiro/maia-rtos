#ifndef MAIA_CAMERA_FRAME_H
#define MAIA_CAMERA_FRAME_H
#include <stdint.h>
#include "preview_overlap.h"
#ifdef MAIA_CAMERA_PREVIEW_EXTENT
#include "preview_extent.h"
#ifdef MAIA_CAMERA_BURST_TEST
#include "preview_burst.h"
#endif
#endif
#include "mipi_owner_runtime_internal.h"

/* Private CPU staging area. The media service serializes all access. */
#ifdef MAIA_CAMERA_OVERLAP_TEST
extern uint16_t __maia_camera_frame[1280 * 720 + 128];
#else
extern uint16_t __maia_camera_frame[1280 * 720];
#endif
/* Worker writes during a grab. The caller reads after the response semaphore. */
typedef struct {
    /* Optional preview-only correction. Recording always requests raw samples. */
    preview_strip_t *colors;
    int first_frame;
    uint32_t wait_us, copy_us, short_count, all_changed, bridge_busy;
#ifdef MAIA_CAMERA_PREVIEW_EXTENT
#ifdef MAIA_CAMERA_BURST_TEST
    camera_burst_t burst;
#endif
    preview_color_t color;
    uint32_t unchanged, depth[PREVIEW_DEPTH_SAMPLES];
#endif
} tab5_camera_sample_t;
/* Core 0 camera owner only. Zero means stop using this session.
 * A non-null sample selects a packed preview. NULL keeps the full frame. */
int tab5_capture_frame(maia_esp32p4_camera_csi_report_t *dphy, uint32_t *stage,
                       tab5_camera_sample_t *preview);
#endif
