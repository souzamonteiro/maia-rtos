#include <maia/services/fatfs.h>

#include "fatfs_diskio.h"
#include "ff.h"

#include <stddef.h>
#include <stdint.h>

_Static_assert(FF_VOLUMES == MAIA_FATFS_VOLUME_COUNT,
               "FatFs volume count must match MaiaFatFs volume mapping");

static FATFS volumes[MAIA_FATFS_VOLUME_COUNT];
static uint8_t mounted[MAIA_FATFS_VOLUME_COUNT];

static maia_fatfs_result_t map_mount_result(FRESULT result) {
    switch (result) {
    case FR_OK:
        return MAIA_FATFS_OK;
    case FR_NOT_READY:
        return MAIA_FATFS_NOT_READY;
    case FR_NO_FILESYSTEM:
        return MAIA_FATFS_NO_FILESYSTEM;
    case FR_DISK_ERR:
    case FR_INT_ERR:
        return MAIA_FATFS_IO_ERROR;
    default:
        return MAIA_FATFS_FAILURE;
    }
}

maia_fatfs_result_t maia_fatfs_mount_volume(
    maia_fatfs_volume_t volume, maia_sd_block_device_t *device) {
    if (volume >= MAIA_FATFS_VOLUME_COUNT) return MAIA_FATFS_INVALID;
    if (device == NULL || device->initialized != 1U ||
        device->read == NULL || device->write == NULL ||
        device->geometry.block_count == 0U ||
        device->geometry.block_count > UINT32_MAX) {
        return MAIA_FATFS_INVALID;
    }
    if (mounted[volume] != 0U) return MAIA_FATFS_BUSY;

    maia_sd_result_t bind_result =
        maia_fatfs_disk_bind((uint8_t)volume, device);
    if (bind_result == MAIA_SD_BUSY) return MAIA_FATFS_BUSY;
    if (bind_result != MAIA_SD_OK) return MAIA_FATFS_INVALID;

    char drive[3] = { (char)('0' + volume), ':', '\0' };
    FRESULT result = f_mount(&volumes[volume], drive, 1U);
    if (result != FR_OK) {
        (void)f_mount(NULL, drive, 0U);
        maia_fatfs_disk_unbind((uint8_t)volume);
        return map_mount_result(result);
    }

    mounted[volume] = 1U;
    return MAIA_FATFS_OK;
}

maia_fatfs_result_t maia_fatfs_unmount_volume(maia_fatfs_volume_t volume) {
    if (volume >= MAIA_FATFS_VOLUME_COUNT) return MAIA_FATFS_INVALID;
    if (mounted[volume] == 0U) return MAIA_FATFS_NOT_READY;
    char drive[3] = { (char)('0' + volume), ':', '\0' };
    FRESULT result = f_mount(NULL, drive, 0U);
    if (result != FR_OK) return map_mount_result(result);
    maia_fatfs_disk_unbind((uint8_t)volume);
    mounted[volume] = 0U;
    return MAIA_FATFS_OK;
}

int maia_fatfs_is_volume_mounted(maia_fatfs_volume_t volume) {
    return volume < MAIA_FATFS_VOLUME_COUNT ? mounted[volume] : 0;
}

maia_fatfs_result_t maia_fatfs_mount(maia_sd_block_device_t *device) {
    return maia_fatfs_mount_volume(MAIA_FATFS_VOLUME_SD, device);
}

maia_fatfs_result_t maia_fatfs_unmount(void) {
    return maia_fatfs_unmount_volume(MAIA_FATFS_VOLUME_SD);
}

int maia_fatfs_is_mounted(void) {
    return maia_fatfs_is_volume_mounted(MAIA_FATFS_VOLUME_SD);
}
