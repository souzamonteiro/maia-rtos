#ifndef MAIA_ESP32P4_MIPI_OWNER_STATE_INTERNAL_H
#define MAIA_ESP32P4_MIPI_OWNER_STATE_INTERNAL_H

#include <stdint.h>

/*
 * Private SoC MIPI ownership state transitions. Callers must serialize access.
 * Ownership is tracked per resource. VO3 is the only shared resource: the
 * ESP-IDF LDO driver reference-counts non-adjustable consumers that request
 * the same voltage, and both the Tab5 DSI BSP and esp_video CSI request VO3 at
 * 2500 mV. Every other resource is exclusive. There is no post-effect release.
 */
typedef enum {
    MAIA_ESP32P4_MIPI_OWNER_NONE = 0,
    MAIA_ESP32P4_MIPI_OWNER_DISPLAY = 1,
    MAIA_ESP32P4_MIPI_OWNER_CAMERA = 2
} maia_esp32p4_mipi_owner_id_t;

#define MAIA_ESP32P4_MIPI_OWNER_COUNT 3U

typedef enum {
    MAIA_ESP32P4_MIPI_OWNER_PHASE_UNCLAIMED = 0,
    MAIA_ESP32P4_MIPI_OWNER_PHASE_RESERVED = 1,
    MAIA_ESP32P4_MIPI_OWNER_PHASE_EFFECT_STARTED = 2,
    MAIA_ESP32P4_MIPI_OWNER_PHASE_QUARANTINED = 3,
    MAIA_ESP32P4_MIPI_OWNER_PHASE_SETTLED = 4
} maia_esp32p4_mipi_owner_phase_t;

typedef enum {
    MAIA_ESP32P4_MIPI_OWNER_OK = 0,
    MAIA_ESP32P4_MIPI_OWNER_INVALID = -1,
    MAIA_ESP32P4_MIPI_OWNER_BUSY = -2,
    MAIA_ESP32P4_MIPI_OWNER_STATE = -3,
    MAIA_ESP32P4_MIPI_OWNER_CONTEXT = -4,
    MAIA_ESP32P4_MIPI_OWNER_VERIFY = -5
} maia_esp32p4_mipi_owner_result_t;

/* VO3 consumer reservation at the fixed 2500 mV setting (shared). */
#define MAIA_ESP32P4_MIPI_RES_VO3_2500 (1U << 0U)
/* HP_SYS_CLKRST MIPI clock/reset registers written read-modify-write. */
#define MAIA_ESP32P4_MIPI_RES_CLKRST (1U << 1U)
/* DSI host, DSI bridge and DSI PHY. */
#define MAIA_ESP32P4_MIPI_RES_DSI (1U << 2U)
/* CSI host, CSI bridge and CSI PHY. */
#define MAIA_ESP32P4_MIPI_RES_CSI (1U << 3U)
#define MAIA_ESP32P4_MIPI_RES_ISP (1U << 4U)
/* DW-GDMA channel 0, used by the native DSI refresh path. */
#define MAIA_ESP32P4_MIPI_RES_GDMA_CH0 (1U << 5U)
/* Zero-based native channel 1 / DW-GDMA CH2; not the CSI handshake ID 1. */
#define MAIA_ESP32P4_MIPI_RES_GDMA_CH1 (1U << 6U)

#define MAIA_ESP32P4_MIPI_RES_SHARED MAIA_ESP32P4_MIPI_RES_VO3_2500

/* Boot preparation parks CSI/ISP and rewrites shared clock/reset registers. */
#define MAIA_ESP32P4_MIPI_DISPLAY_BOOT_RESOURCES \
    (MAIA_ESP32P4_MIPI_RES_VO3_2500 | MAIA_ESP32P4_MIPI_RES_CLKRST | \
     MAIA_ESP32P4_MIPI_RES_DSI | MAIA_ESP32P4_MIPI_RES_CSI | \
     MAIA_ESP32P4_MIPI_RES_ISP | MAIA_ESP32P4_MIPI_RES_GDMA_CH0)
/* Retained by the display after its verified boot setup. */
#define MAIA_ESP32P4_MIPI_DISPLAY_SETTLED_RESOURCES \
    (MAIA_ESP32P4_MIPI_RES_VO3_2500 | MAIA_ESP32P4_MIPI_RES_DSI | \
     MAIA_ESP32P4_MIPI_RES_GDMA_CH0)
/* Channel 1 is the native camera policy slot; it is checked idle at claim. */
#define MAIA_ESP32P4_MIPI_CAMERA_RESOURCES \
    (MAIA_ESP32P4_MIPI_RES_VO3_2500 | MAIA_ESP32P4_MIPI_RES_CLKRST | \
     MAIA_ESP32P4_MIPI_RES_CSI | MAIA_ESP32P4_MIPI_RES_ISP | \
     MAIA_ESP32P4_MIPI_RES_GDMA_CH1)

typedef struct {
    maia_esp32p4_mipi_owner_phase_t phase[MAIA_ESP32P4_MIPI_OWNER_COUNT];
    uint32_t held[MAIA_ESP32P4_MIPI_OWNER_COUNT];
} maia_esp32p4_mipi_owner_state_t;

/*
 * Reserves the owner's complete resource set atomically. Returns BUSY on an
 * exclusive conflict, reentry, or while any other owner is quarantined.
 * A successful claim must precede the caller's first peripheral write.
 */
maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_state_claim(
    maia_esp32p4_mipi_owner_state_t *state,
    maia_esp32p4_mipi_owner_id_t owner);
/* Drops a reservation only if no effect boundary has been crossed. */
maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_state_cancel(
    maia_esp32p4_mipi_owner_state_t *state,
    maia_esp32p4_mipi_owner_id_t owner);
maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_state_begin_first_effect(
    maia_esp32p4_mipi_owner_state_t *state,
    maia_esp32p4_mipi_owner_id_t owner);
/*
 * Display only: after verified boot setup, keep only VO3, DSI and GDMA
 * channel 0. Camera has no verified settle point.
 */
maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_state_settle(
    maia_esp32p4_mipi_owner_state_t *state,
    maia_esp32p4_mipi_owner_id_t owner);
maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_state_quarantine(
    maia_esp32p4_mipi_owner_state_t *state,
    maia_esp32p4_mipi_owner_id_t owner);

#endif
