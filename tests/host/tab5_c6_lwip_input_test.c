#include "c6_netif_input.h"

#include <maia/boards/tab5_c6_link.h>

#include "lwip/netif.h"
#include "lwip/pbuf.h"
#include "lwip/prot/ethernet.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(1); \
    } \
} while (0)

static maia_tab5_c6_result_t g_receive_result;
static uint8_t g_frame[MAIA_TAB5_C6_MAX_PAYLOAD_BYTES];
static size_t g_frame_length;
static size_t g_receive_calls;
static struct pbuf *g_packet;
static size_t g_alloc_calls;
static size_t g_free_calls;
static int g_fail_alloc;
static int g_fail_take;
static err_t g_input_result;
static size_t g_input_calls;

maia_tab5_c6_result_t maia_tab5_c6_receive_sta_frame(
    void *frame, size_t capacity, size_t *length, uint32_t timeout_ticks) {
    (void)timeout_ticks;
    ++g_receive_calls;
    if (g_receive_result != MAIA_TAB5_C6_OK) return g_receive_result;
    if (frame == NULL || length == NULL) return MAIA_TAB5_C6_INVALID;
    if (capacity < g_frame_length) return MAIA_TAB5_C6_BUFFER_TOO_SMALL;
    memcpy(frame, g_frame, g_frame_length);
    *length = g_frame_length;
    return MAIA_TAB5_C6_OK;
}

struct pbuf *pbuf_alloc(pbuf_layer layer, u16_t length, pbuf_type type) {
    CHECK(layer == PBUF_RAW);
    CHECK(type == PBUF_POOL);
    ++g_alloc_calls;
    if (g_fail_alloc) return NULL;
    struct pbuf *packet = calloc(1U, sizeof(*packet));
    if (packet == NULL) return NULL;
    packet->payload = malloc(length);
    if (packet->payload == NULL) {
        free(packet);
        return NULL;
    }
    packet->len = length;
    packet->tot_len = length;
    packet->ref = 1U;
    g_packet = packet;
    return packet;
}

err_t pbuf_take(struct pbuf *packet, const void *source, u16_t length) {
    if (g_fail_take) return ERR_MEM;
    if (packet == NULL || source == NULL || length > packet->tot_len)
        return ERR_ARG;
    memcpy(packet->payload, source, length);
    return ERR_OK;
}

u8_t pbuf_free(struct pbuf *packet) {
    if (packet == NULL) return 0U;
    ++g_free_calls;
    if (packet == g_packet) g_packet = NULL;
    free(packet->payload);
    free(packet);
    return 1U;
}

static err_t test_netif_input(struct pbuf *packet, struct netif *netif) {
    CHECK(packet != NULL);
    CHECK(netif != NULL);
    ++g_input_calls;
    CHECK(packet->tot_len == g_frame_length);
    CHECK(memcmp(packet->payload, g_frame, g_frame_length) == 0);
    return g_input_result;
}

int main(void) {
    struct netif netif = {0};
    netif.input = test_netif_input;
    memset(g_frame, 0x5A, sizeof(g_frame));
    g_frame_length = SIZEOF_ETH_HDR + 20U;

    CHECK(maia_tab5_c6_lwip_input_one(NULL, 0U) == ERR_ARG);
    netif.input = NULL;
    CHECK(maia_tab5_c6_lwip_input_one(&netif, 0U) == ERR_ARG);
    CHECK(g_receive_calls == 0U);
    netif.input = test_netif_input;

    g_receive_result = MAIA_TAB5_C6_WOULD_BLOCK;
    CHECK(maia_tab5_c6_lwip_input_one(&netif, 0U) == ERR_WOULDBLOCK);
    g_receive_result = MAIA_TAB5_C6_TIMEOUT;
    CHECK(maia_tab5_c6_lwip_input_one(&netif, 20U) == ERR_TIMEOUT);
    g_receive_result = MAIA_TAB5_C6_NOT_READY;
    CHECK(maia_tab5_c6_lwip_input_one(&netif, 20U) == ERR_IF);
    CHECK(g_alloc_calls == 0U && g_input_calls == 0U);

    g_receive_result = MAIA_TAB5_C6_OK;
    g_frame_length = SIZEOF_ETH_HDR - 1U;
    CHECK(maia_tab5_c6_lwip_input_one(&netif, 20U) == ERR_VAL);
    CHECK(g_alloc_calls == 0U);

    g_frame_length = SIZEOF_ETH_HDR + 20U;
    g_fail_alloc = 1;
    CHECK(maia_tab5_c6_lwip_input_one(&netif, 20U) == ERR_MEM);
    CHECK(g_alloc_calls == 1U && g_free_calls == 0U);

    g_fail_alloc = 0;
    g_fail_take = 1;
    CHECK(maia_tab5_c6_lwip_input_one(&netif, 20U) == ERR_MEM);
    CHECK(g_free_calls == 1U && g_input_calls == 0U);

    g_fail_take = 0;
    g_input_result = ERR_IF;
    CHECK(maia_tab5_c6_lwip_input_one(&netif, 20U) == ERR_IF);
    CHECK(g_free_calls == 2U && g_input_calls == 1U);

    g_input_result = ERR_OK;
    CHECK(maia_tab5_c6_lwip_input_one(&netif, 20U) == ERR_OK);
    CHECK(g_free_calls == 2U && g_input_calls == 2U);
    CHECK(g_packet != NULL);
    (void)pbuf_free(g_packet);
    CHECK(g_free_calls == 3U);
    CHECK(g_receive_calls == 8U);

    puts("tab5_c6_lwip_input_test: PASS");
    return 0;
}
