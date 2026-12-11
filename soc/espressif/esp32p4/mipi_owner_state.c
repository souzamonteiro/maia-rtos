#include "mipi_owner_state_internal.h"

static int valid_owner(maia_esp32p4_mipi_owner_id_t owner) {
    return owner == MAIA_ESP32P4_MIPI_OWNER_DISPLAY ||
           owner == MAIA_ESP32P4_MIPI_OWNER_CAMERA;
}

static uint32_t claim_set(maia_esp32p4_mipi_owner_id_t owner) {
    return owner == MAIA_ESP32P4_MIPI_OWNER_DISPLAY
               ? MAIA_ESP32P4_MIPI_DISPLAY_BOOT_RESOURCES
               : MAIA_ESP32P4_MIPI_CAMERA_RESOURCES;
}

static int valid_slot(const maia_esp32p4_mipi_owner_state_t *state,
                      maia_esp32p4_mipi_owner_id_t owner) {
    maia_esp32p4_mipi_owner_phase_t phase = state->phase[owner];
    uint32_t held = state->held[owner];
    switch (phase) {
    case MAIA_ESP32P4_MIPI_OWNER_PHASE_UNCLAIMED:
        return held == 0U;
    case MAIA_ESP32P4_MIPI_OWNER_PHASE_RESERVED:
    case MAIA_ESP32P4_MIPI_OWNER_PHASE_EFFECT_STARTED:
        return held == claim_set(owner);
    case MAIA_ESP32P4_MIPI_OWNER_PHASE_SETTLED:
        return owner == MAIA_ESP32P4_MIPI_OWNER_DISPLAY &&
               held == MAIA_ESP32P4_MIPI_DISPLAY_SETTLED_RESOURCES;
    case MAIA_ESP32P4_MIPI_OWNER_PHASE_QUARANTINED:
        return held == claim_set(owner) ||
               (owner == MAIA_ESP32P4_MIPI_OWNER_DISPLAY &&
                held == MAIA_ESP32P4_MIPI_DISPLAY_SETTLED_RESOURCES);
    default:
        return 0;
    }
}

static int valid_state(const maia_esp32p4_mipi_owner_state_t *state) {
    if (state->phase[MAIA_ESP32P4_MIPI_OWNER_NONE] !=
            MAIA_ESP32P4_MIPI_OWNER_PHASE_UNCLAIMED ||
        state->held[MAIA_ESP32P4_MIPI_OWNER_NONE] != 0U ||
        !valid_slot(state, MAIA_ESP32P4_MIPI_OWNER_DISPLAY) ||
        !valid_slot(state, MAIA_ESP32P4_MIPI_OWNER_CAMERA)) {
        return 0;
    }
    uint32_t exclusive_overlap =
        state->held[MAIA_ESP32P4_MIPI_OWNER_DISPLAY] &
        state->held[MAIA_ESP32P4_MIPI_OWNER_CAMERA] &
        ~MAIA_ESP32P4_MIPI_RES_SHARED;
    return exclusive_overlap == 0U;
}

static maia_esp32p4_mipi_owner_id_t other_owner(
    maia_esp32p4_mipi_owner_id_t owner) {
    return owner == MAIA_ESP32P4_MIPI_OWNER_DISPLAY
               ? MAIA_ESP32P4_MIPI_OWNER_CAMERA
               : MAIA_ESP32P4_MIPI_OWNER_DISPLAY;
}

static maia_esp32p4_mipi_owner_result_t check_call(
    const maia_esp32p4_mipi_owner_state_t *state,
    maia_esp32p4_mipi_owner_id_t owner) {
    if (state == 0 || !valid_owner(owner) || !valid_state(state)) {
        return MAIA_ESP32P4_MIPI_OWNER_INVALID;
    }
    return MAIA_ESP32P4_MIPI_OWNER_OK;
}

maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_state_claim(
    maia_esp32p4_mipi_owner_state_t *state,
    maia_esp32p4_mipi_owner_id_t owner) {
    maia_esp32p4_mipi_owner_result_t result = check_call(state, owner);
    if (result != MAIA_ESP32P4_MIPI_OWNER_OK) {
        return result;
    }
    maia_esp32p4_mipi_owner_id_t other = other_owner(owner);
    uint32_t wanted = claim_set(owner);
    if (state->phase[owner] != MAIA_ESP32P4_MIPI_OWNER_PHASE_UNCLAIMED ||
        state->phase[other] == MAIA_ESP32P4_MIPI_OWNER_PHASE_QUARANTINED ||
        (wanted & state->held[other] & ~MAIA_ESP32P4_MIPI_RES_SHARED) != 0U) {
        return MAIA_ESP32P4_MIPI_OWNER_BUSY;
    }

    state->held[owner] = wanted;
    state->phase[owner] = MAIA_ESP32P4_MIPI_OWNER_PHASE_RESERVED;
    return MAIA_ESP32P4_MIPI_OWNER_OK;
}

maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_state_cancel(
    maia_esp32p4_mipi_owner_state_t *state,
    maia_esp32p4_mipi_owner_id_t owner) {
    maia_esp32p4_mipi_owner_result_t result = check_call(state, owner);
    if (result != MAIA_ESP32P4_MIPI_OWNER_OK) {
        return result;
    }
    if (state->phase[owner] == MAIA_ESP32P4_MIPI_OWNER_PHASE_UNCLAIMED) {
        return MAIA_ESP32P4_MIPI_OWNER_BUSY;
    }
    if (state->phase[owner] != MAIA_ESP32P4_MIPI_OWNER_PHASE_RESERVED) {
        return MAIA_ESP32P4_MIPI_OWNER_STATE;
    }

    state->held[owner] = 0U;
    state->phase[owner] = MAIA_ESP32P4_MIPI_OWNER_PHASE_UNCLAIMED;
    return MAIA_ESP32P4_MIPI_OWNER_OK;
}

maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_state_begin_first_effect(
    maia_esp32p4_mipi_owner_state_t *state,
    maia_esp32p4_mipi_owner_id_t owner) {
    maia_esp32p4_mipi_owner_result_t result = check_call(state, owner);
    if (result != MAIA_ESP32P4_MIPI_OWNER_OK) {
        return result;
    }
    if (state->phase[owner] == MAIA_ESP32P4_MIPI_OWNER_PHASE_UNCLAIMED) {
        return MAIA_ESP32P4_MIPI_OWNER_BUSY;
    }
    if (state->phase[owner] != MAIA_ESP32P4_MIPI_OWNER_PHASE_RESERVED) {
        return MAIA_ESP32P4_MIPI_OWNER_STATE;
    }

    state->phase[owner] = MAIA_ESP32P4_MIPI_OWNER_PHASE_EFFECT_STARTED;
    return MAIA_ESP32P4_MIPI_OWNER_OK;
}

maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_state_settle(
    maia_esp32p4_mipi_owner_state_t *state,
    maia_esp32p4_mipi_owner_id_t owner) {
    maia_esp32p4_mipi_owner_result_t result = check_call(state, owner);
    if (result != MAIA_ESP32P4_MIPI_OWNER_OK) {
        return result;
    }
    if (owner != MAIA_ESP32P4_MIPI_OWNER_DISPLAY) {
        return MAIA_ESP32P4_MIPI_OWNER_INVALID;
    }
    if (state->phase[owner] == MAIA_ESP32P4_MIPI_OWNER_PHASE_UNCLAIMED) {
        return MAIA_ESP32P4_MIPI_OWNER_BUSY;
    }
    if (state->phase[owner] != MAIA_ESP32P4_MIPI_OWNER_PHASE_EFFECT_STARTED) {
        return MAIA_ESP32P4_MIPI_OWNER_STATE;
    }

    state->held[owner] = MAIA_ESP32P4_MIPI_DISPLAY_SETTLED_RESOURCES;
    state->phase[owner] = MAIA_ESP32P4_MIPI_OWNER_PHASE_SETTLED;
    return MAIA_ESP32P4_MIPI_OWNER_OK;
}

maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_state_quarantine(
    maia_esp32p4_mipi_owner_state_t *state,
    maia_esp32p4_mipi_owner_id_t owner) {
    maia_esp32p4_mipi_owner_result_t result = check_call(state, owner);
    if (result != MAIA_ESP32P4_MIPI_OWNER_OK) {
        return result;
    }
    if (state->phase[owner] == MAIA_ESP32P4_MIPI_OWNER_PHASE_UNCLAIMED) {
        return MAIA_ESP32P4_MIPI_OWNER_BUSY;
    }
    if (state->phase[owner] != MAIA_ESP32P4_MIPI_OWNER_PHASE_EFFECT_STARTED &&
        state->phase[owner] != MAIA_ESP32P4_MIPI_OWNER_PHASE_SETTLED) {
        return MAIA_ESP32P4_MIPI_OWNER_STATE;
    }

    state->phase[owner] = MAIA_ESP32P4_MIPI_OWNER_PHASE_QUARANTINED;
    return MAIA_ESP32P4_MIPI_OWNER_OK;
}
