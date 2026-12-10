#ifndef MAIA_ESP32P4_MIPI_OWNER_MODEL_INTERNAL_H
#define MAIA_ESP32P4_MIPI_OWNER_MODEL_INTERNAL_H

/*
 * Host-test-only SoC ownership model. This header is private and is not a
 * firmware API. Zero-initialize the state and externally serialize all calls.
 * Persistent ownership has no release operation in this model.
 */
typedef enum {
    MAIA_ESP32P4_MIPI_OWNER_NONE = 0,
    MAIA_ESP32P4_MIPI_OWNER_DISPLAY = 1,
    MAIA_ESP32P4_MIPI_OWNER_CAMERA = 2
} maia_esp32p4_mipi_owner_id_t;

typedef enum {
    MAIA_ESP32P4_MIPI_OWNER_PHASE_UNCLAIMED = 0,
    MAIA_ESP32P4_MIPI_OWNER_PHASE_RESERVED = 1,
    MAIA_ESP32P4_MIPI_OWNER_PHASE_EFFECT_STARTED = 2,
    MAIA_ESP32P4_MIPI_OWNER_PHASE_QUARANTINED = 3
} maia_esp32p4_mipi_owner_phase_t;

typedef enum {
    MAIA_ESP32P4_MIPI_OWNER_OK = 0,
    MAIA_ESP32P4_MIPI_OWNER_INVALID = -1,
    MAIA_ESP32P4_MIPI_OWNER_BUSY = -2,
    MAIA_ESP32P4_MIPI_OWNER_STATE = -3
} maia_esp32p4_mipi_owner_result_t;

typedef struct {
    maia_esp32p4_mipi_owner_id_t owner;
    maia_esp32p4_mipi_owner_phase_t phase;
} maia_esp32p4_mipi_owner_state_t;

/*
 * The display and camera reserve the same exclusive MIPI/VO3/GDMA conflict
 * domain. A successful claim must precede the caller's first peripheral write.
 */
maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_claim(
    maia_esp32p4_mipi_owner_state_t *state,
    maia_esp32p4_mipi_owner_id_t owner);
maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_begin_first_effect(
    maia_esp32p4_mipi_owner_state_t *state,
    maia_esp32p4_mipi_owner_id_t owner);
maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_quarantine(
    maia_esp32p4_mipi_owner_state_t *state,
    maia_esp32p4_mipi_owner_id_t owner);

#endif
