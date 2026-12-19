#include <assert.h>
#include <stdint.h>

#include "stream_handoff_model.h"

#define TEST_FRAME_BYTES 64U
#define TEST_BUFFER_COUNT 3U

static void init_buffers(maia_camera_stream_buffer_t *buffers,
                         size_t count) {
    for (size_t index = 0U; index < count; ++index) {
        buffers[index] = (maia_camera_stream_buffer_t){
            .capacity = TEST_FRAME_BYTES,
            .backup = index == count - 1U,
        };
    }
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
    maia_camera_stream_frame_token_t first = {0};
    maia_camera_stream_frame_token_t second = {0};
    maia_camera_stream_frame_token_t stale;
    maia_camera_stream_frame_token_t reused = {0};
    maia_camera_stream_handoff_t handoff;
    size_t dma_index = MAIA_CAMERA_STREAM_NO_INDEX;
    init_buffers(buffers, TEST_BUFFER_COUNT);

    assert(maia_camera_stream_queue_init(
               &queue, buffers, TEST_BUFFER_COUNT, TEST_FRAME_BYTES) ==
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
    maia_camera_stream_frame_token_t token = {0};
    maia_camera_stream_handoff_t handoff;
    size_t index = MAIA_CAMERA_STREAM_NO_INDEX;
    init_buffers(buffers, 2U);

    assert(maia_camera_stream_queue_init(&queue, buffers, 2U,
                                         TEST_FRAME_BYTES) ==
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
    assert(maia_camera_stream_start(&queue, &index) ==
           MAIA_CAMERA_STREAM_HANDOFF_BUSY);
    assert(maia_camera_stream_dequeue(&queue, &token) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_release(&queue, &token) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
}

static void test_invalid_frame_and_failed_arm_quarantine(void) {
    maia_camera_stream_queue_t queue = {0};
    maia_camera_stream_buffer_t buffers[2];
    maia_camera_stream_handoff_t handoff;
    size_t index = MAIA_CAMERA_STREAM_NO_INDEX;
    init_buffers(buffers, 2U);

    assert(maia_camera_stream_queue_init(&queue, buffers, 2U,
                                         TEST_FRAME_BYTES) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_start(&queue, &index) ==
           MAIA_CAMERA_STREAM_HANDOFF_OK);
    assert(maia_camera_stream_arm_result(&queue, index, false) ==
           MAIA_CAMERA_STREAM_HANDOFF_QUARANTINED);
    assert(queue.phase == MAIA_CAMERA_STREAM_QUEUE_FAULTED);
    assert(buffers[index].state == MAIA_CAMERA_STREAM_BUFFER_QUARANTINED);
    assert(maia_camera_stream_start(&queue, &index) ==
           MAIA_CAMERA_STREAM_HANDOFF_BUSY);

    queue = (maia_camera_stream_queue_t){0};
    init_buffers(buffers, 2U);
    assert(maia_camera_stream_queue_init(&queue, buffers, 2U,
                                         TEST_FRAME_BYTES) ==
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
    maia_camera_stream_handoff_t handoff;
    size_t index = MAIA_CAMERA_STREAM_NO_INDEX;
    init_buffers(buffers, 2U);

    assert(maia_camera_stream_queue_init(&queue, buffers, 2U,
                                         TEST_FRAME_BYTES) ==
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
    init_buffers(buffers, 2U);
    assert(maia_camera_stream_queue_init(&queue, buffers, 2U,
                                         TEST_FRAME_BYTES) ==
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
    maia_camera_stream_frame_token_t token = {0};
    maia_camera_stream_handoff_t handoff;
    size_t index = MAIA_CAMERA_STREAM_NO_INDEX;
    init_buffers(buffers, 2U);

    assert(maia_camera_stream_queue_init(&queue, buffers, 2U,
                                         TEST_FRAME_BYTES) ==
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
    maia_camera_stream_handoff_t handoff;
    size_t index = MAIA_CAMERA_STREAM_NO_INDEX;
    init_buffers(buffers, 2U);

    assert(maia_camera_stream_queue_init(&queue, buffers, 2U, 0U) ==
           MAIA_CAMERA_STREAM_HANDOFF_INVALID);
    buffers[0].capacity = TEST_FRAME_BYTES - 1U;
    assert(maia_camera_stream_queue_init(&queue, buffers, 2U,
                                         TEST_FRAME_BYTES) ==
           MAIA_CAMERA_STREAM_HANDOFF_INVALID);
    buffers[0].capacity = TEST_FRAME_BYTES;
    buffers[1].backup = false;
    assert(maia_camera_stream_queue_init(&queue, buffers, 2U,
                                         TEST_FRAME_BYTES) ==
           MAIA_CAMERA_STREAM_HANDOFF_INVALID);
    buffers[1].backup = true;
    assert(maia_camera_stream_queue_init(&queue, buffers, 2U,
                                         TEST_FRAME_BYTES) ==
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
    test_invalid_frame_and_failed_arm_quarantine();
    test_cache_and_boundary_fail_closed();
    test_counter_exhaustion_preserves_state();
    test_invalid_configuration_and_stale_completion();
    return 0;
}
