#include "capture_session.h"

static void set_phase(maia_camera_capture_session_t *session,
                      maia_camera_capture_phase_t phase) {
    session->phase = phase;
    session->last_phase = phase;
}

static maia_camera_capture_result_t state_error(
    const maia_camera_capture_session_t *session) {
    if (session->phase == MAIA_CAMERA_CAPTURE_QUARANTINED) {
        return MAIA_CAMERA_CAPTURE_QUARANTINED_RESULT;
    }
    return MAIA_CAMERA_CAPTURE_INVALID;
}

static bool can_quiesce(const maia_camera_capture_session_t *session) {
    return session->phase == MAIA_CAMERA_CAPTURE_RESERVED ||
           session->phase == MAIA_CAMERA_CAPTURE_PREPARING ||
           session->phase == MAIA_CAMERA_CAPTURE_ARMED ||
           session->phase == MAIA_CAMERA_CAPTURE_CAPTURING ||
           session->phase == MAIA_CAMERA_CAPTURE_FRAME_OBSERVED;
}

static void enter_quiescing(maia_camera_capture_session_t *session) {
    session->disable_requested = true;
    set_phase(session, MAIA_CAMERA_CAPTURE_QUIESCING);
}

static void reset_attempt(maia_camera_capture_session_t *session,
                          bool hardware_quiescent) {
    session->last_phase = MAIA_CAMERA_CAPTURE_IDLE;
    session->result = MAIA_CAMERA_CAPTURE_OK;
    session->buffer_state = MAIA_CAMERA_BUFFER_UNTOUCHED;
    session->expected_bytes = 0U;
    session->received_bytes = 0U;
    session->leases_held = false;
    session->dma_completion_observed = false;
    session->disable_requested = false;
    session->channel_disabled = false;
    session->hardware_quiescent = hardware_quiescent;
}

maia_camera_capture_result_t maia_camera_capture_reserve(
    maia_camera_capture_session_t *session,
    const maia_camera_capture_preflight_t *preflight) {
    if (session == NULL) {
        return MAIA_CAMERA_CAPTURE_INVALID;
    }
    if (session->phase == MAIA_CAMERA_CAPTURE_QUARANTINED) {
        return MAIA_CAMERA_CAPTURE_QUARANTINED_RESULT;
    }
    if (session->phase != MAIA_CAMERA_CAPTURE_IDLE) {
        return MAIA_CAMERA_CAPTURE_BUSY;
    }
    if (session->leases_held) {
        return MAIA_CAMERA_CAPTURE_INVALID;
    }

    reset_attempt(session,
                  preflight != NULL && preflight->hardware_quiescent);
    if (preflight == NULL) {
        session->result = MAIA_CAMERA_CAPTURE_INVALID;
        return session->result;
    }

    if (!preflight->request_valid || preflight->timeout_ticks == UINT32_MAX) {
        session->result = MAIA_CAMERA_CAPTURE_INVALID;
        return session->result;
    }
    if (preflight->timeout_ticks == 0U) {
        session->result = MAIA_CAMERA_CAPTURE_BUSY;
        return session->result;
    }
    if (preflight->buffer == NULL || preflight->expected_bytes == 0U ||
        preflight->capacity < preflight->expected_bytes ||
        !preflight->dma_qualified) {
        session->result = MAIA_CAMERA_CAPTURE_NO_BUFFER;
        return session->result;
    }
    if (!preflight->resources_available || !preflight->hardware_quiescent) {
        session->result = MAIA_CAMERA_CAPTURE_BUSY;
        return session->result;
    }

    session->result = MAIA_CAMERA_CAPTURE_OK;
    session->buffer_state = MAIA_CAMERA_BUFFER_UNTOUCHED;
    session->expected_bytes = preflight->expected_bytes;
    session->received_bytes = 0U;
    session->leases_held = true;
    session->hardware_quiescent = true;
    set_phase(session, MAIA_CAMERA_CAPTURE_RESERVED);
    return session->result;
}

maia_camera_capture_result_t maia_camera_capture_prepare(
    maia_camera_capture_session_t *session) {
    if (session == NULL) {
        return MAIA_CAMERA_CAPTURE_INVALID;
    }
    if (session->phase != MAIA_CAMERA_CAPTURE_RESERVED) {
        return state_error(session);
    }
    set_phase(session, MAIA_CAMERA_CAPTURE_PREPARING);
    return MAIA_CAMERA_CAPTURE_OK;
}

maia_camera_capture_result_t maia_camera_capture_arm(
    maia_camera_capture_session_t *session) {
    if (session == NULL) {
        return MAIA_CAMERA_CAPTURE_INVALID;
    }
    if (session->phase != MAIA_CAMERA_CAPTURE_PREPARING) {
        return state_error(session);
    }
    set_phase(session, MAIA_CAMERA_CAPTURE_ARMED);
    return MAIA_CAMERA_CAPTURE_OK;
}

maia_camera_capture_result_t maia_camera_capture_start(
    maia_camera_capture_session_t *session) {
    if (session == NULL) {
        return MAIA_CAMERA_CAPTURE_INVALID;
    }
    if (session->phase != MAIA_CAMERA_CAPTURE_ARMED) {
        return state_error(session);
    }
    session->buffer_state = MAIA_CAMERA_BUFFER_MAY_BE_MODIFIED;
    session->hardware_quiescent = false;
    set_phase(session, MAIA_CAMERA_CAPTURE_CAPTURING);
    return MAIA_CAMERA_CAPTURE_OK;
}

maia_camera_capture_result_t maia_camera_capture_frame_observed(
    maia_camera_capture_session_t *session, size_t received_bytes,
    bool completion_ok) {
    if (session == NULL) {
        return MAIA_CAMERA_CAPTURE_INVALID;
    }
    if (session->phase != MAIA_CAMERA_CAPTURE_CAPTURING) {
        return state_error(session);
    }

    session->received_bytes = received_bytes;
    session->dma_completion_observed = true;
    if (!completion_ok) {
        session->result = MAIA_CAMERA_CAPTURE_IO_ERROR;
        session->buffer_state = MAIA_CAMERA_BUFFER_INVALID;
        enter_quiescing(session);
        return session->result;
    }
    if (received_bytes != session->expected_bytes) {
        session->result = MAIA_CAMERA_CAPTURE_VERIFY;
        session->buffer_state = MAIA_CAMERA_BUFFER_INVALID;
        enter_quiescing(session);
        return session->result;
    }

    session->result = MAIA_CAMERA_CAPTURE_OK;
    set_phase(session, MAIA_CAMERA_CAPTURE_FRAME_OBSERVED);
    return session->result;
}

maia_camera_capture_result_t maia_camera_capture_begin_quiesce(
    maia_camera_capture_session_t *session) {
    if (session == NULL) {
        return MAIA_CAMERA_CAPTURE_INVALID;
    }
    if (session->phase != MAIA_CAMERA_CAPTURE_FRAME_OBSERVED ||
        session->result != MAIA_CAMERA_CAPTURE_OK) {
        return state_error(session);
    }
    enter_quiescing(session);
    return MAIA_CAMERA_CAPTURE_OK;
}

maia_camera_capture_result_t maia_camera_capture_fail(
    maia_camera_capture_session_t *session,
    maia_camera_capture_result_t failure) {
    if (session == NULL) {
        return MAIA_CAMERA_CAPTURE_INVALID;
    }
    if (failure != MAIA_CAMERA_CAPTURE_BUS_ERROR &&
        failure != MAIA_CAMERA_CAPTURE_IO_ERROR &&
        failure != MAIA_CAMERA_CAPTURE_VERIFY) {
        return MAIA_CAMERA_CAPTURE_INVALID;
    }
    if (!can_quiesce(session)) {
        return state_error(session);
    }

    session->result = failure;
    if (session->buffer_state == MAIA_CAMERA_BUFFER_MAY_BE_MODIFIED) {
        session->buffer_state = MAIA_CAMERA_BUFFER_INVALID;
    }
    enter_quiescing(session);
    return session->result;
}

maia_camera_capture_result_t maia_camera_capture_timeout(
    maia_camera_capture_session_t *session) {
    if (session == NULL) {
        return MAIA_CAMERA_CAPTURE_INVALID;
    }
    if (session->phase != MAIA_CAMERA_CAPTURE_RESERVED &&
        session->phase != MAIA_CAMERA_CAPTURE_PREPARING &&
        session->phase != MAIA_CAMERA_CAPTURE_ARMED &&
        session->phase != MAIA_CAMERA_CAPTURE_CAPTURING) {
        return state_error(session);
    }

    session->result = MAIA_CAMERA_CAPTURE_TIMEOUT;
    if (session->buffer_state == MAIA_CAMERA_BUFFER_MAY_BE_MODIFIED) {
        session->buffer_state = MAIA_CAMERA_BUFFER_INVALID;
    }
    enter_quiescing(session);
    return session->result;
}

maia_camera_capture_result_t maia_camera_capture_finish(
    maia_camera_capture_session_t *session, bool channel_disabled,
    bool cache_synchronized) {
    if (session == NULL) {
        return MAIA_CAMERA_CAPTURE_INVALID;
    }
    if (session->phase != MAIA_CAMERA_CAPTURE_QUIESCING) {
        return state_error(session);
    }
    if (!session->disable_requested) {
        return MAIA_CAMERA_CAPTURE_INVALID;
    }

    if (!channel_disabled) {
        session->channel_disabled = false;
        session->hardware_quiescent = false;
        session->result = MAIA_CAMERA_CAPTURE_QUARANTINED_RESULT;
        if (session->buffer_state != MAIA_CAMERA_BUFFER_UNTOUCHED) {
            session->buffer_state = MAIA_CAMERA_BUFFER_QUARANTINED;
        }
        set_phase(session, MAIA_CAMERA_CAPTURE_QUARANTINED);
        return session->result;
    }

    session->channel_disabled = true;
    session->hardware_quiescent = true;
    session->leases_held = false;
    if (session->result == MAIA_CAMERA_CAPTURE_OK) {
        if (session->received_bytes != session->expected_bytes) {
            session->result = MAIA_CAMERA_CAPTURE_VERIFY;
            session->buffer_state = MAIA_CAMERA_BUFFER_INVALID;
        } else if (!cache_synchronized) {
            session->result = MAIA_CAMERA_CAPTURE_IO_ERROR;
            session->buffer_state = MAIA_CAMERA_BUFFER_INVALID;
        } else {
            session->buffer_state = MAIA_CAMERA_BUFFER_VALID;
            set_phase(session, MAIA_CAMERA_CAPTURE_COMPLETE);
            return session->result;
        }
    } else if (session->buffer_state == MAIA_CAMERA_BUFFER_MAY_BE_MODIFIED) {
        session->buffer_state = MAIA_CAMERA_BUFFER_INVALID;
    }

    session->phase = MAIA_CAMERA_CAPTURE_IDLE;
    return session->result;
}

maia_camera_capture_result_t maia_camera_capture_release_complete(
    maia_camera_capture_session_t *session) {
    if (session == NULL) {
        return MAIA_CAMERA_CAPTURE_INVALID;
    }
    if (session->phase != MAIA_CAMERA_CAPTURE_COMPLETE) {
        return state_error(session);
    }
    session->phase = MAIA_CAMERA_CAPTURE_IDLE;
    return MAIA_CAMERA_CAPTURE_OK;
}
