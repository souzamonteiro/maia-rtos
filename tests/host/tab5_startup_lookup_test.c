#include "startup_lookup.h"
#include <assert.h>
#include <string.h>

static unsigned busy, ticks, calls;
static maia_vfs_result_t final_result;

maia_vfs_result_t maia_vfs_stat(const char *path, maia_vfs_info_t *info) {
    assert(info && !strcmp(path, "/sd/.shrc"));
    ++calls;
    if (!busy) return final_result;
    --busy;
    return MAIA_VFS_BUSY;
}

void maia_task_delay_ticks(uint32_t delay) { ticks += delay; }

int main(void) {
    assert(startup_lookup("/sd/.shrc") == MAIA_VFS_OK && !ticks);
    busy = 3;
    assert(startup_lookup("/sd/.shrc") == MAIA_VFS_OK && ticks == 15);
    final_result = MAIA_VFS_NOT_FOUND;
    assert(startup_lookup("/sd/.shrc") == MAIA_VFS_NOT_FOUND && ticks == 15);
    final_result = MAIA_VFS_IO_ERROR;
    assert(startup_lookup("/sd/.shrc") == MAIA_VFS_IO_ERROR && ticks == 15);
    busy = 200;
    ticks = calls = 0;
    assert(startup_lookup("/sd/.shrc") == MAIA_VFS_BUSY);
    assert(calls == 101 && ticks == 500);
    return 0;
}
