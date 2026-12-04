#include "c6_sta_rx_queue.h"

#include <maia/kernel.h>

#include <string.h>

#define C6_STA_RX_QUEUE_DEPTH 4U
#define C6_IF_INVALID 0U
#define C6_IF_STA 1U

typedef struct c6_sta_rx_slot {
    uint16_t length;
    uint8_t frame[MAIA_TAB5_C6_MAX_PAYLOAD_BYTES];
} c6_sta_rx_slot_t;

static c6_sta_rx_slot_t *g_slots;
static maia_mutex_t g_lock;
static maia_sem_t g_items;
static size_t g_head;
static size_t g_tail;
static size_t g_count;
static uint8_t g_initialized;

maia_tab5_c6_result_t maia_c6_sta_rx_queue_init(void) {
    if (g_initialized != 0U) return MAIA_TAB5_C6_OK;

    c6_sta_rx_slot_t *slots = maia_mem_alloc_aligned(
        sizeof(*slots) * C6_STA_RX_QUEUE_DEPTH, 16U);
    if (slots == NULL) return MAIA_TAB5_C6_NO_MEMORY;
    if (maia_mutex_init(&g_lock) != MAIA_OK) {
        (void)maia_mem_free(slots);
        return MAIA_TAB5_C6_TRANSPORT_ERROR;
    }
    if (maia_sem_init(&g_items, 0U, C6_STA_RX_QUEUE_DEPTH) != MAIA_OK) {
        (void)maia_mem_free(slots);
        return MAIA_TAB5_C6_TRANSPORT_ERROR;
    }

    memset(slots, 0, sizeof(*slots) * C6_STA_RX_QUEUE_DEPTH);
    g_slots = slots;
    g_head = 0U;
    g_tail = 0U;
    g_count = 0U;
    g_initialized = 1U;
    return MAIA_TAB5_C6_OK;
}

maia_tab5_c6_result_t maia_c6_sta_rx_queue_push(const void *frame,
                                                 size_t length) {
    if (frame == NULL || length == 0U ||
        length > MAIA_TAB5_C6_MAX_PAYLOAD_BYTES)
        return MAIA_TAB5_C6_INVALID;
    if (g_initialized == 0U) return MAIA_TAB5_C6_NOT_READY;
    if (maia_mutex_lock(&g_lock, MAIA_TASK_WAIT_FOREVER) != MAIA_OK)
        return MAIA_TAB5_C6_TRANSPORT_ERROR;
    if (g_count == C6_STA_RX_QUEUE_DEPTH) {
        (void)maia_mutex_unlock(&g_lock, maia_task_current_id());
        return MAIA_TAB5_C6_WOULD_BLOCK;
    }

    c6_sta_rx_slot_t *slot = &g_slots[g_tail];
    memcpy(slot->frame, frame, length);
    slot->length = (uint16_t)length;
    g_tail = (g_tail + 1U) % C6_STA_RX_QUEUE_DEPTH;
    ++g_count;
    maia_status_t status = maia_sem_post(&g_items);
    if (status != MAIA_OK) {
        g_tail = (g_tail + C6_STA_RX_QUEUE_DEPTH - 1U) %
                 C6_STA_RX_QUEUE_DEPTH;
        --g_count;
        (void)maia_mutex_unlock(&g_lock, maia_task_current_id());
        return MAIA_TAB5_C6_TRANSPORT_ERROR;
    }
    if (maia_mutex_unlock(&g_lock, maia_task_current_id()) != MAIA_OK)
        return MAIA_TAB5_C6_TRANSPORT_ERROR;
    return MAIA_TAB5_C6_OK;
}

static maia_tab5_c6_result_t map_wait_result(maia_status_t status) {
    if (status == MAIA_ERR_EMPTY) return MAIA_TAB5_C6_WOULD_BLOCK;
    if (status == MAIA_ERR_TIMEOUT) return MAIA_TAB5_C6_TIMEOUT;
    return MAIA_TAB5_C6_TRANSPORT_ERROR;
}

maia_tab5_c6_result_t maia_c6_sta_rx_queue_receive(
    void *frame, size_t capacity, size_t *length, uint32_t timeout_ticks) {
    if (frame == NULL || length == NULL) return MAIA_TAB5_C6_INVALID;
    if (g_initialized == 0U) return MAIA_TAB5_C6_NOT_READY;

    maia_status_t status = timeout_ticks == 0U
        ? maia_sem_trywait(&g_items)
        : maia_sem_wait(&g_items, timeout_ticks);
    if (status != MAIA_OK) return map_wait_result(status);
    if (maia_mutex_lock(&g_lock, MAIA_TASK_WAIT_FOREVER) != MAIA_OK) {
        (void)maia_sem_post(&g_items);
        return MAIA_TAB5_C6_TRANSPORT_ERROR;
    }
    if (g_count == 0U) {
        (void)maia_mutex_unlock(&g_lock, maia_task_current_id());
        return MAIA_TAB5_C6_TRANSPORT_ERROR;
    }

    c6_sta_rx_slot_t *slot = &g_slots[g_head];
    if (capacity < slot->length) {
        (void)maia_mutex_unlock(&g_lock, maia_task_current_id());
        (void)maia_sem_post(&g_items);
        return MAIA_TAB5_C6_BUFFER_TOO_SMALL;
    }

    memcpy(frame, slot->frame, slot->length);
    *length = slot->length;
    slot->length = 0U;
    g_head = (g_head + 1U) % C6_STA_RX_QUEUE_DEPTH;
    --g_count;
    if (maia_mutex_unlock(&g_lock, maia_task_current_id()) != MAIA_OK)
        return MAIA_TAB5_C6_TRANSPORT_ERROR;
    return MAIA_TAB5_C6_OK;
}

maia_c6_rx_route_result_t maia_c6_route_rx_packet(
    const maia_tab5_c6_packet_info_t *info, const uint8_t *payload,
    maia_c6_rx_filter_fn filter, maia_c6_rx_queue_fn other_queue) {
    if (info == NULL || payload == NULL || info->length == 0U ||
        info->length > MAIA_TAB5_C6_MAX_PAYLOAD_BYTES)
        return MAIA_C6_RX_ROUTE_INVALID;
    if (info->if_type == C6_IF_STA) {
        return maia_c6_sta_rx_queue_push(payload, info->length) ==
                       MAIA_TAB5_C6_OK
            ? MAIA_C6_RX_ROUTE_STA_QUEUED
            : MAIA_C6_RX_ROUTE_STA_DROPPED;
    }
    if (info->if_type == C6_IF_INVALID)
        return MAIA_C6_RX_ROUTE_INVALID;
    if (filter != NULL && filter(info, payload))
        return MAIA_C6_RX_ROUTE_FILTERED;
    if (other_queue == NULL) return MAIA_C6_RX_ROUTE_INVALID;
    return other_queue(info, payload)
        ? MAIA_C6_RX_ROUTE_OTHER_QUEUED
        : MAIA_C6_RX_ROUTE_OTHER_DROPPED;
}
