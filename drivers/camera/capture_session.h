#ifndef MAIA_CAMERA_CAPTURE_SESSION_INTERNAL_H
#define MAIA_CAMERA_CAPTURE_SESSION_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    MAIA_CAMERA_CAPTURE_IDLE = 0,
    MAIA_CAMERA_CAPTURE_RESERVED,
    MAIA_CAMERA_CAPTURE_PREPARING,
    MAIA_CAMERA_CAPTURE_ARMED,
    MAIA_CAMERA_CAPTURE_CAPTURING,
    MAIA_CAMERA_CAPTURE_FRAME_OBSERVED,
    MAIA_CAMERA_CAPTURE_QUIESCING,
    MAIA_CAMERA_CAPTURE_COMPLETE,
    MAIA_CAMERA_CAPTURE_QUARANTINED
} maia_camera_capture_phase_t;

typedef enum {
    MAIA_CAMERA_CAPTURE_OK = 0,
    MAIA_CAMERA_CAPTURE_INVALID = -1,
    MAIA_CAMERA_CAPTURE_BUSY = -2,
    MAIA_CAMERA_CAPTURE_NO_BUFFER = -3,
    MAIA_CAMERA_CAPTURE_BUS_ERROR = -4,
    MAIA_CAMERA_CAPTURE_IO_ERROR = -5,
    MAIA_CAMERA_CAPTURE_VERIFY = -6,
    MAIA_CAMERA_CAPTURE_TIMEOUT = -7,
    MAIA_CAMERA_CAPTURE_QUARANTINED_RESULT = -8
} maia_camera_capture_result_t;

typedef enum {
    MAIA_CAMERA_BUFFER_UNTOUCHED = 0,
    MAIA_CAMERA_BUFFER_MAY_BE_MODIFIED,
    MAIA_CAMERA_BUFFER_INVALID,
    MAIA_CAMERA_BUFFER_VALID,
    MAIA_CAMERA_BUFFER_QUARANTINED
} maia_camera_buffer_state_t;

typedef struct {
    maia_camera_capture_phase_t phase;
    maia_camera_capture_phase_t last_phase;
    maia_camera_capture_result_t result;
    maia_camera_buffer_state_t buffer_state;
    size_t expected_bytes;
    size_t received_bytes;
    bool leases_held;
    bool dma_completion_observed;
    bool disable_requested;
    bool channel_disabled;
    bool hardware_quiescent;
} maia_camera_capture_session_t;

typedef struct {
    bool request_valid;
    const void *buffer;
    size_t capacity;
    size_t expected_bytes;
    bool dma_qualified;
    bool resources_available;
    bool hardware_quiescent;
    uint32_t timeout_ticks;
} maia_camera_capture_preflight_t;

/*
 * Internal host-testable lifecycle logic only. The caller zero-initializes a
 * session once and serializes every operation in task context; never
 * reinitialize a quarantined session. This module performs no MMIO, waiting,
 * allocation, synchronization, or real lease work. The preflight
 * availability/quiescence flags report checks already performed by the
 * eventual hardware/resource owner. UINT32_MAX is the kernel forever timeout.
 */
maia_camera_capture_result_t maia_camera_capture_reserve(
    maia_camera_capture_session_t *session,
    const maia_camera_capture_preflight_t *preflight);
maia_camera_capture_result_t maia_camera_capture_prepare(
    maia_camera_capture_session_t *session);
maia_camera_capture_result_t maia_camera_capture_arm(
    maia_camera_capture_session_t *session);
maia_camera_capture_result_t maia_camera_capture_start(
    maia_camera_capture_session_t *session);
maia_camera_capture_result_t maia_camera_capture_frame_observed(
    maia_camera_capture_session_t *session, size_t received_bytes,
    bool completion_ok);
maia_camera_capture_result_t maia_camera_capture_begin_quiesce(
    maia_camera_capture_session_t *session);
maia_camera_capture_result_t maia_camera_capture_fail(
    maia_camera_capture_session_t *session,
    maia_camera_capture_result_t failure);
maia_camera_capture_result_t maia_camera_capture_timeout(
    maia_camera_capture_session_t *session);
maia_camera_capture_result_t maia_camera_capture_finish(
    maia_camera_capture_session_t *session, bool channel_disabled,
    bool cache_synchronized);
maia_camera_capture_result_t maia_camera_capture_release_complete(
    maia_camera_capture_session_t *session);

#endif
