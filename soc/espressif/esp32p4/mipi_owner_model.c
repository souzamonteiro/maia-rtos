#if !defined(MAIA_ESP32P4_MIPI_OWNER_MODEL_HOST_TEST)
#error "The ESP32-P4 MIPI owner model is host-test-only."
#endif

#include "mipi_owner_model_internal.h"

static int valid_owner(maia_esp32p4_mipi_owner_id_t owner) {
    return owner == MAIA_ESP32P4_MIPI_OWNER_DISPLAY ||
           owner == MAIA_ESP32P4_MIPI_OWNER_CAMERA;
}

static int valid_state(const maia_esp32p4_mipi_owner_state_t *state) {
    if (state->owner == MAIA_ESP32P4_MIPI_OWNER_NONE) {
        return state->phase == MAIA_ESP32P4_MIPI_OWNER_PHASE_UNCLAIMED;
    }

    return valid_owner(state->owner) &&
           (state->phase == MAIA_ESP32P4_MIPI_OWNER_PHASE_RESERVED ||
            state->phase == MAIA_ESP32P4_MIPI_OWNER_PHASE_EFFECT_STARTED ||
            state->phase == MAIA_ESP32P4_MIPI_OWNER_PHASE_QUARANTINED);
}

maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_claim(
    maia_esp32p4_mipi_owner_state_t *state,
    maia_esp32p4_mipi_owner_id_t owner) {
    if (state == 0 || !valid_owner(owner) || !valid_state(state)) {
        return MAIA_ESP32P4_MIPI_OWNER_INVALID;
    }
    if (state->owner != MAIA_ESP32P4_MIPI_OWNER_NONE) {
        return MAIA_ESP32P4_MIPI_OWNER_BUSY;
    }

    state->owner = owner;
    state->phase = MAIA_ESP32P4_MIPI_OWNER_PHASE_RESERVED;
    return MAIA_ESP32P4_MIPI_OWNER_OK;
}

maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_begin_first_effect(
    maia_esp32p4_mipi_owner_state_t *state,
    maia_esp32p4_mipi_owner_id_t owner) {
    if (state == 0 || !valid_owner(owner) || !valid_state(state)) {
        return MAIA_ESP32P4_MIPI_OWNER_INVALID;
    }
    if (state->owner != owner) {
        return MAIA_ESP32P4_MIPI_OWNER_BUSY;
    }
    if (state->phase != MAIA_ESP32P4_MIPI_OWNER_PHASE_RESERVED) {
        return MAIA_ESP32P4_MIPI_OWNER_STATE;
    }

    state->phase = MAIA_ESP32P4_MIPI_OWNER_PHASE_EFFECT_STARTED;
    return MAIA_ESP32P4_MIPI_OWNER_OK;
}

maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_quarantine(
    maia_esp32p4_mipi_owner_state_t *state,
    maia_esp32p4_mipi_owner_id_t owner) {
    if (state == 0 || !valid_owner(owner) || !valid_state(state)) {
        return MAIA_ESP32P4_MIPI_OWNER_INVALID;
    }
    if (state->owner != owner) {
        return MAIA_ESP32P4_MIPI_OWNER_BUSY;
    }
    if (state->phase != MAIA_ESP32P4_MIPI_OWNER_PHASE_EFFECT_STARTED) {
        return MAIA_ESP32P4_MIPI_OWNER_STATE;
    }

    state->phase = MAIA_ESP32P4_MIPI_OWNER_PHASE_QUARANTINED;
    return MAIA_ESP32P4_MIPI_OWNER_OK;
}
