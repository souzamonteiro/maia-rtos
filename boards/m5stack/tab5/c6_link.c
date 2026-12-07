/* Tab5 ESP32-C6 link service: esp_hosted 1.4 SDIO transport bring-up.
 * Protocol constants follow ESP-IDF esp_hosted (Apache-2.0), see
 * platforms/tab5/managed_components/espressif__esp_hosted. */
#include <maia/boards/tab5_c6_link.h>

#include <maia/boards/tab5_sdio.h>
#include <maia/console.h>
#include <maia/kernel.h>
#include <maia/soc/esp32p4_sdio_irq.h>
#if defined(MAIA_DIAGNOSTIC_C6_IRQ_ONLY) || defined(MAIA_DIAGNOSTIC_C6_IRQ_TRACE)
#define MAIA_C6_IRQ_DIAGNOSTICS 1
#include <maia/arch/irq.h>
#include "c6_irq_diag.h"
#endif

#include "../../../network/c6_sta_rx_queue.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define C6_TASK_STACK_BYTES 4096U
#define C6_RX_BYTES 2048U
#define C6_TX_BYTES MAIA_SDIO_MAX_TRANSFER
#define C6_QUEUE_DEPTH 4U
#define C6_TASK_WAIT_MS 10U
#define C6_STATUS_POLL_MS 100U
#define C6_INIT_TIMEOUT_MS 5000U

#define REG_TOKEN_RDATA 0x44U
#define REG_INT_RAW 0x50U
#define REG_PACKET_LEN 0x60U
#define REG_HOST_TO_SLAVE_INTR 0x8CU
#define REG_INT_CLR 0xD4U
#define CMD53_END_ADDRESS 0x1F800U
#define LEN_MASK 0xFFFFFU
#define RX_BYTE_MAX 0x100000U
#define TX_BUFFER_MASK 0xFFFU
#define TX_BUFFER_MAX 0x1000U
#define SLAVE_BUFFER_BYTES 1536U
#define INT_NEW_PACKET (UINT32_C(1) << 23)
#define INT_START_THROTTLE (UINT32_C(1) << 7)
#define INT_STOP_THROTTLE (UINT32_C(1) << 6)
#define OPEN_DATA_PATH_MASK 0x01U

#define HEADER_BYTES 12U
#define C6_RX_CARRY_MAX_BYTES (HEADER_BYTES + MAIA_TAB5_C6_MAX_PAYLOAD_BYTES)
#define C6_RX_BUFFER_BYTES (C6_RX_BYTES + C6_RX_CARRY_MAX_BYTES)
#define IF_PRIV 5U
#define EVENT_INIT 0x22U
#define TAG_CAPABILITY 0x11U
#define CAP_CHECKSUM_ENABLED 0x80U
#define TAG_CHIP_ID 0x12U
#define TAG_CAP_EXT 0x16U
#define TAG_HOST_CAP 0x44U
#define TAG_RCVD_CHIP_ID 0x45U
#define TAG_RAW_TP 0x46U
#define TAG_THROTTLE_HIGH 0x47U
#define TAG_THROTTLE_LOW 0x48U

typedef struct c6_frame {
    maia_tab5_c6_packet_info_t info;
    uint8_t payload[MAIA_TAB5_C6_MAX_PAYLOAD_BYTES];
} c6_frame_t;

static maia_task_id_t g_task = -1;
static maia_tab5_c6_status_t g_status;
static uint8_t *g_rx;
static uint8_t *g_tx;
static c6_frame_t *g_rx_queue;
static c6_frame_t *g_tx_queue;
static maia_mutex_t g_rx_lock;
static maia_mutex_t g_tx_lock;
static maia_sem_t g_rx_items;
static maia_sem_t g_tx_items;
static maia_sem_t g_tx_space;
static size_t g_rx_head;
static size_t g_rx_tail;
static size_t g_rx_count_queue;
static size_t g_tx_head;
static size_t g_tx_tail;
static size_t g_tx_count_queue;
static uint32_t g_rx_count;
static uint32_t g_rx_carry_bytes;
static uint32_t g_tx_count;
static uint16_t g_tx_seq;
static uint8_t g_throttled;
static volatile uint32_t g_irq_notify_error;
static maia_tab5_c6_rx_handler_fn g_rx_handler;
static void put_hex(uint32_t value, unsigned digits);
static void put_dec(int32_t value);

#if defined(MAIA_C6_IRQ_DIAGNOSTICS)
typedef struct c6_irq_diagnostics {
    volatile uint32_t irq_callbacks;
    volatile uint32_t irq_latches;
    volatile uint32_t notify_success;
    volatile uint32_t notify_errors;
    volatile uint32_t service_wakes;
    volatile uint32_t service_timeouts;
    volatile uint32_t service_wait_errors;
    volatile uint32_t task_latches;
    volatile uint32_t poll_calls;
    volatile uint32_t remote_int_nonzero;
    volatile uint32_t irq_rearm_errors;
    volatile uint32_t service_core;
    volatile uint32_t irq_core;
    volatile uint32_t last_notify_result;
    volatile uint32_t initial_remote_int;
    volatile uint32_t last_remote_int;
} c6_irq_diagnostics_t;

static c6_irq_diagnostics_t g_irq_diagnostics;

static void irq_diag_store(volatile uint32_t *slot, uint32_t value) {
    __atomic_store_n(slot, value, __ATOMIC_RELAXED);
}

static void print_irq_diagnostics(void) {
    maia_console_puts("[C6] IRQ-DIAG cores service=");
    put_hex(maia_tab5_c6_irq_diag_read(&g_irq_diagnostics.service_core), 8U);
    maia_console_puts(" irq=");
    put_hex(maia_tab5_c6_irq_diag_read(&g_irq_diagnostics.irq_core), 8U);
    maia_console_puts(" callback=");
    put_dec((int32_t)maia_tab5_c6_irq_diag_read(&g_irq_diagnostics.irq_callbacks));
    maia_console_puts(" latch=");
    put_dec((int32_t)maia_tab5_c6_irq_diag_read(&g_irq_diagnostics.irq_latches));
    maia_console_puts(" notify_ok=");
    put_dec((int32_t)maia_tab5_c6_irq_diag_read(&g_irq_diagnostics.notify_success));
    maia_console_puts(" notify_err=");
    put_dec((int32_t)maia_tab5_c6_irq_diag_read(&g_irq_diagnostics.notify_errors));
    maia_console_puts(" notify_last=");
    put_dec((int32_t)maia_tab5_c6_irq_diag_read(&g_irq_diagnostics.last_notify_result));
    maia_console_puts("\n[C6] IRQ-DIAG wait_ok=");
    put_dec((int32_t)maia_tab5_c6_irq_diag_read(&g_irq_diagnostics.service_wakes));
    maia_console_puts(" wait_timeout=");
    put_dec((int32_t)maia_tab5_c6_irq_diag_read(&g_irq_diagnostics.service_timeouts));
    maia_console_puts(" wait_err=");
    put_dec((int32_t)maia_tab5_c6_irq_diag_read(&g_irq_diagnostics.service_wait_errors));
    maia_console_puts(" task_latch=");
    put_dec((int32_t)maia_tab5_c6_irq_diag_read(&g_irq_diagnostics.task_latches));
    maia_console_puts(" polls=");
    put_dec((int32_t)maia_tab5_c6_irq_diag_read(&g_irq_diagnostics.poll_calls));
    maia_console_puts(" remote_nonzero=");
    put_dec((int32_t)maia_tab5_c6_irq_diag_read(&g_irq_diagnostics.remote_int_nonzero));
    maia_console_puts(" rearm_err=");
    put_dec((int32_t)maia_tab5_c6_irq_diag_read(&g_irq_diagnostics.irq_rearm_errors));
    maia_console_puts(" int_initial=");
    put_hex(maia_tab5_c6_irq_diag_read(&g_irq_diagnostics.initial_remote_int), 8U);
    maia_console_puts(" int_last=");
    put_hex(maia_tab5_c6_irq_diag_read(&g_irq_diagnostics.last_remote_int), 8U);
    maia_console_puts("\n");
}

static void print_irq_hardware_snapshot(const char *stage) {
    maia_tab5_sdio_irq_diagnostic_t host = {0};
    maia_console_puts("[C6] IRQ-HW ");
    maia_console_puts(stage);
    maia_sdio_result_t result = maia_tab5_sdio_irq_diagnostic_snapshot(&host);
    if (result != MAIA_SDIO_OK) {
        maia_console_puts(" snapshot_error=");
        put_dec(result);
    } else {
        maia_console_puts(" ctrl=");
        put_hex(host.host_ctrl, 8U);
        maia_console_puts(" mask=");
        put_hex(host.host_intmask, 8U);
        maia_console_puts(" raw_before=");
        put_hex(host.host_rintsts_before, 8U);
        maia_console_puts(" raw_after=");
        put_hex(host.host_rintsts_after, 8U);
        maia_console_puts(" cccr_ien=");
        put_hex(host.cccr_int_enable, 2U);
    }
    maia_esp32p4_sdio_irq_snapshot_t clic = {0};
    if (maia_esp32p4_sdio_irq_read_snapshot(&clic)) {
        maia_console_puts(" clic_line=");
        put_dec((int32_t)clic.line);
        maia_console_puts(" map=");
        put_hex(clic.source_map, 8U);
        maia_console_puts(" clic_ctrl=");
        put_hex(clic.control, 8U);
    } else {
        maia_console_puts(" clic=unclaimed");
    }
    maia_console_puts("\n");
}
#endif

static void put_hex(uint32_t value, unsigned digits) {
    char text[11];
    text[0] = '0';
    text[1] = 'x';
    for (unsigned i = 0U; i < digits; ++i)
        text[2U + i] = "0123456789ABCDEF"[(value >> (4U * (digits - 1U - i))) & 15U];
    text[2U + digits] = '\0';
    maia_console_puts(text);
}

static void put_dec(int32_t value) {
    char text[12];
    unsigned pos = sizeof(text) - 1U;
    uint32_t magnitude = value < 0 ? (uint32_t)(-(value + 1)) + 1U : (uint32_t)value;
    text[pos] = '\0';
    do {
        text[--pos] = (char)('0' + magnitude % 10U);
        magnitude /= 10U;
    } while (magnitude != 0U);
    if (value < 0) text[--pos] = '-';
    maia_console_puts(&text[pos]);
}

static uint16_t get16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

static uint16_t checksum(const uint8_t *data, size_t length) {
    uint16_t sum = 0U;
    for (size_t i = 0U; i < length; ++i) sum = (uint16_t)(sum + data[i]);
    return sum;
}

static maia_sdio_result_t read_reg32(uint32_t reg, uint32_t *value) {
    uint8_t raw[4];
    maia_sdio_result_t r = maia_tab5_sdio_read(1U, reg, raw, sizeof(raw));
    if (r == MAIA_SDIO_OK)
        *value = (uint32_t)raw[0] | ((uint32_t)raw[1] << 8) | ((uint32_t)raw[2] << 16) |
                 ((uint32_t)raw[3] << 24);
    return r;
}

static maia_sdio_result_t write_reg32(uint32_t reg, uint32_t value) {
    uint8_t raw[4] = {(uint8_t)value, (uint8_t)(value >> 8), (uint8_t)(value >> 16),
                      (uint8_t)(value >> 24)};
    return maia_tab5_sdio_write(1U, reg, raw, sizeof(raw));
}

static void fail(const char *what, int32_t error) {
    g_status.last_error = error;
    maia_console_puts("[C6] ");
    maia_console_puts(what);
    maia_console_puts(" failed: ");
    put_dec(error);
    maia_console_puts("\n");
}

static maia_sdio_result_t send_packet(uint8_t if_type, uint8_t if_num,
                                       uint8_t flags, uint8_t throttle_cmd,
                                       uint8_t packet_type, const uint8_t *payload,
                                       uint16_t length) {
    if (payload == NULL || length == 0U ||
        length > MAIA_TAB5_C6_MAX_PAYLOAD_BYTES || if_type > 0x0FU ||
        if_num > 0x0FU || throttle_cmd > 3U) return MAIA_SDIO_INVALID;
    uint32_t total = HEADER_BYTES + length;
    if (total > 1536U) return MAIA_SDIO_INVALID;
    uint32_t needed = (total + SLAVE_BUFFER_BYTES - 1U) / SLAVE_BUFFER_BYTES;
    uint32_t token = 0U;
    maia_sdio_result_t r = MAIA_SDIO_OK;
    for (unsigned attempt = 0U; attempt < 100U; ++attempt) {
        r = read_reg32(REG_TOKEN_RDATA, &token);
        if (r != MAIA_SDIO_OK) return r;
        uint32_t available = (((token >> 16) & TX_BUFFER_MASK) + TX_BUFFER_MAX - g_tx_count) %
                             TX_BUFFER_MAX;
        if (available >= needed) break;
        if (attempt == 99U) return MAIA_SDIO_BUSY;
        maia_task_delay_ticks(1U);
    }
    uint32_t padded = (total + MAIA_SDIO_BLOCK_BYTES - 1U) &
                      ~(MAIA_SDIO_BLOCK_BYTES - 1U);
    if (padded > C6_TX_BYTES) return MAIA_SDIO_INVALID;
    memset(g_tx, 0, padded);
    g_tx[0] = (uint8_t)((if_type & 0x0FU) | ((if_num & 0x0FU) << 4));
    g_tx[1] = flags;
    put16(&g_tx[2], length);
    put16(&g_tx[4], HEADER_BYTES);
    put16(&g_tx[8], g_tx_seq++);
    g_tx[10] = throttle_cmd;
    g_tx[11] = packet_type;
    memcpy(&g_tx[HEADER_BYTES], payload, length);
    put16(&g_tx[6], checksum(g_tx, total));
    r = maia_tab5_sdio_write(1U, CMD53_END_ADDRESS - total, g_tx, padded);
    if (r != MAIA_SDIO_OK) return r;
    g_tx_count = (g_tx_count + needed) % TX_BUFFER_MAX;
    ++g_status.tx_packets;
    return MAIA_SDIO_OK;
}

static maia_sdio_result_t send_host_config(void) {
    uint8_t payload[17];
    static const uint8_t tags[5] = {TAG_HOST_CAP, TAG_RCVD_CHIP_ID, TAG_RAW_TP,
                                    TAG_THROTTLE_HIGH, TAG_THROTTLE_LOW};
    uint8_t values[5] = {0U, g_status.chip_id, 0U, 0U, 0U};
    payload[0] = EVENT_INIT;
    uint8_t len = 0U;
    for (unsigned i = 0U; i < 5U; ++i) {
        payload[2U + len++] = tags[i];
        payload[2U + len++] = 1U;
        payload[2U + len++] = values[i];
    }
    payload[1] = len;
    return send_packet(IF_PRIV, 0U, 0U, 0U, 0x33U, payload,
                       (uint16_t)(len + 2U));
}

static void parse_init_event(const uint8_t *data, uint16_t length) {
    uint16_t pos = 2U;
    uint16_t end = (uint16_t)(2U + data[1]);
    if (end > length) end = length;
    while (pos + 2U <= end) {
        uint8_t tag = data[pos], tag_len = data[pos + 1U];
        const uint8_t *value = &data[pos + 2U];
        if (pos + 2U + tag_len > end) break;
        if (tag == TAG_CAPABILITY && tag_len >= 1U) g_status.capabilities = value[0];
        else if (tag == TAG_CHIP_ID && tag_len >= 1U) g_status.chip_id = value[0];
        else if (tag == TAG_CAP_EXT && tag_len >= 4U)
            g_status.capabilities_ext = (uint32_t)value[0] | ((uint32_t)value[1] << 8) |
                                        ((uint32_t)value[2] << 16) | ((uint32_t)value[3] << 24);
        pos = (uint16_t)(pos + 2U + tag_len);
    }
    maia_console_puts("[C6] INIT event: chip_id=");
    put_hex(g_status.chip_id, 2U);
    maia_console_puts(" cap=");
    put_hex(g_status.capabilities, 2U);
    maia_console_puts(" cap_ext=");
    put_hex(g_status.capabilities_ext, 8U);
    maia_console_puts("\n");
    maia_sdio_result_t r = send_host_config();
    if (r != MAIA_SDIO_OK) {
        fail("host config", r);
        g_status.state = MAIA_TAB5_C6_ERROR;
        return;
    }
    maia_console_puts("[C6] host config sent; link ready\n");
    g_status.state = MAIA_TAB5_C6_READY;
#if defined(MAIA_C6_IRQ_DIAGNOSTICS)
    print_irq_diagnostics();
#endif
}

static int queue_received_packet(const maia_tab5_c6_packet_info_t *info,
                                 const uint8_t *payload) {
    if (maia_mutex_lock(&g_rx_lock, MAIA_TASK_WAIT_FOREVER) != MAIA_OK) {
        ++g_status.rx_dropped;
        return 0;
    }
    if (g_rx_count_queue == C6_QUEUE_DEPTH) {
        ++g_status.rx_dropped;
        (void)maia_mutex_unlock(&g_rx_lock, maia_task_current_id());
        return 0;
    }
    c6_frame_t *frame = &g_rx_queue[g_rx_tail];
    frame->info = *info;
    memcpy(frame->payload, payload, info->length);
    g_rx_tail = (g_rx_tail + 1U) % C6_QUEUE_DEPTH;
    ++g_rx_count_queue;
    g_status.rx_queued = (uint8_t)g_rx_count_queue;
    if (maia_sem_post(&g_rx_items) != MAIA_OK) {
        g_rx_tail = (g_rx_tail + C6_QUEUE_DEPTH - 1U) % C6_QUEUE_DEPTH;
        --g_rx_count_queue;
        g_status.rx_queued = (uint8_t)g_rx_count_queue;
        ++g_status.rx_dropped;
        (void)maia_mutex_unlock(&g_rx_lock, maia_task_current_id());
        return 0;
    }
    (void)maia_mutex_unlock(&g_rx_lock, maia_task_current_id());
    return 1;
}

static void handle_packet(uint8_t *packet, uint32_t available) {
    uint8_t if_type = packet[0] & 0x0FU;
    uint16_t length = get16(&packet[2]);
    uint16_t offset = get16(&packet[4]);
    uint16_t received = get16(&packet[6]);
    if (length == 0U || length > MAIA_TAB5_C6_MAX_PAYLOAD_BYTES ||
        offset != HEADER_BYTES || (uint32_t)offset + length > available) {
        ++g_status.malformed_packets;
        maia_console_puts("[C6] malformed packet len=");
        put_dec(length);
        maia_console_puts("\n");
        return;
    }
    put16(&packet[6], 0U);
    uint16_t computed = checksum(packet, (size_t)offset + length);
    put16(&packet[6], received);
    /* The slave fills the field only when it advertises CHECKSUM_ENABLED. */
    if ((g_status.capabilities & CAP_CHECKSUM_ENABLED) && computed != received) {
        ++g_status.checksum_errors;
        return;
    }
    ++g_status.rx_packets;
    const uint8_t *payload = packet + offset;
    if (if_type == IF_PRIV && packet[11] == 0x33U &&
        length >= 2U && payload[0] == EVENT_INIT) {
        parse_init_event(payload, length);
    }
    maia_tab5_c6_packet_info_t info = {
        .if_type = if_type,
        .if_num = packet[0] >> 4,
        .flags = packet[1],
        .throttle_cmd = packet[10] & 3U,
        .packet_type = packet[11],
        .sequence = get16(&packet[8]),
        .length = length
    };
    maia_c6_rx_route_result_t route = maia_c6_route_rx_packet(
        &info, payload, g_rx_handler, queue_received_packet);
    if (route == MAIA_C6_RX_ROUTE_STA_QUEUED) {
        ++g_status.sta_rx_packets;
    } else if (route == MAIA_C6_RX_ROUTE_STA_DROPPED) {
        ++g_status.sta_rx_dropped;
    } else if (route == MAIA_C6_RX_ROUTE_INVALID) {
        ++g_status.malformed_packets;
    } else if (route == MAIA_C6_RX_ROUTE_OTHER_QUEUED &&
               g_status.rx_packets <= 4U) {
        maia_console_puts("[C6] RX queued if=");
        put_dec(if_type);
        maia_console_puts(" len=");
        put_dec(length);
        maia_console_puts(" type=");
        put_hex(packet[11], 2U);
        maia_console_puts("\n");
    }
}

static void poll_slave(void) {
    uint32_t interrupts = 0U, packet_len = 0U;
    maia_sdio_result_t r = read_reg32(REG_INT_RAW, &interrupts);
    if (r != MAIA_SDIO_OK) { fail("INT_RAW read", r); return; }
#if defined(MAIA_C6_IRQ_DIAGNOSTICS)
    irq_diag_store(&g_irq_diagnostics.last_remote_int, interrupts);
    if (interrupts != 0U)
        maia_tab5_c6_irq_diag_increment(&g_irq_diagnostics.remote_int_nonzero);
#endif
    if (interrupts == 0U) return;
    r = write_reg32(REG_INT_CLR, interrupts);
    if (r != MAIA_SDIO_OK) { fail("INT_CLR write", r); return; }
    if (interrupts & INT_START_THROTTLE) g_throttled = 1U;
    if (interrupts & INT_STOP_THROTTLE) g_throttled = 0U;
    g_status.tx_throttled = g_throttled;
    if (!(interrupts & INT_NEW_PACKET)) return;
    r = read_reg32(REG_PACKET_LEN, &packet_len);
    if (r != MAIA_SDIO_OK) { fail("PACKET_LEN read", r); return; }
    uint32_t length = ((packet_len & LEN_MASK) + RX_BYTE_MAX - g_rx_count) % RX_BYTE_MAX;
    if (length == 0U) return;
    uint32_t data_left = length;
    while (data_left > 0U) {
        uint32_t chunk = data_left < C6_RX_BYTES ? data_left : C6_RX_BYTES;
        uint32_t padded = (chunk + MAIA_SDIO_BLOCK_BYTES - 1U) & ~(MAIA_SDIO_BLOCK_BYTES - 1U);
        uint32_t carry = g_rx_carry_bytes;
        r = maia_tab5_sdio_read(1U, CMD53_END_ADDRESS - data_left,
                                &g_rx[carry], padded);
        if (r != MAIA_SDIO_OK) { fail("packet read", r); break; }
        uint32_t available = carry + chunk;
        uint32_t pos = 0U;
        while (pos + HEADER_BYTES <= available) {
            if (g_rx[pos] == 0U && g_rx[pos + 1U] == 0U &&
                g_rx[pos + 2U] == 0U && g_rx[pos + 3U] == 0U) {
                pos = available;
                break;
            }
            uint16_t plen = get16(&g_rx[pos + 2U]);
            uint16_t poff = get16(&g_rx[pos + 4U]);
            if (plen == 0U || plen > MAIA_TAB5_C6_MAX_PAYLOAD_BYTES ||
                poff != HEADER_BYTES) {
                ++g_status.malformed_packets;
                maia_console_puts("[C6] malformed RX header len=");
                put_dec(plen);
                maia_console_puts(" offset=");
                put_dec(poff);
                maia_console_puts("\n");
                pos = available;
                break;
            }
            /* esp_hosted concatenates frames without inter-frame padding. */
            uint32_t packet_bytes = (uint32_t)poff + plen;
            if (packet_bytes > available - pos) break;
            handle_packet(&g_rx[pos], available - pos);
            pos += packet_bytes;
        }
        uint32_t carry_bytes = available - pos;
        int padding_only = 1;
        for (uint32_t i = 0U; i < carry_bytes; ++i) {
            if (g_rx[pos + i] != 0U) {
                padding_only = 0;
                break;
            }
        }
        if (padding_only) carry_bytes = 0U;
        if (carry_bytes > C6_RX_CARRY_MAX_BYTES) {
            ++g_status.malformed_packets;
            maia_console_puts("[C6] malformed RX carry\n");
            carry_bytes = 0U;
        }
        g_rx_carry_bytes = carry_bytes;
        if (carry_bytes != 0U) memmove(g_rx, &g_rx[pos], carry_bytes);
        data_left -= chunk;
    }
    g_rx_count = (g_rx_count + length) % RX_BYTE_MAX;
}

static void sdio_irq_wake(void *arg) {
    (void)arg;
#if defined(MAIA_C6_IRQ_DIAGNOSTICS)
    maia_tab5_c6_irq_diag_increment(&g_irq_diagnostics.irq_callbacks);
    irq_diag_store(&g_irq_diagnostics.irq_core, maia_arch_core_id());
#endif
#if defined(MAIA_C6_IRQ_DIAGNOSTICS)
    int latched = maia_tab5_sdio_take_irq();
    if (latched != 0)
        maia_tab5_c6_irq_diag_increment(&g_irq_diagnostics.irq_latches);
#else
    (void)maia_tab5_sdio_take_irq();
#endif
    maia_task_id_t task = g_task;
    maia_status_t notify_result =
        task < 0 ? MAIA_ERR_INVALID : maia_task_notify(task);
#if defined(MAIA_C6_IRQ_DIAGNOSTICS)
    irq_diag_store(&g_irq_diagnostics.last_notify_result,
                   (uint32_t)(int32_t)notify_result);
    if (notify_result == MAIA_OK)
        maia_tab5_c6_irq_diag_increment(&g_irq_diagnostics.notify_success);
    else
        maia_tab5_c6_irq_diag_increment(&g_irq_diagnostics.notify_errors);
#endif
    if (notify_result != MAIA_OK) g_irq_notify_error = 1U;
}

static int is_throttleable(uint8_t if_type) {
    return if_type == 1U || if_type == 2U || if_type == 7U;
}

static void process_queued_tx(void) {
    c6_frame_t pending;
    if (maia_mutex_lock(&g_tx_lock, MAIA_TASK_WAIT_FOREVER) != MAIA_OK) return;
    if (g_tx_count_queue == 0U) {
        (void)maia_mutex_unlock(&g_tx_lock, maia_task_current_id());
        return;
    }
    c6_frame_t *head = &g_tx_queue[g_tx_head];
    if (g_throttled && is_throttleable(head->info.if_type)) {
        (void)maia_mutex_unlock(&g_tx_lock, maia_task_current_id());
        return;
    }
    if (maia_sem_trywait(&g_tx_items) != MAIA_OK) {
        (void)maia_mutex_unlock(&g_tx_lock, maia_task_current_id());
        return;
    }
    memcpy(&pending, head, sizeof(pending));
    g_tx_head = (g_tx_head + 1U) % C6_QUEUE_DEPTH;
    --g_tx_count_queue;
    g_status.tx_queued = (uint8_t)g_tx_count_queue;
    (void)maia_sem_post(&g_tx_space);
    (void)maia_mutex_unlock(&g_tx_lock, maia_task_current_id());

    maia_sdio_result_t r = send_packet(
        pending.info.if_type, pending.info.if_num, pending.info.flags,
        pending.info.throttle_cmd, pending.info.packet_type, pending.payload,
        pending.info.length);
    if (r != MAIA_SDIO_OK) {
        ++g_status.tx_dropped;
        fail("queued TX", r);
    }
}

static void service_entry(void *arg) {
    (void)arg;
    g_task = maia_task_current_id();
#if defined(MAIA_C6_IRQ_DIAGNOSTICS)
    irq_diag_store(&g_irq_diagnostics.service_core, maia_arch_core_id());
#endif
    g_status.state = MAIA_TAB5_C6_PROBING;
    maia_tab5_sdio_info_t info = {0};
    maia_sdio_result_t r = maia_tab5_sdio_init(&info);
    g_status.ocr = info.ocr;
    g_status.clock_khz = info.clock_khz;
    g_status.bus_width = info.bus_width;
    g_status.sdio_stage = info.stage;
    maia_console_puts("[C6] SDIO init=");
    put_dec(r);
    maia_console_puts(" stage=");
    put_dec(info.stage);
    maia_console_puts(" ocr=");
    put_hex(info.ocr, 8U);
    maia_console_puts(" rca=");
    put_hex(info.rca, 4U);
    maia_console_puts(" cccr=");
    put_hex(info.cccr_rev, 2U);
    maia_console_puts(" cap=");
    put_hex(info.card_cap, 2U);
    maia_console_puts(" bus=");
    put_dec(info.bus_width);
    maia_console_puts(" clk_khz=");
    put_dec((int32_t)info.clock_khz);
    maia_console_puts(" cmd5=");
    put_dec(info.cmd5_attempts);
    maia_console_puts(" raw=");
    put_hex(info.raw_status, 8U);
    maia_console_puts("\n");
    if (r != MAIA_SDIO_OK) {
        g_status.last_error = r;
        g_status.state = MAIA_TAB5_C6_NO_CARD;
        for (;;) maia_task_delay_ticks(60000U);
    }

    if (maia_esp32p4_sdio_irq_claim(sdio_irq_wake, NULL)) {
#if defined(MAIA_C6_IRQ_DIAGNOSTICS)
        print_irq_hardware_snapshot("pre-enable");
#endif
        r = maia_tab5_sdio_irq_enable(1);
        if (r == MAIA_SDIO_OK) {
            g_status.sdio_irq_enabled = 1U;
            maia_console_puts("[C6] SDIO IRQ routed to kernel\n");
#if defined(MAIA_C6_IRQ_DIAGNOSTICS)
            print_irq_hardware_snapshot("armed");
#endif
        } else {
            fail("SDIO IRQ enable", r);
            maia_sdio_result_t disable_result = maia_tab5_sdio_irq_enable(0);
            if (disable_result != MAIA_SDIO_OK)
                fail("SDIO IRQ disable", disable_result);
            maia_console_puts("[C6] polling fallback active\n");
        }
    } else {
        maia_console_puts("[C6] SDIO IRQ route unavailable; polling fallback active\n");
    }
#if defined(MAIA_DIAGNOSTIC_C6_IRQ_ONLY)
    maia_console_puts("[C6] IRQ-only diagnostic: periodic status polling disabled\n");
#endif

    uint32_t token = 0U, packet_len = 0U, interrupts = 0U;
    (void)read_reg32(REG_TOKEN_RDATA, &token);
    (void)read_reg32(REG_PACKET_LEN, &packet_len);
    (void)read_reg32(REG_INT_RAW, &interrupts);
#if defined(MAIA_C6_IRQ_DIAGNOSTICS)
    irq_diag_store(&g_irq_diagnostics.initial_remote_int, interrupts);
    irq_diag_store(&g_irq_diagnostics.last_remote_int, interrupts);
#endif
    maia_console_puts("[C6] slave token=");
    put_hex(token, 8U);
    maia_console_puts(" packet_len=");
    put_hex(packet_len, 8U);
    maia_console_puts(" int_raw=");
    put_hex(interrupts, 8U);
    maia_console_puts("\n");
    g_rx_count = 0U;
    g_tx_count = 0U;

    r = maia_tab5_sdio_write_byte(1U, REG_HOST_TO_SLAVE_INTR, OPEN_DATA_PATH_MASK);
    if (r != MAIA_SDIO_OK) {
        fail("open data path", r);
        g_status.state = MAIA_TAB5_C6_ERROR;
        for (;;) maia_task_delay_ticks(60000U);
    }
    g_status.state = MAIA_TAB5_C6_WAIT_INIT;
    uint64_t start = maia_tick_get();
#if !defined(MAIA_DIAGNOSTIC_C6_IRQ_ONLY)
    uint64_t last_status_poll = start;
#endif
    int timeout_reported = 0;
    for (;;) {
        maia_status_t wake = maia_task_wait_notification(C6_TASK_WAIT_MS);
#if defined(MAIA_C6_IRQ_DIAGNOSTICS)
        if (wake == MAIA_OK)
            maia_tab5_c6_irq_diag_increment(&g_irq_diagnostics.service_wakes);
        else if (wake == MAIA_ERR_TIMEOUT)
            maia_tab5_c6_irq_diag_increment(&g_irq_diagnostics.service_timeouts);
        else
            maia_tab5_c6_irq_diag_increment(&g_irq_diagnostics.service_wait_errors);
#endif
        if (wake != MAIA_OK && wake != MAIA_ERR_TIMEOUT) {
            fail("SDIO notification wait", wake);
        }
        uint64_t now = maia_tick_get();
        if (g_irq_notify_error != 0U) {
            g_irq_notify_error = 0U;
            fail("SDIO IRQ task notification", MAIA_SDIO_HOST_STATE);
        }
        int should_poll = wake == MAIA_OK;
#if !defined(MAIA_DIAGNOSTIC_C6_IRQ_ONLY)
        if (!should_poll && now - last_status_poll >= C6_STATUS_POLL_MS)
            should_poll = 1;
#endif
        if (should_poll) {
#if defined(MAIA_C6_IRQ_DIAGNOSTICS)
            maia_tab5_c6_irq_diag_increment(&g_irq_diagnostics.poll_calls);
#endif
#if defined(MAIA_C6_IRQ_DIAGNOSTICS)
            int task_latched = maia_tab5_sdio_take_irq();
            if (task_latched != 0)
                maia_tab5_c6_irq_diag_increment(&g_irq_diagnostics.task_latches);
#else
            (void)maia_tab5_sdio_take_irq();
#endif
            poll_slave();
#if !defined(MAIA_DIAGNOSTIC_C6_IRQ_ONLY)
            last_status_poll = now;
#endif
            if (g_status.sdio_irq_enabled && !maia_esp32p4_sdio_irq_rearm()) {
                g_status.sdio_irq_enabled = 0U;
#if defined(MAIA_C6_IRQ_DIAGNOSTICS)
                maia_tab5_c6_irq_diag_increment(&g_irq_diagnostics.irq_rearm_errors);
                print_irq_diagnostics();
                print_irq_hardware_snapshot("rearm-failure");
#endif
                maia_sdio_result_t disable_result = maia_tab5_sdio_irq_enable(0);
                if (disable_result != MAIA_SDIO_OK)
                    fail("SDIO IRQ disable after route loss", disable_result);
                maia_console_puts("[C6] SDIO IRQ route lost; polling fallback active\n");
            }
        }
        process_queued_tx();
        if (!timeout_reported && g_status.state == MAIA_TAB5_C6_WAIT_INIT &&
            now - start > C6_INIT_TIMEOUT_MS) {
            maia_console_puts("[C6] no INIT event after 5 s\n");
#if defined(MAIA_C6_IRQ_DIAGNOSTICS)
            print_irq_diagnostics();
            print_irq_hardware_snapshot("timeout");
#endif
            timeout_reported = 1;
        }
    }
}

int maia_tab5_c6_link_start(void) {
    if (g_task >= 0) return 0;
    g_status.state = MAIA_TAB5_C6_OFF;
    uint8_t *stack = maia_mem_alloc_aligned(C6_TASK_STACK_BYTES, 16U);
    if (g_rx == NULL) g_rx = maia_mem_alloc_aligned(C6_RX_BUFFER_BYTES, 4U);
    if (g_tx == NULL) g_tx = maia_mem_alloc_aligned(C6_TX_BYTES, 4U);
    if (g_rx_queue == NULL)
        g_rx_queue = maia_mem_alloc_aligned(sizeof(c6_frame_t) * C6_QUEUE_DEPTH, 16U);
    if (g_tx_queue == NULL)
        g_tx_queue = maia_mem_alloc_aligned(sizeof(c6_frame_t) * C6_QUEUE_DEPTH, 16U);
    if (stack == NULL || g_rx == NULL || g_tx == NULL ||
        g_rx_queue == NULL || g_tx_queue == NULL) {
        if (stack != NULL) (void)maia_mem_free(stack);
        if (g_rx != NULL) { (void)maia_mem_free(g_rx); g_rx = NULL; }
        if (g_tx != NULL) { (void)maia_mem_free(g_tx); g_tx = NULL; }
        if (g_rx_queue != NULL) { (void)maia_mem_free(g_rx_queue); g_rx_queue = NULL; }
        if (g_tx_queue != NULL) { (void)maia_mem_free(g_tx_queue); g_tx_queue = NULL; }
        return -1;
    }
    if (maia_mutex_init(&g_rx_lock) != MAIA_OK ||
        maia_mutex_init(&g_tx_lock) != MAIA_OK ||
        maia_sem_init(&g_rx_items, 0U, C6_QUEUE_DEPTH) != MAIA_OK ||
        maia_sem_init(&g_tx_items, 0U, C6_QUEUE_DEPTH) != MAIA_OK ||
        maia_sem_init(&g_tx_space, C6_QUEUE_DEPTH, C6_QUEUE_DEPTH) != MAIA_OK) {
        (void)maia_mem_free(stack);
        (void)maia_mem_free(g_rx); g_rx = NULL;
        (void)maia_mem_free(g_tx); g_tx = NULL;
        (void)maia_mem_free(g_rx_queue); g_rx_queue = NULL;
        (void)maia_mem_free(g_tx_queue); g_tx_queue = NULL;
        return -1;
    }
    if (maia_c6_sta_rx_queue_init() != MAIA_TAB5_C6_OK) {
        (void)maia_mem_free(stack);
        (void)maia_mem_free(g_rx); g_rx = NULL;
        (void)maia_mem_free(g_tx); g_tx = NULL;
        (void)maia_mem_free(g_rx_queue); g_rx_queue = NULL;
        (void)maia_mem_free(g_tx_queue); g_tx_queue = NULL;
        return -1;
    }
    memset(g_rx_queue, 0, sizeof(c6_frame_t) * C6_QUEUE_DEPTH);
    memset(g_tx_queue, 0, sizeof(c6_frame_t) * C6_QUEUE_DEPTH);
    g_rx_head = g_rx_tail = g_rx_count_queue = 0U;
    g_tx_head = g_tx_tail = g_tx_count_queue = 0U;
    g_rx_carry_bytes = 0U;
    g_status.rx_queued = 0U;
    g_status.tx_queued = 0U;
    g_status.sdio_irq_enabled = 0U;
    g_irq_notify_error = 0U;
#if defined(MAIA_C6_IRQ_DIAGNOSTICS)
    irq_diag_store(&g_irq_diagnostics.irq_core, UINT32_MAX);
    irq_diag_store(&g_irq_diagnostics.last_notify_result,
                   (uint32_t)(int32_t)MAIA_ERR_EMPTY);
#endif
    maia_task_id_t id = -1;
    if (maia_task_create("c6_link", service_entry, NULL, MAIA_PRIO_NORMAL, stack,
                         C6_TASK_STACK_BYTES, &id) != MAIA_OK) {
        (void)maia_mem_free(stack);
        (void)maia_mem_free(g_rx); g_rx = NULL;
        (void)maia_mem_free(g_tx); g_tx = NULL;
        (void)maia_mem_free(g_rx_queue); g_rx_queue = NULL;
        (void)maia_mem_free(g_tx_queue); g_tx_queue = NULL;
        return -1;
    }
    g_task = id;
    return 0;
}

int maia_tab5_c6_link_set_rx_handler(maia_tab5_c6_rx_handler_fn handler) {
    if (g_task >= 0) return -1;
    g_rx_handler = handler;
    return 0;
}

void maia_tab5_c6_link_get_status(maia_tab5_c6_status_t *out) {
    if (out != NULL) *out = g_status;
}

const char *maia_tab5_c6_state_name(maia_tab5_c6_state_t state) {
    switch (state) {
    case MAIA_TAB5_C6_OFF: return "off";
    case MAIA_TAB5_C6_PROBING: return "probing";
    case MAIA_TAB5_C6_NO_CARD: return "no sdio card";
    case MAIA_TAB5_C6_WAIT_INIT: return "waiting init";
    case MAIA_TAB5_C6_READY: return "ready";
    case MAIA_TAB5_C6_ERROR: return "error";
    }
    return "unknown";
}

static maia_tab5_c6_result_t map_sem_result(maia_status_t status) {
    if (status == MAIA_OK) return MAIA_TAB5_C6_OK;
    if (status == MAIA_ERR_EMPTY) return MAIA_TAB5_C6_WOULD_BLOCK;
    if (status == MAIA_ERR_TIMEOUT) return MAIA_TAB5_C6_TIMEOUT;
    return MAIA_TAB5_C6_TRANSPORT_ERROR;
}

maia_tab5_c6_result_t maia_tab5_c6_send(
    uint8_t if_type, uint8_t if_num, uint8_t flags, uint8_t throttle_cmd,
    uint8_t packet_type, const void *payload, uint16_t length,
    uint32_t timeout_ticks) {
    if (payload == NULL || length == 0U ||
        length > MAIA_TAB5_C6_MAX_PAYLOAD_BYTES || if_type > 0x0FU ||
        if_num > 0x0FU || throttle_cmd > 3U) return MAIA_TAB5_C6_INVALID;
    if (g_task < 0 || g_status.state != MAIA_TAB5_C6_READY)
        return MAIA_TAB5_C6_NOT_READY;
    maia_status_t status = timeout_ticks == 0U
        ? maia_sem_trywait(&g_tx_space)
        : maia_sem_wait(&g_tx_space, timeout_ticks);
    if (status != MAIA_OK) {
        if (status == MAIA_ERR_EMPTY || status == MAIA_ERR_TIMEOUT)
            ++g_status.tx_dropped;
        return map_sem_result(status);
    }
    if (maia_mutex_lock(&g_tx_lock, MAIA_TASK_WAIT_FOREVER) != MAIA_OK) {
        (void)maia_sem_post(&g_tx_space);
        return MAIA_TAB5_C6_TRANSPORT_ERROR;
    }
    if (g_status.state != MAIA_TAB5_C6_READY ||
        g_tx_count_queue >= C6_QUEUE_DEPTH) {
        (void)maia_mutex_unlock(&g_tx_lock, maia_task_current_id());
        (void)maia_sem_post(&g_tx_space);
        return g_status.state == MAIA_TAB5_C6_READY
            ? MAIA_TAB5_C6_WOULD_BLOCK : MAIA_TAB5_C6_NOT_READY;
    }
    c6_frame_t *frame = &g_tx_queue[g_tx_tail];
    frame->info.if_type = if_type;
    frame->info.if_num = if_num;
    frame->info.flags = flags;
    frame->info.throttle_cmd = throttle_cmd;
    frame->info.packet_type = packet_type;
    frame->info.sequence = 0U;
    frame->info.length = length;
    memcpy(frame->payload, payload, length);
    g_tx_tail = (g_tx_tail + 1U) % C6_QUEUE_DEPTH;
    ++g_tx_count_queue;
    g_status.tx_queued = (uint8_t)g_tx_count_queue;
    status = maia_sem_post(&g_tx_items);
    if (status != MAIA_OK) {
        g_tx_tail = (g_tx_tail + C6_QUEUE_DEPTH - 1U) % C6_QUEUE_DEPTH;
        --g_tx_count_queue;
        g_status.tx_queued = (uint8_t)g_tx_count_queue;
        (void)maia_mutex_unlock(&g_tx_lock, maia_task_current_id());
        (void)maia_sem_post(&g_tx_space);
        return MAIA_TAB5_C6_TRANSPORT_ERROR;
    }
    (void)maia_mutex_unlock(&g_tx_lock, maia_task_current_id());
    return MAIA_TAB5_C6_OK;
}

maia_tab5_c6_result_t maia_tab5_c6_receive(
    maia_tab5_c6_packet_info_t *info, void *payload, size_t capacity,
    uint32_t timeout_ticks) {
    if (info == NULL || (payload == NULL && capacity != 0U))
        return MAIA_TAB5_C6_INVALID;
    if (g_task < 0 || g_status.state != MAIA_TAB5_C6_READY)
        return MAIA_TAB5_C6_NOT_READY;
    maia_status_t status = timeout_ticks == 0U
        ? maia_sem_trywait(&g_rx_items)
        : maia_sem_wait(&g_rx_items, timeout_ticks);
    if (status != MAIA_OK) return map_sem_result(status);
    if (maia_mutex_lock(&g_rx_lock, MAIA_TASK_WAIT_FOREVER) != MAIA_OK) {
        (void)maia_sem_post(&g_rx_items);
        return MAIA_TAB5_C6_TRANSPORT_ERROR;
    }
    if (g_rx_count_queue == 0U) {
        (void)maia_mutex_unlock(&g_rx_lock, maia_task_current_id());
        return MAIA_TAB5_C6_TRANSPORT_ERROR;
    }
    c6_frame_t *frame = &g_rx_queue[g_rx_head];
    *info = frame->info;
    if (capacity < frame->info.length) {
        (void)maia_mutex_unlock(&g_rx_lock, maia_task_current_id());
        (void)maia_sem_post(&g_rx_items);
        return MAIA_TAB5_C6_BUFFER_TOO_SMALL;
    }
    memcpy(payload, frame->payload, frame->info.length);
    g_rx_head = (g_rx_head + 1U) % C6_QUEUE_DEPTH;
    --g_rx_count_queue;
    g_status.rx_queued = (uint8_t)g_rx_count_queue;
    (void)maia_mutex_unlock(&g_rx_lock, maia_task_current_id());
    return MAIA_TAB5_C6_OK;
}

maia_tab5_c6_result_t maia_tab5_c6_receive_sta_frame(
    void *frame, size_t capacity, size_t *length, uint32_t timeout_ticks) {
    if (g_task < 0 || g_status.state != MAIA_TAB5_C6_READY)
        return MAIA_TAB5_C6_NOT_READY;
    maia_tab5_c6_result_t result = maia_c6_sta_rx_queue_receive(
        frame, capacity, length, timeout_ticks);
    return result;
}
