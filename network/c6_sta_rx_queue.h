#ifndef MAIA_C6_STA_RX_QUEUE_H
#define MAIA_C6_STA_RX_QUEUE_H

#include <maia/boards/tab5_c6_link.h>

typedef int (*maia_c6_rx_filter_fn)(
    const maia_tab5_c6_packet_info_t *info, const uint8_t *payload);
typedef int (*maia_c6_rx_queue_fn)(
    const maia_tab5_c6_packet_info_t *info, const uint8_t *payload);

typedef enum maia_c6_rx_route_result {
    MAIA_C6_RX_ROUTE_INVALID = -1,
    MAIA_C6_RX_ROUTE_FILTERED,
    MAIA_C6_RX_ROUTE_STA_QUEUED,
    MAIA_C6_RX_ROUTE_STA_DROPPED,
    MAIA_C6_RX_ROUTE_OTHER_QUEUED,
    MAIA_C6_RX_ROUTE_OTHER_DROPPED
} maia_c6_rx_route_result_t;

maia_tab5_c6_result_t maia_c6_sta_rx_queue_init(void);
maia_tab5_c6_result_t maia_c6_sta_rx_queue_push(const void *frame,
                                                 size_t length);
maia_tab5_c6_result_t maia_c6_sta_rx_queue_receive(
    void *frame, size_t capacity, size_t *length, uint32_t timeout_ticks);
maia_c6_rx_route_result_t maia_c6_route_rx_packet(
    const maia_tab5_c6_packet_info_t *info, const uint8_t *payload,
    maia_c6_rx_filter_fn filter, maia_c6_rx_queue_fn other_queue);

#endif
