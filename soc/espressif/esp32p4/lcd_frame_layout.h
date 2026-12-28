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
/* The Studio lease owns this otherwise unused tail of the LCD reservation.
 * CPU writes 360 rows and pads eight more for JPEG. Both DMA clients read. */
#define STUDIO_RGB_SOURCE (MAIA_PSRAM_WINDOW_VADDR + 0x388000U)
#define STUDIO_RGB_BYTES (640U * 368U * 2U)
#define DSI_FB_BYTES 1843200U
#define DSI_FB_SOURCE (MAIA_PSRAM_WINDOW_VADDR + 128U + DSI_FB_GUARD)
#define DSI_FB_BACK_SOURCE (DSI_FB_SOURCE + DSI_FB_BYTES + 2U * DSI_FB_GUARD)
_Static_assert(DSI_FB_BACK_SOURCE + DSI_FB_BYTES + DSI_FB_GUARD <=
               STUDIO_RGB_SOURCE, "LCD overlaps recording surface");
_Static_assert(STUDIO_RGB_SOURCE + STUDIO_RGB_BYTES <=
               MAIA_PSRAM_WINDOW_VADDR + 0x400000U, "Recording surface overlaps wallpaper");
#endif
