#ifndef MAIA_DRIVERS_USB_MSC_H
#define MAIA_DRIVERS_USB_MSC_H

/* USB Mass Storage (Bulk-Only Transport + SCSI transparent command set).
 *
 * Hardware-independent: all bus access goes through maia_usb_msc_transport_t,
 * so the protocol, error recovery and descriptor parsing are host-testable.
 * Every transfer is bounded by a timeout; no operation waits forever. */

#include <maia/drivers/sd_read.h>

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum maia_usb_result {
    MAIA_USB_OK = 0,
    MAIA_USB_INVALID = -1,
    MAIA_USB_TIMEOUT = -2,
    MAIA_USB_STALL = -3,
    MAIA_USB_IO_ERROR = -4,
    MAIA_USB_DISCONNECTED = -5,
    MAIA_USB_NO_MEDIA = -6,
    MAIA_USB_UNSUPPORTED = -7,
    MAIA_USB_PROTOCOL = -8,
    MAIA_USB_BUSY = -9,
    MAIA_USB_WRITE_PROTECTED = -10,
    MAIA_USB_NOT_READY = -11
} maia_usb_result_t;

const char *maia_usb_result_name(maia_usb_result_t result);

/* Endpoint and interface selected from a configuration descriptor. */
typedef struct maia_usb_msc_info {
    uint8_t configuration;
    uint8_t interface;
    uint8_t ep_in;      /* endpoint address with bit 7 set */
    uint8_t ep_out;     /* endpoint address with bit 7 clear */
    uint16_t mps_in;
    uint16_t mps_out;
} maia_usb_msc_info_t;

/* Finds the first SCSI transparent (subclass 6), Bulk-Only (protocol 0x50)
 * mass-storage interface (alternate setting 0) and its two bulk endpoints.
 * Rejects malformed descriptor chains. Pure; output unchanged on failure. */
maia_usb_result_t maia_usb_parse_msc_config(const uint8_t *config, size_t length,
                                            maia_usb_msc_info_t *out);

/* Validates an 18-byte device descriptor. */
maia_usb_result_t maia_usb_parse_device(const uint8_t *device, size_t length,
                                        uint16_t *vendor, uint16_t *product,
                                        uint8_t *ep0_mps, uint8_t *configurations);

/* Fills an 8-byte SETUP packet. */
void maia_usb_setup(uint8_t setup[8], uint8_t type, uint8_t request,
                    uint16_t value, uint16_t index, uint16_t length);

/* Bus access supplied by the host controller driver.
 *
 * bulk(): one transfer on a bulk endpoint (address includes direction bit).
 *   For IN, length is the buffer capacity and a short packet ends the
 *   transfer; *actual reports bytes received. The driver tracks the data
 *   toggle per endpoint and returns MAIA_USB_STALL when the device stalls.
 * control(): SETUP + optional data stage + status on EP0. data may be NULL
 *   when the setup wLength is zero.
 * reset_toggle(): sets the endpoint toggle back to DATA0 (after the device
 *   accepted CLEAR_FEATURE(ENDPOINT_HALT) or a reset).
 * delay_ms(): task-context sleep. */
typedef struct maia_usb_msc_transport {
    void *context;
    maia_usb_result_t (*bulk)(void *context, uint8_t endpoint, void *data,
                              uint32_t length, uint32_t *actual,
                              uint32_t timeout_ms);
    maia_usb_result_t (*control)(void *context, const uint8_t setup[8],
                                 void *data, uint32_t *actual,
                                 uint32_t timeout_ms);
    void (*reset_toggle)(void *context, uint8_t endpoint);
    void (*delay_ms)(void *context, uint32_t milliseconds);
} maia_usb_msc_transport_t;

#define MAIA_USB_MSC_MAX_BLOCKS_PER_COMMAND 64U

/* Timing used by the recovery paths; can be lowered by tests. */
typedef struct maia_usb_msc_timing {
    uint32_t command_timeout_ms;  /* CBW, CSW and small data phases */
    uint32_t data_timeout_ms;     /* per READ/WRITE data phase */
    uint32_t ready_attempts;      /* TEST UNIT READY attempts during attach */
    uint32_t ready_interval_ms;
} maia_usb_msc_timing_t;

typedef struct maia_usb_msc_stats {
    uint32_t commands;
    uint32_t command_failures;
    uint32_t stalls_cleared;
    uint32_t reset_recoveries;
    uint32_t not_ready_retries;
} maia_usb_msc_stats_t;

typedef struct maia_usb_msc {
    const maia_usb_msc_transport_t *transport;
    maia_usb_msc_info_t info;
    maia_usb_msc_timing_t timing;
    uint8_t lun;
    uint8_t max_lun;
    uint8_t ready;
    uint8_t write_protected;
    uint32_t tag;
    uint32_t block_size;
    uint64_t block_count;
    uint8_t sense_key;
    uint8_t asc;
    uint8_t ascq;
    char vendor[9];
    char product[17];
    char revision[5];
    maia_usb_msc_stats_t stats;
    maia_sd_block_device_t device;
} maia_usb_msc_t;

void maia_usb_msc_default_timing(maia_usb_msc_timing_t *timing);

/* Attach sequence after SET_CONFIGURATION: GET MAX LUN, INQUIRY, waits for the
 * medium (TEST UNIT READY / REQUEST SENSE with bounded retries), READ
 * CAPACITY. Only 512-byte logical blocks are supported. Returns
 * MAIA_USB_NO_MEDIA when the device keeps reporting 02/3A/xx. On success the
 * embedded block device (maia_usb_msc_block_device) is initialized.
 * Thread context; the transport must be exclusively owned by the caller. */
maia_usb_result_t maia_usb_msc_attach(maia_usb_msc_t *msc,
                                      const maia_usb_msc_transport_t *transport,
                                      const maia_usb_msc_info_t *info,
                                      const maia_usb_msc_timing_t *timing);

/* Re-runs the readiness/capacity part of attach (e.g. after NO_MEDIA). */
maia_usb_result_t maia_usb_msc_probe_media(maia_usb_msc_t *msc);

maia_usb_result_t maia_usb_msc_read(maia_usb_msc_t *msc, uint32_t lba,
                                    uint32_t count, uint8_t *buffer,
                                    uint32_t *completed);
maia_usb_result_t maia_usb_msc_write(maia_usb_msc_t *msc, uint32_t lba,
                                     uint32_t count, const uint8_t *buffer,
                                     uint32_t *completed);
maia_usb_result_t maia_usb_msc_sync(maia_usb_msc_t *msc);

/* Marks the device gone; later I/O returns NOT_READY without bus access. */
void maia_usb_msc_detach(maia_usb_msc_t *msc);

/* Block device for FatFs; valid after a successful attach until detach. */
maia_sd_block_device_t *maia_usb_msc_block_device(maia_usb_msc_t *msc);

maia_sd_result_t maia_usb_msc_to_sd_result(maia_usb_result_t result);

#ifdef __cplusplus
}
#endif
#endif
