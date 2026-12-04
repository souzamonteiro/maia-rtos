#include "c6_sta_rx_queue.h"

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

static maia_mutex_t *g_locked_mutex;
static size_t g_alloc_count;
static int g_fail_allocation;
static size_t g_filter_count;
static size_t g_other_queue_count;

maia_status_t maia_mutex_init(maia_mutex_t *mutex) {
    if (mutex == NULL) return MAIA_ERR_INVALID;
    memset(mutex, 0, sizeof(*mutex));
    mutex->owner_task_id = -1;
    return MAIA_OK;
}

maia_status_t maia_mutex_lock(maia_mutex_t *mutex, uint32_t timeout_ticks) {
    (void)timeout_ticks;
    if (mutex == NULL || mutex->locked != 0U) return MAIA_ERR_BUSY;
    mutex->locked = 1U;
    mutex->owner_task_id = 1;
    g_locked_mutex = mutex;
    return MAIA_OK;
}

maia_status_t maia_mutex_unlock(maia_mutex_t *mutex, int32_t task_id) {
    if (mutex == NULL || mutex != g_locked_mutex || task_id != 1)
        return MAIA_ERR_PERM;
    mutex->locked = 0U;
    mutex->owner_task_id = -1;
    g_locked_mutex = NULL;
    return MAIA_OK;
}

maia_status_t maia_sem_init(maia_sem_t *sem, uint32_t initial_count,
                            uint32_t max_count) {
    if (sem == NULL || max_count == 0U || initial_count > max_count)
        return MAIA_ERR_INVALID;
    sem->count = initial_count;
    sem->max_count = max_count;
    sem->waiters = 0U;
    return MAIA_OK;
}

maia_status_t maia_sem_trywait(maia_sem_t *sem) {
    if (sem == NULL) return MAIA_ERR_INVALID;
    if (sem->count == 0U) return MAIA_ERR_EMPTY;
    --sem->count;
    return MAIA_OK;
}

maia_status_t maia_sem_wait(maia_sem_t *sem, uint32_t timeout_ticks) {
    maia_status_t status = maia_sem_trywait(sem);
    if (status == MAIA_OK) return status;
    return timeout_ticks == 0U ? MAIA_ERR_EMPTY : MAIA_ERR_TIMEOUT;
}

maia_status_t maia_sem_post(maia_sem_t *sem) {
    if (sem == NULL) return MAIA_ERR_INVALID;
    if (sem->count == sem->max_count) return MAIA_ERR_FULL;
    ++sem->count;
    return MAIA_OK;
}

void *maia_mem_alloc_aligned(size_t size, size_t alignment) {
    (void)alignment;
    if (g_fail_allocation) return NULL;
    void *result = malloc(size);
    if (result != NULL) ++g_alloc_count;
    return result;
}

maia_status_t maia_mem_free(void *ptr) {
    free(ptr);
    return MAIA_OK;
}

maia_task_id_t maia_task_current_id(void) {
    return 1;
}

static int filter_rpc_event(const maia_tab5_c6_packet_info_t *info,
                            const uint8_t *payload) {
    (void)payload;
    ++g_filter_count;
    return info->if_type == 3U;
}

static int queue_other_packet(const maia_tab5_c6_packet_info_t *info,
                              const uint8_t *payload) {
    CHECK(info->if_type != 1U);
    CHECK(payload != NULL);
    ++g_other_queue_count;
    return 1;
}

int main(void) {
    CHECK(maia_c6_sta_rx_queue_push("x", 1U) == MAIA_TAB5_C6_NOT_READY);
    g_fail_allocation = 1;
    CHECK(maia_c6_sta_rx_queue_init() == MAIA_TAB5_C6_NO_MEMORY);
    g_fail_allocation = 0;
    CHECK(maia_c6_sta_rx_queue_init() == MAIA_TAB5_C6_OK);
    CHECK(maia_c6_sta_rx_queue_init() == MAIA_TAB5_C6_OK);
    CHECK(g_alloc_count == 1U);

    uint8_t frames[4][14];
    for (size_t frame = 0U; frame < 4U; ++frame) {
        memset(frames[frame], (int)(0x20U + frame), sizeof(frames[frame]));
    }

    maia_tab5_c6_packet_info_t info = {
        .if_type = 1U,
        .length = sizeof(frames[0])
    };
    CHECK(maia_c6_route_rx_packet(&info, frames[0], filter_rpc_event,
                                  queue_other_packet) ==
          MAIA_C6_RX_ROUTE_STA_QUEUED);
    CHECK(g_filter_count == 0U && g_other_queue_count == 0U);
    uint8_t received[MAIA_TAB5_C6_MAX_PAYLOAD_BYTES];
    size_t received_length = 777U;
    CHECK(maia_c6_sta_rx_queue_receive(received, sizeof(received),
                                       &received_length, 0U) ==
          MAIA_TAB5_C6_OK);
    CHECK(received_length == sizeof(frames[0]));
    CHECK(memcmp(received, frames[0], received_length) == 0);

    info.if_type = 3U;
    CHECK(maia_c6_route_rx_packet(&info, frames[0], filter_rpc_event,
                                  queue_other_packet) ==
          MAIA_C6_RX_ROUTE_FILTERED);
    CHECK(g_filter_count == 1U);
    CHECK(g_other_queue_count == 0U);
    info.if_type = 2U;
    CHECK(maia_c6_route_rx_packet(&info, frames[0], filter_rpc_event,
                                  queue_other_packet) ==
          MAIA_C6_RX_ROUTE_OTHER_QUEUED);
    CHECK(g_other_queue_count == 1U);

    info.if_type = 0U;
    CHECK(maia_c6_route_rx_packet(&info, frames[0], filter_rpc_event,
                                  queue_other_packet) ==
          MAIA_C6_RX_ROUTE_INVALID);
    CHECK(g_other_queue_count == 1U);
    info.if_type = 1U;
    for (size_t frame = 0U; frame < 4U; ++frame) {
        CHECK(maia_c6_route_rx_packet(&info, frames[frame], NULL,
                                      queue_other_packet) ==
              MAIA_C6_RX_ROUTE_STA_QUEUED);
    }
    CHECK(maia_c6_route_rx_packet(&info, frames[0], NULL,
                                  queue_other_packet) ==
          MAIA_C6_RX_ROUTE_STA_DROPPED);
    for (size_t frame = 0U; frame < 4U; ++frame) {
        CHECK(maia_c6_sta_rx_queue_receive(received, sizeof(received),
                                           &received_length, 0U) ==
              MAIA_TAB5_C6_OK);
        CHECK(received_length == sizeof(frames[frame]));
        CHECK(memcmp(received, frames[frame], received_length) == 0);
    }

    for (size_t frame = 0U; frame < 4U; ++frame) {
        CHECK(maia_c6_sta_rx_queue_push(frames[frame],
                                        sizeof(frames[frame])) ==
              MAIA_TAB5_C6_OK);
    }
    CHECK(maia_c6_sta_rx_queue_push(frames[0], sizeof(frames[0])) ==
          MAIA_TAB5_C6_WOULD_BLOCK);
    CHECK(maia_c6_sta_rx_queue_push(NULL, sizeof(frames[0])) ==
          MAIA_TAB5_C6_INVALID);
    CHECK(maia_c6_sta_rx_queue_push(frames[0], 0U) ==
          MAIA_TAB5_C6_INVALID);
    CHECK(maia_c6_sta_rx_queue_push(
              frames[0], MAIA_TAB5_C6_MAX_PAYLOAD_BYTES + 1U) ==
          MAIA_TAB5_C6_INVALID);

    received_length = 777U;
    CHECK(maia_c6_sta_rx_queue_receive(received, sizeof(received), NULL, 0U) ==
          MAIA_TAB5_C6_INVALID);
    CHECK(maia_c6_sta_rx_queue_receive(received, 4U, &received_length, 0U) ==
          MAIA_TAB5_C6_BUFFER_TOO_SMALL);
    CHECK(received_length == 777U);
    for (size_t frame = 0U; frame < 4U; ++frame) {
        CHECK(maia_c6_sta_rx_queue_receive(received, sizeof(received),
                                           &received_length, 0U) ==
              MAIA_TAB5_C6_OK);
        CHECK(received_length == sizeof(frames[frame]));
        CHECK(memcmp(received, frames[frame], received_length) == 0);
    }
    CHECK(maia_c6_sta_rx_queue_receive(received, sizeof(received),
                                       &received_length, 0U) ==
          MAIA_TAB5_C6_WOULD_BLOCK);
    CHECK(maia_c6_sta_rx_queue_receive(received, sizeof(received),
                                       &received_length, 9U) ==
          MAIA_TAB5_C6_TIMEOUT);

    uint8_t maximum_frame[MAIA_TAB5_C6_MAX_PAYLOAD_BYTES];
    memset(maximum_frame, 0xA5, sizeof(maximum_frame));
    CHECK(maia_c6_sta_rx_queue_push(maximum_frame,
                                    sizeof(maximum_frame)) ==
          MAIA_TAB5_C6_OK);
    CHECK(maia_c6_sta_rx_queue_receive(received, sizeof(received),
                                       &received_length, 1U) ==
          MAIA_TAB5_C6_OK);
    CHECK(received_length == sizeof(maximum_frame));
    CHECK(memcmp(received, maximum_frame, sizeof(maximum_frame)) == 0);

    puts("tab5_c6_sta_rx_test: PASS");
    return 0;
}
