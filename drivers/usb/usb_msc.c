#include <maia/drivers/usb_msc.h>

#include <string.h>

#define BOT_CBW_SIGNATURE UINT32_C(0x43425355)
#define BOT_CSW_SIGNATURE UINT32_C(0x53425355)
#define BOT_CBW_BYTES 31U
#define BOT_CSW_BYTES 13U
#define BOT_CSW_PASSED 0U
#define BOT_CSW_PHASE_ERROR 2U

#define SCSI_TEST_UNIT_READY 0x00U
#define SCSI_REQUEST_SENSE 0x03U
#define SCSI_INQUIRY 0x12U
#define SCSI_READ_CAPACITY_10 0x25U
#define SCSI_READ_10 0x28U
#define SCSI_WRITE_10 0x2aU
#define SCSI_SYNCHRONIZE_CACHE_10 0x35U

#define SENSE_NOT_READY 0x02U
#define SENSE_ILLEGAL_REQUEST 0x05U
#define SENSE_UNIT_ATTENTION 0x06U
#define SENSE_DATA_PROTECT 0x07U
#define ASC_MEDIUM_NOT_PRESENT 0x3aU

#define USB_REQ_CLEAR_FEATURE 0x01U
#define USB_FEATURE_ENDPOINT_HALT 0x00U
#define BOT_REQ_RESET 0xffU
#define BOT_REQ_GET_MAX_LUN 0xfeU

#define IO_ATTEMPTS 3U

const char *maia_usb_result_name(maia_usb_result_t result) {
    switch (result) {
    case MAIA_USB_OK: return "ok";
    case MAIA_USB_INVALID: return "invalid";
    case MAIA_USB_TIMEOUT: return "timeout";
    case MAIA_USB_STALL: return "stall";
    case MAIA_USB_IO_ERROR: return "io-error";
    case MAIA_USB_DISCONNECTED: return "disconnected";
    case MAIA_USB_NO_MEDIA: return "no-media";
    case MAIA_USB_UNSUPPORTED: return "unsupported";
    case MAIA_USB_PROTOCOL: return "protocol";
    case MAIA_USB_BUSY: return "busy";
    case MAIA_USB_WRITE_PROTECTED: return "write-protected";
    case MAIA_USB_NOT_READY: return "not-ready";
    }
    return "unknown";
}

static uint16_t le16(const uint8_t *p) {
    return (uint16_t)(p[0] | (p[1] << 8));
}

static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static uint32_t be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static void put_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static void put_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

void maia_usb_setup(uint8_t setup[8], uint8_t type, uint8_t request,
                    uint16_t value, uint16_t index, uint16_t length) {
    setup[0] = type;
    setup[1] = request;
    setup[2] = (uint8_t)value;
    setup[3] = (uint8_t)(value >> 8);
    setup[4] = (uint8_t)index;
    setup[5] = (uint8_t)(index >> 8);
    setup[6] = (uint8_t)length;
    setup[7] = (uint8_t)(length >> 8);
}

maia_usb_result_t maia_usb_parse_device(const uint8_t *device, size_t length,
                                        uint16_t *vendor, uint16_t *product,
                                        uint8_t *ep0_mps, uint8_t *configurations) {
    if (device == NULL || length < 18U || device[0] != 18U || device[1] != 1U)
        return MAIA_USB_PROTOCOL;
    const uint8_t mps = device[7];
    if (mps != 8U && mps != 16U && mps != 32U && mps != 64U) return MAIA_USB_PROTOCOL;
    if (device[17] == 0U) return MAIA_USB_PROTOCOL;
    if (vendor) *vendor = le16(device + 8);
    if (product) *product = le16(device + 10);
    if (ep0_mps) *ep0_mps = mps;
    if (configurations) *configurations = device[17];
    return MAIA_USB_OK;
}

static int valid_bulk_mps(uint16_t mps) {
    return mps == 8U || mps == 16U || mps == 32U || mps == 64U || mps == 512U;
}

maia_usb_result_t maia_usb_parse_msc_config(const uint8_t *config, size_t length,
                                            maia_usb_msc_info_t *out) {
    if (config == NULL || out == NULL || length < 9U || config[0] < 9U ||
        config[1] != 2U)
        return MAIA_USB_PROTOCOL;
    const size_t total = le16(config + 2);
    if (total < 9U || total > length) return MAIA_USB_PROTOCOL;

    maia_usb_msc_info_t info;
    memset(&info, 0, sizeof(info));
    int in_msc = 0, found = 0;
    for (size_t pos = config[0]; pos < total;) {
        const size_t size = config[pos];
        if (size < 2U || pos + size > total) return MAIA_USB_PROTOCOL;
        const uint8_t type = config[pos + 1U];
        if (type == 4U) {
            if (size < 9U) return MAIA_USB_PROTOCOL;
            if (found) break;
            in_msc = config[pos + 3U] == 0U && config[pos + 5U] == 8U &&
                     config[pos + 6U] == 6U && config[pos + 7U] == 0x50U;
            memset(&info, 0, sizeof(info));
            if (in_msc) info.interface = config[pos + 2U];
        } else if (type == 5U && in_msc) {
            if (size < 7U) return MAIA_USB_PROTOCOL;
            const uint8_t address = config[pos + 2U];
            const uint16_t mps = (uint16_t)(le16(config + pos + 4U) & 0x7ffU);
            if ((config[pos + 3U] & 3U) == 2U && valid_bulk_mps(mps) &&
                (address & 0x0fU) != 0U) {
                if ((address & 0x80U) && info.ep_in == 0U) {
                    info.ep_in = address;
                    info.mps_in = mps;
                } else if (!(address & 0x80U) && info.ep_out == 0U) {
                    info.ep_out = address;
                    info.mps_out = mps;
                }
                found = info.ep_in != 0U && info.ep_out != 0U;
            }
        }
        pos += size;
    }
    if (!found) return MAIA_USB_UNSUPPORTED;
    info.configuration = config[5];
    if (info.configuration == 0U) return MAIA_USB_PROTOCOL;
    *out = info;
    return MAIA_USB_OK;
}

void maia_usb_msc_default_timing(maia_usb_msc_timing_t *timing) {
    timing->command_timeout_ms = 1000U;
    timing->data_timeout_ms = 10000U;
    timing->ready_attempts = 10U;
    timing->ready_interval_ms = 300U;
}

maia_sd_result_t maia_usb_msc_to_sd_result(maia_usb_result_t result) {
    switch (result) {
    case MAIA_USB_OK: return MAIA_SD_OK;
    case MAIA_USB_INVALID: return MAIA_SD_INVALID;
    case MAIA_USB_TIMEOUT: return MAIA_SD_TIMEOUT;
    case MAIA_USB_NO_MEDIA: return MAIA_SD_NO_MEDIA;
    case MAIA_USB_BUSY: return MAIA_SD_BUSY;
    case MAIA_USB_UNSUPPORTED: return MAIA_SD_UNSUPPORTED;
    case MAIA_USB_DISCONNECTED:
    case MAIA_USB_NOT_READY: return MAIA_SD_NOT_READY;
    default: return MAIA_SD_IO_ERROR;
    }
}

static maia_usb_result_t control(maia_usb_msc_t *msc, uint8_t type, uint8_t request,
                                 uint16_t value, uint16_t index, void *data,
                                 uint16_t length, uint32_t *actual) {
    uint8_t setup[8];
    uint32_t got = 0U;
    maia_usb_setup(setup, type, request, value, index, length);
    maia_usb_result_t r = msc->transport->control(msc->transport->context, setup,
                                                  data, &got,
                                                  msc->timing.command_timeout_ms);
    if (actual) *actual = got;
    return r;
}

static maia_usb_result_t clear_halt(maia_usb_msc_t *msc, uint8_t endpoint) {
    maia_usb_result_t r = control(msc, 0x02U, USB_REQ_CLEAR_FEATURE,
                                  USB_FEATURE_ENDPOINT_HALT, endpoint, NULL, 0U, NULL);
    if (r == MAIA_USB_OK) {
        msc->transport->reset_toggle(msc->transport->context, endpoint);
        ++msc->stats.stalls_cleared;
    }
    return r;
}

/* BOT 5.3.4: Bulk-Only Mass Storage Reset, then clear both bulk halts. */
static maia_usb_result_t reset_recovery(maia_usb_msc_t *msc) {
    ++msc->stats.reset_recoveries;
    maia_usb_result_t r = control(msc, 0x21U, BOT_REQ_RESET, 0U,
                                  msc->info.interface, NULL, 0U, NULL);
    if (r == MAIA_USB_DISCONNECTED) return r;
    maia_usb_result_t in = clear_halt(msc, msc->info.ep_in);
    maia_usb_result_t out = clear_halt(msc, msc->info.ep_out);
    if (in == MAIA_USB_DISCONNECTED || out == MAIA_USB_DISCONNECTED)
        return MAIA_USB_DISCONNECTED;
    if (r != MAIA_USB_OK) return r;
    return in != MAIA_USB_OK ? in : out;
}

static maia_usb_result_t bulk(maia_usb_msc_t *msc, uint8_t endpoint, void *data,
                              uint32_t length, uint32_t *actual, uint32_t timeout) {
    *actual = 0U;
    return msc->transport->bulk(msc->transport->context, endpoint, data, length,
                                actual, timeout);
}

static maia_usb_result_t fail_with_recovery(maia_usb_msc_t *msc, maia_usb_result_t r) {
    if (r != MAIA_USB_DISCONNECTED && reset_recovery(msc) == MAIA_USB_DISCONNECTED)
        return MAIA_USB_DISCONNECTED;
    return r;
}

/* The device returns the CSW only after finishing the command (for writes,
 * after programming flash), so it gets the command's own timeout. */
static maia_usb_result_t read_csw(maia_usb_msc_t *msc, uint8_t *csw, uint32_t *actual,
                                  uint32_t timeout) {
    maia_usb_result_t r = bulk(msc, msc->info.ep_in, csw, BOT_CSW_BYTES, actual,
                               timeout);
    if (r == MAIA_USB_STALL) {
        r = clear_halt(msc, msc->info.ep_in);
        if (r == MAIA_USB_OK)
            r = bulk(msc, msc->info.ep_in, csw, BOT_CSW_BYTES, actual, timeout);
    }
    return r;
}

/* One BOT command. *status receives the CSW status (0 passed, 1 failed). */
static maia_usb_result_t bot_command(maia_usb_msc_t *msc, const uint8_t *cdb,
                                     uint8_t cdb_len, int data_in, void *data,
                                     uint32_t data_len, uint32_t timeout,
                                     uint8_t *status, uint32_t *residue) {
    uint8_t cbw[BOT_CBW_BYTES];
    uint8_t csw[BOT_CSW_BYTES];
    uint32_t actual = 0U;
    const uint32_t tag = ++msc->tag;

    ++msc->stats.commands;
    memset(cbw, 0, sizeof(cbw));
    put_le32(cbw, BOT_CBW_SIGNATURE);
    put_le32(cbw + 4, tag);
    put_le32(cbw + 8, data_len);
    cbw[12] = data_in ? 0x80U : 0U;
    cbw[13] = msc->lun;
    cbw[14] = cdb_len;
    memcpy(cbw + 15, cdb, cdb_len);

    maia_usb_result_t r = bulk(msc, msc->info.ep_out, cbw, BOT_CBW_BYTES, &actual,
                               msc->timing.command_timeout_ms);
    if (r == MAIA_USB_OK && actual != BOT_CBW_BYTES) r = MAIA_USB_PROTOCOL;
    if (r != MAIA_USB_OK) return fail_with_recovery(msc, r);

    uint32_t transferred = 0U;
    if (data_len != 0U) {
        const uint8_t ep = data_in ? msc->info.ep_in : msc->info.ep_out;
        r = bulk(msc, ep, data, data_len, &transferred, timeout);
        if (r == MAIA_USB_STALL) {
            /* The device ended the data phase early; the CSW still follows. */
            r = clear_halt(msc, ep);
            if (r != MAIA_USB_OK) return fail_with_recovery(msc, r);
        } else if (r != MAIA_USB_OK) {
            return fail_with_recovery(msc, r);
        }
    }

    r = read_csw(msc, csw, &actual,
                 timeout > msc->timing.command_timeout_ms ? timeout
                                                          : msc->timing.command_timeout_ms);
    if (r != MAIA_USB_OK) return fail_with_recovery(msc, r);
    if (actual != BOT_CSW_BYTES || le32(csw) != BOT_CSW_SIGNATURE ||
        le32(csw + 4) != tag || csw[12] >= BOT_CSW_PHASE_ERROR)
        return fail_with_recovery(msc, MAIA_USB_PROTOCOL);

    *status = csw[12];
    /* Trust the bytes actually moved when the device reports less residue. */
    const uint32_t reported = le32(csw + 8);
    const uint32_t missing = data_len - transferred;
    *residue = reported > missing ? reported : missing;
    if (*residue > data_len) *residue = data_len;
    return MAIA_USB_OK;
}

static maia_usb_result_t request_sense(maia_usb_msc_t *msc) {
    const uint8_t cdb[6] = {SCSI_REQUEST_SENSE, 0U, 0U, 0U, 18U, 0U};
    uint8_t sense[18];
    uint8_t status = 0xffU;
    uint32_t residue = 0U;
    memset(sense, 0, sizeof(sense));
    maia_usb_result_t r = bot_command(msc, cdb, sizeof(cdb), 1, sense, sizeof(sense),
                                      msc->timing.command_timeout_ms, &status, &residue);
    if (r != MAIA_USB_OK) return r;
    if (status != BOT_CSW_PASSED || residue > sizeof(sense) - 14U ||
        (sense[0] & 0x7eU) != 0x70U)
        return MAIA_USB_PROTOCOL;
    msc->sense_key = sense[2] & 0x0fU;
    msc->asc = sense[12];
    msc->ascq = sense[13];
    return MAIA_USB_OK;
}

static maia_usb_result_t sense_result(const maia_usb_msc_t *msc) {
    switch (msc->sense_key) {
    case SENSE_NOT_READY:
    case SENSE_UNIT_ATTENTION:
        return msc->asc == ASC_MEDIUM_NOT_PRESENT ? MAIA_USB_NO_MEDIA : MAIA_USB_NOT_READY;
    case SENSE_DATA_PROTECT:
        return MAIA_USB_WRITE_PROTECTED;
    case SENSE_ILLEGAL_REQUEST:
        return MAIA_USB_UNSUPPORTED;
    default:
        return MAIA_USB_IO_ERROR;
    }
}

/* Runs a SCSI command; a failed CSW is turned into a result via REQUEST SENSE. */
static maia_usb_result_t scsi(maia_usb_msc_t *msc, const uint8_t *cdb, uint8_t cdb_len,
                              int data_in, void *data, uint32_t data_len,
                              uint32_t timeout, uint32_t *residue) {
    uint8_t status = 0xffU;
    uint32_t left = 0U;
    msc->sense_key = msc->asc = msc->ascq = 0U;
    maia_usb_result_t r = bot_command(msc, cdb, cdb_len, data_in, data, data_len,
                                      timeout, &status, &left);
    if (residue) *residue = left;
    if (r == MAIA_USB_OK && status == BOT_CSW_PASSED) return MAIA_USB_OK;
    ++msc->stats.command_failures;
    if (r == MAIA_USB_OK) {
        r = request_sense(msc);
        if (r == MAIA_USB_OK) return sense_result(msc);
    }
    if (r == MAIA_USB_DISCONNECTED) msc->ready = 0U;
    return r;
}

static maia_usb_result_t test_unit_ready(maia_usb_msc_t *msc) {
    const uint8_t cdb[6] = {SCSI_TEST_UNIT_READY, 0U, 0U, 0U, 0U, 0U};
    return scsi(msc, cdb, sizeof(cdb), 0, NULL, 0U, msc->timing.command_timeout_ms, NULL);
}

static void copy_trimmed(char *out, const uint8_t *in, size_t length) {
    size_t end = length;
    while (end > 0U && (in[end - 1U] == ' ' || in[end - 1U] == 0U)) --end;
    for (size_t i = 0U; i < end; ++i)
        out[i] = (in[i] >= 0x20U && in[i] < 0x7fU) ? (char)in[i] : '?';
    out[end] = '\0';
}

static maia_sd_result_t device_read(void *context, uint32_t first_block, uint32_t count,
                                    uint8_t *buffer, uint32_t *completed) {
    return maia_usb_msc_to_sd_result(
        maia_usb_msc_read((maia_usb_msc_t *)context, first_block, count, buffer, completed));
}

static maia_sd_result_t device_write(void *context, uint32_t first_block, uint32_t count,
                                     const uint8_t *buffer, uint32_t *completed) {
    return maia_usb_msc_to_sd_result(
        maia_usb_msc_write((maia_usb_msc_t *)context, first_block, count, buffer, completed));
}

static int retry_ready(maia_usb_result_t r) {
    return r == MAIA_USB_NO_MEDIA || r == MAIA_USB_NOT_READY || r == MAIA_USB_TIMEOUT ||
           r == MAIA_USB_PROTOCOL || r == MAIA_USB_STALL;
}

maia_usb_result_t maia_usb_msc_probe_media(maia_usb_msc_t *msc) {
    if (msc == NULL || msc->transport == NULL) return MAIA_USB_INVALID;
    msc->ready = 0U;
    msc->device.initialized = 0U;

    maia_usb_result_t r = MAIA_USB_NOT_READY;
    const uint32_t attempts = msc->timing.ready_attempts ? msc->timing.ready_attempts : 1U;
    for (uint32_t attempt = 0U; attempt < attempts; ++attempt) {
        if (attempt != 0U) {
            ++msc->stats.not_ready_retries;
            msc->transport->delay_ms(msc->transport->context, msc->timing.ready_interval_ms);
        }
        r = test_unit_ready(msc);
        if (!retry_ready(r)) break;
    }
    if (r != MAIA_USB_OK) return r;

    const uint8_t cdb[10] = {SCSI_READ_CAPACITY_10};
    uint8_t capacity[8];
    uint32_t residue = 0U;
    memset(capacity, 0, sizeof(capacity));
    r = scsi(msc, cdb, sizeof(cdb), 1, capacity, sizeof(capacity),
             msc->timing.command_timeout_ms, &residue);
    if (r != MAIA_USB_OK) return r;
    if (residue != 0U) return MAIA_USB_PROTOCOL;
    const uint32_t last = be32(capacity);
    const uint32_t block = be32(capacity + 4);
    if (last == UINT32_MAX || block != MAIA_SD_BLOCK_BYTES) return MAIA_USB_UNSUPPORTED;

    msc->block_size = block;
    msc->block_count = (uint64_t)last + 1U;
    maia_sd_geometry_t geometry = {msc->block_count};
    if (maia_sd_block_device_init(&msc->device, &geometry, device_read, device_write,
                                  msc) != MAIA_SD_OK)
        return MAIA_USB_UNSUPPORTED;
    msc->ready = 1U;
    return MAIA_USB_OK;
}

maia_usb_result_t maia_usb_msc_attach(maia_usb_msc_t *msc,
                                      const maia_usb_msc_transport_t *transport,
                                      const maia_usb_msc_info_t *info,
                                      const maia_usb_msc_timing_t *timing) {
    if (msc == NULL || transport == NULL || info == NULL || transport->bulk == NULL ||
        transport->control == NULL || transport->reset_toggle == NULL ||
        transport->delay_ms == NULL || info->ep_in == 0U || info->ep_out == 0U)
        return MAIA_USB_INVALID;

    memset(msc, 0, sizeof(*msc));
    msc->transport = transport;
    msc->info = *info;
    if (timing) msc->timing = *timing;
    else maia_usb_msc_default_timing(&msc->timing);

    /* Devices with a single LUN may stall GET MAX LUN (BOT 3.2). */
    uint8_t max_lun = 0U;
    uint32_t actual = 0U;
    maia_usb_result_t r = control(msc, 0xa1U, BOT_REQ_GET_MAX_LUN, 0U,
                                  info->interface, &max_lun, 1U, &actual);
    if (r == MAIA_USB_DISCONNECTED) return r;
    msc->max_lun = (r == MAIA_USB_OK && actual == 1U) ? (uint8_t)(max_lun & 0x0fU) : 0U;

    const uint8_t cdb[6] = {SCSI_INQUIRY, 0U, 0U, 0U, 36U, 0U};
    uint8_t inquiry[36];
    uint32_t residue = 0U;
    memset(inquiry, 0, sizeof(inquiry));
    r = scsi(msc, cdb, sizeof(cdb), 1, inquiry, sizeof(inquiry),
             msc->timing.command_timeout_ms, &residue);
    if (r != MAIA_USB_OK) return r;
    if (sizeof(inquiry) - residue < 32U) return MAIA_USB_PROTOCOL;
    if ((inquiry[0] & 0x1fU) != 0U) return MAIA_USB_UNSUPPORTED;
    copy_trimmed(msc->vendor, inquiry + 8, 8U);
    copy_trimmed(msc->product, inquiry + 16, 16U);
    copy_trimmed(msc->revision, inquiry + 32, 4U);

    return maia_usb_msc_probe_media(msc);
}

static int retry_io(maia_usb_result_t r) {
    return r == MAIA_USB_NOT_READY || r == MAIA_USB_TIMEOUT || r == MAIA_USB_PROTOCOL ||
           r == MAIA_USB_STALL || r == MAIA_USB_IO_ERROR;
}

static maia_usb_result_t transfer(maia_usb_msc_t *msc, int write, uint32_t lba,
                                  uint32_t count, uint8_t *buffer, uint32_t *completed) {
    if (completed) *completed = 0U;
    if (msc == NULL || buffer == NULL || completed == NULL || count == 0U)
        return MAIA_USB_INVALID;
    if (!msc->ready) return MAIA_USB_NOT_READY;
    if ((uint64_t)lba + count > msc->block_count) return MAIA_USB_INVALID;

    while (*completed < count) {
        uint32_t blocks = count - *completed;
        if (blocks > MAIA_USB_MSC_MAX_BLOCKS_PER_COMMAND)
            blocks = MAIA_USB_MSC_MAX_BLOCKS_PER_COMMAND;
        uint8_t cdb[10] = {write ? SCSI_WRITE_10 : SCSI_READ_10};
        put_be32(cdb + 2, lba + *completed);
        cdb[7] = (uint8_t)(blocks >> 8);
        cdb[8] = (uint8_t)blocks;
        const uint32_t bytes = blocks * MAIA_SD_BLOCK_BYTES;
        uint8_t *chunk = buffer + (size_t)*completed * MAIA_SD_BLOCK_BYTES;

        maia_usb_result_t r = MAIA_USB_IO_ERROR;
        for (uint32_t attempt = 0U; attempt < IO_ATTEMPTS; ++attempt) {
            if (attempt != 0U) msc->transport->delay_ms(msc->transport->context, 10U);
            uint32_t residue = 0U;
            r = scsi(msc, cdb, sizeof(cdb), !write, chunk, bytes,
                     msc->timing.data_timeout_ms, &residue);
            if (r == MAIA_USB_OK && residue != 0U) r = MAIA_USB_IO_ERROR;
            if (!retry_io(r)) break;
        }
        if (r != MAIA_USB_OK) {
            if (r == MAIA_USB_NO_MEDIA || r == MAIA_USB_DISCONNECTED) {
                msc->ready = 0U;
                msc->device.initialized = 0U;
            }
            return r;
        }
        *completed += blocks;
    }
    return MAIA_USB_OK;
}

maia_usb_result_t maia_usb_msc_read(maia_usb_msc_t *msc, uint32_t lba, uint32_t count,
                                    uint8_t *buffer, uint32_t *completed) {
    return transfer(msc, 0, lba, count, buffer, completed);
}

maia_usb_result_t maia_usb_msc_write(maia_usb_msc_t *msc, uint32_t lba, uint32_t count,
                                     const uint8_t *buffer, uint32_t *completed) {
    /* The transport only reads from the buffer on OUT transfers. */
    return transfer(msc, 1, lba, count, (uint8_t *)(uintptr_t)buffer, completed);
}

maia_usb_result_t maia_usb_msc_sync(maia_usb_msc_t *msc) {
    if (msc == NULL) return MAIA_USB_INVALID;
    if (!msc->ready) return MAIA_USB_NOT_READY;
    const uint8_t cdb[10] = {SCSI_SYNCHRONIZE_CACHE_10};
    maia_usb_result_t r = scsi(msc, cdb, sizeof(cdb), 0, NULL, 0U,
                               msc->timing.data_timeout_ms, NULL);
    /* Many flash drives do not implement the command; they write through. */
    return r == MAIA_USB_UNSUPPORTED ? MAIA_USB_OK : r;
}

void maia_usb_msc_detach(maia_usb_msc_t *msc) {
    if (msc == NULL) return;
    msc->ready = 0U;
    msc->device.initialized = 0U;
}

maia_sd_block_device_t *maia_usb_msc_block_device(maia_usb_msc_t *msc) {
    if (msc == NULL || !msc->ready || msc->device.initialized != 1U) return NULL;
    return &msc->device;
}
