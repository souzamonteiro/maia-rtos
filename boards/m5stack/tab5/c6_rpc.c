#include <maia/boards/tab5_c6_link.h>
#include <maia/boards/tab5_power.h>
#include <maia/boards/tab5_wifi_rpc.h>
#include <maia/console.h>
#include <maia/kernel.h>

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#define RPC_TIMEOUT_TICKS 5000U
#define RPC_REQUEST_TIMEOUT_TICKS 1000U
#define RPC_MAX_AP_RECORDS 12U
#define RPC_TLV_HEADER_BYTES 12U
#define RPC_ENDPOINT_BYTES 6U

#define RPC_TYPE_REQUEST 1U
#define RPC_TYPE_RESPONSE 2U
#define RPC_TYPE_EVENT 3U

#define RPC_ID_WIFI_INIT 278U
#define RPC_ID_GET_MAC_ADDRESS 257U
#define RPC_ID_WIFI_SET_MODE 260U
#define RPC_ID_WIFI_SET_PS 270U
#define RPC_ID_WIFI_GET_PS 271U
#define RPC_ID_WIFI_START 280U
#define RPC_ID_WIFI_CONNECT 282U
#define RPC_ID_WIFI_DISCONNECT 283U
#define RPC_ID_WIFI_SET_CONFIG 284U
#define RPC_ID_WIFI_SCAN_START 286U
#define RPC_ID_WIFI_SCAN_GET_AP_NUM 288U
#define RPC_ID_WIFI_SCAN_GET_AP_RECORDS 289U
#define RPC_EVENT_ESP_INIT 769U
#define RPC_EVENT_SCAN_DONE 774U
#define RPC_EVENT_STA_CONNECTED 775U
#define RPC_EVENT_STA_DISCONNECTED 776U

#define WIFI_SSID_MAX_BYTES 32U
#define WIFI_PASSWORD_MAX_BYTES 64U

typedef enum wifi_connection_state {
    WIFI_CONNECTION_DISCONNECTED = 0,
    WIFI_CONNECTION_CONNECTING,
    WIFI_CONNECTION_ASSOCIATED
} wifi_connection_state_t;

typedef struct pb_writer {
    uint8_t *data;
    size_t capacity;
    size_t length;
    int failed;
} pb_writer_t;

typedef struct pb_reader {
    const uint8_t *data;
    size_t length;
    size_t offset;
} pb_reader_t;

typedef struct pb_field {
    uint32_t number;
    uint8_t wire_type;
    uint64_t value;
    const uint8_t *bytes;
    size_t bytes_length;
} pb_field_t;

typedef struct rpc_message {
    uint32_t type;
    uint32_t id;
    uint32_t uid;
    uint32_t payload_field;
    const uint8_t *payload;
    size_t payload_length;
} rpc_message_t;

typedef struct scan_record {
    const uint8_t *ssid;
    size_t ssid_length;
    const uint8_t *bssid;
    size_t bssid_length;
    int32_t channel;
    int32_t rssi;
    int32_t authmode;
} scan_record_t;

static maia_mutex_t g_rpc_mutex;
static maia_mutex_t g_wifi_state_mutex;
static uint8_t g_mutex_ready;
static uint8_t g_wifi_state_mutex_ready;
static uint8_t g_slave_ready;
static uint8_t g_wifi_started;
static wifi_connection_state_t g_wifi_connection_state;
static char g_wifi_ssid[WIFI_SSID_MAX_BYTES + 1U];
static uint32_t g_next_uid = 1U;
static int32_t g_last_rpc_error;
static maia_tab5_wifi_ip_describer_fn g_ip_describer;

static void pb_put_varint(pb_writer_t *writer, uint64_t value) {
    while (value >= 0x80U && !writer->failed) {
        if (writer->length >= writer->capacity) {
            writer->failed = 1;
            return;
        }
        writer->data[writer->length++] = (uint8_t)(value | 0x80U);
        value >>= 7U;
    }
    if (!writer->failed) {
        if (writer->length >= writer->capacity) {
            writer->failed = 1;
            return;
        }
        writer->data[writer->length++] = (uint8_t)value;
    }
}

static void pb_put_key(pb_writer_t *writer, uint32_t field, uint8_t wire_type) {
    pb_put_varint(writer, ((uint64_t)field << 3U) | wire_type);
}

static void pb_put_uint(pb_writer_t *writer, uint32_t field, uint64_t value) {
    pb_put_key(writer, field, 0U);
    pb_put_varint(writer, value);
}

static void pb_put_bytes(pb_writer_t *writer, uint32_t field,
                         const uint8_t *bytes, size_t length) {
    pb_put_key(writer, field, 2U);
    pb_put_varint(writer, length);
    if (writer->failed || length > writer->capacity - writer->length) {
        writer->failed = 1;
        return;
    }
    if (length != 0U) {
        memcpy(&writer->data[writer->length], bytes, length);
        writer->length += length;
    }
}

static int pb_read_varint(pb_reader_t *reader, uint64_t *value) {
    uint64_t result = 0U;
    for (unsigned index = 0U; index < 10U; ++index) {
        if (reader->offset >= reader->length) return -1;
        uint8_t byte = reader->data[reader->offset++];
        if (index == 9U && byte > 1U) return -1;
        result |= (uint64_t)(byte & 0x7FU) << (7U * index);
        if ((byte & 0x80U) == 0U) {
            *value = result;
            return 0;
        }
    }
    return -1;
}

static int pb_next(pb_reader_t *reader, pb_field_t *field) {
    if (reader->offset == reader->length) return 0;
    uint64_t key;
    if (pb_read_varint(reader, &key) != 0 || (key >> 3U) == 0U ||
        (key >> 3U) > 0x1FFFFFFFU) return -1;

    field->number = (uint32_t)(key >> 3U);
    field->wire_type = (uint8_t)(key & 7U);
    field->value = 0U;
    field->bytes = NULL;
    field->bytes_length = 0U;

    if (field->wire_type == 0U) {
        return pb_read_varint(reader, &field->value) == 0 ? 1 : -1;
    }
    if (field->wire_type == 1U) {
        if (reader->length - reader->offset < 8U) return -1;
        reader->offset += 8U;
        return 1;
    }
    if (field->wire_type == 2U) {
        uint64_t length;
        if (pb_read_varint(reader, &length) != 0 ||
            length > (uint64_t)(reader->length - reader->offset)) return -1;
        field->bytes = &reader->data[reader->offset];
        field->bytes_length = (size_t)length;
        reader->offset += (size_t)length;
        return 1;
    }
    if (field->wire_type == 5U) {
        if (reader->length - reader->offset < 4U) return -1;
        reader->offset += 4U;
        return 1;
    }
    return -1;
}

static int parse_rpc_message(const uint8_t *data, size_t length,
                             rpc_message_t *message) {
    pb_reader_t reader = {data, length, 0U};
    pb_field_t field;
    memset(message, 0, sizeof(*message));
    int next;
    while ((next = pb_next(&reader, &field)) > 0) {
        if (field.number == 1U && field.wire_type == 0U) {
            message->type = (uint32_t)field.value;
        } else if (field.number == 2U && field.wire_type == 0U) {
            message->id = (uint32_t)field.value;
        } else if (field.number == 3U && field.wire_type == 0U) {
            message->uid = (uint32_t)field.value;
        } else if (field.number >= 257U && field.wire_type == 2U) {
            message->payload_field = field.number;
            message->payload = field.bytes;
            message->payload_length = field.bytes_length;
        }
    }
    if (next < 0 || message->type == 0U || message->id == 0U ||
        message->payload_field == 0U) return -1;
    return 0;
}

static int parse_tlv(const uint8_t *data, size_t length, int *is_event,
                     const uint8_t **protobuf, size_t *protobuf_length) {
    if (data == NULL || length < RPC_TLV_HEADER_BYTES ||
        data[0] != 0x01U || data[1] != RPC_ENDPOINT_BYTES ||
        data[2] != 0U) return -1;

    if (memcmp(&data[3], "RPCRsp", RPC_ENDPOINT_BYTES) == 0) {
        *is_event = 0;
    } else if (memcmp(&data[3], "RPCEvt", RPC_ENDPOINT_BYTES) == 0) {
        *is_event = 1;
    } else {
        return -1;
    }
    if (data[9] != 0x02U) return -1;

    size_t payload_length = (size_t)data[10] | ((size_t)data[11] << 8U);
    if (payload_length != length - RPC_TLV_HEADER_BYTES) return -1;
    *protobuf = &data[RPC_TLV_HEADER_BYTES];
    *protobuf_length = payload_length;
    return 0;
}

static size_t compose_tlv(uint8_t *out, size_t capacity,
                          const uint8_t *protobuf, size_t protobuf_length) {
    if (capacity < RPC_TLV_HEADER_BYTES ||
        protobuf_length > UINT16_MAX ||
        protobuf_length > capacity - RPC_TLV_HEADER_BYTES) return 0U;
    out[0] = 0x01U;
    out[1] = RPC_ENDPOINT_BYTES;
    out[2] = 0U;
    memcpy(&out[3], "RPCRsp", RPC_ENDPOINT_BYTES);
    out[9] = 0x02U;
    out[10] = (uint8_t)protobuf_length;
    out[11] = (uint8_t)(protobuf_length >> 8U);
    memcpy(&out[RPC_TLV_HEADER_BYTES], protobuf, protobuf_length);
    return RPC_TLV_HEADER_BYTES + protobuf_length;
}

static int make_wifi_init_request(uint8_t *out, size_t capacity, size_t *length) {
    uint8_t config[128];
    pb_writer_t config_writer = {config, sizeof(config), 0U, 0};
    pb_put_uint(&config_writer, 1U, 10U);
    pb_put_uint(&config_writer, 2U, 32U);
    pb_put_uint(&config_writer, 3U, 1U);
    pb_put_uint(&config_writer, 5U, 32U);
    pb_put_uint(&config_writer, 8U, 1U);
    pb_put_uint(&config_writer, 9U, 1U);
    /* Leave nvs_enable false: STA credentials must not be stored on the C6. */
    pb_put_uint(&config_writer, 13U, 6U);
    pb_put_uint(&config_writer, 15U, 752U);
    pb_put_uint(&config_writer, 16U, 32U);
    pb_put_uint(&config_writer, 17U, 0xA1U);
    pb_put_uint(&config_writer, 18U, 1U);
    pb_put_uint(&config_writer, 19U, 7U);
    pb_put_uint(&config_writer, 20U, UINT32_C(0x1F2F3F4F));
    if (config_writer.failed) return -1;

    pb_writer_t writer = {out, capacity, 0U, 0};
    pb_put_bytes(&writer, 1U, config, config_writer.length);
    if (writer.failed) return -1;
    *length = writer.length;
    return 0;
}

static int make_scan_start_request(uint8_t *out, size_t capacity,
                                   size_t *length) {
    uint8_t active_time[16];
    pb_writer_t active_writer = {active_time, sizeof(active_time), 0U, 0};
    pb_put_uint(&active_writer, 1U, 100U);
    pb_put_uint(&active_writer, 2U, 250U);

    uint8_t scan_time[24];
    pb_writer_t time_writer = {scan_time, sizeof(scan_time), 0U, 0};
    pb_put_bytes(&time_writer, 1U, active_time, active_writer.length);

    uint8_t scan_config[40];
    pb_writer_t config_writer = {scan_config, sizeof(scan_config), 0U, 0};
    pb_put_bytes(&config_writer, 6U, scan_time, time_writer.length);

    pb_writer_t writer = {out, capacity, 0U, 0};
    pb_put_bytes(&writer, 1U, scan_config, config_writer.length);
    pb_put_uint(&writer, 2U, 1U);
    pb_put_uint(&writer, 3U, 1U);
    if (active_writer.failed || time_writer.failed || config_writer.failed ||
        writer.failed) return -1;
    *length = writer.length;
    return 0;
}

static int extract_response_status(const uint8_t *data, size_t length,
                                   int32_t *status) {
    pb_reader_t reader = {data, length, 0U};
    pb_field_t field;
    /* Protobuf omits scalar fields whose value is the default zero. */
    *status = 0;
    int next;
    while ((next = pb_next(&reader, &field)) > 0) {
        if (field.number == 1U && field.wire_type == 0U) {
            *status = (int32_t)(uint32_t)field.value;
        }
    }
    return next < 0 ? -1 : 0;
}

static int parse_wifi_mac_response(const uint8_t *data, size_t length,
                                  uint8_t mac[6], int32_t *status) {
    pb_reader_t reader = {data, length, 0U};
    pb_field_t field;
    uint8_t parsed_mac[6];
    int mac_seen = 0;
    int status_seen = 0;
    *status = 0;
    int next;
    while ((next = pb_next(&reader, &field)) > 0) {
        if (field.number == 1U && field.wire_type == 2U) {
            if (mac_seen || field.bytes_length != sizeof(parsed_mac))
                return -1;
            memcpy(parsed_mac, field.bytes, sizeof(parsed_mac));
            mac_seen = 1;
        } else if (field.number == 2U && field.wire_type == 0U) {
            if (status_seen) return -1;
            *status = (int32_t)(uint32_t)field.value;
            status_seen = 1;
        }
    }
    if (next < 0 || !mac_seen) return -1;
    memcpy(mac, parsed_mac, sizeof(parsed_mac));
    return 0;
}

static int get_wifi_event_body(const rpc_message_t *message,
                               const uint8_t **body, size_t *body_length) {
    if (message->type != RPC_TYPE_EVENT ||
        message->payload_field != message->id) return -1;
    int32_t event_status;
    if (extract_response_status(message->payload, message->payload_length,
                                &event_status) != 0 || event_status != 0)
        return -1;

    pb_reader_t reader = {message->payload, message->payload_length, 0U};
    pb_field_t field;
    const uint8_t *event_body = NULL;
    size_t event_body_length = 0U;
    int next;
    while ((next = pb_next(&reader, &field)) > 0) {
        if (field.number == 2U && field.wire_type == 2U) {
            event_body = field.bytes;
            event_body_length = field.bytes_length;
        }
    }
    if (next < 0 || event_body == NULL) return -1;

    pb_reader_t body_reader = {event_body, event_body_length, 0U};
    while ((next = pb_next(&body_reader, &field)) > 0) {}
    if (next < 0) return -1;
    *body = event_body;
    *body_length = event_body_length;
    return 0;
}

static int dispatch_wifi_event(const rpc_message_t *message) {
    if (message->id != RPC_EVENT_STA_CONNECTED &&
        message->id != RPC_EVENT_STA_DISCONNECTED) return 0;
    const uint8_t *body;
    size_t body_length;
    if (get_wifi_event_body(message, &body, &body_length) != 0) {
        maia_console_puts(message->id == RPC_EVENT_STA_CONNECTED
                              ? "[WIFI] STA connected event rejected\n"
                              : "[WIFI] STA disconnected event rejected\n");
        return 0;
    }
    if (message->id == RPC_EVENT_STA_CONNECTED) {
        maia_console_puts("[WIFI] STA connected event\n");
    } else {
        uint64_t reason = 0U;
        int32_t rssi = 0;
        uint8_t bssid[6] = {0};
        pb_reader_t reader = {body, body_length, 0U};
        pb_field_t field;
        while (pb_next(&reader, &field) > 0) {
            if (field.number == 4U && field.wire_type == 0U)
                reason = field.value;
            else if (field.number == 5U && field.wire_type == 0U)
                rssi = (int32_t)(uint32_t)field.value;
            else if (field.number == 3U && field.wire_type == 2U &&
                     field.bytes_length == sizeof(bssid))
                memcpy(bssid, field.bytes, sizeof(bssid));
        }
        char line[128];
        (void)snprintf(line, sizeof(line),
                       "[WIFI] STA disconnected event reason=%" PRIu32
                       " bssid=%02X:%02X:%02X:%02X:%02X:%02X rssi=%" PRId32 "\n",
                       (uint32_t)reason, bssid[0], bssid[1], bssid[2],
                       bssid[3], bssid[4], bssid[5], rssi);
        maia_console_puts(line);
    }
    if (!g_wifi_state_mutex_ready ||
        maia_mutex_lock(&g_wifi_state_mutex, MAIA_TASK_WAIT_FOREVER) != MAIA_OK)
        return 0;
    if (message->id == RPC_EVENT_STA_CONNECTED) {
        g_wifi_connection_state = WIFI_CONNECTION_ASSOCIATED;
    } else {
        g_wifi_connection_state = WIFI_CONNECTION_DISCONNECTED;
        g_wifi_ssid[0] = '\0';
    }
    (void)maia_mutex_unlock(&g_wifi_state_mutex, maia_task_current_id());
    return 1;
}

static int wifi_link_rx_handler(const maia_tab5_c6_packet_info_t *info,
                                const uint8_t *payload) {
    if (info == NULL || payload == NULL || info->if_type != 3U) return 0;
    int is_event;
    const uint8_t *protobuf;
    size_t protobuf_length;
    if (parse_tlv(payload, info->length, &is_event, &protobuf,
                  &protobuf_length) != 0 || !is_event) return 0;
    rpc_message_t message;
    if (parse_rpc_message(protobuf, protobuf_length, &message) != 0) return 0;
    return dispatch_wifi_event(&message);
}

static int receive_packet(maia_tab5_c6_packet_info_t *info,
                          uint8_t *payload, size_t *length,
                          uint64_t start_tick) {
    uint64_t elapsed = maia_tick_get() - start_tick;
    if (elapsed >= RPC_TIMEOUT_TICKS) return -1;
    uint32_t remaining = RPC_TIMEOUT_TICKS - (uint32_t)elapsed;
    maia_tab5_c6_result_t result = maia_tab5_c6_receive(
        info, payload, MAIA_TAB5_C6_MAX_PAYLOAD_BYTES, remaining);
    if (result != MAIA_TAB5_C6_OK || info->length == 0U ||
        info->length > MAIA_TAB5_C6_MAX_PAYLOAD_BYTES) return -1;
    *length = info->length;
    return 0;
}

static int wait_for_slave_ready(void) {
    if (g_slave_ready) return 0;
    maia_tab5_c6_status_t link_status;
    uint8_t frame[MAIA_TAB5_C6_MAX_PAYLOAD_BYTES];
    uint64_t start_tick = maia_tick_get();
    for (;;) {
        maia_tab5_c6_link_get_status(&link_status);
        if (link_status.state == MAIA_TAB5_C6_NO_CARD ||
            link_status.state == MAIA_TAB5_C6_ERROR) return -1;
        if (link_status.state == MAIA_TAB5_C6_READY) break;
        if (maia_tick_get() - start_tick >= RPC_TIMEOUT_TICKS) return -1;
        maia_task_delay_ticks(10U);
    }

    for (;;) {
        maia_tab5_c6_packet_info_t info;
        size_t length;
        if (receive_packet(&info, frame, &length, start_tick) != 0) return -1;
        if (info.if_type != 3U) continue;

        int is_event;
        const uint8_t *protobuf;
        size_t protobuf_length;
        if (parse_tlv(frame, length, &is_event, &protobuf,
                      &protobuf_length) != 0 || !is_event) return -1;
        rpc_message_t message;
        if (parse_rpc_message(protobuf, protobuf_length, &message) != 0)
            return -1;
        if (message.type == RPC_TYPE_EVENT &&
            message.id == RPC_EVENT_ESP_INIT &&
            message.payload_field == RPC_EVENT_ESP_INIT) {
            g_slave_ready = 1U;
            return 0;
        }
    }
}

static int rpc_call(uint32_t request_id, const uint8_t *request_body,
                    size_t request_length, uint8_t *response_body,
                    size_t response_capacity, size_t *response_length) {
    uint8_t protobuf[MAIA_TAB5_C6_MAX_PAYLOAD_BYTES];
    pb_writer_t writer = {protobuf, sizeof(protobuf), 0U, 0};
    uint32_t uid = g_next_uid++;
    if (g_next_uid == 0U) g_next_uid = 1U;
    pb_put_uint(&writer, 1U, RPC_TYPE_REQUEST);
    pb_put_uint(&writer, 2U, request_id);
    pb_put_uint(&writer, 3U, uid);
    pb_put_bytes(&writer, request_id, request_body, request_length);
    if (writer.failed) return -1;

    uint8_t frame[MAIA_TAB5_C6_MAX_PAYLOAD_BYTES];
    size_t frame_length = compose_tlv(frame, sizeof(frame), protobuf,
                                      writer.length);
    if (frame_length == 0U ||
        maia_tab5_c6_send(3U, 0U, 0U, 0U, 0U, frame,
                          (uint16_t)frame_length,
                          RPC_REQUEST_TIMEOUT_TICKS) != MAIA_TAB5_C6_OK)
        return -1;

    uint8_t received[MAIA_TAB5_C6_MAX_PAYLOAD_BYTES];
    uint64_t start_tick = maia_tick_get();
    for (;;) {
        maia_tab5_c6_packet_info_t info;
        size_t received_length;
        if (receive_packet(&info, received, &received_length,
                           start_tick) != 0) return -1;
        if (info.if_type != 3U) continue;

        int is_event;
        const uint8_t *response_protobuf;
        size_t response_protobuf_length;
        if (parse_tlv(received, received_length, &is_event,
                      &response_protobuf, &response_protobuf_length) != 0)
            return -1;
        rpc_message_t message;
        if (parse_rpc_message(response_protobuf, response_protobuf_length,
                              &message) != 0) return -1;

        if (message.type == RPC_TYPE_EVENT && is_event) {
            if (message.id == RPC_EVENT_ESP_INIT) g_slave_ready = 1U;
            if (message.id == RPC_EVENT_SCAN_DONE) continue;
            dispatch_wifi_event(&message);
            continue;
        }
        if (message.type != RPC_TYPE_RESPONSE || is_event ||
            message.uid != uid) continue;
        if (message.id != request_id + 256U ||
            message.payload_field != message.id) return -1;
        if (message.payload_length > response_capacity) return -1;

        int32_t remote_status;
        if (extract_response_status(message.payload, message.payload_length,
                                    &remote_status) != 0) return -1;
        g_last_rpc_error = remote_status;
        if (remote_status != 0) return -1;

        if (message.payload_length != 0U)
            memcpy(response_body, message.payload, message.payload_length);
        *response_length = message.payload_length;
        return 0;
    }
}

static void delay_ms(uint32_t milliseconds) {
    maia_task_delay_ticks(milliseconds);
}

static int wifi_initialize_locked(void) {
    if (g_wifi_started) return 0;
    if (wait_for_slave_ready() != 0) return -1;

    uint8_t request[160];
    uint8_t response[32];
    size_t request_length;
    size_t response_length;
    if (make_wifi_init_request(request, sizeof(request), &request_length) != 0 ||
        rpc_call(RPC_ID_WIFI_INIT, request, request_length, response,
                 sizeof(response), &response_length) != 0) return -1;

    pb_writer_t mode_writer = {request, sizeof(request), 0U, 0};
    pb_put_uint(&mode_writer, 1U, 1U);
    if (mode_writer.failed ||
        rpc_call(RPC_ID_WIFI_SET_MODE, request, mode_writer.length, response,
                 sizeof(response), &response_length) != 0 ||
        rpc_call(RPC_ID_WIFI_START, NULL, 0U, response, sizeof(response),
                 &response_length) != 0) return -1;

    /* Mirrors the working Tab5 reference: enable the RF switch after start. */
    maia_i2c_result_t antenna_error;
    maia_console_puts(maia_tab5_set_ext_antenna(delay_ms, 1, &antenna_error) ==
                              MAIA_TAB5_POWER_OK
                          ? "[WIFI] RF antenna switch enabled\n"
                          : "[WIFI] RF antenna switch update failed\n");

    g_wifi_started = 1U;
    g_last_rpc_error = 0;
    return 0;
}

static int append_text(char *buffer, size_t capacity, size_t *used,
                       const char *text) {
    if (*used >= capacity) return -1;
    int written = snprintf(&buffer[*used], capacity - *used, "%s", text);
    if (written < 0 || (size_t)written >= capacity - *used) {
        buffer[capacity - 1U] = '\0';
        return -1;
    }
    *used += (size_t)written;
    return 0;
}

static int append_scan_line(char *buffer, size_t capacity, size_t *used,
                            unsigned index, const char *ssid,
                            int32_t channel, int32_t rssi,
                            const char *security, const char *bssid) {
    if (*used >= capacity) return -1;
    int written = snprintf(&buffer[*used], capacity - *used,
                           "%u  %-32s ch %2" PRId32 "  RSSI %4" PRId32
                           "  %-10s %s\n",
                           index, ssid, channel, rssi, security, bssid);
    if (written < 0 || (size_t)written >= capacity - *used) {
        buffer[capacity - 1U] = '\0';
        return -1;
    }
    *used += (size_t)written;
    return 0;
}

static const char *security_name(int32_t authmode) {
    switch (authmode) {
    case 0: return "open";
    case 1: return "WEP";
    case 2: return "WPA";
    case 3: return "WPA2";
    case 4: return "WPA/WPA2";
    case 5: return "enterprise";
    case 6: return "WPA3";
    case 7: return "WPA2/WPA3";
    default: return "unknown";
    }
}

static int parse_scan_record(const uint8_t *data, size_t length,
                             scan_record_t *record) {
    pb_reader_t reader = {data, length, 0U};
    pb_field_t field;
    memset(record, 0, sizeof(*record));
    int next;
    while ((next = pb_next(&reader, &field)) > 0) {
        if (field.number == 1U && field.wire_type == 2U) {
            record->bssid = field.bytes;
            record->bssid_length = field.bytes_length;
        } else if (field.number == 2U && field.wire_type == 2U) {
            record->ssid = field.bytes;
            record->ssid_length = field.bytes_length;
        } else if (field.number == 3U && field.wire_type == 0U) {
            record->channel = (int32_t)(uint32_t)field.value;
        } else if (field.number == 5U && field.wire_type == 0U) {
            record->rssi = (int32_t)(uint32_t)field.value;
        } else if (field.number == 6U && field.wire_type == 0U) {
            record->authmode = (int32_t)(uint32_t)field.value;
        }
    }
    return next < 0 ? -1 : 0;
}

static int append_scan_record(char *buffer, size_t capacity, size_t *used,
                              unsigned index, const uint8_t *data,
                              size_t length) {
    scan_record_t record;
    if (parse_scan_record(data, length, &record) != 0) return -1;
    char ssid[33];
    size_t ssid_length = record.ssid_length;
    if (ssid_length > 32U) ssid_length = 32U;
    while (ssid_length > 0U && record.ssid[ssid_length - 1U] == 0U)
        --ssid_length;
    if (ssid_length == 0U) {
        memcpy(ssid, "<hidden>", sizeof("<hidden>"));
    } else {
        for (size_t i = 0U; i < ssid_length; ++i) {
            uint8_t character = record.ssid[i];
            ssid[i] = character >= 0x20U && character <= 0x7EU
                          ? (char)character : '?';
        }
        ssid[ssid_length] = '\0';
    }

    char bssid[18] = "unknown";
    if (record.bssid_length == 6U) {
        static const char hex[] = "0123456789ABCDEF";
        for (size_t i = 0U; i < 6U; ++i) {
            bssid[i * 3U] = hex[record.bssid[i] >> 4U];
            bssid[i * 3U + 1U] = hex[record.bssid[i] & 0x0FU];
            bssid[i * 3U + 2U] = i == 5U ? '\0' : ':';
        }
    }
    return append_scan_line(buffer, capacity, used, index, ssid,
                            record.channel, record.rssi,
                            security_name(record.authmode), bssid);
}

static int wifi_scan_locked(char *buffer, size_t capacity) {
    uint8_t request[64];
    uint8_t response[MAIA_TAB5_C6_MAX_PAYLOAD_BYTES];
    size_t request_length;
    size_t response_length;

    if (make_scan_start_request(request, sizeof(request), &request_length) != 0 ||
        rpc_call(RPC_ID_WIFI_SCAN_START, request, request_length, response,
                 sizeof(response), &response_length) != 0 ||
        rpc_call(RPC_ID_WIFI_SCAN_GET_AP_NUM, NULL, 0U, response,
                 sizeof(response), &response_length) != 0) return -1;

    pb_reader_t number_reader = {response, response_length, 0U};
    pb_field_t field;
    uint32_t total_records = 0U;
    int next;
    while ((next = pb_next(&number_reader, &field)) > 0) {
        if (field.number == 2U && field.wire_type == 0U) {
            total_records = (uint32_t)field.value;
        }
    }
    if (next < 0 || total_records > UINT16_MAX) return -1;

    size_t used = 0U;
    int header_length = snprintf(buffer, capacity,
                                 "Found %" PRIu32 " access point(s):\n",
                                 total_records);
    if (header_length < 0 || (size_t)header_length >= capacity) {
        buffer[capacity - 1U] = '\0';
        return -1;
    }
    used = (size_t)header_length;
    if (total_records == 0U) return 0;

    uint32_t requested = total_records;
    if (requested > RPC_MAX_AP_RECORDS) requested = RPC_MAX_AP_RECORDS;
    pb_writer_t records_writer = {request, sizeof(request), 0U, 0};
    pb_put_uint(&records_writer, 1U, requested);
    if (records_writer.failed ||
        rpc_call(RPC_ID_WIFI_SCAN_GET_AP_RECORDS, request,
                 records_writer.length, response, sizeof(response),
                 &response_length) != 0) return -1;

    uint32_t actual_records = 0U;
    pb_reader_t records_reader = {response, response_length, 0U};
    while ((next = pb_next(&records_reader, &field)) > 0) {
        if (field.number == 3U && field.wire_type == 2U) {
            if (append_scan_record(buffer, capacity, &used,
                                   actual_records + 1U, field.bytes,
                                   field.bytes_length) != 0) return -1;
            ++actual_records;
        }
    }
    if (next < 0 || actual_records > requested) return -1;
    if (total_records > actual_records) {
        char truncated[64];
        int written = snprintf(truncated, sizeof(truncated),
                               "... showing %" PRIu32 " of %" PRIu32
                               " access points\n",
                               actual_records, total_records);
        if (written < 0 || (size_t)written >= sizeof(truncated) ||
            append_text(buffer, capacity, &used, truncated) != 0) return -1;
    }
    return (int)actual_records;
}

static size_t bounded_string_length(const char *text, size_t max_length) {
    size_t length = 0U;
    while (length <= max_length && text[length] != '\0') ++length;
    return length;
}

static void copy_display_ssid(const char *ssid, size_t length) {
    if (length > WIFI_SSID_MAX_BYTES) length = WIFI_SSID_MAX_BYTES;
    for (size_t i = 0U; i < length; ++i) {
        unsigned char character = (unsigned char)ssid[i];
        g_wifi_ssid[i] = character >= 0x20U && character <= 0x7EU
                             ? (char)character : '?';
    }
    g_wifi_ssid[length] = '\0';
}

static int set_wifi_connection_state(wifi_connection_state_t state,
                                     const char *ssid, size_t ssid_length) {
    if (!g_wifi_state_mutex_ready ||
        maia_mutex_lock(&g_wifi_state_mutex, MAIA_TASK_WAIT_FOREVER) != MAIA_OK)
        return -1;
    g_wifi_connection_state = state;
    if (ssid != NULL) {
        copy_display_ssid(ssid, ssid_length);
    } else if (state == WIFI_CONNECTION_DISCONNECTED) {
        g_wifi_ssid[0] = '\0';
    }
    (void)maia_mutex_unlock(&g_wifi_state_mutex, maia_task_current_id());
    return 0;
}

static int make_wifi_config_request(const char *ssid, size_t ssid_length,
                                    const char *password,
                                    size_t password_length,
                                    uint8_t *request, size_t capacity,
                                    size_t *request_length) {
    uint8_t threshold[16];
    pb_writer_t threshold_writer = {threshold, sizeof(threshold), 0U, 0};
    pb_put_uint(&threshold_writer, 2U, password_length == 0U ? 0U : 3U);

    uint8_t pmf_config[1];
    pb_writer_t pmf_writer = {pmf_config, sizeof(pmf_config), 0U, 0};

    uint8_t station_config[160];
    pb_writer_t station_writer = {station_config, sizeof(station_config), 0U, 0};
    pb_put_bytes(&station_writer, 1U, (const uint8_t *)ssid, ssid_length);
    pb_put_bytes(&station_writer, 2U, (const uint8_t *)password,
                 password_length);
    /* WIFI_ALL_CHANNEL_SCAN; sort_method stays WIFI_CONNECT_AP_BY_SIGNAL (0). */
    pb_put_uint(&station_writer, 3U, 1U);
    pb_put_bytes(&station_writer, 9U, threshold, threshold_writer.length);
    pb_put_bytes(&station_writer, 10U, pmf_config, pmf_writer.length);

    uint8_t wifi_config[176];
    pb_writer_t wifi_writer = {wifi_config, sizeof(wifi_config), 0U, 0};
    pb_put_bytes(&wifi_writer, 2U, station_config, station_writer.length);

    pb_writer_t request_writer = {request, capacity, 0U, 0};
    pb_put_uint(&request_writer, 1U, 0U);
    pb_put_bytes(&request_writer, 2U, wifi_config, wifi_writer.length);
    if (threshold_writer.failed || pmf_writer.failed ||
        station_writer.failed || wifi_writer.failed || request_writer.failed)
        return -1;
    *request_length = request_writer.length;
    return 0;
}

int maia_tab5_wifi_rpc_init(void) {
    if (g_mutex_ready) return 0;
    if (maia_mutex_init(&g_rpc_mutex) != MAIA_OK ||
        maia_mutex_init(&g_wifi_state_mutex) != MAIA_OK) return -1;
    g_wifi_state_mutex_ready = 1U;
    if (maia_tab5_c6_link_set_rx_handler(wifi_link_rx_handler) != 0) {
        g_wifi_state_mutex_ready = 0U;
        return -1;
    }
    g_mutex_ready = 1U;
    return 0;
}

int32_t host_wifi_init(void) {
    if (!g_mutex_ready ||
        maia_mutex_lock(&g_rpc_mutex, MAIA_TASK_WAIT_FOREVER) != MAIA_OK)
        return -1;
    int result = wifi_initialize_locked();
    (void)maia_mutex_unlock(&g_rpc_mutex, maia_task_current_id());
    return result;
}

int32_t host_wifi_get_sta_mac(uint8_t mac[6]) {
    if (mac == NULL || !g_mutex_ready ||
        maia_mutex_lock(&g_rpc_mutex, MAIA_TASK_WAIT_FOREVER) != MAIA_OK)
        return -1;

    int result = wifi_initialize_locked();
    uint8_t request[8];
    uint8_t response[32];
    size_t response_length = 0U;
    pb_writer_t writer = {request, sizeof(request), 0U, 0};
    pb_put_uint(&writer, 1U, 0U);
    if (result == 0 && (writer.failed ||
        rpc_call(RPC_ID_GET_MAC_ADDRESS, request, writer.length, response,
                 sizeof(response), &response_length) != 0)) result = -1;
    if (result == 0) {
        uint8_t parsed_mac[6];
        int32_t remote_status = 0;
        if (parse_wifi_mac_response(response, response_length, parsed_mac,
                                    &remote_status) != 0) {
            g_last_rpc_error = -1;
            result = -1;
        } else if (remote_status != 0) {
            g_last_rpc_error = remote_status;
            result = -1;
        } else {
            memcpy(mac, parsed_mac, sizeof(parsed_mac));
        }
    }
    (void)maia_mutex_unlock(&g_rpc_mutex, maia_task_current_id());
    return result;
}

int32_t host_wifi_scan(char *buffer, size_t max_length) {
    if (buffer == NULL || max_length == 0U) return -1;
    buffer[0] = '\0';
    if (!g_mutex_ready ||
        maia_mutex_lock(&g_rpc_mutex, MAIA_TASK_WAIT_FOREVER) != MAIA_OK)
        return -1;
    int result = wifi_initialize_locked();
    if (result == 0) result = wifi_scan_locked(buffer, max_length);
    (void)maia_mutex_unlock(&g_rpc_mutex, maia_task_current_id());
    return result;
}

int32_t host_wifi_connect(const char *ssid, const char *pass) {
    if (ssid == NULL) return -1;
    size_t ssid_length = bounded_string_length(ssid, WIFI_SSID_MAX_BYTES);
    const char *password = pass != NULL ? pass : "";
    size_t password_length =
        bounded_string_length(password, WIFI_PASSWORD_MAX_BYTES);
    if (ssid_length == 0U || ssid_length > WIFI_SSID_MAX_BYTES ||
        password_length > WIFI_PASSWORD_MAX_BYTES) return -1;
    if (!g_mutex_ready ||
        maia_mutex_lock(&g_rpc_mutex, MAIA_TASK_WAIT_FOREVER) != MAIA_OK)
        return -1;

    int result = wifi_initialize_locked();
    uint8_t request[256];
    size_t request_length = 0U;
    uint8_t response[32];
    size_t response_length;
    if (result == 0 &&
        make_wifi_config_request(ssid, ssid_length, password,
                                 password_length, request, sizeof(request),
                                 &request_length) != 0) result = -1;
    if (result == 0 &&
        rpc_call(RPC_ID_WIFI_SET_CONFIG, request, request_length, response,
                 sizeof(response), &response_length) != 0) result = -1;
    if (result == 0) {
        if (set_wifi_connection_state(WIFI_CONNECTION_CONNECTING, ssid,
                                      ssid_length) != 0) result = -1;
        if (result == 0 &&
            rpc_call(RPC_ID_WIFI_CONNECT, NULL, 0U, response, sizeof(response),
                     &response_length) != 0) {
            (void)set_wifi_connection_state(WIFI_CONNECTION_DISCONNECTED,
                                            NULL, 0U);
            result = -1;
        }
    }
    memset(request, 0, sizeof(request));
    (void)maia_mutex_unlock(&g_rpc_mutex, maia_task_current_id());
    return result;
}

int32_t host_wifi_disconnect(void) {
    if (!g_mutex_ready ||
        maia_mutex_lock(&g_rpc_mutex, MAIA_TASK_WAIT_FOREVER) != MAIA_OK)
        return -1;
    uint8_t response[32];
    size_t response_length;
    int result = g_wifi_started
                     ? rpc_call(RPC_ID_WIFI_DISCONNECT, NULL, 0U, response,
                                sizeof(response), &response_length)
                     : -1;
    if (result == 0) {
        result = set_wifi_connection_state(WIFI_CONNECTION_DISCONNECTED,
                                           NULL, 0U);
    }
    (void)maia_mutex_unlock(&g_rpc_mutex, maia_task_current_id());
    return result;
}

int32_t host_wifi_set_ps(int32_t type) {
    if (type < 0 || type > 2 || !g_mutex_ready ||
        maia_mutex_lock(&g_rpc_mutex, MAIA_TASK_WAIT_FOREVER) != MAIA_OK)
        return -1;
    int result = wifi_initialize_locked();
    uint8_t request[8];
    uint8_t response[32];
    size_t response_length;
    pb_writer_t writer = {request, sizeof(request), 0U, 0};
    pb_put_uint(&writer, 1U, (uint32_t)type);
    if (result == 0 && (writer.failed ||
        rpc_call(RPC_ID_WIFI_SET_PS, request, writer.length, response,
                 sizeof(response), &response_length) != 0)) result = -1;
    (void)maia_mutex_unlock(&g_rpc_mutex, maia_task_current_id());
    return result;
}

int32_t host_wifi_get_ps(int32_t *type) {
    if (type == NULL || !g_mutex_ready ||
        maia_mutex_lock(&g_rpc_mutex, MAIA_TASK_WAIT_FOREVER) != MAIA_OK)
        return -1;
    int result = wifi_initialize_locked();
    uint8_t response[32];
    size_t response_length = 0U;
    if (result == 0 &&
        rpc_call(RPC_ID_WIFI_GET_PS, NULL, 0U, response, sizeof(response),
                 &response_length) != 0) result = -1;
    if (result == 0) {
        pb_reader_t reader = {response, response_length, 0U};
        pb_field_t field;
        int32_t parsed = 0;
        int next;
        while ((next = pb_next(&reader, &field)) > 0) {
            if (field.number == 2U && field.wire_type == 0U)
                parsed = (int32_t)(uint32_t)field.value;
        }
        if (next < 0 || parsed < 0 || parsed > 2) result = -1;
        else *type = parsed;
    }
    (void)maia_mutex_unlock(&g_rpc_mutex, maia_task_current_id());
    return result;
}

int maia_tab5_wifi_rpc_is_associated(void) {
    if (!g_wifi_state_mutex_ready ||
        maia_mutex_lock(&g_wifi_state_mutex, MAIA_TASK_WAIT_FOREVER) != MAIA_OK)
        return 0;
    int associated = g_wifi_connection_state == WIFI_CONNECTION_ASSOCIATED;
    (void)maia_mutex_unlock(&g_wifi_state_mutex, maia_task_current_id());
    return associated;
}

void maia_tab5_wifi_rpc_set_ip_describer(maia_tab5_wifi_ip_describer_fn fn) {
    __atomic_store_n(&g_ip_describer, fn, __ATOMIC_RELEASE);
}

int32_t host_wifi_status(char *buffer, size_t max_length) {
    if (buffer == NULL || max_length == 0U) return -1;
    maia_tab5_c6_status_t status;
    uint8_t wifi_started = 0U;
    int32_t last_rpc_error = 0;
    wifi_connection_state_t connection_state_value =
        WIFI_CONNECTION_DISCONNECTED;
    char ssid[WIFI_SSID_MAX_BYTES + 1U] = {0};
    if (g_mutex_ready) {
        if (maia_mutex_lock(&g_rpc_mutex, MAIA_TASK_WAIT_FOREVER) != MAIA_OK)
            return -1;
        wifi_started = g_wifi_started;
        last_rpc_error = g_last_rpc_error;
        (void)maia_mutex_unlock(&g_rpc_mutex, maia_task_current_id());
        if (maia_mutex_lock(&g_wifi_state_mutex,
                            MAIA_TASK_WAIT_FOREVER) != MAIA_OK) return -1;
        connection_state_value = g_wifi_connection_state;
        memcpy(ssid, g_wifi_ssid, sizeof(ssid));
        (void)maia_mutex_unlock(&g_wifi_state_mutex, maia_task_current_id());
    }
    maia_tab5_c6_link_get_status(&status);
    const char *connection_state_name =
        connection_state_value == WIFI_CONNECTION_ASSOCIATED ? "associated" :
        connection_state_value == WIFI_CONNECTION_CONNECTING ? "connecting" :
        "disconnected";
    const char *ssid_label =
        (connection_state_value != WIFI_CONNECTION_DISCONNECTED &&
         ssid[0] != '\0')
            ? ssid : "";
    char ipv4[160] = "IPv4 unavailable (network stack not started)";
    maia_tab5_wifi_ip_describer_fn describer =
        __atomic_load_n(&g_ip_describer, __ATOMIC_ACQUIRE);
    if (describer != NULL) {
        int described = describer(ipv4, sizeof(ipv4));
        if (described < 0)
            (void)snprintf(ipv4, sizeof(ipv4), "IPv4 status unavailable");
    }
    int written = snprintf(buffer, max_length,
                           "C6 link: %s; Wi-Fi RPC: %s; STA: %s%s%s; %s; last remote status: %ld\n",
                           maia_tab5_c6_state_name(status.state),
                           wifi_started ? "initialized" : "not initialized",
                           connection_state_name,
                           ssid_label[0] != '\0' ? "; SSID: " : "",
                           ssid_label,
                           ipv4,
                           (long)last_rpc_error);
    if (written < 0 || (size_t)written >= max_length) {
        buffer[max_length - 1U] = '\0';
        return -1;
    }
    return 0;
}
