#include <maia/boards/tab5_c6_link.h>
#include <maia/boards/tab5_power.h>
#include <maia/boards/tab5_wifi_rpc.h>
#include <maia/kernel.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(1); \
    } \
} while (0)

void maia_console_puts(const char *text) {
    (void)text;
}

#define RPC_TLV_HEADER_BYTES 12U
#define RPC_MAX_QUEUED 32U
#define TEST_WIFI_SSID_MAX_BYTES 32U

typedef struct writer {
    uint8_t bytes[MAIA_TAB5_C6_MAX_PAYLOAD_BYTES];
    size_t length;
} writer_t;

typedef struct queued_packet {
    maia_tab5_c6_packet_info_t info;
    uint8_t payload[MAIA_TAB5_C6_MAX_PAYLOAD_BYTES];
} queued_packet_t;

static queued_packet_t g_packets[RPC_MAX_QUEUED];
static size_t g_packet_count;
static size_t g_packet_read;
static uint32_t g_sent_ids[24];
static uint32_t g_ps_mode = 1U;
static size_t g_sent_count;
static int g_malformed_next_scan;
static int g_fail_next_response;
static int g_fail_next_mac_response;
static int g_short_mac_response;
static int g_link_state = MAIA_TAB5_C6_OFF;
static maia_tab5_c6_rx_handler_fn g_rx_handler;

static void put_varint(writer_t *writer, uint64_t value) {
    do {
        uint8_t byte = (uint8_t)(value & 0x7FU);
        value >>= 7U;
        if (value != 0U) byte |= 0x80U;
        CHECK(writer->length < sizeof(writer->bytes));
        writer->bytes[writer->length++] = byte;
    } while (value != 0U);
}

static void put_field_uint(writer_t *writer, uint32_t field, uint64_t value) {
    put_varint(writer, ((uint64_t)field << 3U));
    put_varint(writer, value);
}

static void put_field_bytes(writer_t *writer, uint32_t field,
                            const uint8_t *bytes, size_t length) {
    put_varint(writer, ((uint64_t)field << 3U) | 2U);
    put_varint(writer, length);
    CHECK(length <= sizeof(writer->bytes) - writer->length);
    if (length != 0U) {
        memcpy(&writer->bytes[writer->length], bytes, length);
        writer->length += length;
    }
}

static int next_field(const uint8_t *data, size_t length, size_t *offset,
                      uint32_t *field, uint8_t *wire_type,
                      uint64_t *value, const uint8_t **bytes,
                      size_t *bytes_length) {
    if (*offset == length) return 0;
    uint64_t key = 0U;
    unsigned shift = 0U;
    for (;;) {
        CHECK(*offset < length && shift < 70U);
        uint8_t byte = data[(*offset)++];
        key |= (uint64_t)(byte & 0x7FU) << shift;
        if ((byte & 0x80U) == 0U) break;
        shift += 7U;
    }
    *field = (uint32_t)(key >> 3U);
    *wire_type = (uint8_t)(key & 7U);
    *value = 0U;
    *bytes = NULL;
    *bytes_length = 0U;
    if (*wire_type == 0U) {
        shift = 0U;
        for (;;) {
            CHECK(*offset < length && shift < 70U);
            uint8_t byte = data[(*offset)++];
            *value |= (uint64_t)(byte & 0x7FU) << shift;
            if ((byte & 0x80U) == 0U) break;
            shift += 7U;
        }
    } else if (*wire_type == 2U) {
        uint64_t count = 0U;
        shift = 0U;
        for (;;) {
            CHECK(*offset < length && shift < 70U);
            uint8_t byte = data[(*offset)++];
            count |= (uint64_t)(byte & 0x7FU) << shift;
            if ((byte & 0x80U) == 0U) break;
            shift += 7U;
        }
        CHECK(count <= length - *offset);
        *bytes = &data[*offset];
        *bytes_length = (size_t)count;
        *offset += (size_t)count;
    } else {
        CHECK(0 && "unexpected protobuf wire type");
    }
    return 1;
}

static void queue_packet(uint8_t if_type, const uint8_t *payload,
                         size_t length) {
    CHECK(g_packet_count < RPC_MAX_QUEUED);
    CHECK(length <= MAIA_TAB5_C6_MAX_PAYLOAD_BYTES);
    queued_packet_t *packet = &g_packets[g_packet_count++];
    memset(packet, 0, sizeof(*packet));
    packet->info.if_type = if_type;
    packet->info.length = (uint16_t)length;
    if (length != 0U) memcpy(packet->payload, payload, length);
}

static void queue_rpc(const char *endpoint, uint32_t type, uint32_t id,
                      uint32_t uid, uint32_t payload_field,
                      const uint8_t *payload, size_t payload_length) {
    writer_t message = {{0}, 0U};
    put_field_uint(&message, 1U, type);
    put_field_uint(&message, 2U, id);
    put_field_uint(&message, 3U, uid);
    put_field_bytes(&message, payload_field, payload, payload_length);

    uint8_t frame[MAIA_TAB5_C6_MAX_PAYLOAD_BYTES];
    CHECK(message.length + RPC_TLV_HEADER_BYTES <= sizeof(frame));
    frame[0] = 1U;
    frame[1] = 6U;
    frame[2] = 0U;
    memcpy(&frame[3], endpoint, 6U);
    frame[9] = 2U;
    frame[10] = (uint8_t)message.length;
    frame[11] = (uint8_t)(message.length >> 8U);
    memcpy(&frame[RPC_TLV_HEADER_BYTES], message.bytes, message.length);
    maia_tab5_c6_packet_info_t info = {
        .if_type = 3U,
        .length = (uint16_t)(message.length + RPC_TLV_HEADER_BYTES)
    };
    if (g_rx_handler != NULL && g_rx_handler(&info, frame)) return;
    queue_packet(3U, frame, message.length + RPC_TLV_HEADER_BYTES);
}

static void queue_response(uint32_t request_id, uint32_t uid,
                           const uint8_t *body, size_t body_length) {
    queue_rpc("RPCRsp", 2U, request_id + 256U, uid, request_id + 256U,
              body, body_length);
}

static void make_scan_records(writer_t *body) {
    writer_t record = {{0}, 0U};
    static const uint8_t bssid[] = {0x00U, 0x11U, 0x22U, 0x33U, 0x44U, 0x55U};
    static const uint8_t ssid1[] = "TestNet";
    put_field_bytes(&record, 1U, bssid, sizeof(bssid));
    put_field_bytes(&record, 2U, ssid1, sizeof(ssid1) - 1U);
    put_field_uint(&record, 3U, 6U);
    put_field_uint(&record, 5U, (uint64_t)(int64_t)-42);
    put_field_uint(&record, 6U, 3U);
    put_field_bytes(body, 3U, record.bytes, record.length);

    memset(&record, 0, sizeof(record));
    static const uint8_t ssid2[] = {'B', 'a', 'd', '\n', 'N', 'e', 't'};
    put_field_bytes(&record, 2U, ssid2, sizeof(ssid2));
    put_field_uint(&record, 3U, 11U);
    put_field_uint(&record, 5U, (uint64_t)(int64_t)-70);
    put_field_uint(&record, 6U, 0U);
    put_field_bytes(body, 3U, record.bytes, record.length);
}

static void queue_response_for(uint32_t request_id, uint32_t uid) {
    writer_t body = {{0}, 0U};
    if (request_id == 257U) {
        static const uint8_t station_mac[6] =
            {0x02U, 0xA1U, 0xB2U, 0xC3U, 0xD4U, 0xE5U};
        size_t mac_length = g_short_mac_response
            ? sizeof(station_mac) - 1U : sizeof(station_mac);
        put_field_bytes(&body, 1U, station_mac, mac_length);
        g_short_mac_response = 0;
        if (g_fail_next_mac_response) {
            put_field_uint(&body, 2U, (uint64_t)(int64_t)-7);
            g_fail_next_mac_response = 0;
        }
    } else if (g_fail_next_response) {
        put_field_uint(&body, 1U, (uint64_t)(int64_t)-1);
        g_fail_next_response = 0;
    }
    if (request_id == 271U) {
        put_field_uint(&body, 2U, g_ps_mode);
    } else if (request_id == 288U) {
        put_field_uint(&body, 2U, 2U);
    } else if (request_id == 289U) {
        put_field_uint(&body, 2U, 2U);
        make_scan_records(&body);
    }
    queue_response(request_id, uid, body.bytes, body.length);
}

static const uint8_t *find_bytes_field(const uint8_t *data, size_t length,
                                       uint32_t wanted, size_t *bytes_length) {
    size_t offset = 0U;
    uint32_t field;
    uint8_t wire_type;
    uint64_t value;
    const uint8_t *bytes;
    size_t candidate_length;
    int next;
    while ((next = next_field(data, length, &offset, &field, &wire_type,
                              &value, &bytes, &candidate_length)) > 0) {
        if (field == wanted && wire_type == 2U) {
            *bytes_length = candidate_length;
            return bytes;
        }
    }
    CHECK(next == 0);
    CHECK(0 && "required protobuf bytes field missing");
    return NULL;
}

static uint64_t find_uint_field(const uint8_t *data, size_t length,
                                uint32_t wanted) {
    size_t offset = 0U;
    uint32_t field;
    uint8_t wire_type;
    uint64_t value;
    const uint8_t *bytes;
    size_t bytes_length;
    int next;
    while ((next = next_field(data, length, &offset, &field, &wire_type,
                              &value, &bytes, &bytes_length)) > 0) {
        if (field == wanted && wire_type == 0U) return value;
    }
    CHECK(next == 0);
    CHECK(0 && "required protobuf integer field missing");
    return 0U;
}

static void verify_wifi_config(const uint8_t *request, size_t request_length,
                               const char *expected_ssid,
                               const char *expected_password) {
    size_t config_length;
    const uint8_t *config =
        find_bytes_field(request, request_length, 2U, &config_length);
    CHECK(find_uint_field(request, request_length, 1U) == 0U);
    size_t station_length;
    const uint8_t *station =
        find_bytes_field(config, config_length, 2U, &station_length);
    size_t ssid_length;
    const uint8_t *ssid =
        find_bytes_field(station, station_length, 1U, &ssid_length);
    CHECK(ssid_length == strlen(expected_ssid));
    CHECK(memcmp(ssid, expected_ssid, ssid_length) == 0);
    size_t password_length;
    const uint8_t *password =
        find_bytes_field(station, station_length, 2U, &password_length);
    CHECK(password_length == strlen(expected_password));
    CHECK(memcmp(password, expected_password, password_length) == 0);
    size_t threshold_length;
    const uint8_t *threshold =
        find_bytes_field(station, station_length, 9U, &threshold_length);
    CHECK(find_uint_field(threshold, threshold_length, 2U) == 3U);
    size_t pmf_length;
    (void)find_bytes_field(station, station_length, 10U, &pmf_length);
    CHECK(pmf_length == 0U);
}

static void queue_wifi_event(uint32_t event_id) {
    static const uint8_t ssid[] = "TestNet";
    writer_t wifi_event = {{0}, 0U};
    put_field_bytes(&wifi_event, 1U, ssid, sizeof(ssid) - 1U);
    put_field_uint(&wifi_event, 2U, sizeof(ssid) - 1U);
    if (event_id == 776U) put_field_uint(&wifi_event, 4U, 201U);

    writer_t event_payload = {{0}, 0U};
    put_field_bytes(&event_payload, 2U, wifi_event.bytes,
                    wifi_event.length);
    queue_rpc("RPCEvt", 3U, event_id, 0U, event_id, event_payload.bytes,
              event_payload.length);
}

static void queue_malformed_wifi_event(uint32_t event_id) {
    static const uint8_t malformed_body[] = {0x0AU, 0x02U, 0x01U};
    writer_t event_payload = {{0}, 0U};
    put_field_bytes(&event_payload, 2U, malformed_body,
                    sizeof(malformed_body));
    queue_rpc("RPCEvt", 3U, event_id, 0U, event_id, event_payload.bytes,
              event_payload.length);
}

static void verify_wifi_init(const uint8_t *body, size_t length) {
    size_t offset = 0U;
    uint32_t field;
    uint8_t wire_type;
    uint64_t value;
    const uint8_t *config = NULL;
    size_t config_length = 0U;
    const uint8_t *bytes;
    size_t bytes_length;
    while (next_field(body, length, &offset, &field, &wire_type, &value,
                      &bytes, &bytes_length) > 0) {
        if (field == 1U && wire_type == 2U) {
            config = bytes;
            config_length = bytes_length;
        }
    }
    CHECK(config != NULL);

    offset = 0U;
    uint32_t values[21] = {0U};
    while (next_field(config, config_length, &offset, &field, &wire_type,
                      &value, &bytes, &bytes_length) > 0) {
        if (wire_type == 0U && field <= 20U) values[field] = (uint32_t)value;
    }
    CHECK(values[1] == 10U && values[2] == 32U);
    CHECK(values[3] == 1U && values[5] == 32U);
    CHECK(values[8] == 1U && values[9] == 1U && values[11] == 0U);
    CHECK(values[13] == 6U && values[15] == 752U && values[16] == 32U);
    CHECK(values[17] == 0xA1U && values[18] == 1U && values[19] == 7U);
    CHECK(values[20] == UINT32_C(0x1F2F3F4F));
}

static void verify_scan_start(const uint8_t *body, size_t length) {
    size_t offset = 0U;
    uint32_t field;
    uint8_t wire_type;
    uint64_t value;
    const uint8_t *config = NULL;
    size_t config_length = 0U;
    const uint8_t *bytes;
    size_t bytes_length;
    int block = 0;
    int config_set = 0;
    while (next_field(body, length, &offset, &field, &wire_type, &value,
                      &bytes, &bytes_length) > 0) {
        if (field == 1U && wire_type == 2U) {
            config = bytes;
            config_length = bytes_length;
        } else if (field == 2U && wire_type == 0U) {
            block = value == 1U;
        } else if (field == 3U && wire_type == 0U) {
            config_set = value == 1U;
        }
    }
    CHECK(config != NULL && block && config_set);

    offset = 0U;
    const uint8_t *scan_time = NULL;
    size_t scan_time_length = 0U;
    while (next_field(config, config_length, &offset, &field, &wire_type,
                      &value, &bytes, &bytes_length) > 0) {
        if (field == 6U && wire_type == 2U) {
            scan_time = bytes;
            scan_time_length = bytes_length;
        }
    }
    CHECK(scan_time != NULL);
    offset = 0U;
    const uint8_t *active_time = NULL;
    size_t active_time_length = 0U;
    while (next_field(scan_time, scan_time_length, &offset, &field,
                      &wire_type, &value, &bytes, &bytes_length) > 0) {
        if (field == 1U && wire_type == 2U) {
            active_time = bytes;
            active_time_length = bytes_length;
        }
    }
    CHECK(active_time != NULL);
    offset = 0U;
    uint32_t minimum = 0U;
    uint32_t maximum = 0U;
    while (next_field(active_time, active_time_length, &offset, &field,
                      &wire_type, &value, &bytes, &bytes_length) > 0) {
        if (field == 1U && wire_type == 0U) minimum = (uint32_t)value;
        if (field == 2U && wire_type == 0U) maximum = (uint32_t)value;
    }
    CHECK(minimum == 100U && maximum == 250U);
}

maia_status_t maia_mutex_init(maia_mutex_t *mutex) {
    memset(mutex, 0, sizeof(*mutex));
    return MAIA_OK;
}

int maia_tab5_c6_link_set_rx_handler(maia_tab5_c6_rx_handler_fn handler) {
    g_rx_handler = handler;
    return 0;
}

maia_status_t maia_mutex_lock(maia_mutex_t *mutex, uint32_t timeout_ticks) {
    (void)mutex;
    (void)timeout_ticks;
    return MAIA_OK;
}

maia_status_t maia_mutex_unlock(maia_mutex_t *mutex, int32_t task_id) {
    (void)mutex;
    (void)task_id;
    return MAIA_OK;
}

static int g_antenna_enabled;

maia_tab5_power_result_t maia_tab5_set_ext_antenna(maia_tab5_power_delay_fn delay_ms,
                                                   int enable,
                                                   maia_i2c_result_t *bus_error) {
    CHECK(delay_ms != NULL);
    g_antenna_enabled = enable;
    if (bus_error) *bus_error = MAIA_I2C_OK;
    return MAIA_TAB5_POWER_OK;
}

maia_task_id_t maia_task_current_id(void) {
    return 1;
}

uint64_t maia_tick_get(void) {
    return 0U;
}

void maia_task_delay_ticks(uint32_t ticks) {
    CHECK(ticks == 10U);
    if (g_link_state == MAIA_TAB5_C6_OFF)
        g_link_state = MAIA_TAB5_C6_WAIT_INIT;
    else if (g_link_state == MAIA_TAB5_C6_WAIT_INIT)
        g_link_state = MAIA_TAB5_C6_READY;
}

void maia_tab5_c6_link_get_status(maia_tab5_c6_status_t *out) {
    memset(out, 0, sizeof(*out));
    out->state = (maia_tab5_c6_state_t)g_link_state;
}

const char *maia_tab5_c6_state_name(maia_tab5_c6_state_t state) {
    return state == MAIA_TAB5_C6_READY ? "READY" :
           state == MAIA_TAB5_C6_WAIT_INIT ? "WAIT_INIT" : "NOT_READY";
}

maia_tab5_c6_result_t maia_tab5_c6_receive(
    maia_tab5_c6_packet_info_t *info, void *payload, size_t capacity,
    uint32_t timeout_ticks) {
    (void)timeout_ticks;
    if (g_packet_read >= g_packet_count) return MAIA_TAB5_C6_TIMEOUT;
    queued_packet_t *packet = &g_packets[g_packet_read];
    if (capacity < packet->info.length) return MAIA_TAB5_C6_BUFFER_TOO_SMALL;
    *info = packet->info;
    memcpy(payload, packet->payload, packet->info.length);
    ++g_packet_read;
    return MAIA_TAB5_C6_OK;
}

maia_tab5_c6_result_t maia_tab5_c6_send(
    uint8_t if_type, uint8_t if_num, uint8_t flags, uint8_t throttle_cmd,
    uint8_t packet_type, const void *payload, uint16_t length,
    uint32_t timeout_ticks) {
    (void)timeout_ticks;
    CHECK(if_type == 3U && if_num == 0U && flags == 0U);
    CHECK(throttle_cmd == 0U && packet_type == 0U);
    const uint8_t *frame = (const uint8_t *)payload;
    CHECK(length >= RPC_TLV_HEADER_BYTES && frame[0] == 1U);
    CHECK(frame[1] == 6U && frame[2] == 0U);
    CHECK(memcmp(&frame[3], "RPCRsp", 6U) == 0 && frame[9] == 2U);
    size_t protobuf_length = (size_t)frame[10] | ((size_t)frame[11] << 8U);
    CHECK(protobuf_length == (size_t)length - RPC_TLV_HEADER_BYTES);

    const uint8_t *protobuf = &frame[RPC_TLV_HEADER_BYTES];
    size_t offset = 0U;
    uint32_t field;
    uint8_t wire_type;
    uint64_t value;
    const uint8_t *request_body = NULL;
    size_t request_length = 0U;
    uint32_t request_id = 0U;
    uint32_t uid = 0U;
    const uint8_t *bytes;
    size_t bytes_length;
    while (next_field(protobuf, protobuf_length, &offset, &field, &wire_type,
                      &value, &bytes, &bytes_length) > 0) {
        if (field == 2U && wire_type == 0U) request_id = (uint32_t)value;
        else if (field == 3U && wire_type == 0U) uid = (uint32_t)value;
        else if (field >= 257U && wire_type == 2U) {
            request_body = bytes;
            request_length = bytes_length;
        }
    }
    CHECK(request_id != 0U && uid != 0U && request_body != NULL);
    CHECK(g_sent_count < sizeof(g_sent_ids) / sizeof(g_sent_ids[0]));
    g_sent_ids[g_sent_count++] = request_id;

    if (request_id == 278U) verify_wifi_init(request_body, request_length);
    if (request_id == 257U)
        CHECK(find_uint_field(request_body, request_length, 1U) == 0U);
    if (request_id == 284U)
        verify_wifi_config(request_body, request_length, "TestNet",
                           "test-password");
    if (request_id == 282U) CHECK(request_length == 0U);
    if (request_id == 283U) CHECK(request_length == 0U);
    if (request_id == 260U) {
        size_t body_offset = 0U;
        uint32_t mode = 0U;
        while (next_field(request_body, request_length, &body_offset, &field,
                          &wire_type, &value, &bytes, &bytes_length) > 0) {
            if (field == 1U && wire_type == 0U) mode = (uint32_t)value;
        }
        CHECK(mode == 1U);
    }
    if (request_id == 286U) verify_scan_start(request_body, request_length);
    if (request_id == 270U) {
        size_t body_offset = 0U;
        uint32_t mode = 99U;
        while (next_field(request_body, request_length, &body_offset, &field,
                          &wire_type, &value, &bytes, &bytes_length) > 0) {
            if (field == 1U && wire_type == 0U) mode = (uint32_t)value;
        }
        /* proto3 omits zero, so WIFI_PS_NONE arrives as an empty body. */
        if (mode == 99U) mode = 0U;
        g_ps_mode = mode;
    }
    if (request_id == 271U) CHECK(request_length == 0U);
    if (request_id == 289U) {
        size_t body_offset = 0U;
        uint32_t number = 0U;
        while (next_field(request_body, request_length, &body_offset, &field,
                          &wire_type, &value, &bytes, &bytes_length) > 0) {
            if (field == 1U && wire_type == 0U) number = (uint32_t)value;
        }
        CHECK(number == 2U);
    }

    if (request_id == 286U) {
        queue_rpc("RPCEvt", 3U, 774U, 0U, 774U, NULL, 0U);
        if (g_malformed_next_scan) {
            static const uint8_t malformed[] = {1U, 6U, 0U, 'B', 'A', 'D',
                                                'E', 'N', 'D', 2U, 0U, 0U};
            queue_packet(3U, malformed, sizeof(malformed));
            g_malformed_next_scan = 0;
        } else {
            queue_response(request_id, uid + 1U, NULL, 0U);
            queue_response_for(request_id, uid);
        }
    } else if (request_id == 282U) {
        queue_wifi_event(775U);
        queue_response_for(request_id, uid);
    } else if (request_id == 283U) {
        queue_wifi_event(776U);
        queue_response_for(request_id, uid);
    } else {
        queue_response_for(request_id, uid);
    }
    return MAIA_TAB5_C6_OK;
}

int main(void) {
    uint8_t private_packet = 0U;
    queue_packet(5U, &private_packet, sizeof(private_packet));
    queue_rpc("RPCEvt", 3U, 769U, 0U, 769U, NULL, 0U);
    CHECK(maia_tab5_wifi_rpc_init() == 0);
    CHECK(g_rx_handler != NULL);
    CHECK(g_link_state == MAIA_TAB5_C6_OFF);

    char output[1536];
    CHECK(!g_antenna_enabled);
    int result = host_wifi_scan(output, sizeof(output));
    CHECK(result == 2);
    CHECK(g_antenna_enabled == 1);
    CHECK(strstr(output, "Found 2 access point(s)") != NULL);
    CHECK(strstr(output, "TestNet") != NULL);
    CHECK(strstr(output, "Bad?Net") != NULL);
    CHECK(strstr(output, "00:11:22:33:44:55") != NULL);
    CHECK(strstr(output, "RSSI  -42") != NULL);
    CHECK(g_sent_count == 6U);
    CHECK(g_sent_ids[0] == 278U && g_sent_ids[1] == 260U &&
          g_sent_ids[2] == 280U && g_sent_ids[3] == 286U &&
          g_sent_ids[4] == 288U && g_sent_ids[5] == 289U);

    char small[8];
    CHECK(host_wifi_scan(small, sizeof(small)) == -1);
    CHECK(small[sizeof(small) - 1U] == '\0');

    g_malformed_next_scan = 1;
    CHECK(host_wifi_scan(output, sizeof(output)) == -1);
    CHECK(output[0] == '\0');
    CHECK(host_wifi_connect("", "test-password") == -1);
    char oversized_ssid[TEST_WIFI_SSID_MAX_BYTES + 2U];
    memset(oversized_ssid, 'x', sizeof(oversized_ssid) - 1U);
    oversized_ssid[sizeof(oversized_ssid) - 1U] = '\0';
    CHECK(host_wifi_connect(oversized_ssid, "test-password") == -1);
    CHECK(host_wifi_connect("TestNet", "test-password") == 0);
    CHECK(g_sent_count == 11U);
    CHECK(g_sent_ids[9] == 284U && g_sent_ids[10] == 282U);

    char status[256];
    CHECK(host_wifi_status(status, sizeof(status)) == 0);
    CHECK(strstr(status, "STA: associated") != NULL);
    CHECK(strstr(status, "SSID: TestNet") != NULL);
    CHECK(strstr(status, "test-password") == NULL);

    size_t queued_before_event = g_packet_count;
    queue_malformed_wifi_event(776U);
    CHECK(g_packet_count == queued_before_event + 1U);
    CHECK(host_wifi_status(status, sizeof(status)) == 0);
    CHECK(strstr(status, "STA: associated") != NULL);

    queued_before_event = g_packet_count;
    queue_wifi_event(776U);
    CHECK(g_packet_count == queued_before_event);
    CHECK(host_wifi_status(status, sizeof(status)) == 0);
    CHECK(strstr(status, "STA: disconnected") != NULL);
    CHECK(strstr(status, "SSID: TestNet") == NULL);

    g_fail_next_response = 1;
    CHECK(host_wifi_disconnect() == -1);
    CHECK(host_wifi_disconnect() == 0);
    CHECK(g_sent_count == 13U);
    CHECK(g_sent_ids[11] == 283U && g_sent_ids[12] == 283U);

    CHECK(host_wifi_status(status, sizeof(status)) == 0);
    CHECK(strstr(status, "C6 link: READY") != NULL);
    CHECK(strstr(status, "last remote status: 0") != NULL);
    CHECK(strstr(status, "STA: disconnected") != NULL);
    CHECK(strstr(status, "IPv4 unavailable (network stack not started)") != NULL);

    uint8_t station_mac[6];
    memset(station_mac, 0xA5, sizeof(station_mac));
    static const uint8_t unchanged_mac[6] =
        {0xA5U, 0xA5U, 0xA5U, 0xA5U, 0xA5U, 0xA5U};
    CHECK(host_wifi_get_sta_mac(NULL) == -1);
    g_short_mac_response = 1;
    CHECK(host_wifi_get_sta_mac(station_mac) == -1);
    CHECK(memcmp(station_mac, unchanged_mac, sizeof(station_mac)) == 0);
    g_fail_next_mac_response = 1;
    CHECK(host_wifi_get_sta_mac(station_mac) == -1);
    CHECK(memcmp(station_mac, unchanged_mac, sizeof(station_mac)) == 0);
    CHECK(host_wifi_status(status, sizeof(status)) == 0);
    CHECK(strstr(status, "last remote status: -7") != NULL);
    CHECK(g_sent_ids[13] == 257U);
    CHECK(host_wifi_get_sta_mac(station_mac) == 0);
    static const uint8_t expected_mac[6] =
        {0x02U, 0xA1U, 0xB2U, 0xC3U, 0xD4U, 0xE5U};
    CHECK(memcmp(station_mac, expected_mac, sizeof(station_mac)) == 0);
    CHECK(g_sent_count == 16U && g_sent_ids[15] == 257U);

    int32_t ps_mode = -1;
    CHECK(host_wifi_set_ps(3) == -1);
    CHECK(host_wifi_set_ps(-1) == -1);
    CHECK(host_wifi_get_ps(NULL) == -1);
    CHECK(g_sent_count == 16U);
    CHECK(host_wifi_get_ps(&ps_mode) == 0 && ps_mode == 1);
    CHECK(host_wifi_set_ps(0) == 0 && g_ps_mode == 0U);
    CHECK(host_wifi_get_ps(&ps_mode) == 0 && ps_mode == 0);
    CHECK(host_wifi_set_ps(2) == 0 && g_ps_mode == 2U);
    g_fail_next_response = 1;
    CHECK(host_wifi_set_ps(1) == -1);
    g_ps_mode = 7U;
    ps_mode = -1;
    CHECK(host_wifi_get_ps(&ps_mode) == -1 && ps_mode == -1);
    CHECK(g_sent_ids[16] == 271U && g_sent_ids[17] == 270U &&
          g_sent_ids[19] == 270U && g_sent_ids[20] == 270U &&
          g_sent_ids[21] == 271U);
    puts("Tab5 C6 hosted Wi-Fi RPC tests passed");
    return 0;
}
