#include "stream_handoff_model.h"

static int queue_is_empty(const maia_camera_stream_queue_t *queue) {
    return queue->buffers == 0 &&
           queue->phase == MAIA_CAMERA_STREAM_QUEUE_UNINITIALIZED;
}

static int range_lease_is_empty(
    const maia_camera_buffer_range_lease_t *lease) {
    return lease->begin == 0U && lease->bytes == 0U &&
           lease->slot_index == 0U && lease->owner_id == 0U &&
           lease->generation == 0U;
}

static maia_camera_stream_handoff_result_t map_range_result(
    maia_camera_buffer_range_lease_result_t result) {
    switch (result) {
    case MAIA_CAMERA_BUFFER_RANGE_LEASE_OK:
        return MAIA_CAMERA_STREAM_HANDOFF_OK;
    case MAIA_CAMERA_BUFFER_RANGE_LEASE_INVALID:
        return MAIA_CAMERA_STREAM_HANDOFF_INVALID;
    case MAIA_CAMERA_BUFFER_RANGE_LEASE_BUSY:
        return MAIA_CAMERA_STREAM_HANDOFF_BUSY;
    case MAIA_CAMERA_BUFFER_RANGE_LEASE_NO_CAPACITY:
        return MAIA_CAMERA_STREAM_HANDOFF_RANGE_CAPACITY;
    case MAIA_CAMERA_BUFFER_RANGE_LEASE_STALE:
        return MAIA_CAMERA_STREAM_HANDOFF_STALE;
    case MAIA_CAMERA_BUFFER_RANGE_LEASE_EXHAUSTED:
        return MAIA_CAMERA_STREAM_HANDOFF_EXHAUSTED;
    case MAIA_CAMERA_BUFFER_RANGE_LEASE_QUARANTINED:
        return MAIA_CAMERA_STREAM_HANDOFF_QUARANTINED;
    default:
        return MAIA_CAMERA_STREAM_HANDOFF_INVALID;
    }
}

static maia_camera_stream_handoff_result_t quarantine_buffer(
    maia_camera_stream_queue_t *queue, size_t index,
    maia_camera_stream_handoff_result_t result) {
    queue->buffers[index].state = MAIA_CAMERA_STREAM_BUFFER_QUARANTINED;
    queue->phase = MAIA_CAMERA_STREAM_QUEUE_FAULTED;
    maia_camera_buffer_range_lease_result_t lease_result =
        maia_camera_buffer_range_lease_quarantine(
            queue->range_table, &queue->buffers[index].range_lease);
    if (lease_result != MAIA_CAMERA_BUFFER_RANGE_LEASE_OK) {
        return map_range_result(lease_result);
    }
    return result;
}

static size_t free_pop(maia_camera_stream_queue_t *queue) {
    size_t index = queue->free_head;
    if (index == MAIA_CAMERA_STREAM_NO_INDEX) {
        return index;
    }

    maia_camera_stream_buffer_t *buffer = &queue->buffers[index];
    queue->free_head = buffer->next_index;
    if (queue->free_head == MAIA_CAMERA_STREAM_NO_INDEX) {
        queue->free_tail = MAIA_CAMERA_STREAM_NO_INDEX;
    }
    buffer->next_index = MAIA_CAMERA_STREAM_NO_INDEX;
    return index;
}

static void free_push(maia_camera_stream_queue_t *queue, size_t index) {
    maia_camera_stream_buffer_t *buffer = &queue->buffers[index];
    buffer->next_index = MAIA_CAMERA_STREAM_NO_INDEX;
    if (queue->free_tail == MAIA_CAMERA_STREAM_NO_INDEX) {
        queue->free_head = index;
    } else {
        queue->buffers[queue->free_tail].next_index = index;
    }
    queue->free_tail = index;
}

static int ready_push(maia_camera_stream_queue_t *queue, size_t index) {
    if (queue->ready_count >= queue->buffer_count) {
        return 0;
    }
    maia_camera_stream_buffer_t *buffer = &queue->buffers[index];
    buffer->next_index = MAIA_CAMERA_STREAM_NO_INDEX;
    if (queue->ready_tail == MAIA_CAMERA_STREAM_NO_INDEX) {
        queue->ready_head = index;
    } else {
        queue->buffers[queue->ready_tail].next_index = index;
    }
    queue->ready_tail = index;
    ++queue->ready_count;
    return 1;
}

static size_t ready_pop(maia_camera_stream_queue_t *queue) {
    size_t index = queue->ready_head;
    if (index == MAIA_CAMERA_STREAM_NO_INDEX) {
        return index;
    }

    maia_camera_stream_buffer_t *buffer = &queue->buffers[index];
    queue->ready_head = buffer->next_index;
    if (queue->ready_head == MAIA_CAMERA_STREAM_NO_INDEX) {
        queue->ready_tail = MAIA_CAMERA_STREAM_NO_INDEX;
    }
    buffer->next_index = MAIA_CAMERA_STREAM_NO_INDEX;
    --queue->ready_count;
    return index;
}

static maia_camera_stream_handoff_result_t fail_active(
    maia_camera_stream_queue_t *queue,
    maia_camera_stream_handoff_result_t result) {
    size_t index = queue->active_index;
    queue->active_index = MAIA_CAMERA_STREAM_NO_INDEX;
    if (index < queue->buffer_count) {
        return quarantine_buffer(queue, index, result);
    }
    queue->phase = MAIA_CAMERA_STREAM_QUEUE_FAULTED;
    return result;
}

maia_camera_stream_handoff_result_t maia_camera_stream_queue_init(
    maia_camera_stream_queue_t *queue,
    maia_camera_buffer_range_table_t *range_table, uint32_t owner_id,
    maia_camera_stream_buffer_t *buffers, size_t buffer_count,
    size_t frame_bytes) {
    if (queue == 0 || !queue_is_empty(queue) || range_table == 0 ||
        owner_id == 0U || buffers == 0 || buffer_count < 2U ||
        frame_bytes == 0U) {
        return MAIA_CAMERA_STREAM_HANDOFF_INVALID;
    }
    if (queue->next_generation == UINT64_MAX) {
        return MAIA_CAMERA_STREAM_HANDOFF_EXHAUSTED;
    }

    uint64_t next_generation = queue->next_generation;
    size_t backup_index = MAIA_CAMERA_STREAM_NO_INDEX;
    size_t regular_count = 0U;
    for (size_t index = 0U; index < buffer_count; ++index) {
        if (buffers[index].capacity < frame_bytes ||
            !range_lease_is_empty(&buffers[index].range_lease)) {
            return MAIA_CAMERA_STREAM_HANDOFF_INVALID;
        }
        if (buffers[index].backup) {
            if (backup_index != MAIA_CAMERA_STREAM_NO_INDEX) {
                return MAIA_CAMERA_STREAM_HANDOFF_INVALID;
            }
            backup_index = index;
        } else {
            ++regular_count;
        }
    }
    if (backup_index == MAIA_CAMERA_STREAM_NO_INDEX || regular_count == 0U) {
        return MAIA_CAMERA_STREAM_HANDOFF_INVALID;
    }

    size_t acquired = 0U;
    for (; acquired < buffer_count; ++acquired) {
        maia_camera_buffer_range_lease_result_t result =
            maia_camera_buffer_range_lease_acquire(
                range_table, owner_id, buffers[acquired].begin,
                buffers[acquired].capacity,
                &buffers[acquired].range_lease);
        if (result != MAIA_CAMERA_BUFFER_RANGE_LEASE_OK) {
            maia_camera_stream_handoff_result_t mapped =
                map_range_result(result);
            while (acquired != 0U) {
                --acquired;
                maia_camera_buffer_range_lease_result_t rollback =
                    maia_camera_buffer_range_lease_release(
                        range_table, &buffers[acquired].range_lease);
                if (rollback != MAIA_CAMERA_BUFFER_RANGE_LEASE_OK) {
                    return map_range_result(rollback);
                }
            }
            return mapped;
        }
    }

    *queue = (maia_camera_stream_queue_t){
        .buffers = buffers,
        .range_table = range_table,
        .owner_id = owner_id,
        .buffer_count = buffer_count,
        .frame_bytes = frame_bytes,
        .phase = MAIA_CAMERA_STREAM_QUEUE_INITIALIZED,
        .free_head = MAIA_CAMERA_STREAM_NO_INDEX,
        .free_tail = MAIA_CAMERA_STREAM_NO_INDEX,
        .ready_head = MAIA_CAMERA_STREAM_NO_INDEX,
        .ready_tail = MAIA_CAMERA_STREAM_NO_INDEX,
        .ready_count = 0U,
        .active_index = MAIA_CAMERA_STREAM_NO_INDEX,
        .pending_index = MAIA_CAMERA_STREAM_NO_INDEX,
        .backup_index = backup_index,
        .next_generation = next_generation,
        .dropped_frames = 0U,
        .stop_requested = false,
    };

    for (size_t index = 0U; index < buffer_count; ++index) {
        maia_camera_stream_buffer_t *buffer = &buffers[index];
        buffer->next_index = MAIA_CAMERA_STREAM_NO_INDEX;
        buffer->generation = 0U;
        if (index == backup_index) {
            buffer->state = MAIA_CAMERA_STREAM_BUFFER_BACKUP_FREE;
        } else {
            buffer->state = MAIA_CAMERA_STREAM_BUFFER_FREE;
            free_push(queue, index);
        }
    }
    return MAIA_CAMERA_STREAM_HANDOFF_OK;
}

maia_camera_stream_handoff_result_t maia_camera_stream_start(
    maia_camera_stream_queue_t *queue, size_t *buffer_index) {
    if (buffer_index != 0) {
        *buffer_index = MAIA_CAMERA_STREAM_NO_INDEX;
    }
    if (queue == 0 || buffer_index == 0 || queue->buffers == 0) {
        return MAIA_CAMERA_STREAM_HANDOFF_INVALID;
    }
    if (queue->phase != MAIA_CAMERA_STREAM_QUEUE_INITIALIZED) {
        return MAIA_CAMERA_STREAM_HANDOFF_BUSY;
    }

    size_t index = free_pop(queue);
    if (index == MAIA_CAMERA_STREAM_NO_INDEX) {
        return MAIA_CAMERA_STREAM_HANDOFF_NO_BUFFER;
    }
    if (index >= queue->buffer_count) {
        queue->phase = MAIA_CAMERA_STREAM_QUEUE_FAULTED;
        return MAIA_CAMERA_STREAM_HANDOFF_INVALID;
    }
    if (queue->buffers[index].state != MAIA_CAMERA_STREAM_BUFFER_FREE ||
        queue->buffers[index].backup) {
        return quarantine_buffer(queue, index,
                                 MAIA_CAMERA_STREAM_HANDOFF_INVALID);
    }
    queue->buffers[index].state = MAIA_CAMERA_STREAM_BUFFER_ARM_PENDING;
    queue->pending_index = index;
    queue->phase = MAIA_CAMERA_STREAM_QUEUE_START_PENDING;
    *buffer_index = index;
    return MAIA_CAMERA_STREAM_HANDOFF_OK;
}

maia_camera_stream_handoff_result_t maia_camera_stream_arm_result(
    maia_camera_stream_queue_t *queue, size_t buffer_index,
    bool buffer_prepared_for_dma) {
    if (queue == 0 || queue->buffers == 0) {
        return MAIA_CAMERA_STREAM_HANDOFF_INVALID;
    }
    if (queue->phase != MAIA_CAMERA_STREAM_QUEUE_START_PENDING &&
        queue->phase != MAIA_CAMERA_STREAM_QUEUE_REARM_PENDING) {
        return MAIA_CAMERA_STREAM_HANDOFF_BUSY;
    }
    if (buffer_index != queue->pending_index ||
        buffer_index >= queue->buffer_count) {
        return MAIA_CAMERA_STREAM_HANDOFF_STALE;
    }

    maia_camera_stream_buffer_t *buffer = &queue->buffers[buffer_index];
    int backup = buffer_index == queue->backup_index;
    if (!buffer_prepared_for_dma) {
        queue->pending_index = MAIA_CAMERA_STREAM_NO_INDEX;
        return quarantine_buffer(queue, buffer_index,
                                 MAIA_CAMERA_STREAM_HANDOFF_QUARANTINED);
    }
    if (buffer->state != (backup ? MAIA_CAMERA_STREAM_BUFFER_BACKUP_PENDING
                                 : MAIA_CAMERA_STREAM_BUFFER_ARM_PENDING)) {
        buffer->state = MAIA_CAMERA_STREAM_BUFFER_QUARANTINED;
        queue->pending_index = MAIA_CAMERA_STREAM_NO_INDEX;
        return quarantine_buffer(queue, buffer_index,
                                 MAIA_CAMERA_STREAM_HANDOFF_INVALID);
    }

    buffer->state = backup ? MAIA_CAMERA_STREAM_BUFFER_BACKUP_DMA
                           : MAIA_CAMERA_STREAM_BUFFER_DMA;
    queue->active_index = buffer_index;
    queue->pending_index = MAIA_CAMERA_STREAM_NO_INDEX;
    queue->phase = MAIA_CAMERA_STREAM_QUEUE_RUNNING;
    return MAIA_CAMERA_STREAM_HANDOFF_OK;
}

maia_camera_stream_handoff_result_t maia_camera_stream_request_stop(
    maia_camera_stream_queue_t *queue) {
    if (queue == 0 || queue->buffers == 0) {
        return MAIA_CAMERA_STREAM_HANDOFF_INVALID;
    }
    if (queue->phase != MAIA_CAMERA_STREAM_QUEUE_RUNNING ||
        queue->stop_requested) {
        return MAIA_CAMERA_STREAM_HANDOFF_BUSY;
    }
    queue->stop_requested = true;
    return MAIA_CAMERA_STREAM_HANDOFF_OK;
}

maia_camera_stream_handoff_result_t maia_camera_stream_complete(
    maia_camera_stream_queue_t *queue, size_t completed_index,
    size_t received_bytes, bool transfer_ok, bool cache_synchronized,
    bool frame_boundary_safe, maia_camera_stream_handoff_t *handoff) {
    if (handoff != 0) {
        *handoff = (maia_camera_stream_handoff_t){
            .action = MAIA_CAMERA_STREAM_ACTION_NONE,
            .next_buffer_index = MAIA_CAMERA_STREAM_NO_INDEX,
            .frame_published = false,
            .frame_dropped = false,
        };
    }
    if (queue == 0 || handoff == 0 || queue->buffers == 0) {
        return MAIA_CAMERA_STREAM_HANDOFF_INVALID;
    }
    if (queue->phase != MAIA_CAMERA_STREAM_QUEUE_RUNNING ||
        queue->active_index >= queue->buffer_count) {
        return MAIA_CAMERA_STREAM_HANDOFF_BUSY;
    }
    if (completed_index != queue->active_index) {
        return MAIA_CAMERA_STREAM_HANDOFF_STALE;
    }

    maia_camera_stream_buffer_t *completed = &queue->buffers[completed_index];
    int backup = completed_index == queue->backup_index;
    if (completed->state !=
        (backup ? MAIA_CAMERA_STREAM_BUFFER_BACKUP_DMA
                : MAIA_CAMERA_STREAM_BUFFER_DMA)) {
        return fail_active(queue, MAIA_CAMERA_STREAM_HANDOFF_INVALID);
    }
    if (!transfer_ok) {
        return fail_active(queue, MAIA_CAMERA_STREAM_HANDOFF_IO_ERROR);
    }
    if (received_bytes != queue->frame_bytes) {
        return fail_active(queue, MAIA_CAMERA_STREAM_HANDOFF_VERIFY);
    }
    if (!frame_boundary_safe) {
        return fail_active(queue, MAIA_CAMERA_STREAM_HANDOFF_QUARANTINED);
    }
    if (!backup && !cache_synchronized) {
        return fail_active(queue, MAIA_CAMERA_STREAM_HANDOFF_IO_ERROR);
    }
    if (backup && queue->dropped_frames == UINT64_MAX) {
        return fail_active(queue, MAIA_CAMERA_STREAM_HANDOFF_EXHAUSTED);
    }

    queue->active_index = MAIA_CAMERA_STREAM_NO_INDEX;
    if (backup) {
        completed->state = MAIA_CAMERA_STREAM_BUFFER_BACKUP_FREE;
        ++queue->dropped_frames;
        handoff->frame_dropped = true;
    } else {
        completed->state = MAIA_CAMERA_STREAM_BUFFER_READY;
        if (!ready_push(queue, completed_index)) {
            return quarantine_buffer(queue, completed_index,
                                     MAIA_CAMERA_STREAM_HANDOFF_NO_BUFFER);
        }
        handoff->frame_published = true;
    }

    if (queue->stop_requested) {
        queue->phase = MAIA_CAMERA_STREAM_QUEUE_STOPPED;
        handoff->action = MAIA_CAMERA_STREAM_ACTION_STOP;
        return MAIA_CAMERA_STREAM_HANDOFF_OK;
    }

    size_t next = free_pop(queue);
    if (next != MAIA_CAMERA_STREAM_NO_INDEX) {
        queue->buffers[next].state = MAIA_CAMERA_STREAM_BUFFER_ARM_PENDING;
        handoff->action = MAIA_CAMERA_STREAM_ACTION_REARM_BUFFER;
    } else if (queue->buffers[queue->backup_index].state ==
               MAIA_CAMERA_STREAM_BUFFER_BACKUP_FREE) {
        next = queue->backup_index;
        queue->buffers[next].state = MAIA_CAMERA_STREAM_BUFFER_BACKUP_PENDING;
        handoff->action = MAIA_CAMERA_STREAM_ACTION_REARM_BACKUP;
    } else {
        queue->phase = MAIA_CAMERA_STREAM_QUEUE_FAULTED;
        return MAIA_CAMERA_STREAM_HANDOFF_NO_BUFFER;
    }
    queue->pending_index = next;
    queue->phase = MAIA_CAMERA_STREAM_QUEUE_REARM_PENDING;
    handoff->next_buffer_index = next;
    return MAIA_CAMERA_STREAM_HANDOFF_OK;
}

maia_camera_stream_handoff_result_t maia_camera_stream_dequeue(
    maia_camera_stream_queue_t *queue,
    maia_camera_stream_frame_token_t *token) {
    if (queue == 0 || token == 0 || queue->buffers == 0) {
        return MAIA_CAMERA_STREAM_HANDOFF_INVALID;
    }
    if (queue->phase == MAIA_CAMERA_STREAM_QUEUE_UNINITIALIZED ||
        queue->phase == MAIA_CAMERA_STREAM_QUEUE_INITIALIZED ||
        queue->phase == MAIA_CAMERA_STREAM_QUEUE_START_PENDING) {
        return MAIA_CAMERA_STREAM_HANDOFF_BUSY;
    }
    if (token->generation != 0U || token->buffer_index != 0U) {
        return MAIA_CAMERA_STREAM_HANDOFF_INVALID;
    }
    if (queue->ready_head == MAIA_CAMERA_STREAM_NO_INDEX) {
        return MAIA_CAMERA_STREAM_HANDOFF_EMPTY;
    }
    if (queue->ready_head >= queue->buffer_count) {
        queue->phase = MAIA_CAMERA_STREAM_QUEUE_FAULTED;
        return MAIA_CAMERA_STREAM_HANDOFF_INVALID;
    }
    if (queue->buffers[queue->ready_head].state !=
            MAIA_CAMERA_STREAM_BUFFER_READY ||
        queue->buffers[queue->ready_head].backup) {
        return quarantine_buffer(queue, queue->ready_head,
                                 MAIA_CAMERA_STREAM_HANDOFF_INVALID);
    }
    if (queue->next_generation == UINT64_MAX) {
        return MAIA_CAMERA_STREAM_HANDOFF_EXHAUSTED;
    }

    size_t index = ready_pop(queue);
    uint64_t generation = queue->next_generation + 1U;
    queue->next_generation = generation;
    queue->buffers[index].state = MAIA_CAMERA_STREAM_BUFFER_PROCESSING;
    queue->buffers[index].generation = generation;
    *token = (maia_camera_stream_frame_token_t){
        .buffer_index = index,
        .generation = generation,
    };
    return MAIA_CAMERA_STREAM_HANDOFF_OK;
}

maia_camera_stream_handoff_result_t maia_camera_stream_release(
    maia_camera_stream_queue_t *queue,
    maia_camera_stream_frame_token_t *token) {
    if (queue == 0 || token == 0 || queue->buffers == 0 ||
        token->generation == 0U) {
        return MAIA_CAMERA_STREAM_HANDOFF_INVALID;
    }
    if (token->buffer_index >= queue->buffer_count) {
        return MAIA_CAMERA_STREAM_HANDOFF_STALE;
    }

    maia_camera_stream_buffer_t *buffer =
        &queue->buffers[token->buffer_index];
    if (buffer->state != MAIA_CAMERA_STREAM_BUFFER_PROCESSING ||
        buffer->generation != token->generation || buffer->backup) {
        return MAIA_CAMERA_STREAM_HANDOFF_STALE;
    }

    buffer->state = MAIA_CAMERA_STREAM_BUFFER_FREE;
    if (queue->phase == MAIA_CAMERA_STREAM_QUEUE_RUNNING ||
        queue->phase == MAIA_CAMERA_STREAM_QUEUE_REARM_PENDING) {
        free_push(queue, token->buffer_index);
    }
    *token = (maia_camera_stream_frame_token_t){0};
    return MAIA_CAMERA_STREAM_HANDOFF_OK;
}

maia_camera_stream_handoff_result_t maia_camera_stream_release_ranges(
    maia_camera_stream_queue_t *queue, bool hardware_quiescent) {
    if (queue == 0 || queue->buffers == 0 || queue->range_table == 0) {
        return MAIA_CAMERA_STREAM_HANDOFF_INVALID;
    }
    if (queue->phase == MAIA_CAMERA_STREAM_QUEUE_FAULTED) {
        return MAIA_CAMERA_STREAM_HANDOFF_QUARANTINED;
    }
    if (queue->phase != MAIA_CAMERA_STREAM_QUEUE_STOPPED ||
        queue->active_index != MAIA_CAMERA_STREAM_NO_INDEX ||
        queue->pending_index != MAIA_CAMERA_STREAM_NO_INDEX ||
        queue->ready_count != 0U ||
        queue->ready_head != MAIA_CAMERA_STREAM_NO_INDEX ||
        queue->ready_tail != MAIA_CAMERA_STREAM_NO_INDEX) {
        return MAIA_CAMERA_STREAM_HANDOFF_BUSY;
    }
    uint64_t next_generation = queue->next_generation;
    for (size_t index = 0U; index < queue->buffer_count; ++index) {
        maia_camera_stream_buffer_t *buffer = &queue->buffers[index];
        maia_camera_stream_buffer_state_t expected =
            buffer->backup ? MAIA_CAMERA_STREAM_BUFFER_BACKUP_FREE
                           : MAIA_CAMERA_STREAM_BUFFER_FREE;
        if (buffer->state != expected) {
            return MAIA_CAMERA_STREAM_HANDOFF_BUSY;
        }
    }
    if (!hardware_quiescent) {
        return MAIA_CAMERA_STREAM_HANDOFF_TEARDOWN_REQUIRED;
    }

    for (size_t index = 0U; index < queue->buffer_count; ++index) {
        maia_camera_stream_buffer_t *buffer = &queue->buffers[index];
        if (range_lease_is_empty(&buffer->range_lease)) {
            continue;
        }
        maia_camera_buffer_range_lease_result_t result =
            maia_camera_buffer_range_lease_release(
                queue->range_table, &buffer->range_lease);
        if (result != MAIA_CAMERA_BUFFER_RANGE_LEASE_OK) {
            return map_range_result(result);
        }
    }

    for (size_t index = 0U; index < queue->buffer_count; ++index) {
        queue->buffers[index].state = MAIA_CAMERA_STREAM_BUFFER_FREE;
        queue->buffers[index].next_index = MAIA_CAMERA_STREAM_NO_INDEX;
        queue->buffers[index].generation = 0U;
    }
    *queue = (maia_camera_stream_queue_t){0};
    queue->next_generation = next_generation;
    return MAIA_CAMERA_STREAM_HANDOFF_OK;
}
