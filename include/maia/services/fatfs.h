#ifndef MAIA_SERVICES_FATFS_H
#define MAIA_SERVICES_FATFS_H

#include <maia/drivers/sd_read.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum maia_fatfs_result {
    MAIA_FATFS_OK = 0,
    MAIA_FATFS_INVALID = -1,
    MAIA_FATFS_NOT_READY = -2,
    MAIA_FATFS_NO_FILESYSTEM = -3,
    MAIA_FATFS_IO_ERROR = -4,
    MAIA_FATFS_BUSY = -5,
    MAIA_FATFS_FAILURE = -6
} maia_fatfs_result_t;

typedef enum maia_fatfs_volume {
    MAIA_FATFS_VOLUME_SD = 0,
    MAIA_FATFS_VOLUME_USB = 1,
    MAIA_FATFS_VOLUME_COUNT = 2
} maia_fatfs_volume_t;

/* Mounts a block device on the selected volume in boot or quiescent thread
 * context. Mount and unmount must not overlap VFS calls; VFS serializes its own
 * FatFs operations and returns BUSY on contention. Do not call FatFs APIs
 * directly. Mount never formats or writes media. The block device must remain
 * valid until unmount. */
maia_fatfs_result_t maia_fatfs_mount_volume(
    maia_fatfs_volume_t volume, maia_sd_block_device_t *device);
/* Unmount only after all VFS handles on the volume are closed and callers are
 * quiescent. */
maia_fatfs_result_t maia_fatfs_unmount_volume(maia_fatfs_volume_t volume);
int maia_fatfs_is_volume_mounted(maia_fatfs_volume_t volume);

/* SD compatibility wrappers for the original single-volume API. */
maia_fatfs_result_t maia_fatfs_mount(maia_sd_block_device_t *device);
maia_fatfs_result_t maia_fatfs_unmount(void);

/* Reports whether the SD volume is mounted. */
int maia_fatfs_is_mounted(void);

#if defined(MAIA_FATFS_DIAGNOSTIC_FAULT_INJECTION)
typedef enum maia_fatfs_diag_io {
    MAIA_FATFS_DIAG_READ = 1,
    MAIA_FATFS_DIAG_WRITE = 2
} maia_fatfs_diag_io_t;

/* Diagnostic-only one-shot diskio failure, consumed before block I/O. */
void maia_fatfs_diag_fail_next(maia_fatfs_diag_io_t operation);
/* Clear an unconsumed fault so it cannot affect a later disk operation. */
void maia_fatfs_diag_clear_pending_fault(void);
uint32_t maia_fatfs_diag_faults_triggered(void);
#endif

#ifdef __cplusplus
}
#endif
#endif
