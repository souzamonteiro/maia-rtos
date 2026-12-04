#ifndef MAIA_BOARDS_TAB5_USB_STORAGE_H
#define MAIA_BOARDS_TAB5_USB_STORAGE_H

/* Tab5 USB-A pendrive service: a task watches the root port, enumerates a
 * Bulk-Only mass-storage device, mounts it on /usb and unmounts it on
 * removal. Media that report "not present" are re-probed periodically
 * without blocking the rest of the system. */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum maia_tab5_usb_state {
    MAIA_TAB5_USB_OFF = 0,
    MAIA_TAB5_USB_NO_DEVICE,
    MAIA_TAB5_USB_ENUMERATING,
    MAIA_TAB5_USB_UNSUPPORTED,   /* not a Bulk-Only mass-storage device */
    MAIA_TAB5_USB_NO_MEDIA,      /* attached, medium not ready; re-probed */
    MAIA_TAB5_USB_NO_FILESYSTEM, /* medium ready, no FAT volume */
    MAIA_TAB5_USB_MOUNTED,
    MAIA_TAB5_USB_EJECTED,       /* unmounted by the user; replug or rescan */
    MAIA_TAB5_USB_ERROR          /* enumeration kept failing; rescan */
} maia_tab5_usb_state_t;

typedef struct maia_tab5_usb_status {
    maia_tab5_usb_state_t state;
    int32_t last_error;          /* maia_usb_result_t of the last failure */
    uint16_t vendor_id;
    uint16_t product_id;
    uint8_t high_speed;
    uint8_t write_protected;
    char vendor[9];
    char product[17];
    char revision[5];
    uint64_t block_count;
    uint32_t attach_count;
    uint32_t media_probes;
    uint32_t msc_commands;
    uint32_t msc_failures;
    uint32_t msc_stalls_cleared;
    uint32_t msc_reset_recoveries;
    uint32_t hcd_naks_retried;
    uint32_t hcd_timeouts;
    uint32_t hcd_errors;
    uint32_t sense_key;
    uint32_t asc;
    uint32_t ascq;
} maia_tab5_usb_status_t;

/* Boot context after the scheduler is initialized; creates the service task. */
int maia_tab5_usb_storage_start(void);

void maia_tab5_usb_storage_get_status(maia_tab5_usb_status_t *out);
const char *maia_tab5_usb_state_name(maia_tab5_usb_state_t state);

/* Thread context. Flushes and unmounts /usb; it stays unmounted until the
 * drive is replugged or a rescan is requested. Returns 0 on success. */
int maia_tab5_usb_storage_eject(void);

/* Asks the service to drop the device and enumerate it again. */
int maia_tab5_usb_storage_rescan(void);

int maia_tab5_usb_storage_mounted(void);

#ifdef __cplusplus
}
#endif
#endif
