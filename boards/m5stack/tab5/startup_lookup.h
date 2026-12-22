#ifndef TAB5_STARTUP_LOOKUP_H
#define TAB5_STARTUP_LOOKUP_H

#include <maia/kernel.h>
#include <maia/services/vfs.h>

/* Shell task only. USB volume attachment can hold the shared VFS lock.
 * Wait only for lookup contention, never replay a script with side effects. */
static maia_vfs_result_t startup_lookup(const char *path) {
    maia_vfs_info_t info;
    for (unsigned attempt = 0; ; ++attempt) {
        maia_vfs_result_t result = maia_vfs_stat(path, &info);
        if (result != MAIA_VFS_BUSY || attempt == 100U) return result;
        maia_task_delay_ticks(5U);
    }
}

#endif
