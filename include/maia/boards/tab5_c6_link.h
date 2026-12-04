#ifndef MAIA_BOARDS_TAB5_C6_LINK_H
#define MAIA_BOARDS_TAB5_C6_LINK_H

/* Tab5 ESP32-C6 link over SDIO (esp_hosted 1.4 transport). */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum maia_tab5_c6_state {
    MAIA_TAB5_C6_OFF = 0,
    MAIA_TAB5_C6_PROBING,
    MAIA_TAB5_C6_NO_CARD,     /* SDIO enumeration failed */
    MAIA_TAB5_C6_WAIT_INIT,   /* data path open, waiting for the INIT event */
    MAIA_TAB5_C6_READY,       /* INIT received and host config sent */
    MAIA_TAB5_C6_ERROR
} maia_tab5_c6_state_t;

typedef struct maia_tab5_c6_status {
    maia_tab5_c6_state_t state;
    int32_t last_error;
    uint32_t ocr;
    uint32_t clock_khz;
    uint32_t rx_packets;
    uint32_t tx_packets;
    uint32_t rx_dropped;
    uint32_t tx_dropped;
    uint32_t sta_rx_packets;
    uint32_t sta_rx_dropped;
    uint32_t malformed_packets;
    uint32_t checksum_errors;
    uint32_t capabilities_ext;
    uint8_t chip_id;
    uint8_t capabilities;
    uint8_t bus_width;
    uint8_t sdio_stage;
    uint8_t tx_throttled;
    uint8_t sdio_irq_enabled;
    uint8_t rx_queued;
    uint8_t tx_queued;
} maia_tab5_c6_status_t;

#define MAIA_TAB5_C6_MAX_PAYLOAD_BYTES 1524U

typedef enum maia_tab5_c6_result {
    MAIA_TAB5_C6_OK = 0,
    MAIA_TAB5_C6_INVALID = -1,
    MAIA_TAB5_C6_TIMEOUT = -2,
    MAIA_TAB5_C6_WOULD_BLOCK = -3,
    MAIA_TAB5_C6_NO_MEMORY = -4,
    MAIA_TAB5_C6_NOT_READY = -5,
    MAIA_TAB5_C6_BUFFER_TOO_SMALL = -6,
    MAIA_TAB5_C6_TRANSPORT_ERROR = -7
} maia_tab5_c6_result_t;

typedef struct maia_tab5_c6_packet_info {
    uint8_t if_type;
    uint8_t if_num;
    uint8_t flags;
    uint8_t throttle_cmd;
    uint8_t packet_type;
    uint16_t sequence;
    uint16_t length;
} maia_tab5_c6_packet_info_t;

typedef int (*maia_tab5_c6_rx_handler_fn)(
    const maia_tab5_c6_packet_info_t *info, const uint8_t *payload);

int maia_tab5_c6_link_start(void);
/* Install a receive filter before link_start. Callbacks run in the C6 service
 * task and must not block on I/O; return nonzero to consume a packet. */
int maia_tab5_c6_link_set_rx_handler(maia_tab5_c6_rx_handler_fn handler);
void maia_tab5_c6_link_get_status(maia_tab5_c6_status_t *out);
const char *maia_tab5_c6_state_name(maia_tab5_c6_state_t state);

/* Copy a packet into the bounded transmit queue. timeout_ticks is in kernel
 * ticks; zero returns WOULD_BLOCK when full. Packet types follow esp_hosted. */
maia_tab5_c6_result_t maia_tab5_c6_send(
    uint8_t if_type, uint8_t if_num, uint8_t flags, uint8_t throttle_cmd,
    uint8_t packet_type, const void *payload, uint16_t length,
    uint32_t timeout_ticks);

/* Receive one queued packet. On BUFFER_TOO_SMALL, the packet remains queued.
 * timeout_ticks is in kernel ticks; zero is nonblocking. */
maia_tab5_c6_result_t maia_tab5_c6_receive(
    maia_tab5_c6_packet_info_t *info, void *payload, size_t capacity,
    uint32_t timeout_ticks);

/* Receive one copied Ethernet frame from the STA data interface. This queue is
 * separate from RPC/control packets; full queues drop new frames. */
maia_tab5_c6_result_t maia_tab5_c6_receive_sta_frame(
    void *frame, size_t capacity, size_t *length, uint32_t timeout_ticks);

#ifdef __cplusplus
}
#endif
#endif
