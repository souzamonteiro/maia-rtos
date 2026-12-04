/* Tab5 USB-A pendrive service on the native DWC2 host and MSC layers. */
#include <maia/boards/tab5_usb_storage.h>

#include <maia/drivers/usb_msc.h>
#include <maia/kernel.h>
#include <maia/services/vfs.h>
#include <maia/soc/esp32p4_sram.h>
#include <maia/soc/esp32p4_usb_host.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define USB_DEVICE_ADDRESS 1U
#define USB_POLL_MS 250U
#define USB_DEBOUNCE_MS 100U
#define USB_CONNECT_TIMEOUT_MS 500U
#define USB_CONTROL_TIMEOUT_MS 1000U
#define USB_ENUM_ATTEMPTS 3U
#define USB_MEDIA_RETRY_MS 3000U
#define USB_HCD_RETRY_MS 5000U
#define USB_IO_LOCK_TICKS 5000U
#define USB_VFS_TICKS 5000U
#define USB_CONFIG_BYTES 512U
#define USB_TASK_STACK_BYTES 6144U

enum {
    REQUEST_RESCAN = 1U << 0,
    REQUEST_DROP = 1U << 1
};

typedef struct usb_link {
    uint8_t address;
    uint16_t ep0_mps;
    uint8_t toggle_in;
    uint8_t toggle_out;
    maia_usb_msc_info_t info;
} usb_link_t;

static uint8_t g_stack[USB_TASK_STACK_BYTES] MAIA_SRAM_HIGH_BSS __attribute__((aligned(16)));
static maia_task_id_t g_task = -1;
static maia_mutex_t g_lock;
static usb_link_t g_link;
static maia_usb_msc_t g_msc;
static maia_sd_block_device_t g_device;
static uint8_t g_config[USB_CONFIG_BYTES] MAIA_SRAM_HIGH_BSS;
static volatile uint32_t g_requests;
static volatile uint8_t g_present;
static maia_tab5_usb_status_t g_status;

static void delay_ms(uint32_t ms) {
    maia_task_delay_ticks(ms == 0U ? 1U : ms);
}

static int lock_io(uint32_t ticks) {
    return maia_mutex_lock(&g_lock, ticks) == MAIA_OK;
}

static void unlock_io(void) {
    (void)maia_mutex_unlock(&g_lock, maia_task_current_id());
}

static void wake_service(void) {
    if (g_task >= 0) (void)maia_task_notify(g_task);
}

static maia_usb_result_t t_bulk(void *context, uint8_t endpoint, void *data,
                                uint32_t length, uint32_t *actual,
                                uint32_t timeout_ms) {
    usb_link_t *link = (usb_link_t *)context;
    const int in = (endpoint & 0x80U) != 0U;
    return maia_esp32p4_usb_host_bulk(link->address, endpoint,
                                      in ? link->info.mps_in : link->info.mps_out,
                                      in ? &link->toggle_in : &link->toggle_out,
                                      data, length, actual, timeout_ms);
}

static maia_usb_result_t t_control(void *context, const uint8_t setup[8],
                                   void *data, uint32_t *actual,
                                   uint32_t timeout_ms) {
    usb_link_t *link = (usb_link_t *)context;
    return maia_esp32p4_usb_host_control(link->address, link->ep0_mps, setup,
                                         data, actual, timeout_ms);
}

static void t_reset_toggle(void *context, uint8_t endpoint) {
    usb_link_t *link = (usb_link_t *)context;
    if (endpoint & 0x80U) link->toggle_in = 0U;
    else link->toggle_out = 0U;
}

static void t_delay(void *context, uint32_t ms) {
    (void)context;
    delay_ms(ms);
}

static const maia_usb_msc_transport_t g_transport = {
    &g_link, t_bulk, t_control, t_reset_toggle, t_delay
};

static void note_io_failure(maia_usb_result_t r) {
    if (r == MAIA_USB_DISCONNECTED || r == MAIA_USB_NO_MEDIA) {
        g_present = 0U;
        g_requests |= REQUEST_DROP;
        wake_service();
    }
}

/* FatFs block callbacks. Never block forever and fail fast after removal. */
static maia_sd_result_t device_read(void *context, uint32_t first_block,
                                    uint32_t count, uint8_t *buffer,
                                    uint32_t *completed) {
    (void)context;
    *completed = 0U;
    if (!g_present) return MAIA_SD_NO_MEDIA;
    if (!lock_io(USB_IO_LOCK_TICKS)) return MAIA_SD_BUSY;
    maia_usb_result_t r = maia_usb_msc_read(&g_msc, first_block, count, buffer,
                                            completed);
    unlock_io();
    if (r != MAIA_USB_OK) note_io_failure(r);
    return maia_usb_msc_to_sd_result(r);
}

static maia_sd_result_t device_write(void *context, uint32_t first_block,
                                     uint32_t count, const uint8_t *buffer,
                                     uint32_t *completed) {
    (void)context;
    *completed = 0U;
    if (!g_present) return MAIA_SD_NO_MEDIA;
    if (!lock_io(USB_IO_LOCK_TICKS)) return MAIA_SD_BUSY;
    maia_usb_result_t r = maia_usb_msc_write(&g_msc, first_block, count, buffer,
                                             completed);
    unlock_io();
    if (r == MAIA_USB_WRITE_PROTECTED) g_status.write_protected = 1U;
    if (r != MAIA_USB_OK) note_io_failure(r);
    return maia_usb_msc_to_sd_result(r);
}

static void set_state(maia_tab5_usb_state_t state, maia_usb_result_t error) {
    g_status.state = state;
    if (error != MAIA_USB_OK) g_status.last_error = error;
}

static maia_usb_result_t get_descriptor(uint8_t type, uint16_t length,
                                        uint8_t *out, uint32_t *actual) {
    uint8_t setup[8];
    maia_usb_setup(setup, 0x80U, 6U, (uint16_t)(type << 8), 0U, length);
    return maia_esp32p4_usb_host_control(g_link.address, g_link.ep0_mps, setup,
                                         out, actual, USB_CONTROL_TIMEOUT_MS);
}

/* Enumeration up to SET_CONFIGURATION. Caller holds g_lock. */
static maia_usb_result_t enumerate(void) {
    maia_usb_speed_t speed = MAIA_USB_SPEED_HIGH;
    uint32_t actual = 0U;
    uint8_t setup[8];
    maia_usb_result_t r = maia_esp32p4_usb_host_reset_port(
        USB_DEBOUNCE_MS, USB_CONNECT_TIMEOUT_MS, &speed);
    if (r != MAIA_USB_OK) return r;

    memset(&g_link, 0, sizeof(g_link));
    g_link.ep0_mps = speed == MAIA_USB_SPEED_HIGH ? 64U : 8U;
    g_status.high_speed = speed == MAIA_USB_SPEED_HIGH;
    r = get_descriptor(1U, 8U, g_config, &actual);
    if (r != MAIA_USB_OK) return r;
    if (actual != 8U || g_config[0] != 18U || g_config[1] != 1U)
        return MAIA_USB_PROTOCOL;
    g_link.ep0_mps = g_config[7];

    maia_usb_setup(setup, 0x00U, 5U, USB_DEVICE_ADDRESS, 0U, 0U);
    r = maia_esp32p4_usb_host_control(0U, g_link.ep0_mps, setup, NULL, &actual,
                                      USB_CONTROL_TIMEOUT_MS);
    if (r != MAIA_USB_OK) return r;
    delay_ms(10U);
    g_link.address = USB_DEVICE_ADDRESS;

    uint8_t configurations = 0U, mps = 0U;
    r = get_descriptor(1U, 18U, g_config, &actual);
    if (r != MAIA_USB_OK) return r;
    r = maia_usb_parse_device(g_config, actual, &g_status.vendor_id,
                              &g_status.product_id, &mps, &configurations);
    if (r != MAIA_USB_OK) return r;

    r = get_descriptor(2U, 9U, g_config, &actual);
    if (r != MAIA_USB_OK) return r;
    if (actual != 9U || g_config[1] != 2U) return MAIA_USB_PROTOCOL;
    const uint16_t total = (uint16_t)(g_config[2] | (g_config[3] << 8));
    if (total < 9U || total > USB_CONFIG_BYTES) return MAIA_USB_UNSUPPORTED;
    r = get_descriptor(2U, total, g_config, &actual);
    if (r != MAIA_USB_OK) return r;
    r = maia_usb_parse_msc_config(g_config, actual, &g_link.info);
    if (r != MAIA_USB_OK) return r;

    maia_usb_setup(setup, 0x00U, 9U, g_link.info.configuration, 0U, 0U);
    return maia_esp32p4_usb_host_control(g_link.address, g_link.ep0_mps, setup,
                                         NULL, &actual, USB_CONTROL_TIMEOUT_MS);
}

static void copy_identity(void) {
    memcpy(g_status.vendor, g_msc.vendor, sizeof(g_status.vendor));
    memcpy(g_status.product, g_msc.product, sizeof(g_status.product));
    memcpy(g_status.revision, g_msc.revision, sizeof(g_status.revision));
    g_status.block_count = g_msc.block_count;
    g_status.sense_key = g_msc.sense_key;
    g_status.asc = g_msc.asc;
    g_status.ascq = g_msc.ascq;
}

static void mount_ready_medium(void) {
    if (maia_sd_block_device_init(&g_device, &g_msc.device.geometry,
                                  device_read, device_write, NULL) != MAIA_SD_OK) {
        set_state(MAIA_TAB5_USB_ERROR, MAIA_USB_UNSUPPORTED);
        return;
    }
    g_present = 1U;
    maia_vfs_result_t r = maia_vfs_mount_volume(MAIA_FATFS_VOLUME_USB, &g_device,
                                                USB_VFS_TICKS);
    if (r == MAIA_VFS_OK) {
        ++g_status.attach_count;
        set_state(MAIA_TAB5_USB_MOUNTED, MAIA_USB_OK);
    } else if (r == MAIA_VFS_NOT_FOUND) {
        set_state(MAIA_TAB5_USB_NO_FILESYSTEM, MAIA_USB_OK);
    } else if (g_present) {
        set_state(MAIA_TAB5_USB_ERROR, MAIA_USB_IO_ERROR);
    }
}

static void restart_controller(void) {
    maia_esp32p4_usb_host_stop();
    (void)maia_esp32p4_usb_host_start();
}

static void attach_device(void) {
    maia_usb_result_t r = MAIA_USB_IO_ERROR;
    set_state(MAIA_TAB5_USB_ENUMERATING, MAIA_USB_OK);
    for (uint32_t attempt = 0U; attempt < USB_ENUM_ATTEMPTS; ++attempt) {
        if (attempt != 0U) restart_controller();
        if (!lock_io(USB_IO_LOCK_TICKS)) return;
        r = enumerate();
        if (r == MAIA_USB_OK) {
            r = maia_usb_msc_attach(&g_msc, &g_transport, &g_link.info, NULL);
            copy_identity();
        }
        unlock_io();
        if (r == MAIA_USB_OK || r == MAIA_USB_NO_MEDIA || r == MAIA_USB_NOT_READY ||
            r == MAIA_USB_UNSUPPORTED || r == MAIA_USB_DISCONNECTED)
            break;
    }
    ++g_status.media_probes;
    if (r == MAIA_USB_OK) {
        mount_ready_medium();
    } else if (r == MAIA_USB_NO_MEDIA || r == MAIA_USB_NOT_READY) {
        set_state(MAIA_TAB5_USB_NO_MEDIA, r);
    } else if (r == MAIA_USB_UNSUPPORTED) {
        set_state(MAIA_TAB5_USB_UNSUPPORTED, r);
    } else if (r == MAIA_USB_DISCONNECTED) {
        set_state(MAIA_TAB5_USB_NO_DEVICE, r);
    } else {
        set_state(MAIA_TAB5_USB_ERROR, r);
    }
}

static void retry_media(void) {
    if (!lock_io(USB_IO_LOCK_TICKS)) return;
    maia_usb_result_t r = maia_usb_msc_probe_media(&g_msc);
    copy_identity();
    unlock_io();
    ++g_status.media_probes;
    if (r == MAIA_USB_OK) mount_ready_medium();
    else if (r == MAIA_USB_DISCONNECTED) set_state(MAIA_TAB5_USB_NO_DEVICE, r);
    else g_status.last_error = r;
}

/* Removes the volume and forgets the device; the port is reset by the next
 * enumeration. Returns 0 while VFS users still block the unmount. */
static int drop_device(int flush) {
    g_present = flush ? g_present : 0U;
    if (maia_fatfs_is_volume_mounted(MAIA_FATFS_VOLUME_USB)) {
        maia_vfs_result_t r = maia_vfs_unmount_volume(MAIA_FATFS_VOLUME_USB, flush,
                                                      USB_VFS_TICKS, NULL);
        if (r == MAIA_VFS_BUSY) return 0;
    }
    g_present = 0U;
    if (lock_io(USB_IO_LOCK_TICKS)) {
        if (flush && g_msc.ready) (void)maia_usb_msc_sync(&g_msc);
        maia_usb_msc_detach(&g_msc);
        unlock_io();
    }
    return 1;
}

static void sync_hcd_stats(void) {
    maia_esp32p4_usb_host_stats_t hcd;
    maia_esp32p4_usb_host_get_stats(&hcd);
    g_status.hcd_naks_retried = hcd.naks_retried;
    g_status.hcd_timeouts = hcd.timeouts;
    g_status.hcd_errors = hcd.errors;
    g_status.msc_commands = g_msc.stats.commands;
    g_status.msc_failures = g_msc.stats.command_failures;
    g_status.msc_stalls_cleared = g_msc.stats.stalls_cleared;
    g_status.msc_reset_recoveries = g_msc.stats.reset_recoveries;
}

static void service_entry(void *arg) {
    (void)arg;
    uint64_t next_media_probe = 0U;
    for (;;) {
        if (!maia_esp32p4_usb_host_started()) {
            maia_usb_result_t r = maia_esp32p4_usb_host_start();
            if (r != MAIA_USB_OK) {
                set_state(MAIA_TAB5_USB_OFF, r);
                (void)maia_task_wait_notification(USB_HCD_RETRY_MS);
                continue;
            }
            set_state(MAIA_TAB5_USB_NO_DEVICE, MAIA_USB_OK);
        }

        const uint32_t requests = g_requests;
        g_requests = 0U;
        const maia_tab5_usb_state_t state = g_status.state;
        const int connected = maia_esp32p4_usb_host_connected();
        const int attached = state != MAIA_TAB5_USB_NO_DEVICE &&
                             state != MAIA_TAB5_USB_OFF;

        if ((requests & REQUEST_RESCAN) ||
            (attached && (!connected || (requests & REQUEST_DROP)))) {
            if (!drop_device(0)) {
                g_requests |= requests;
                (void)maia_task_wait_notification(USB_POLL_MS);
                continue;
            }
            restart_controller();
            set_state(MAIA_TAB5_USB_NO_DEVICE, MAIA_USB_OK);
            if (requests & REQUEST_RESCAN) continue;
        } else if (!attached && connected) {
            attach_device();
            next_media_probe = maia_time_us() + USB_MEDIA_RETRY_MS * 1000ULL;
        } else if (state == MAIA_TAB5_USB_NO_MEDIA && maia_time_us() >= next_media_probe) {
            retry_media();
            next_media_probe = maia_time_us() + USB_MEDIA_RETRY_MS * 1000ULL;
        }
        sync_hcd_stats();
        (void)maia_task_wait_notification(USB_POLL_MS);
    }
}

int maia_tab5_usb_storage_start(void) {
    if (g_task >= 0) return 0;
    if (maia_mutex_init(&g_lock) != MAIA_OK) return -1;
    g_status.state = MAIA_TAB5_USB_OFF;
    maia_task_id_t id = -1;
    if (maia_task_create("usb_storage", service_entry, NULL, MAIA_PRIO_NORMAL,
                         g_stack, sizeof(g_stack), &id) != MAIA_OK)
        return -1;
    g_task = id;
    return 0;
}

void maia_tab5_usb_storage_get_status(maia_tab5_usb_status_t *out) {
    if (out != NULL) *out = g_status;
}

const char *maia_tab5_usb_state_name(maia_tab5_usb_state_t state) {
    switch (state) {
    case MAIA_TAB5_USB_OFF: return "off";
    case MAIA_TAB5_USB_NO_DEVICE: return "no device";
    case MAIA_TAB5_USB_ENUMERATING: return "enumerating";
    case MAIA_TAB5_USB_UNSUPPORTED: return "unsupported device";
    case MAIA_TAB5_USB_NO_MEDIA: return "no media";
    case MAIA_TAB5_USB_NO_FILESYSTEM: return "no FAT filesystem";
    case MAIA_TAB5_USB_MOUNTED: return "mounted";
    case MAIA_TAB5_USB_EJECTED: return "ejected";
    case MAIA_TAB5_USB_ERROR: return "error";
    default: return "?";
    }
}

int maia_tab5_usb_storage_eject(void) {
    if (g_status.state != MAIA_TAB5_USB_MOUNTED) return -1;
    if (!drop_device(1)) return -1;
    set_state(MAIA_TAB5_USB_EJECTED, MAIA_USB_OK);
    return 0;
}

int maia_tab5_usb_storage_rescan(void) {
    if (g_task < 0) return -1;
    g_requests |= REQUEST_RESCAN;
    wake_service();
    return 0;
}

int maia_tab5_usb_storage_mounted(void) {
    return maia_fatfs_is_volume_mounted(MAIA_FATFS_VOLUME_USB) != 0;
}

bool host_is_usb_mounted(void);
int32_t host_usb_unmount(void);

bool host_is_usb_mounted(void) {
    return maia_tab5_usb_storage_mounted() != 0;
}

int32_t host_usb_unmount(void) {
    return maia_tab5_usb_storage_eject() == 0 ? 0 : -1;
}
