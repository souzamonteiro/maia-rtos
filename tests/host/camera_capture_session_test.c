#include <assert.h>
#include <stdint.h>

#include "capture_session.h"
#include "../../drivers/camera/native_camera_dma_stop_gate.h"

#define TEST_FRAME_BYTES 64U

static uint8_t test_buffer[TEST_FRAME_BYTES];

static void test_dma_destination_stability_gate(void) {
    assert(camera_dma_natural_completion(CAMERA_DMA_DONE, 0));
    assert(!camera_dma_natural_completion(CAMERA_DMA_DONE, 1));
    assert(!camera_dma_natural_completion(CAMERA_DMA_DONE |
                                              CAMERA_DMA_ERRORS,
                                          0));
    assert(!camera_dma_natural_completion(CAMERA_DMA_DISABLED, 0));
    assert(camera_dma_stop_acknowledged(CAMERA_DMA_DISABLED, 0));
    assert(camera_dma_stop_acknowledged(CAMERA_DMA_DISABLED |
                                            CAMERA_DMA_ERRORS,
                                        0));
    assert(!camera_dma_stop_acknowledged(CAMERA_DMA_DISABLED, 1));
    assert(!camera_dma_stop_acknowledged(CAMERA_DMA_DONE, 0));
    assert(!camera_dma_stop_acknowledged(CAMERA_DMA_ERRORS, 0));

    assert(camera_dma_destination_stable(CAMERA_DMA_DONE, 0));
    assert(camera_dma_destination_stable(CAMERA_DMA_DISABLED, 0));
    assert(camera_dma_destination_stable(CAMERA_DMA_DISABLED |
                                              CAMERA_DMA_ERRORS,
                                          0));
    assert(!camera_dma_destination_stable(CAMERA_DMA_DISABLED, 1));
    assert(!camera_dma_destination_stable(CAMERA_DMA_DONE |
                                              CAMERA_DMA_ERRORS,
                                          0));
    assert(!camera_dma_destination_stable(CAMERA_DMA_DONE, 1));
    assert(!camera_dma_destination_stable(CAMERA_DMA_ERRORS, 0));

    assert(camera_dma_active_partial_transfer(0U, 1, 1U, 8U));
    assert(!camera_dma_active_partial_transfer(0U, 0, 1U, 8U));
    assert(!camera_dma_active_partial_transfer(0U, 1, 0U, 8U));
    assert(!camera_dma_active_partial_transfer(0U, 1, 8U, 8U));
    assert(!camera_dma_active_partial_transfer(0U, 1, 1U, 0U));
    assert(!camera_dma_active_partial_transfer(CAMERA_DMA_DONE, 1, 1U, 8U));
    assert(!camera_dma_active_partial_transfer(CAMERA_DMA_ERRORS, 1, 1U, 8U));
}

static maia_camera_capture_preflight_t valid_preflight(void) {
    return (maia_camera_capture_preflight_t){
        .request_valid = true,
        .buffer = test_buffer,
        .capacity = TEST_FRAME_BYTES,
        .expected_bytes = TEST_FRAME_BYTES,
        .dma_qualified = true,
        .resources_available = true,
        .hardware_quiescent = true,
        .timeout_ticks = 100U,
    };
}

static void assert_idle_without_lease(
    const maia_camera_capture_session_t *session) {
    assert(session->phase == MAIA_CAMERA_CAPTURE_IDLE);
    assert(!session->leases_held);
    assert(session->buffer_state == MAIA_CAMERA_BUFFER_UNTOUCHED);
}

static void test_preflight_rejections(void) {
    maia_camera_capture_session_t session = {0};
    maia_camera_capture_preflight_t preflight = valid_preflight();

    preflight.request_valid = false;
    assert(maia_camera_capture_reserve(&session, &preflight) ==
           MAIA_CAMERA_CAPTURE_INVALID);
    assert_idle_without_lease(&session);

    preflight = valid_preflight();
    preflight.timeout_ticks = 0U;
    assert(maia_camera_capture_reserve(&session, &preflight) ==
           MAIA_CAMERA_CAPTURE_BUSY);
    assert_idle_without_lease(&session);

    preflight = valid_preflight();
    preflight.timeout_ticks = UINT32_MAX;
    assert(maia_camera_capture_reserve(&session, &preflight) ==
           MAIA_CAMERA_CAPTURE_INVALID);
    assert_idle_without_lease(&session);

    preflight = valid_preflight();
    preflight.buffer = NULL;
    assert(maia_camera_capture_reserve(&session, &preflight) ==
           MAIA_CAMERA_CAPTURE_NO_BUFFER);
    assert_idle_without_lease(&session);

    preflight = valid_preflight();
    preflight.capacity = TEST_FRAME_BYTES - 1U;
    assert(maia_camera_capture_reserve(&session, &preflight) ==
           MAIA_CAMERA_CAPTURE_NO_BUFFER);
    assert_idle_without_lease(&session);

    preflight = valid_preflight();
    preflight.dma_qualified = false;
    assert(maia_camera_capture_reserve(&session, &preflight) ==
           MAIA_CAMERA_CAPTURE_NO_BUFFER);
    assert_idle_without_lease(&session);

    preflight = valid_preflight();
    preflight.resources_available = false;
    assert(maia_camera_capture_reserve(&session, &preflight) ==
           MAIA_CAMERA_CAPTURE_BUSY);
    assert_idle_without_lease(&session);

    preflight = valid_preflight();
    preflight.hardware_quiescent = false;
    assert(maia_camera_capture_reserve(&session, &preflight) ==
           MAIA_CAMERA_CAPTURE_BUSY);
    assert_idle_without_lease(&session);

    assert(maia_camera_capture_reserve(NULL, &preflight) ==
           MAIA_CAMERA_CAPTURE_INVALID);
    assert(maia_camera_capture_reserve(&session, NULL) ==
           MAIA_CAMERA_CAPTURE_INVALID);
}

static void reserve_and_start(maia_camera_capture_session_t *session) {
    maia_camera_capture_preflight_t preflight = valid_preflight();
    assert(maia_camera_capture_reserve(session, &preflight) ==
           MAIA_CAMERA_CAPTURE_OK);
    assert(session->phase == MAIA_CAMERA_CAPTURE_RESERVED);
    assert(session->leases_held && session->hardware_quiescent);
    assert(session->buffer_state == MAIA_CAMERA_BUFFER_UNTOUCHED);
    assert(maia_camera_capture_prepare(session) == MAIA_CAMERA_CAPTURE_OK);
    assert(maia_camera_capture_arm(session) == MAIA_CAMERA_CAPTURE_OK);
    assert(maia_camera_capture_start(session) == MAIA_CAMERA_CAPTURE_OK);
    assert(session->phase == MAIA_CAMERA_CAPTURE_CAPTURING);
    assert(!session->hardware_quiescent);
    assert(session->buffer_state == MAIA_CAMERA_BUFFER_MAY_BE_MODIFIED);
}

static void test_successful_frame(void) {
    maia_camera_capture_session_t session = {0};
    reserve_and_start(&session);
    maia_camera_capture_preflight_t preflight = valid_preflight();

    assert(maia_camera_capture_reserve(&session, &preflight) ==
           MAIA_CAMERA_CAPTURE_BUSY);
    assert(session.phase == MAIA_CAMERA_CAPTURE_CAPTURING);
    assert(session.leases_held);

    assert(maia_camera_capture_frame_observed(&session, TEST_FRAME_BYTES, true) ==
           MAIA_CAMERA_CAPTURE_OK);
    assert(session.phase == MAIA_CAMERA_CAPTURE_FRAME_OBSERVED);
    assert(session.dma_completion_observed);
    assert(!session.disable_requested && !session.channel_disabled);
    assert(maia_camera_capture_begin_quiesce(&session) ==
           MAIA_CAMERA_CAPTURE_OK);
    assert(session.disable_requested && !session.channel_disabled);
    assert(maia_camera_capture_finish(&session, true, true) ==
           MAIA_CAMERA_CAPTURE_OK);
    assert(session.phase == MAIA_CAMERA_CAPTURE_COMPLETE);
    assert(session.last_phase == MAIA_CAMERA_CAPTURE_COMPLETE);
    assert(session.buffer_state == MAIA_CAMERA_BUFFER_VALID);
    assert(session.hardware_quiescent && session.channel_disabled);
    assert(!session.leases_held);
    assert(maia_camera_capture_reserve(&session, &preflight) ==
           MAIA_CAMERA_CAPTURE_BUSY);
    assert(session.phase == MAIA_CAMERA_CAPTURE_COMPLETE);
    assert(maia_camera_capture_release_complete(&session) ==
           MAIA_CAMERA_CAPTURE_OK);
    assert(session.phase == MAIA_CAMERA_CAPTURE_IDLE);
    assert(session.buffer_state == MAIA_CAMERA_BUFFER_VALID);
}

static void test_short_frame_and_io_failure(void) {
    maia_camera_capture_session_t session = {0};
    reserve_and_start(&session);

    assert(maia_camera_capture_frame_observed(&session, TEST_FRAME_BYTES - 1U, true) ==
           MAIA_CAMERA_CAPTURE_VERIFY);
    assert(session.dma_completion_observed && session.disable_requested);
    assert(session.phase == MAIA_CAMERA_CAPTURE_QUIESCING);
    assert(session.buffer_state == MAIA_CAMERA_BUFFER_INVALID);
    assert(maia_camera_capture_finish(&session, true, false) ==
           MAIA_CAMERA_CAPTURE_VERIFY);
    assert(session.phase == MAIA_CAMERA_CAPTURE_IDLE);
    assert(session.hardware_quiescent && !session.leases_held);
    assert(session.buffer_state == MAIA_CAMERA_BUFFER_INVALID);

    session = (maia_camera_capture_session_t){0};
    reserve_and_start(&session);
    assert(maia_camera_capture_frame_observed(&session, 0U, false) ==
           MAIA_CAMERA_CAPTURE_IO_ERROR);
    assert(session.dma_completion_observed && session.disable_requested);
    assert(maia_camera_capture_finish(&session, true, false) ==
           MAIA_CAMERA_CAPTURE_IO_ERROR);
    assert(session.phase == MAIA_CAMERA_CAPTURE_IDLE);
    assert(session.buffer_state == MAIA_CAMERA_BUFFER_INVALID);
    assert(!session.leases_held);
}

static void test_cache_sync_failure(void) {
    maia_camera_capture_session_t session = {0};
    reserve_and_start(&session);

    assert(maia_camera_capture_frame_observed(&session, TEST_FRAME_BYTES, true) ==
           MAIA_CAMERA_CAPTURE_OK);
    assert(maia_camera_capture_begin_quiesce(&session) ==
           MAIA_CAMERA_CAPTURE_OK);
    assert(maia_camera_capture_finish(&session, true, false) ==
           MAIA_CAMERA_CAPTURE_IO_ERROR);
    assert(session.phase == MAIA_CAMERA_CAPTURE_IDLE);
    assert(session.hardware_quiescent && !session.leases_held);
    assert(session.buffer_state == MAIA_CAMERA_BUFFER_INVALID);
}

static void test_timeout_late_completion_and_clean_drain(void) {
    maia_camera_capture_session_t session = {0};
    reserve_and_start(&session);

    assert(maia_camera_capture_timeout(&session) ==
           MAIA_CAMERA_CAPTURE_TIMEOUT);
    assert(session.phase == MAIA_CAMERA_CAPTURE_QUIESCING);
    assert(!session.dma_completion_observed && session.disable_requested);
    assert(session.buffer_state == MAIA_CAMERA_BUFFER_INVALID);
    assert(session.leases_held && !session.hardware_quiescent);

    assert(maia_camera_capture_frame_observed(&session, TEST_FRAME_BYTES, true) ==
           MAIA_CAMERA_CAPTURE_INVALID);
    assert(session.phase == MAIA_CAMERA_CAPTURE_QUIESCING);
    assert(session.result == MAIA_CAMERA_CAPTURE_TIMEOUT);

    assert(maia_camera_capture_finish(&session, true, false) ==
           MAIA_CAMERA_CAPTURE_TIMEOUT);
    assert(session.phase == MAIA_CAMERA_CAPTURE_IDLE);
    assert(session.last_phase == MAIA_CAMERA_CAPTURE_QUIESCING);
    assert(session.hardware_quiescent && !session.leases_held);
    assert(session.buffer_state == MAIA_CAMERA_BUFFER_INVALID);

    session = (maia_camera_capture_session_t){0};
    maia_camera_capture_preflight_t preflight = valid_preflight();
    assert(maia_camera_capture_reserve(&session, &preflight) ==
           MAIA_CAMERA_CAPTURE_OK);
    assert(maia_camera_capture_timeout(&session) ==
           MAIA_CAMERA_CAPTURE_TIMEOUT);
    assert(maia_camera_capture_finish(&session, true, false) ==
           MAIA_CAMERA_CAPTURE_TIMEOUT);
    assert(session.buffer_state == MAIA_CAMERA_BUFFER_UNTOUCHED);
    assert(!session.leases_held && session.hardware_quiescent);
}

static void test_quarantine_is_sticky(void) {
    maia_camera_capture_session_t session = {0};
    reserve_and_start(&session);

    assert(maia_camera_capture_timeout(&session) ==
           MAIA_CAMERA_CAPTURE_TIMEOUT);
    assert(maia_camera_capture_finish(&session, false, false) ==
           MAIA_CAMERA_CAPTURE_QUARANTINED_RESULT);
    assert(session.phase == MAIA_CAMERA_CAPTURE_QUARANTINED);
    assert(session.last_phase == MAIA_CAMERA_CAPTURE_QUARANTINED);
    assert(session.buffer_state == MAIA_CAMERA_BUFFER_QUARANTINED);
    assert(session.disable_requested && !session.channel_disabled);
    assert(session.leases_held && !session.hardware_quiescent);

    maia_camera_capture_preflight_t preflight = valid_preflight();
    assert(maia_camera_capture_reserve(&session, &preflight) ==
           MAIA_CAMERA_CAPTURE_QUARANTINED_RESULT);
    assert(maia_camera_capture_prepare(&session) ==
           MAIA_CAMERA_CAPTURE_QUARANTINED_RESULT);
    assert(maia_camera_capture_release_complete(&session) ==
           MAIA_CAMERA_CAPTURE_QUARANTINED_RESULT);
    assert(session.phase == MAIA_CAMERA_CAPTURE_QUARANTINED);
    assert(session.leases_held);
}

static void test_dma_completion_does_not_confirm_channel_disabled(void) {
    maia_camera_capture_session_t session = {0};
    reserve_and_start(&session);

    assert(maia_camera_capture_frame_observed(&session, TEST_FRAME_BYTES, true) ==
           MAIA_CAMERA_CAPTURE_OK);
    assert(session.dma_completion_observed && !session.channel_disabled);
    assert(maia_camera_capture_begin_quiesce(&session) ==
           MAIA_CAMERA_CAPTURE_OK);
    assert(session.disable_requested && !session.channel_disabled);

    assert(maia_camera_capture_finish(&session, false, true) ==
           MAIA_CAMERA_CAPTURE_QUARANTINED_RESULT);
    assert(session.phase == MAIA_CAMERA_CAPTURE_QUARANTINED);
    assert(session.dma_completion_observed && session.disable_requested);
    assert(!session.channel_disabled && !session.hardware_quiescent);
    assert(session.leases_held);
}

static void test_failure_before_dma_and_illegal_order(void) {
    maia_camera_capture_session_t session = {0};
    maia_camera_capture_preflight_t preflight = valid_preflight();

    assert(maia_camera_capture_arm(&session) == MAIA_CAMERA_CAPTURE_INVALID);
    assert_idle_without_lease(&session);
    assert(maia_camera_capture_reserve(&session, &preflight) ==
           MAIA_CAMERA_CAPTURE_OK);
    assert(maia_camera_capture_start(&session) == MAIA_CAMERA_CAPTURE_INVALID);
    assert(session.phase == MAIA_CAMERA_CAPTURE_RESERVED);
    assert(session.leases_held && session.buffer_state ==
           MAIA_CAMERA_BUFFER_UNTOUCHED);

    assert(maia_camera_capture_fail(&session, MAIA_CAMERA_CAPTURE_BUS_ERROR) ==
           MAIA_CAMERA_CAPTURE_BUS_ERROR);
    assert(session.phase == MAIA_CAMERA_CAPTURE_QUIESCING);
    assert(session.buffer_state == MAIA_CAMERA_BUFFER_UNTOUCHED);
    assert(maia_camera_capture_finish(&session, true, false) ==
           MAIA_CAMERA_CAPTURE_BUS_ERROR);
    assert(session.phase == MAIA_CAMERA_CAPTURE_IDLE);
    assert(session.buffer_state == MAIA_CAMERA_BUFFER_UNTOUCHED);
    assert(!session.leases_held && session.hardware_quiescent);
}

int main(void) {
    test_dma_destination_stability_gate();
    test_preflight_rejections();
    test_successful_frame();
    test_short_frame_and_io_failure();
    test_cache_sync_failure();
    test_timeout_late_completion_and_clean_drain();
    test_quarantine_is_sticky();
    test_dma_completion_does_not_confirm_channel_disabled();
    test_failure_before_dma_and_illegal_order();
    return 0;
}
