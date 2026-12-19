#ifndef MAIA_CAMERA_STREAM_HANDOFF_MODEL_INTERNAL_H
#define MAIA_CAMERA_STREAM_HANDOFF_MODEL_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "buffer_range_lease.h"

#define MAIA_CAMERA_STREAM_NO_INDEX SIZE_MAX

typedef enum {
    MAIA_CAMERA_STREAM_HANDOFF_OK = 0,
    MAIA_CAMERA_STREAM_HANDOFF_INVALID = -1,
    MAIA_CAMERA_STREAM_HANDOFF_BUSY = -2,
    MAIA_CAMERA_STREAM_HANDOFF_EMPTY = -3,
    MAIA_CAMERA_STREAM_HANDOFF_STALE = -4,
    MAIA_CAMERA_STREAM_HANDOFF_IO_ERROR = -5,
    MAIA_CAMERA_STREAM_HANDOFF_VERIFY = -6,
    MAIA_CAMERA_STREAM_HANDOFF_QUARANTINED = -7,
    MAIA_CAMERA_STREAM_HANDOFF_EXHAUSTED = -8,
    MAIA_CAMERA_STREAM_HANDOFF_NO_BUFFER = -9,
    MAIA_CAMERA_STREAM_HANDOFF_RANGE_CAPACITY = -10,
    MAIA_CAMERA_STREAM_HANDOFF_TEARDOWN_REQUIRED = -11
} maia_camera_stream_handoff_result_t;

typedef enum {
    MAIA_CAMERA_STREAM_QUEUE_UNINITIALIZED = 0,
    MAIA_CAMERA_STREAM_QUEUE_INITIALIZED,
    MAIA_CAMERA_STREAM_QUEUE_START_PENDING,
    MAIA_CAMERA_STREAM_QUEUE_RUNNING,
    MAIA_CAMERA_STREAM_QUEUE_REARM_PENDING,
    MAIA_CAMERA_STREAM_QUEUE_STOPPED,
    MAIA_CAMERA_STREAM_QUEUE_FAULTED
} maia_camera_stream_queue_phase_t;

typedef enum {
    MAIA_CAMERA_STREAM_BUFFER_FREE = 0,
    MAIA_CAMERA_STREAM_BUFFER_ARM_PENDING,
    MAIA_CAMERA_STREAM_BUFFER_DMA,
    MAIA_CAMERA_STREAM_BUFFER_READY,
    MAIA_CAMERA_STREAM_BUFFER_PROCESSING,
    MAIA_CAMERA_STREAM_BUFFER_BACKUP_FREE,
    MAIA_CAMERA_STREAM_BUFFER_BACKUP_PENDING,
    MAIA_CAMERA_STREAM_BUFFER_BACKUP_DMA,
    MAIA_CAMERA_STREAM_BUFFER_QUARANTINED
} maia_camera_stream_buffer_state_t;

typedef enum {
    MAIA_CAMERA_STREAM_ACTION_NONE = 0,
    MAIA_CAMERA_STREAM_ACTION_REARM_BUFFER,
    MAIA_CAMERA_STREAM_ACTION_REARM_BACKUP,
    MAIA_CAMERA_STREAM_ACTION_STOP
} maia_camera_stream_action_t;

typedef struct {
    uintptr_t begin;
    size_t capacity;
    bool backup;
    maia_camera_stream_buffer_state_t state;
    size_t next_index;
    uint64_t generation;
    maia_camera_buffer_range_lease_t range_lease;
} maia_camera_stream_buffer_t;

typedef struct {
    maia_camera_stream_buffer_t *buffers;
    maia_camera_buffer_range_table_t *range_table;
    uint32_t owner_id;
    size_t buffer_count;
    size_t frame_bytes;
    maia_camera_stream_queue_phase_t phase;
    size_t free_head;
    size_t free_tail;
    size_t ready_head;
    size_t ready_tail;
    size_t ready_count;
    size_t active_index;
    size_t pending_index;
    size_t backup_index;
    uint64_t next_generation;
    uint64_t dropped_frames;
    bool stop_requested;
} maia_camera_stream_queue_t;

typedef struct {
    size_t buffer_index;
    uint64_t generation;
} maia_camera_stream_frame_token_t;

typedef struct {
    maia_camera_stream_action_t action;
    size_t next_buffer_index;
    bool frame_published;
    bool frame_dropped;
} maia_camera_stream_handoff_t;

/*
 * Private host-test policy model. Zero-initialize the queue, buffer lease
 * tokens and frame tokens; buffer begin/capacity/backup fields are input
 * configuration. Init leases each full capacity range; serialize calls and
 * do not modify runtime fields after init. STOP does not release ranges:
 * release requires STOPPED, drained consumers and caller-reported hardware
 * quiescence. No allocation, DMA/cache operation, IRQ handling, sensor
 * control, or hardware-state verification is performed.
 */
maia_camera_stream_handoff_result_t maia_camera_stream_queue_init(
    maia_camera_stream_queue_t *queue,
    maia_camera_buffer_range_table_t *range_table, uint32_t owner_id,
    maia_camera_stream_buffer_t *buffers, size_t buffer_count,
    size_t frame_bytes);
maia_camera_stream_handoff_result_t maia_camera_stream_start(
    maia_camera_stream_queue_t *queue, size_t *buffer_index);
maia_camera_stream_handoff_result_t maia_camera_stream_arm_result(
    maia_camera_stream_queue_t *queue, size_t buffer_index,
    bool buffer_prepared_for_dma);
maia_camera_stream_handoff_result_t maia_camera_stream_request_stop(
    maia_camera_stream_queue_t *queue);
maia_camera_stream_handoff_result_t maia_camera_stream_complete(
    maia_camera_stream_queue_t *queue, size_t completed_index,
    size_t received_bytes, bool transfer_ok, bool cache_synchronized,
    bool frame_boundary_safe, maia_camera_stream_handoff_t *handoff);
maia_camera_stream_handoff_result_t maia_camera_stream_dequeue(
    maia_camera_stream_queue_t *queue,
    maia_camera_stream_frame_token_t *token);
maia_camera_stream_handoff_result_t maia_camera_stream_release(
    maia_camera_stream_queue_t *queue,
    maia_camera_stream_frame_token_t *token);
maia_camera_stream_handoff_result_t maia_camera_stream_release_ranges(
    maia_camera_stream_queue_t *queue, bool hardware_quiescent);

#endif
