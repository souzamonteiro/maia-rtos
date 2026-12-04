/* Host tests for the USB MSC Bulk-Only/SCSI layer against a simulated drive. */
#include <maia/drivers/usb_msc.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(cond)                                                            \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__,   \
                    #cond);                                                    \
            ++failures;                                                        \
        }                                                                      \
    } while (0)

/* Descriptors captured from the Tab5 USB-A port (SanDisk, normal and
 * "2308 PRAM" states). */
static const uint8_t sandisk_device[18] = {
    0x12, 0x01, 0x10, 0x02, 0x00, 0x00, 0x00, 0x40, 0x81, 0x07,
    0xb1, 0x55, 0x10, 0x01, 0x01, 0x02, 0x03, 0x01};
static const uint8_t sandisk_config[32] = {
    0x09, 0x02, 0x20, 0x00, 0x01, 0x01, 0x00, 0x80, 0x96, 0x09, 0x04,
    0x00, 0x00, 0x02, 0x08, 0x06, 0x50, 0x00, 0x07, 0x05, 0x81, 0x02,
    0x00, 0x02, 0x00, 0x07, 0x05, 0x02, 0x02, 0x00, 0x02, 0x00};

#define DISK_BLOCKS 256U
#define EP_IN 0x81U
#define EP_OUT 0x02U

enum sim_state { WAIT_CBW, DATA_IN, DATA_OUT, SEND_CSW };

typedef struct sim {
    uint8_t disk[DISK_BLOCKS * 512U];
    enum sim_state state;
    uint32_t tag;
    uint32_t expected;
    uint8_t csw_status;
    uint32_t residue;
    uint8_t response[64 * 512];
    uint32_t response_len;
    uint32_t out_lba;
    uint8_t sense[3];
    int halted_in, halted_out;
    /* fault injection */
    int no_media_turs;       /* TURs failing with 02/3A before ready; <0 = forever */
    int unit_attention_reads;
    int stall_read_data;
    int csw_timeouts;
    uint32_t csw_latency_ms;  /* CSW requests with a shorter timeout time out */
    int bad_tag_csws;
    int disconnect_after_commands; /* <0 disabled */
    int write_protected;
    int stall_get_max_lun;
    /* observations */
    int commands, turs, bot_resets, clear_halts, toggle_resets, delays;
    int read_commands, write_commands;
    int bus_calls;
    int disconnected;
} sim_t;

static uint32_t rd_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static uint32_t rd_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static void wr_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

static void wr_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

static void fail_cmd(sim_t *s, uint8_t key, uint8_t asc) {
    s->sense[0] = key; s->sense[1] = asc; s->sense[2] = 0;
    s->csw_status = 1U;
}

static void begin_command(sim_t *s, const uint8_t *cbw) {
    const uint8_t *cdb = cbw + 15;
    const int in = (cbw[12] & 0x80U) != 0;
    s->tag = rd_le32(cbw + 4);
    s->expected = rd_le32(cbw + 8);
    s->csw_status = 0U;
    s->response_len = 0U;
    ++s->commands;

    switch (cdb[0]) {
    case 0x00: /* TEST UNIT READY */
        ++s->turs;
        if (s->no_media_turs != 0) {
            if (s->no_media_turs > 0) --s->no_media_turs;
            fail_cmd(s, 2U, 0x3aU);
        } else {
            memset(s->sense, 0, sizeof(s->sense));
        }
        break;
    case 0x03: /* REQUEST SENSE */
        memset(s->response, 0, 18);
        s->response[0] = 0x70U;
        s->response[2] = s->sense[0];
        s->response[7] = 10U;
        s->response[12] = s->sense[1];
        s->response_len = 18U;
        memset(s->sense, 0, sizeof(s->sense));
        break;
    case 0x12: /* INQUIRY */
        memset(s->response, 0, 36);
        s->response[0] = 0x00U;
        s->response[1] = 0x80U;
        memcpy(s->response + 8, "SanDisk ", 8);
        memcpy(s->response + 16, "SanDisk 3.2Gen1 ", 16);
        memcpy(s->response + 32, "DL17", 4);
        s->response_len = 36U;
        break;
    case 0x25: /* READ CAPACITY(10) */
        wr_be32(s->response, DISK_BLOCKS - 1U);
        wr_be32(s->response + 4, 512U);
        s->response_len = 8U;
        break;
    case 0x28: { /* READ(10) */
        const uint32_t lba = rd_be32(cdb + 2);
        const uint32_t n = (uint32_t)(cdb[7] << 8 | cdb[8]);
        ++s->read_commands;
        if (s->unit_attention_reads > 0) {
            --s->unit_attention_reads;
            fail_cmd(s, 6U, 0x28U);
            break;
        }
        if (lba + n > DISK_BLOCKS) { fail_cmd(s, 5U, 0x21U); break; }
        memcpy(s->response, s->disk + (size_t)lba * 512U, (size_t)n * 512U);
        s->response_len = n * 512U;
        break;
    }
    case 0x2a: { /* WRITE(10) */
        const uint32_t lba = rd_be32(cdb + 2);
        ++s->write_commands;
        s->out_lba = lba;
        if (s->write_protected) fail_cmd(s, 7U, 0x27U);
        break;
    }
    case 0x35:
        fail_cmd(s, 5U, 0x20U);
        break;
    default:
        fail_cmd(s, 5U, 0x20U);
        break;
    }

    if (s->expected == 0U) s->state = SEND_CSW;
    else s->state = in ? DATA_IN : DATA_OUT;
}

static maia_usb_result_t sim_bulk(void *context, uint8_t ep, void *data, uint32_t length,
                                  uint32_t *actual, uint32_t timeout_ms) {
    sim_t *s = context;
    (void)timeout_ms;
    ++s->bus_calls;
    *actual = 0U;
    if (s->disconnected) return MAIA_USB_DISCONNECTED;

    if (ep == EP_OUT) {
        if (s->halted_out) return MAIA_USB_STALL;
        if (s->state == WAIT_CBW) {
            if (s->disconnect_after_commands >= 0 &&
                s->commands >= s->disconnect_after_commands) {
                s->disconnected = 1;
                return MAIA_USB_DISCONNECTED;
            }
            const uint8_t *cbw = data;
            if (length != 31U || rd_le32(cbw) != 0x43425355U) {
                s->halted_in = s->halted_out = 1;
                return MAIA_USB_STALL;
            }
            begin_command(s, cbw);
            *actual = 31U;
            return MAIA_USB_OK;
        }
        if (s->state == DATA_OUT) {
            if (s->csw_status != 0U) {
                s->halted_out = 1;
                s->residue = s->expected;
                s->state = SEND_CSW;
                return MAIA_USB_STALL;
            }
            memcpy(s->disk + (size_t)s->out_lba * 512U, data, length);
            *actual = length;
            s->residue = s->expected - length;
            s->state = SEND_CSW;
            return MAIA_USB_OK;
        }
        return MAIA_USB_STALL;
    }

    if (ep != EP_IN) return MAIA_USB_INVALID;
    if (s->halted_in) return MAIA_USB_STALL;
    if (s->state == DATA_IN) {
        s->state = SEND_CSW;
        if (s->csw_status != 0U) {
            s->residue = s->expected;
            s->halted_in = 1;
            return MAIA_USB_STALL;
        }
        if (s->stall_read_data > 0 && s->response_len >= 512U) {
            --s->stall_read_data;
            fail_cmd(s, 4U, 0x44U);
            s->residue = s->expected;
            s->halted_in = 1;
            return MAIA_USB_STALL;
        }
        uint32_t n = s->response_len < length ? s->response_len : length;
        memcpy(data, s->response, n);
        *actual = n;
        s->residue = s->expected > n ? s->expected - n : 0U;
        return MAIA_USB_OK;
    }
    if (s->state == SEND_CSW) {
        if (s->csw_timeouts > 0) {
            --s->csw_timeouts;
            return MAIA_USB_TIMEOUT;
        }
        if (timeout_ms < s->csw_latency_ms) return MAIA_USB_TIMEOUT;
        uint8_t *csw = data;
        if (length < 13U) return MAIA_USB_IO_ERROR;
        wr_le32(csw, 0x53425355U);
        wr_le32(csw + 4, s->tag);
        if (s->bad_tag_csws > 0) {
            --s->bad_tag_csws;
            wr_le32(csw + 4, s->tag + 7U);
        }
        if (s->expected == 0U) s->residue = 0U;
        wr_le32(csw + 8, s->residue);
        csw[12] = s->csw_status;
        *actual = 13U;
        s->state = WAIT_CBW;
        return MAIA_USB_OK;
    }
    return MAIA_USB_TIMEOUT;
}

static maia_usb_result_t sim_control(void *context, const uint8_t setup[8], void *data,
                                     uint32_t *actual, uint32_t timeout_ms) {
    sim_t *s = context;
    (void)timeout_ms;
    ++s->bus_calls;
    *actual = 0U;
    if (s->disconnected) return MAIA_USB_DISCONNECTED;
    if (setup[0] == 0xa1U && setup[1] == 0xfeU) {
        if (s->stall_get_max_lun) return MAIA_USB_STALL;
        *(uint8_t *)data = 0U;
        *actual = 1U;
        return MAIA_USB_OK;
    }
    if (setup[0] == 0x21U && setup[1] == 0xffU) {
        ++s->bot_resets;
        s->state = WAIT_CBW;
        return MAIA_USB_OK;
    }
    if (setup[0] == 0x02U && setup[1] == 0x01U) {
        ++s->clear_halts;
        if (setup[4] == EP_IN) s->halted_in = 0;
        if (setup[4] == EP_OUT) s->halted_out = 0;
        return MAIA_USB_OK;
    }
    return MAIA_USB_STALL;
}

static void sim_reset_toggle(void *context, uint8_t ep) {
    (void)ep;
    ++((sim_t *)context)->toggle_resets;
}

static void sim_delay(void *context, uint32_t ms) {
    (void)ms;
    ++((sim_t *)context)->delays;
}

static sim_t *new_sim(maia_usb_msc_transport_t *transport) {
    sim_t *s = calloc(1, sizeof(*s));
    for (size_t i = 0; i < sizeof(s->disk); ++i) s->disk[i] = (uint8_t)(i * 7U + (i >> 9));
    s->disconnect_after_commands = -1;
    transport->context = s;
    transport->bulk = sim_bulk;
    transport->control = sim_control;
    transport->reset_toggle = sim_reset_toggle;
    transport->delay_ms = sim_delay;
    return s;
}

static maia_usb_msc_info_t sandisk_info(void) {
    maia_usb_msc_info_t info;
    CHECK(maia_usb_parse_msc_config(sandisk_config, sizeof(sandisk_config), &info) ==
          MAIA_USB_OK);
    return info;
}

static void test_descriptors(void) {
    uint16_t vid = 0, pid = 0;
    uint8_t mps = 0, configs = 0;
    CHECK(maia_usb_parse_device(sandisk_device, sizeof(sandisk_device), &vid, &pid, &mps,
                                &configs) == MAIA_USB_OK);
    CHECK(vid == 0x0781U && pid == 0x55b1U && mps == 64U && configs == 1U);

    maia_usb_msc_info_t info = sandisk_info();
    CHECK(info.configuration == 1U && info.interface == 0U);
    CHECK(info.ep_in == 0x81U && info.ep_out == 0x02U);
    CHECK(info.mps_in == 512U && info.mps_out == 512U);

    /* Truncated chain and wTotalLength beyond the buffer are rejected. */
    uint8_t bad[32];
    memcpy(bad, sandisk_config, sizeof(bad));
    bad[18] = 40U;
    maia_usb_msc_info_t untouched = {0};
    CHECK(maia_usb_parse_msc_config(bad, sizeof(bad), &untouched) == MAIA_USB_PROTOCOL);
    CHECK(untouched.ep_in == 0U);
    CHECK(maia_usb_parse_msc_config(sandisk_config, 31U, &untouched) == MAIA_USB_PROTOCOL);

    /* Composite device: HID interface first, then a full-speed MSC interface. */
    const uint8_t composite[] = {
        0x09, 0x02, 0x37, 0x00, 0x02, 0x02, 0x00, 0x80, 0x32,
        0x09, 0x04, 0x00, 0x00, 0x01, 0x03, 0x01, 0x01, 0x00,
        0x07, 0x05, 0x83, 0x03, 0x08, 0x00, 0x0a,
        0x09, 0x04, 0x01, 0x00, 0x02, 0x08, 0x06, 0x50, 0x00,
        0x07, 0x05, 0x84, 0x02, 0x40, 0x00, 0x00,
        0x07, 0x05, 0x05, 0x02, 0x40, 0x00, 0x00,
        0x07, 0x05, 0x86, 0x03, 0x08, 0x00, 0x0a};
    CHECK(maia_usb_parse_msc_config(composite, sizeof(composite), &info) == MAIA_USB_OK);
    CHECK(info.configuration == 2U && info.interface == 1U);
    CHECK(info.ep_in == 0x84U && info.ep_out == 0x05U && info.mps_in == 64U);

    /* HID only: not a mass-storage device. */
    CHECK(maia_usb_parse_msc_config(composite, 25U, &info) == MAIA_USB_PROTOCOL);
    uint8_t hid_only[25];
    memcpy(hid_only, composite, sizeof(hid_only));
    hid_only[2] = 25U;
    CHECK(maia_usb_parse_msc_config(hid_only, sizeof(hid_only), &info) == MAIA_USB_UNSUPPORTED);
}

static maia_usb_msc_timing_t fast_timing(void) {
    maia_usb_msc_timing_t t;
    maia_usb_msc_default_timing(&t);
    t.ready_attempts = 5U;
    return t;
}

static void test_attach_and_roundtrip(void) {
    maia_usb_msc_transport_t tr;
    sim_t *s = new_sim(&tr);
    maia_usb_msc_info_t info = sandisk_info();
    maia_usb_msc_timing_t timing = fast_timing();
    maia_usb_msc_t *msc = calloc(1, sizeof(*msc));
    s->stall_get_max_lun = 1;

    CHECK(maia_usb_msc_attach(msc, &tr, &info, &timing) == MAIA_USB_OK);
    CHECK(strcmp(msc->vendor, "SanDisk") == 0);
    CHECK(strcmp(msc->product, "SanDisk 3.2Gen1") == 0);
    CHECK(strcmp(msc->revision, "DL17") == 0);
    CHECK(msc->block_count == DISK_BLOCKS && msc->max_lun == 0U);
    CHECK(s->bot_resets == 0 && s->delays == 0);

    maia_sd_block_device_t *dev = maia_usb_msc_block_device(msc);
    CHECK(dev != NULL);

    /* 100 blocks need two READ(10) commands (64 + 36). */
    uint8_t *buf = malloc(100U * 512U);
    uint32_t done = 0U;
    CHECK(maia_sd_block_device_read(dev, 10U, 100U, buf, &done) == MAIA_SD_OK);
    CHECK(done == 100U && s->read_commands == 2);
    CHECK(memcmp(buf, s->disk + 10U * 512U, 100U * 512U) == 0);

    for (uint32_t i = 0; i < 100U * 512U; ++i) buf[i] = (uint8_t)(0xa5U ^ i);
    CHECK(maia_sd_block_device_write(dev, 120U, 100U, buf, &done) == MAIA_SD_OK);
    CHECK(done == 100U && s->write_commands == 2);
    CHECK(memcmp(s->disk + 120U * 512U, buf, 100U * 512U) == 0);

    /* Out of range never reaches the bus. */
    const int calls = s->bus_calls;
    CHECK(maia_usb_msc_read(msc, DISK_BLOCKS - 1U, 2U, buf, &done) == MAIA_USB_INVALID);
    CHECK(s->bus_calls == calls);

    /* SYNCHRONIZE CACHE unsupported (05/20) is treated as write-through. */
    CHECK(maia_usb_msc_sync(msc) == MAIA_USB_OK);

    /* A slow flash write delays the CSW past the command timeout but within
     * the data timeout; it must complete without recovery. */
    s->csw_latency_ms = timing.command_timeout_ms + 1U;
    CHECK(maia_sd_block_device_write(dev, 200U, 8U, buf, &done) == MAIA_SD_OK);
    CHECK(done == 8U && s->bot_resets == 0 && msc->stats.reset_recoveries == 0U);
    s->csw_latency_ms = 0U;
    free(buf);
    free(msc);
    free(s);
}

static void test_no_media(void) {
    maia_usb_msc_transport_t tr;
    sim_t *s = new_sim(&tr);
    maia_usb_msc_info_t info = sandisk_info();
    maia_usb_msc_timing_t timing = fast_timing();
    maia_usb_msc_t *msc = calloc(1, sizeof(*msc));

    /* Becomes ready after three "medium not present" answers. */
    s->no_media_turs = 3;
    CHECK(maia_usb_msc_attach(msc, &tr, &info, &timing) == MAIA_USB_OK);
    CHECK(s->turs == 4 && msc->stats.not_ready_retries == 3U && s->delays == 3);

    /* Never ready: bounded attempts, NO_MEDIA, no block device. */
    sim_t *s2 = new_sim(&tr);
    s2->no_media_turs = -1;
    CHECK(maia_usb_msc_attach(msc, &tr, &info, &timing) == MAIA_USB_NO_MEDIA);
    CHECK(s2->turs == 5 && s2->delays == 4);
    CHECK(msc->sense_key == 2U && msc->asc == 0x3aU);
    CHECK(maia_usb_msc_block_device(msc) == NULL);
    uint8_t block[512];
    uint32_t done = 0U;
    CHECK(maia_usb_msc_read(msc, 0U, 1U, block, &done) == MAIA_USB_NOT_READY);

    /* Medium appears later: probe_media brings the device up. */
    s2->no_media_turs = 0;
    CHECK(maia_usb_msc_probe_media(msc) == MAIA_USB_OK);
    CHECK(maia_usb_msc_read(msc, 0U, 1U, block, &done) == MAIA_USB_OK && done == 1U);
    free(msc);
    free(s);
    free(s2);
}

static void test_recovery(void) {
    maia_usb_msc_transport_t tr;
    sim_t *s = new_sim(&tr);
    maia_usb_msc_info_t info = sandisk_info();
    maia_usb_msc_timing_t timing = fast_timing();
    maia_usb_msc_t *msc = calloc(1, sizeof(*msc));
    CHECK(maia_usb_msc_attach(msc, &tr, &info, &timing) == MAIA_USB_OK);
    uint8_t buf[4 * 512];
    uint32_t done = 0U;

    /* Data-phase STALL: clear the halt, read the CSW, retry the command. */
    s->stall_read_data = 1;
    CHECK(maia_usb_msc_read(msc, 4U, 4U, buf, &done) == MAIA_USB_OK && done == 4U);
    CHECK(memcmp(buf, s->disk + 4U * 512U, sizeof(buf)) == 0);
    CHECK(s->clear_halts == 1 && s->toggle_resets == 1 && s->bot_resets == 0);

    /* CSW timeout: reset recovery (BOT reset + two clear halts), then retry. */
    s->csw_timeouts = 1;
    CHECK(maia_usb_msc_read(msc, 0U, 2U, buf, &done) == MAIA_USB_OK && done == 2U);
    CHECK(s->bot_resets == 1 && s->clear_halts == 3);
    CHECK(msc->stats.reset_recoveries == 1U);

    /* Wrong CSW tag is a protocol error handled the same way. */
    s->bad_tag_csws = 1;
    CHECK(maia_usb_msc_read(msc, 0U, 1U, buf, &done) == MAIA_USB_OK);
    CHECK(s->bot_resets == 2);

    /* Unit attention once: retried transparently. */
    s->unit_attention_reads = 1;
    CHECK(maia_usb_msc_read(msc, 7U, 1U, buf, &done) == MAIA_USB_OK);
    CHECK(memcmp(buf, s->disk + 7U * 512U, 512U) == 0);

    /* Persistent CSW timeouts end after a bounded number of attempts. */
    s->csw_timeouts = 1000;
    const int resets = s->bot_resets;
    CHECK(maia_usb_msc_read(msc, 0U, 1U, buf, &done) == MAIA_USB_TIMEOUT && done == 0U);
    CHECK(s->bot_resets - resets == 3);
    s->csw_timeouts = 0;
    CHECK(maia_usb_msc_read(msc, 0U, 1U, buf, &done) == MAIA_USB_OK);

    /* Write protection is reported without retries. */
    s->write_protected = 1;
    const int writes = s->write_commands;
    CHECK(maia_usb_msc_write(msc, 0U, 1U, buf, &done) == MAIA_USB_WRITE_PROTECTED);
    CHECK(s->write_commands - writes == 1);
    CHECK(maia_sd_block_device_write(&msc->device, 0U, 1U, buf, &done) == MAIA_SD_IO_ERROR);
    free(msc);
    free(s);
}

static void test_disconnect(void) {
    maia_usb_msc_transport_t tr;
    sim_t *s = new_sim(&tr);
    maia_usb_msc_info_t info = sandisk_info();
    maia_usb_msc_timing_t timing = fast_timing();
    maia_usb_msc_t *msc = calloc(1, sizeof(*msc));
    CHECK(maia_usb_msc_attach(msc, &tr, &info, &timing) == MAIA_USB_OK);
    uint8_t *buf = malloc(100U * 512U);
    uint32_t done = 0U;

    /* Unplugged after the first of two READ(10) commands. */
    s->disconnect_after_commands = s->commands + 1;
    CHECK(maia_usb_msc_read(msc, 0U, 100U, buf, &done) == MAIA_USB_DISCONNECTED);
    CHECK(done == 64U && !msc->ready && s->bot_resets == 0);
    const int calls = s->bus_calls;
    CHECK(maia_sd_block_device_read(&msc->device, 0U, 1U, buf, &done) == MAIA_SD_NOT_READY);
    CHECK(maia_usb_msc_read(msc, 0U, 1U, buf, &done) == MAIA_USB_NOT_READY);
    CHECK(s->bus_calls == calls);
    CHECK(maia_usb_msc_block_device(msc) == NULL);
    free(buf);
    free(msc);
    free(s);
}

static void test_invalid_transport(void) {
    maia_usb_msc_transport_t tr;
    sim_t *s = new_sim(&tr);
    maia_usb_msc_info_t info = sandisk_info();
    maia_usb_msc_t msc;
    tr.delay_ms = NULL;
    CHECK(maia_usb_msc_attach(&msc, &tr, &info, NULL) == MAIA_USB_INVALID);
    CHECK(s->bus_calls == 0);
    free(s);
}

int main(void) {
    test_descriptors();
    test_attach_and_roundtrip();
    test_no_media();
    test_recovery();
    test_disconnect();
    test_invalid_transport();
    if (failures) {
        fprintf(stderr, "usb_msc_test: %d failure(s)\n", failures);
        return 1;
    }
    puts("usb_msc_test: PASS");
    return 0;
}
