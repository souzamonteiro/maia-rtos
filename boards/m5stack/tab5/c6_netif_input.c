#include "c6_netif_input.h"

#include <maia/boards/tab5_c6_link.h>

#include "lwip/netif.h"
#include "lwip/pbuf.h"
#include "lwip/prot/ethernet.h"

#include <stddef.h>
#include <stdint.h>

static err_t map_receive_result(maia_tab5_c6_result_t result) {
    switch (result) {
    case MAIA_TAB5_C6_OK: return ERR_OK;
    case MAIA_TAB5_C6_INVALID: return ERR_ARG;
    case MAIA_TAB5_C6_TIMEOUT: return ERR_TIMEOUT;
    case MAIA_TAB5_C6_WOULD_BLOCK: return ERR_WOULDBLOCK;
    case MAIA_TAB5_C6_NO_MEMORY: return ERR_MEM;
    case MAIA_TAB5_C6_BUFFER_TOO_SMALL: return ERR_BUF;
    case MAIA_TAB5_C6_NOT_READY:
    case MAIA_TAB5_C6_TRANSPORT_ERROR:
    default:
        return ERR_IF;
    }
}

err_t maia_tab5_c6_lwip_input_one(struct netif *netif, uint32_t timeout_ticks) {
    if (netif == NULL || netif->input == NULL) return ERR_ARG;

    uint8_t frame[MAIA_TAB5_C6_MAX_PAYLOAD_BYTES];
    size_t frame_length = 0U;
    maia_tab5_c6_result_t receive_result =
        maia_tab5_c6_receive_sta_frame(frame, sizeof(frame), &frame_length,
                                       timeout_ticks);
    if (receive_result != MAIA_TAB5_C6_OK)
        return map_receive_result(receive_result);
    if (frame_length < SIZEOF_ETH_HDR ||
        frame_length > MAIA_TAB5_C6_MAX_PAYLOAD_BYTES ||
        frame_length > UINT16_MAX)
        return ERR_VAL;

    struct pbuf *packet = pbuf_alloc(PBUF_RAW, (u16_t)frame_length, PBUF_POOL);
    if (packet == NULL) return ERR_MEM;

    err_t result = pbuf_take(packet, frame, (u16_t)frame_length);
    if (result != ERR_OK) {
        pbuf_free(packet);
        return result;
    }

    result = netif->input(packet, netif);
    if (result != ERR_OK) pbuf_free(packet);
    return result;
}
