#include <maia/arch/irq.h>

#include "mipi_owner_runtime_internal.h"

static maia_esp32p4_mipi_owner_state_t s_mipi_owner;

static int valid_owner(maia_esp32p4_mipi_owner_id_t owner) {
    return owner == MAIA_ESP32P4_MIPI_OWNER_DISPLAY ||
           owner == MAIA_ESP32P4_MIPI_OWNER_CAMERA;
}

maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_reserve(
    maia_esp32p4_mipi_owner_id_t owner) {
    if (!valid_owner(owner)) {
        return MAIA_ESP32P4_MIPI_OWNER_INVALID;
    }
    uintptr_t irq = maia_arch_irq_save();
    maia_esp32p4_mipi_owner_result_t result =
        maia_esp32p4_mipi_owner_state_claim(&s_mipi_owner, owner);
    maia_arch_irq_restore(irq);
    return result;
}

maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_begin_effect(
    maia_esp32p4_mipi_owner_id_t owner) {
    if (!valid_owner(owner)) {
        return MAIA_ESP32P4_MIPI_OWNER_INVALID;
    }
    uintptr_t irq = maia_arch_irq_save();
    maia_esp32p4_mipi_owner_result_t result =
        maia_esp32p4_mipi_owner_state_begin_first_effect(&s_mipi_owner, owner);
    maia_arch_irq_restore(irq);
    return result;
}

maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_quarantine(
    maia_esp32p4_mipi_owner_id_t owner) {
    if (!valid_owner(owner)) {
        return MAIA_ESP32P4_MIPI_OWNER_INVALID;
    }
    uintptr_t irq = maia_arch_irq_save();
    maia_esp32p4_mipi_owner_result_t result =
        maia_esp32p4_mipi_owner_state_quarantine(&s_mipi_owner, owner);
    maia_arch_irq_restore(irq);
    return result;
}
