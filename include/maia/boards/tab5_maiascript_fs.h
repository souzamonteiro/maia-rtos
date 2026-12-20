#ifndef MAIA_BOARDS_TAB5_MAIASCRIPT_FS_H
#define MAIA_BOARDS_TAB5_MAIASCRIPT_FS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Task only. Read up to capacity - 1 bytes and terminate. Missing files
 * start empty. Returns bytes read or a negative VFS error. */
int32_t maia_tab5_read_text(const char *path, char *buffer, uint32_t capacity);

/* Task only. Replace a file and return the byte count or a negative VFS error. */
int32_t maia_tab5_write_text(const char *path, const char *content, uint32_t length);

int maia_tab5_fs_register_maiascript_symbols(void);

#ifdef __cplusplus
}
#endif

#endif
