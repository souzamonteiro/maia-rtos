#include <assert.h>
#include <stdint.h>

#include "mipi_owner_state_internal.h"
#include "resource_lease.h"

#define TEST_DISPLAY_OWNER 1U
#define TEST_CAMERA_OWNER 2U

static void test_claim_precedes_first_effect(void) {
    maia_esp32p4_mipi_owner_state_t state = {0};
    uint32_t simulated_mipi_writes = 0U;

    assert(maia_esp32p4_mipi_owner_state_begin_first_effect(
               &state, MAIA_ESP32P4_MIPI_OWNER_DISPLAY) ==
           MAIA_ESP32P4_MIPI_OWNER_BUSY);
    assert(simulated_mipi_writes == 0U);
    assert(state.owner == MAIA_ESP32P4_MIPI_OWNER_NONE);
    assert(state.phase == MAIA_ESP32P4_MIPI_OWNER_PHASE_UNCLAIMED);

    assert(maia_esp32p4_mipi_owner_state_claim(
               &state, MAIA_ESP32P4_MIPI_OWNER_DISPLAY) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(maia_esp32p4_mipi_owner_state_claim(
               &state, MAIA_ESP32P4_MIPI_OWNER_DISPLAY) ==
           MAIA_ESP32P4_MIPI_OWNER_BUSY);
    assert(maia_esp32p4_mipi_owner_state_claim(
               &state, MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_BUSY);
    assert(maia_esp32p4_mipi_owner_state_begin_first_effect(
               &state, MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_BUSY);
    assert(simulated_mipi_writes == 0U);
    assert(maia_esp32p4_mipi_owner_state_begin_first_effect(
               &state, MAIA_ESP32P4_MIPI_OWNER_DISPLAY) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    ++simulated_mipi_writes;
    assert(simulated_mipi_writes == 1U);
    assert(state.phase == MAIA_ESP32P4_MIPI_OWNER_PHASE_EFFECT_STARTED);

    assert(maia_esp32p4_mipi_owner_state_begin_first_effect(
               &state, MAIA_ESP32P4_MIPI_OWNER_DISPLAY) ==
           MAIA_ESP32P4_MIPI_OWNER_STATE);
    assert(simulated_mipi_writes == 1U);
}

static void test_display_conflict_survives_operation_release(void) {
    maia_esp32p4_mipi_owner_state_t soc_state = {0};
    maia_camera_resource_lease_table_t lease_table = {0};
    maia_camera_resource_lease_t persistent_display_lease = {0};
    maia_camera_resource_lease_t framebuffer_lease = {0};
    maia_camera_resource_lease_t irq_lease = {0};

    const uint32_t display_resources =
        MAIA_CAMERA_RESOURCE_VO3 | MAIA_CAMERA_RESOURCE_MIPI_FABRIC |
        MAIA_CAMERA_RESOURCE_GDMA_POOL;
    assert(maia_esp32p4_mipi_owner_state_claim(
               &soc_state, MAIA_ESP32P4_MIPI_OWNER_DISPLAY) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(maia_esp32p4_mipi_owner_state_begin_first_effect(
               &soc_state, MAIA_ESP32P4_MIPI_OWNER_DISPLAY) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(maia_camera_resource_lease_acquire_persistent(
               &lease_table, TEST_DISPLAY_OWNER, display_resources,
               &persistent_display_lease) ==
           MAIA_CAMERA_RESOURCE_LEASE_OK);
    assert(maia_camera_resource_lease_acquire(
               &lease_table, TEST_DISPLAY_OWNER,
               MAIA_CAMERA_RESOURCE_FRAMEBUFFER, &framebuffer_lease) ==
           MAIA_CAMERA_RESOURCE_LEASE_OK);
    assert(maia_camera_resource_lease_acquire(
               &lease_table, TEST_DISPLAY_OWNER, MAIA_CAMERA_RESOURCE_IRQ_ROUTE,
               &irq_lease) == MAIA_CAMERA_RESOURCE_LEASE_OK);

    assert(maia_camera_resource_lease_release(&lease_table, &framebuffer_lease) ==
           MAIA_CAMERA_RESOURCE_LEASE_OK);
    assert(maia_camera_resource_lease_release(&lease_table, &irq_lease) ==
           MAIA_CAMERA_RESOURCE_LEASE_OK);
    assert(soc_state.owner == MAIA_ESP32P4_MIPI_OWNER_DISPLAY);
    assert(soc_state.phase ==
           MAIA_ESP32P4_MIPI_OWNER_PHASE_EFFECT_STARTED);

    maia_camera_resource_lease_t camera_lease = {0};
    assert(maia_camera_resource_lease_acquire(
               &lease_table, TEST_CAMERA_OWNER,
               MAIA_CAMERA_CAPTURE_RESOURCE_MASK, &camera_lease) ==
           MAIA_CAMERA_RESOURCE_LEASE_BUSY);
    assert(maia_esp32p4_mipi_owner_state_claim(
               &soc_state, MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_BUSY);
    assert(soc_state.owner == MAIA_ESP32P4_MIPI_OWNER_DISPLAY);
    assert(soc_state.phase ==
           MAIA_ESP32P4_MIPI_OWNER_PHASE_EFFECT_STARTED);
}

static void test_post_effect_failure_is_quarantined(void) {
    maia_esp32p4_mipi_owner_state_t state = {0};
    assert(maia_esp32p4_mipi_owner_state_claim(
               &state, MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(maia_esp32p4_mipi_owner_state_quarantine(
               &state, MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_STATE);
    assert(maia_esp32p4_mipi_owner_state_begin_first_effect(
               &state, MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(maia_esp32p4_mipi_owner_state_quarantine(
               &state, MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(state.owner == MAIA_ESP32P4_MIPI_OWNER_CAMERA);
    assert(state.phase == MAIA_ESP32P4_MIPI_OWNER_PHASE_QUARANTINED);
    assert(maia_esp32p4_mipi_owner_state_begin_first_effect(
               &state, MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_STATE);

    assert(maia_esp32p4_mipi_owner_state_claim(
               &state, MAIA_ESP32P4_MIPI_OWNER_DISPLAY) ==
           MAIA_ESP32P4_MIPI_OWNER_BUSY);
    assert(state.owner == MAIA_ESP32P4_MIPI_OWNER_CAMERA);
    assert(state.phase == MAIA_ESP32P4_MIPI_OWNER_PHASE_QUARANTINED);
}

static void test_invalid_state_and_owner(void) {
    maia_esp32p4_mipi_owner_state_t state = {0};
    maia_esp32p4_mipi_owner_state_t corrupt = {
        .owner = MAIA_ESP32P4_MIPI_OWNER_NONE,
        .phase = MAIA_ESP32P4_MIPI_OWNER_PHASE_QUARANTINED
    };

    assert(maia_esp32p4_mipi_owner_state_claim(
               0, MAIA_ESP32P4_MIPI_OWNER_DISPLAY) ==
           MAIA_ESP32P4_MIPI_OWNER_INVALID);
    assert(maia_esp32p4_mipi_owner_state_claim(
               &state, MAIA_ESP32P4_MIPI_OWNER_NONE) ==
           MAIA_ESP32P4_MIPI_OWNER_INVALID);
    assert(maia_esp32p4_mipi_owner_state_claim(
               &corrupt, MAIA_ESP32P4_MIPI_OWNER_DISPLAY) ==
           MAIA_ESP32P4_MIPI_OWNER_INVALID);
}

int main(void) {
    test_claim_precedes_first_effect();
    test_display_conflict_survives_operation_release();
    test_post_effect_failure_is_quarantined();
    test_invalid_state_and_owner();
    return 0;
}
