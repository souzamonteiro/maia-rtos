#ifndef MAIA_LCD_FRAME_LAYOUT_H
#define MAIA_LCD_FRAME_LAYOUT_H
#include <maia/soc/esp32p4_psram.h>

/* First 4 MiB of the mapped window. Diagnostic guard lines belong to the
 * corresponding frame lease. Scanout always starts at the first pixel. */
#ifdef MAIA_CAMERA_PREVIEW_EXTENT
#define DSI_FB_GUARD 128U
#else
#define DSI_FB_GUARD 0U
#endif
#define DSI_FB_BYTES 1843200U
#define DSI_FB_SOURCE (MAIA_PSRAM_WINDOW_VADDR + 128U + DSI_FB_GUARD)
#define DSI_FB_BACK_SOURCE (DSI_FB_SOURCE + DSI_FB_BYTES + 2U * DSI_FB_GUARD)
_Static_assert(DSI_FB_BACK_SOURCE + DSI_FB_BYTES + DSI_FB_GUARD <=
               MAIA_PSRAM_WINDOW_VADDR + 0x400000U, "LCD reservation exceeded");
#endif
