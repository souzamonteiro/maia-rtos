#ifndef MAIA_ESP32P4_MIPI_OWNER_RUNTIME_INTERNAL_H
#define MAIA_ESP32P4_MIPI_OWNER_RUNTIME_INTERNAL_H

#include "mipi_owner_state_internal.h"

/*
 * Internal boot/task-context coordinator. Calls are not ISR-safe. No release
 * exists until a complete shared-resource teardown is verified.
 */
maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_reserve(
    maia_esp32p4_mipi_owner_id_t owner);
maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_begin_effect(
    maia_esp32p4_mipi_owner_id_t owner);
maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_quarantine(
    maia_esp32p4_mipi_owner_id_t owner);

#endif
