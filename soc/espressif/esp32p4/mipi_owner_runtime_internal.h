#ifndef MAIA_ESP32P4_MIPI_OWNER_RUNTIME_INTERNAL_H
#define MAIA_ESP32P4_MIPI_OWNER_RUNTIME_INTERNAL_H

#include "mipi_owner_state_internal.h"

/*
 * Internal boot/task-context coordinator. Calls are not ISR-safe. Each call
 * holds the global architecture lock for short state transitions and the
 * bounded read-only camera preflight, never across peripheral setup. No
 * post-effect release exists until a complete shared-resource teardown is
 * verified.
 */
maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_reserve(
    maia_esp32p4_mipi_owner_id_t owner);
/* Camera-only task-context preflight; requires scheduler started, core0 and
 * local interrupts enabled. Returns VERIFY for changed/unparked RCC state,
 * BUSY for unavailable DMA/channel state, and reserves only after readback. */
maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_camera_reserve_parked(void);
maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_cancel(
    maia_esp32p4_mipi_owner_id_t owner);
maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_begin_effect(
    maia_esp32p4_mipi_owner_id_t owner);
maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_settle(
    maia_esp32p4_mipi_owner_id_t owner);
maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_quarantine(
    maia_esp32p4_mipi_owner_id_t owner);

#endif
