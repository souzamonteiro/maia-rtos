#ifndef MAIA_NATIVE_DISPLAY_H
#define MAIA_NATIVE_DISPLAY_H

#include <maia/exec/mnm.h>

#ifdef __cplusplus
extern "C" {
#endif

const maia_display_api_t *maia_native_display_api(void);
/* Exclusive display thread only. Stage physical RGB565 in the backbuffer.
 * Subsequent drawing joins this frame until sync. The default SD image is
 * cached for this outer module scope. Returns zero or negative on failure. */
int maia_native_display_wallpaper(const char *path);
int maia_native_display_scope_begin(void);
int maia_native_display_scope_end(void);

#ifdef __cplusplus
}
#endif

#endif
