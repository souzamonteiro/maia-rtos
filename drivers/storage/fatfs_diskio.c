#include "fatfs_diskio.h"

#include "diskio.h"

#include <maia/services/fatfs.h>

#include <limits.h>
#include <stddef.h>
#include <stdint.h>

_Static_assert(sizeof(LBA_t) == sizeof(uint32_t),
               "FatFs LBA_t must match the block-address width");
_Static_assert(sizeof(UINT) == sizeof(uint32_t),
               "FatFs UINT must match the multi-sector request width");
_Static_assert(FF_VOLUMES == MAIA_FATFS_VOLUME_COUNT,
               "FatFs volume count must match MaiaFatFs volume mapping");

static maia_sd_block_device_t *bound_devices[MAIA_FATFS_VOLUME_COUNT];

#if defined(MAIA_FATFS_DIAGNOSTIC_FAULT_INJECTION)
static volatile uint32_t diag_fail_next;
static volatile uint32_t diag_fault_count;

void maia_fatfs_diag_fail_next(maia_fatfs_diag_io_t operation) {
    diag_fail_next = (uint32_t)operation;
}

void maia_fatfs_diag_clear_pending_fault(void) {
    diag_fail_next = 0U;
}

uint32_t maia_fatfs_diag_faults_triggered(void) {
    return diag_fault_count;
}

static int consume_diag_fault(maia_fatfs_diag_io_t operation) {
    if (diag_fail_next != (uint32_t)operation) return 0;
    diag_fail_next = 0U;
    ++diag_fault_count;
    return 1;
}
#endif

static int device_ready(uint8_t pdrv) {
    maia_sd_block_device_t *device;
    if (pdrv >= MAIA_FATFS_VOLUME_COUNT) return 0;
    device = bound_devices[pdrv];
    return device != NULL && device->initialized == 1U &&
           device->read != NULL && device->write != NULL &&
           device->geometry.block_count != 0U &&
           device->geometry.block_count <= UINT32_MAX;
}

static DRESULT map_result(maia_sd_result_t result) {
    switch (result) {
    case MAIA_SD_OK:
        return RES_OK;
    case MAIA_SD_INVALID:
    case MAIA_SD_OUT_OF_RANGE:
        return RES_PARERR;
    case MAIA_SD_NOT_READY:
    case MAIA_SD_BUSY:
    case MAIA_SD_NO_MEDIA:
        return RES_NOTRDY;
    case MAIA_SD_UNSUPPORTED:
    case MAIA_SD_TIMEOUT:
    case MAIA_SD_IO_ERROR:
    default:
        return RES_ERROR;
    }
}

maia_sd_result_t maia_fatfs_disk_bind(uint8_t pdrv,
                                      maia_sd_block_device_t *device) {
    if (pdrv >= MAIA_FATFS_VOLUME_COUNT) return MAIA_SD_INVALID;
    if (device == NULL || device->initialized != 1U ||
        device->read == NULL || device->write == NULL ||
        device->geometry.block_count == 0U ||
        device->geometry.block_count > UINT32_MAX) {
        return MAIA_SD_INVALID;
    }
    if (bound_devices[pdrv] != NULL) return MAIA_SD_BUSY;
    bound_devices[pdrv] = device;
    return MAIA_SD_OK;
}

void maia_fatfs_disk_unbind(uint8_t pdrv) {
    if (pdrv < MAIA_FATFS_VOLUME_COUNT) bound_devices[pdrv] = NULL;
}

DSTATUS disk_initialize(BYTE pdrv) {
    if (!device_ready(pdrv)) return STA_NOINIT;
    return 0U;
}

DSTATUS disk_status(BYTE pdrv) {
    if (!device_ready(pdrv)) return STA_NOINIT;
    return 0U;
}

DRESULT disk_read(BYTE pdrv, BYTE *buff, LBA_t sector, UINT count) {
    if (pdrv >= MAIA_FATFS_VOLUME_COUNT || buff == NULL || count == 0U)
        return RES_PARERR;
    if (!device_ready(pdrv)) return RES_NOTRDY;
#if defined(MAIA_FATFS_DIAGNOSTIC_FAULT_INJECTION)
    if (consume_diag_fault(MAIA_FATFS_DIAG_READ)) return RES_ERROR;
#endif

    uint32_t completed = 0U;
    return map_result(maia_sd_block_device_read(
        bound_devices[pdrv], (uint64_t)sector, (uint32_t)count, buff,
        &completed));
}

DRESULT disk_write(BYTE pdrv, const BYTE *buff, LBA_t sector, UINT count) {
    if (pdrv >= MAIA_FATFS_VOLUME_COUNT || buff == NULL || count == 0U)
        return RES_PARERR;
    if (!device_ready(pdrv)) return RES_NOTRDY;
#if defined(MAIA_FATFS_DIAGNOSTIC_FAULT_INJECTION)
    if (consume_diag_fault(MAIA_FATFS_DIAG_WRITE)) return RES_ERROR;
#endif

    uint32_t completed = 0U;
    return map_result(maia_sd_block_device_write(
        bound_devices[pdrv], (uint64_t)sector, (uint32_t)count, buff,
        &completed));
}

DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void *buff) {
    if (pdrv >= MAIA_FATFS_VOLUME_COUNT) return RES_PARERR;
    if (!device_ready(pdrv)) return RES_NOTRDY;

    switch (cmd) {
    case CTRL_SYNC:
        return RES_OK;
    case GET_SECTOR_COUNT:
        if (buff == NULL) return RES_PARERR;
        *(LBA_t *)buff = (LBA_t)bound_devices[pdrv]->geometry.block_count;
        return RES_OK;
    case GET_SECTOR_SIZE:
        if (buff == NULL) return RES_PARERR;
        *(WORD *)buff = (WORD)MAIA_SD_BLOCK_BYTES;
        return RES_OK;
    case GET_BLOCK_SIZE:
        if (buff == NULL) return RES_PARERR;
        *(DWORD *)buff = 1U;
        return RES_OK;
    default:
        return RES_PARERR;
    }
}
