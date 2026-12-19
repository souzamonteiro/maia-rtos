#include <assert.h>
#include <stdint.h>

#include "stream_handoff_model.h"

#define TEST_FRAME_BYTES 64U
#define TEST_BUFFER_COUNT 3U
#define TEST_RANGE_SLOT_COUNT (TEST_BUFFER_COUNT + 1U)
#define TEST_OWNER_ID 17U

typedef struct {
    maia_camera_buffer_range_table_t table;
    maia_camera_buffer_range_slot_t slots[TEST_RANGE_SLOT_COUNT];
} test_range_table_t;

static void init_range_table(test_range_table_t *ranges) {
    *ranges = (test_range_table_t){0};
    ranges->table.slots = ranges->slots;
    ranges->table.slot_count = TEST_RANGE_SLOT_COUNT;
}

static void init_buffers(maia_camera_stream_buffer_t *buffers,
                         size_t count, uintptr_t base) {
    for (size_t index = 0U; index < count; ++index) {
        buffers[index] = (maia_camera_stream_buffer_t){
            .begin = base + (uintptr_t)index * 0x100U,
            .capacity = TEST_FRAME_BYTES,
            .backup = index == count - 1U,
        };
    }
}

static maia_camera_stream_handoff_result_t init_queue(
    maia_camera_stream_queue_t *queue, test_range_table_t *ranges,
    maia_camera_stream_buffer_t *buffers, size_t count) {
    return maia_camera_stream_queue_init(
        queue, &ranges->table, TEST_OWNER_ID, buffers, count,
        TEST_FRAME_BYTES);
}

static size_t active_range_count(const test_range_table_t *ranges) {
    size_t count = 0U;
    for (size_t index = 0U; index < TEST_RANGE_SLOT_COUNT; ++index) {
        if (ranges->slots[index].owner_id != 0U) {
            ++count;
        }
    }
    return count;
}

static maia_camera_stream_handoff_result_t complete_frame(
    maia_camera_stream_queue_t *queue, size_t index, size_t bytes,
    bool transfer_ok, bool cache_synchronized, bool boundary_safe,
    maia_camera_stream_handoff_t *handoff) {
    return maia_camera_stream_complete(
        queue, index, bytes, transfer_ok, cache_synchronized, boundary_safe,
        handoff);
}

static void test_consumer_backpressure_uses_backup_without_overwrite(void) {
    maia_camera_stream_queue_t queue = {0};
    maia_camera_stream_buffer_t buffers[TEST_BUFFER_COUNT];
    test_range_table_t ranges;
    maia_camera_stream_frame_token_t first = {0};
    maia_camera_stream_frame_token_t second = {0};
    maia_camera_stream_frame_token_t stale;
    maia_camera_stream_frame_token_t reused = {0};
    maia_camera_stream_handoff_t handoff;
    size_t dma_index = MAIA_CAMERA_STREAM_NO_INDEX;
    init_range_table(&ranges);
    init_buffers(buffers, TEST_BUFFER_COUNT, 0x10000U);

    assert(init_queue(&queue, &ranges, buffers, TEST_BUFFER_COUNT) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_start(&queue, &dma_index) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(dma_index == 0U);
    assert(maia_camera_stream_arm_result(&queue, dma_index, true) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);

    assert(complete_frame(&queue, 0U, TEST_FRAME_BYTES, true, true, true,
                          &handoff) == MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(handoff.frame_published && !handoff.frame_dropped);
    assert(handoff.action == MAIA_CAMERA_STREAM_ACTION_REARM_BUFFER);
    assert(handoff.next_buffer_index == 1U);
    assert(maia_camera_stream_dequeue(&queue, &first) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(first.buffer_index == 0U);
    stale = first;
    assert(buffers[0].state == MAIA_CAMERA_STREAM_BUFFER_PROCESSING);
    assert(maia_camera_stream_arm_result(&queue, 1U, true) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);

    assert(complete_frame(&queue, 1U, TEST_FRAME_BYTES, true, true, true,
                          &handoff) == MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(handoff.frame_published && !handoff.frame_dropped);
    assert(handoff.action == MAIA_CAMERA_STREAM_ACTION_REARM_BACKUP);
    assert(handoff.next_buffer_index == 2U);
    assert(maia_camera_stream_dequeue(&queue, &second) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(second.buffer_index == 1U);
    assert(maia_camera_stream_arm_result(&queue, 2U, true) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);

    assert(complete_frame(&queue, 2U, TEST_FRAME_BYTES, true, false, true,
                          &handoff) == MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(!handoff.frame_published && handoff.frame_dropped);
    assert(handoff.action == MAIA_CAMERA_STREAM_ACTION_REARM_BACKUP);
    assert(queue.dropped_frames == 1U);
    assert(buffers[0].state == MAIA_CAMERA_STREAM_BUFFER_PROCESSING);
    assert(buffers[1].state == MAIA_CAMERA_STREAM_BUFFER_PROCESSING);
    assert(maia_camera_stream_arm_result(&queue, 2U, true) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);

    assert(maia_camera_stream_release(&queue, &first) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_release(&queue, &stale) ==
           MAIA_CAMERA_STREAM_HANDOFF_STALE);
    assert(complete_frame(&queue, 2U, TEST_FRAME_BYTES, true, false, true,
                          &handoff) == MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(handoff.frame_dropped && queue.dropped_frames == 2U);
    assert(handoff.action == MAIA_CAMERA_STREAM_ACTION_REARM_BUFFER);
    assert(handoff.next_buffer_index == 0U);
    assert(maia_camera_stream_arm_result(&queue, 0U, true) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);

    assert(complete_frame(&queue, 0U, TEST_FRAME_BYTES, true, true, true,
                          &handoff) == MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(handoff.frame_published);
    assert(maia_camera_stream_dequeue(&queue, &reused) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(reused.buffer_index == 0U);
    assert(reused.generation != stale.generation);
    assert(buffers[1].state == MAIA_CAMERA_STREAM_BUFFER_PROCESSING);
    assert(maia_camera_stream_release(&queue, &stale) ==
           MAIA_CAMERA_STREAM_HANDOFF_STALE);
    assert(buffers[0].state == MAIA_CAMERA_STREAM_BUFFER_PROCESSING);
    assert(maia_camera_stream_release(&queue, &second) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_release(&queue, &reused) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
}

static void test_stop_takes_effect_only_at_safe_frame_boundary(void) {
    maia_camera_stream_queue_t queue = {0};
    maia_camera_stream_buffer_t buffers[2];
    test_range_table_t ranges;
    maia_camera_buffer_range_lease_t lcd_lease = {0};
    maia_camera_stream_frame_token_t token = {0};
    maia_camera_stream_frame_token_t stale;
    maia_camera_stream_frame_token_t next_token = {0};
    maia_camera_stream_handoff_t handoff;
    size_t index = MAIA_CAMERA_STREAM_NO_INDEX;
    init_range_table(&ranges);
    assert(maia_camera_buffer_range_lease_acquire(
               &ranges.table, 99U, 0x20000U, 0x100U, &lcd_lease) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_OK);
    init_buffers(buffers, 2U, 0x11000U);

    assert(init_queue(&queue, &ranges, buffers, 2U) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_start(&queue, &index) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_arm_result(&queue, index, true) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_request_stop(&queue) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_complete(
               &queue, index, TEST_FRAME_BYTES, true, true, true, &handoff) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(handoff.action == MAIA_CAMERA_STREAM_ACTION_STOP);
    assert(handoff.frame_published);
    assert(handoff.next_buffer_index == MAIA_CAMERA_STREAM_NO_INDEX);
    assert(queue.phase == MAIA_CAMERA_STREAM_QUEUE_STOPPED);
    assert(queue.active_index == MAIA_CAMERA_STREAM_NO_INDEX);
    assert(active_range_count(&ranges) == 3U);
    assert(maia_camera_stream_release_ranges(&queue, true) ==
           MAIA_CAMERA_STREAM_HANDOFF_BUSY);
    assert(maia_camera_stream_start(&queue, &index) ==
           MAIA_CAMERA_STREAM_HANDOFF_BUSY);
    assert(maia_camera_stream_dequeue(&queue, &token) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    stale = token;
    assert(maia_camera_stream_release(&queue, &token) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_release_ranges(&queue, false) ==
           MAIA_CAMERA_STREAM_HANDOFF_TEARDOWN_REQUIRED);
    assert(active_range_count(&ranges) == 3U);
    assert(maia_camera_stream_release_ranges(&queue, true) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(active_range_count(&ranges) == 1U);

    assert(init_queue(&queue, &ranges, buffers, 2U) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_start(&queue, &index) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_arm_result(&queue, index, true) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_request_stop(&queue) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_complete(
               &queue, index, TEST_FRAME_BYTES, true, true, true, &handoff) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_dequeue(&queue, &next_token) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(next_token.generation != stale.generation);
    assert(maia_camera_stream_release(&queue, &stale) ==
           MAIA_CAMERA_STREAM_HANDOFF_STALE);
    assert(buffers[next_token.buffer_index].state ==
           MAIA_CAMERA_STREAM_BUFFER_PROCESSING);
    assert(maia_camera_stream_release(&queue, &next_token) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_release_ranges(&queue, true) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(active_range_count(&ranges) == 1U);
    assert(maia_camera_buffer_range_lease_release(&ranges.table, &lcd_lease) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_OK);
    assert(active_range_count(&ranges) == 0U);
}

static void test_lcd_overlap_rolls_back_partial_stream_claims(void) {
    maia_camera_stream_queue_t queue = {0};
    maia_camera_stream_buffer_t buffers[TEST_BUFFER_COUNT];
    test_range_table_t ranges;
    maia_camera_buffer_range_lease_t lcd_lease = {0};

    init_range_table(&ranges);
    assert(maia_camera_buffer_range_lease_acquire(
               &ranges.table, 99U, 0x20000U, 0x100U, &lcd_lease) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_OK);
    init_buffers(buffers, TEST_BUFFER_COUNT, 0x21000U);
    buffers[1].begin = 0x20080U;

    assert(init_queue(&queue, &ranges, buffers, TEST_BUFFER_COUNT) ==
           MAIA_CAMERA_STREAM_HANDOFF_BUSY);
    assert(queue.buffers == 0);
    assert(active_range_count(&ranges) == 1U);
    assert(buffers[0].range_lease.generation == 0U);
    assert(buffers[1].range_lease.generation == 0U);
    assert(buffers[2].range_lease.generation == 0U);
    assert(maia_camera_buffer_range_lease_release(&ranges.table, &lcd_lease) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_OK);
}

static void test_invalid_frame_and_failed_arm_quarantine(void) {
    maia_camera_stream_queue_t queue = {0};
    maia_camera_stream_buffer_t buffers[2];
    test_range_table_t ranges;
    maia_camera_stream_handoff_t handoff;
    size_t index = MAIA_CAMERA_STREAM_NO_INDEX;
    init_range_table(&ranges);
    init_buffers(buffers, 2U, 0x12000U);

    assert(init_queue(&queue, &ranges, buffers, 2U) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_start(&queue, &index) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_arm_result(&queue, index, false) ==
           MAIA_CAMERA_STREAM_HANDOFF_QUARANTINED);
    assert(queue.phase == MAIA_CAMERA_STREAM_QUEUE_FAULTED);
    assert(buffers[index].state == MAIA_CAMERA_STREAM_BUFFER_QUARANTINED);
    assert(ranges.slots[buffers[index].range_lease.slot_index].quarantined);
    assert(maia_camera_stream_release_ranges(&queue, true) ==
           MAIA_CAMERA_STREAM_HANDOFF_QUARANTINED);
    assert(maia_camera_stream_start(&queue, &index) ==
           MAIA_CAMERA_STREAM_HANDOFF_BUSY);

    queue = (maia_camera_stream_queue_t){0};
    init_range_table(&ranges);
    init_buffers(buffers, 2U, 0x13000U);
    assert(init_queue(&queue, &ranges, buffers, 2U) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_start(&queue, &index) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_arm_result(&queue, index, true) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_complete(
               &queue, index, TEST_FRAME_BYTES - 1U, true, true, true,
               &handoff) == MAIA_CAMERA_STREAM_HANDOFF_VERIFY);
    assert(queue.phase == MAIA_CAMERA_STREAM_QUEUE_FAULTED);
    assert(buffers[index].state == MAIA_CAMERA_STREAM_BUFFER_QUARANTINED);
    assert(handoff.action == MAIA_CAMERA_STREAM_ACTION_NONE);
    assert(handoff.next_buffer_index == MAIA_CAMERA_STREAM_NO_INDEX);
}

static void test_cache_and_boundary_fail_closed(void) {
    maia_camera_stream_queue_t queue = {0};
    maia_camera_stream_buffer_t buffers[2];
    test_range_table_t ranges;
    maia_camera_stream_handoff_t handoff;
    size_t index = MAIA_CAMERA_STREAM_NO_INDEX;
    init_range_table(&ranges);
    init_buffers(buffers, 2U, 0x14000U);

    assert(init_queue(&queue, &ranges, buffers, 2U) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_start(&queue, &index) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_arm_result(&queue, index, true) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_complete(
               &queue, index, TEST_FRAME_BYTES, true, false, true, &handoff) ==
           MAIA_CAMERA_STREAM_HANDOFF_IO_ERROR);
    assert(queue.phase == MAIA_CAMERA_STREAM_QUEUE_FAULTED);
    assert(buffers[index].state == MAIA_CAMERA_STREAM_BUFFER_QUARANTINED);

    queue = (maia_camera_stream_queue_t){0};
    init_range_table(&ranges);
    init_buffers(buffers, 2U, 0x15000U);
    assert(init_queue(&queue, &ranges, buffers, 2U) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_start(&queue, &index) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_arm_result(&queue, index, true) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_complete(
               &queue, index, TEST_FRAME_BYTES, true, true, false, &handoff) ==
           MAIA_CAMERA_STREAM_HANDOFF_QUARANTINED);
    assert(queue.phase == MAIA_CAMERA_STREAM_QUEUE_FAULTED);
    assert(buffers[index].state == MAIA_CAMERA_STREAM_BUFFER_QUARANTINED);
}

static void test_counter_exhaustion_preserves_state(void) {
    maia_camera_stream_queue_t queue = {0};
    maia_camera_stream_buffer_t buffers[2];
    test_range_table_t ranges;
    maia_camera_stream_frame_token_t token = {0};
    maia_camera_stream_handoff_t handoff;
    size_t index = MAIA_CAMERA_STREAM_NO_INDEX;
    init_range_table(&ranges);
    init_buffers(buffers, 2U, 0x16000U);

    assert(init_queue(&queue, &ranges, buffers, 2U) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_start(&queue, &index) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_arm_result(&queue, index, true) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_complete(
               &queue, index, TEST_FRAME_BYTES, true, true, true, &handoff) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(handoff.action == MAIA_CAMERA_STREAM_ACTION_REARM_BACKUP);
    queue.next_generation = UINT64_MAX;
    assert(maia_camera_stream_dequeue(&queue, &token) ==
           MAIA_CAMERA_STREAM_HANDOFF_EXHAUSTED);
    assert(queue.ready_count == 1U);
    assert(buffers[index].state == MAIA_CAMERA_STREAM_BUFFER_READY);

    assert(maia_camera_stream_arm_result(
               &queue, handoff.next_buffer_index, true) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(queue.dropped_frames == 0U);
    queue.dropped_frames = UINT64_MAX;
    assert(maia_camera_stream_complete(
               &queue, handoff.next_buffer_index, TEST_FRAME_BYTES, true,
               false, true, &handoff) ==
           MAIA_CAMERA_STREAM_HANDOFF_EXHAUSTED);
    assert(queue.phase == MAIA_CAMERA_STREAM_QUEUE_FAULTED);
    assert(buffers[queue.backup_index].state ==
           MAIA_CAMERA_STREAM_BUFFER_QUARANTINED);
}

static void test_invalid_configuration_and_stale_completion(void) {
    maia_camera_stream_queue_t queue = {0};
    maia_camera_stream_buffer_t buffers[2];
    test_range_table_t ranges;
    maia_camera_stream_handoff_t handoff;
    size_t index = MAIA_CAMERA_STREAM_NO_INDEX;
    init_range_table(&ranges);
    init_buffers(buffers, 2U, 0x17000U);

    assert(maia_camera_stream_queue_init(
               &queue, &ranges.table, TEST_OWNER_ID, buffers, 2U, 0U) ==
           MAIA_CAMERA_STREAM_HANDOFF_INVALID);
    buffers[0].capacity = TEST_FRAME_BYTES - 1U;
    assert(init_queue(&queue, &ranges, buffers, 2U) ==
           MAIA_CAMERA_STREAM_HANDOFF_INVALID);
    buffers[0].capacity = TEST_FRAME_BYTES;
    buffers[1].backup = false;
    assert(init_queue(&queue, &ranges, buffers, 2U) ==
           MAIA_CAMERA_STREAM_HANDOFF_INVALID);
    buffers[1].backup = true;
    assert(init_queue(&queue, &ranges, buffers, 2U) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_start(&queue, &index) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_arm_result(&queue, index, true) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_complete(
               &queue, index + 1U, TEST_FRAME_BYTES, true, true, true,
               &handoff) == MAIA_CAMERA_STREAM_HANDOFF_STALE);
    assert(queue.phase == MAIA_CAMERA_STREAM_QUEUE_RUNNING);
    assert(queue.active_index == index);
}

int main(void) {
    test_consumer_backpressure_uses_backup_without_overwrite();
    test_stop_takes_effect_only_at_safe_frame_boundary();
    test_lcd_overlap_rolls_back_partial_stream_claims();
    test_invalid_frame_and_failed_arm_quarantine();
    test_cache_and_boundary_fail_closed();
    test_counter_exhaustion_preserves_state();
    test_invalid_configuration_and_stale_completion();
    return 0;
}
