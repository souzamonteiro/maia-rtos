#include <assert.h>
#include <stdint.h>

#include "mipi_owner_state_internal.h"
#include "resource_lease.h"

#define TEST_DISPLAY_OWNER 1U
#define TEST_CAMERA_OWNER 2U

#define DISPLAY MAIA_ESP32P4_MIPI_OWNER_DISPLAY
#define CAMERA MAIA_ESP32P4_MIPI_OWNER_CAMERA
#define OK MAIA_ESP32P4_MIPI_OWNER_OK
#define BUSY MAIA_ESP32P4_MIPI_OWNER_BUSY
#define STATE MAIA_ESP32P4_MIPI_OWNER_STATE
#define INVALID MAIA_ESP32P4_MIPI_OWNER_INVALID

static void settle_display(maia_esp32p4_mipi_owner_state_t *state) {
    assert(maia_esp32p4_mipi_owner_state_claim(state, DISPLAY) == OK);
    assert(maia_esp32p4_mipi_owner_state_begin_first_effect(state, DISPLAY) == OK);
    assert(maia_esp32p4_mipi_owner_state_settle(state, DISPLAY) == OK);
}

static void test_claim_precedes_first_effect(void) {
    maia_esp32p4_mipi_owner_state_t state = {0};
    uint32_t simulated_mipi_writes = 0U;

    assert(maia_esp32p4_mipi_owner_state_begin_first_effect(&state, DISPLAY) == BUSY);
    assert(state.phase[DISPLAY] == MAIA_ESP32P4_MIPI_OWNER_PHASE_UNCLAIMED);
    assert(state.held[DISPLAY] == 0U);

    assert(maia_esp32p4_mipi_owner_state_claim(&state, DISPLAY) == OK);
    assert(state.held[DISPLAY] == MAIA_ESP32P4_MIPI_DISPLAY_BOOT_RESOURCES);
    assert(maia_esp32p4_mipi_owner_state_claim(&state, DISPLAY) == BUSY);
    assert(maia_esp32p4_mipi_owner_state_begin_first_effect(&state, CAMERA) == BUSY);
    assert(maia_esp32p4_mipi_owner_state_begin_first_effect(&state, DISPLAY) == OK);
    ++simulated_mipi_writes;
    assert(state.phase[DISPLAY] == MAIA_ESP32P4_MIPI_OWNER_PHASE_EFFECT_STARTED);
    assert(maia_esp32p4_mipi_owner_state_begin_first_effect(&state, DISPLAY) == STATE);
    assert(simulated_mipi_writes == 1U);
}

static void test_display_boot_blocks_camera_until_settled(void) {
    maia_esp32p4_mipi_owner_state_t state = {0};
    assert(maia_esp32p4_mipi_owner_state_claim(&state, DISPLAY) == OK);
    assert(maia_esp32p4_mipi_owner_state_claim(&state, CAMERA) == BUSY);
    assert(maia_esp32p4_mipi_owner_state_settle(&state, DISPLAY) == STATE);
    assert(maia_esp32p4_mipi_owner_state_begin_first_effect(&state, DISPLAY) == OK);
    assert(maia_esp32p4_mipi_owner_state_claim(&state, CAMERA) == BUSY);
    assert(state.phase[CAMERA] == MAIA_ESP32P4_MIPI_OWNER_PHASE_UNCLAIMED);

    assert(maia_esp32p4_mipi_owner_state_settle(&state, DISPLAY) == OK);
    assert(state.held[DISPLAY] == MAIA_ESP32P4_MIPI_DISPLAY_SETTLED_RESOURCES);
    assert(maia_esp32p4_mipi_owner_state_settle(&state, DISPLAY) == STATE);
    assert(maia_esp32p4_mipi_owner_state_claim(&state, DISPLAY) == BUSY);

    assert(maia_esp32p4_mipi_owner_state_claim(&state, CAMERA) == OK);
    assert((state.held[DISPLAY] & state.held[CAMERA]) ==
           MAIA_ESP32P4_MIPI_RES_VO3_2500);
    assert((state.held[CAMERA] & MAIA_ESP32P4_MIPI_RES_GDMA_CH0) == 0U);
    assert((state.held[CAMERA] & MAIA_ESP32P4_MIPI_RES_GDMA_CH1) != 0U);
    assert(maia_esp32p4_mipi_owner_state_claim(&state, CAMERA) == BUSY);
    assert(maia_esp32p4_mipi_owner_state_settle(&state, CAMERA) == INVALID);
}

static void test_cancel_only_before_effect(void) {
    maia_esp32p4_mipi_owner_state_t state = {0};
    settle_display(&state);
    assert(maia_esp32p4_mipi_owner_state_cancel(&state, DISPLAY) == STATE);
    assert(maia_esp32p4_mipi_owner_state_cancel(&state, CAMERA) == BUSY);

    assert(maia_esp32p4_mipi_owner_state_claim(&state, CAMERA) == OK);
    assert(maia_esp32p4_mipi_owner_state_cancel(&state, CAMERA) == OK);
    assert(state.held[CAMERA] == 0U);
    assert(state.phase[CAMERA] == MAIA_ESP32P4_MIPI_OWNER_PHASE_UNCLAIMED);
    assert(state.held[DISPLAY] == MAIA_ESP32P4_MIPI_DISPLAY_SETTLED_RESOURCES);

    assert(maia_esp32p4_mipi_owner_state_claim(&state, CAMERA) == OK);
    assert(maia_esp32p4_mipi_owner_state_begin_first_effect(&state, CAMERA) == OK);
    assert(maia_esp32p4_mipi_owner_state_cancel(&state, CAMERA) == STATE);
    assert(state.phase[CAMERA] == MAIA_ESP32P4_MIPI_OWNER_PHASE_EFFECT_STARTED);
}

static void test_display_conflict_survives_operation_release(void) {
    maia_esp32p4_mipi_owner_state_t soc_state = {0};
    maia_camera_resource_lease_table_t lease_table = {0};
    maia_camera_resource_lease_t framebuffer_lease = {0};
    maia_camera_resource_lease_t irq_lease = {0};

    assert(maia_esp32p4_mipi_owner_state_claim(&soc_state, DISPLAY) == OK);
    assert(maia_esp32p4_mipi_owner_state_begin_first_effect(&soc_state, DISPLAY) == OK);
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

    assert(soc_state.phase[DISPLAY] == MAIA_ESP32P4_MIPI_OWNER_PHASE_EFFECT_STARTED);
    assert(soc_state.held[DISPLAY] == MAIA_ESP32P4_MIPI_DISPLAY_BOOT_RESOURCES);
    assert(maia_esp32p4_mipi_owner_state_claim(&soc_state, CAMERA) == BUSY);
}

static void test_quarantine_blocks_other_owner(void) {
    maia_esp32p4_mipi_owner_state_t boot = {0};
    assert(maia_esp32p4_mipi_owner_state_claim(&boot, DISPLAY) == OK);
    assert(maia_esp32p4_mipi_owner_state_quarantine(&boot, DISPLAY) == STATE);
    assert(maia_esp32p4_mipi_owner_state_begin_first_effect(&boot, DISPLAY) == OK);
    assert(maia_esp32p4_mipi_owner_state_quarantine(&boot, DISPLAY) == OK);
    assert(maia_esp32p4_mipi_owner_state_settle(&boot, DISPLAY) == STATE);
    assert(maia_esp32p4_mipi_owner_state_claim(&boot, CAMERA) == BUSY);

    maia_esp32p4_mipi_owner_state_t settled = {0};
    settle_display(&settled);
    assert(maia_esp32p4_mipi_owner_state_quarantine(&settled, DISPLAY) == OK);
    assert(settled.held[DISPLAY] == MAIA_ESP32P4_MIPI_DISPLAY_SETTLED_RESOURCES);
    assert(maia_esp32p4_mipi_owner_state_claim(&settled, CAMERA) == BUSY);

    maia_esp32p4_mipi_owner_state_t camera = {0};
    settle_display(&camera);
    assert(maia_esp32p4_mipi_owner_state_claim(&camera, CAMERA) == OK);
    assert(maia_esp32p4_mipi_owner_state_begin_first_effect(&camera, CAMERA) == OK);
    assert(maia_esp32p4_mipi_owner_state_quarantine(&camera, CAMERA) == OK);
    assert(maia_esp32p4_mipi_owner_state_begin_first_effect(&camera, CAMERA) == STATE);
    assert(camera.phase[DISPLAY] == MAIA_ESP32P4_MIPI_OWNER_PHASE_SETTLED);
}

static void test_invalid_state_and_owner(void) {
    maia_esp32p4_mipi_owner_state_t state = {0};
    assert(maia_esp32p4_mipi_owner_state_claim(0, DISPLAY) == INVALID);
    assert(maia_esp32p4_mipi_owner_state_claim(&state, MAIA_ESP32P4_MIPI_OWNER_NONE) ==
           INVALID);

    maia_esp32p4_mipi_owner_state_t phantom = {0};
    phantom.phase[DISPLAY] = MAIA_ESP32P4_MIPI_OWNER_PHASE_QUARANTINED;
    assert(maia_esp32p4_mipi_owner_state_claim(&phantom, CAMERA) == INVALID);

    maia_esp32p4_mipi_owner_state_t overlap = {0};
    overlap.phase[DISPLAY] = MAIA_ESP32P4_MIPI_OWNER_PHASE_EFFECT_STARTED;
    overlap.held[DISPLAY] = MAIA_ESP32P4_MIPI_DISPLAY_BOOT_RESOURCES;
    overlap.phase[CAMERA] = MAIA_ESP32P4_MIPI_OWNER_PHASE_RESERVED;
    overlap.held[CAMERA] = MAIA_ESP32P4_MIPI_CAMERA_RESOURCES;
    assert(maia_esp32p4_mipi_owner_state_quarantine(&overlap, DISPLAY) == INVALID);
    assert(overlap.phase[DISPLAY] == MAIA_ESP32P4_MIPI_OWNER_PHASE_EFFECT_STARTED);

    maia_esp32p4_mipi_owner_state_t settled_camera = {0};
    settled_camera.phase[CAMERA] = MAIA_ESP32P4_MIPI_OWNER_PHASE_SETTLED;
    settled_camera.held[CAMERA] = MAIA_ESP32P4_MIPI_DISPLAY_SETTLED_RESOURCES;
    assert(maia_esp32p4_mipi_owner_state_claim(&settled_camera, DISPLAY) == INVALID);

    maia_esp32p4_mipi_owner_state_t none_slot = {0};
    none_slot.held[MAIA_ESP32P4_MIPI_OWNER_NONE] = MAIA_ESP32P4_MIPI_RES_DSI;
    assert(maia_esp32p4_mipi_owner_state_claim(&none_slot, CAMERA) == INVALID);
}

int main(void) {
    test_claim_precedes_first_effect();
    test_display_boot_blocks_camera_until_settled();
    test_cancel_only_before_effect();
    test_display_conflict_survives_operation_release();
    test_quarantine_blocks_other_owner();
    test_invalid_state_and_owner();
    return 0;
}
