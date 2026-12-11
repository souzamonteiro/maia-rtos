#include <maia/arch/irq.h>

#include "mipi_owner_runtime_internal.h"

typedef maia_esp32p4_mipi_owner_result_t (*owner_transition_t)(
    maia_esp32p4_mipi_owner_state_t *state,
    maia_esp32p4_mipi_owner_id_t owner);

static maia_esp32p4_mipi_owner_state_t s_mipi_owner;

static maia_esp32p4_mipi_owner_result_t run_locked(
    owner_transition_t transition, maia_esp32p4_mipi_owner_id_t owner) {
    if (owner != MAIA_ESP32P4_MIPI_OWNER_DISPLAY &&
        owner != MAIA_ESP32P4_MIPI_OWNER_CAMERA) {
        return MAIA_ESP32P4_MIPI_OWNER_INVALID;
    }
    uintptr_t irq = maia_arch_irq_save();
    maia_esp32p4_mipi_owner_result_t result = transition(&s_mipi_owner, owner);
    maia_arch_irq_restore(irq);
    return result;
}

maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_reserve(
    maia_esp32p4_mipi_owner_id_t owner) {
    return run_locked(maia_esp32p4_mipi_owner_state_claim, owner);
}

maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_cancel(
    maia_esp32p4_mipi_owner_id_t owner) {
    return run_locked(maia_esp32p4_mipi_owner_state_cancel, owner);
}

maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_begin_effect(
    maia_esp32p4_mipi_owner_id_t owner) {
    return run_locked(maia_esp32p4_mipi_owner_state_begin_first_effect, owner);
}

maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_settle(
    maia_esp32p4_mipi_owner_id_t owner) {
    return run_locked(maia_esp32p4_mipi_owner_state_settle, owner);
}

maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_quarantine(
    maia_esp32p4_mipi_owner_id_t owner) {
    return run_locked(maia_esp32p4_mipi_owner_state_quarantine, owner);
}
