#ifndef MAIA_ESP32P4_MIPI_OWNER_RUNTIME_INTERNAL_H
#define MAIA_ESP32P4_MIPI_OWNER_RUNTIME_INTERNAL_H

#include "mipi_owner_state_internal.h"

#define MAIA_ESP32P4_MIPI_OWNER_DMA_CH1_SIGNAL_WRITABLE_MASK 0xF83F7FFBU

enum {
    MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_CONTEXT = 1U << 0U,
    MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_OWNER = 1U << 1U,
    MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_PARKED_FIELDS = 1U << 2U,
    MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_DMA_BUS_CLOCK = 1U << 3U,
    MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_DMA_RESET = 1U << 4U,
    MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_DMA_ENABLE = 1U << 5U,
    MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_DMA_ABORT = 1U << 6U,
    MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_DMA_PENDING = 1U << 7U,
    MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_DMA_STATUS = 1U << 8U,
    MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_DMA_FIFO = 1U << 9U,
    MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_DMA_SIGNAL = 1U << 10U,
    MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_READBACK = 1U << 11U,
    MAIA_ESP32P4_CAMERA_PREFLIGHT_FAILURE_CANCEL = 1U << 12U
};

typedef struct {
    uint32_t failure_flags;
    uint32_t dma_ch1_signal;
} maia_esp32p4_camera_preflight_report_t;

typedef enum {
    MAIA_ESP32P4_CAMERA_CSI_NOT_STARTED = 0,
    MAIA_ESP32P4_CAMERA_CSI_EFFECT_STARTED,
    MAIA_ESP32P4_CAMERA_CSI_HOST_ACCESS,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_ACCESS,
    MAIA_ESP32P4_CAMERA_CSI_PHY_CLOCK,
    MAIA_ESP32P4_CAMERA_CSI_PARKED_ACCESS,
    MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_RESET,
    MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_CODE,
    MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_DATA_WRITTEN,
    MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_VERIFIED
} maia_esp32p4_camera_csi_stage_t;

typedef struct {
    maia_esp32p4_camera_csi_stage_t stage;
    uint32_t host_version;
    uint32_t dphy_test_dout;
} maia_esp32p4_camera_csi_report_t;

/*
 * Internal boot/task-context coordinator. Calls are not ISR-safe. Each call
 * holds the global architecture lock for short state transitions and the
 * bounded camera preflight/clock-reset accesses, never across a hardware
 * wait. No post-effect release exists until teardown is verified.
 */
maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_reserve(
    maia_esp32p4_mipi_owner_id_t owner);
/* Camera-only task-context preflight; requires scheduler started, core0 and
 * local interrupts enabled. Returns VERIFY for changed/unparked RCC state,
 * BUSY for unavailable DMA/channel state, and reserves only after readback.
 * report is required and records failed checks and the observed CH1 signal
 * register without additional MMIO. */
maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_camera_reserve_parked(
    maia_esp32p4_camera_preflight_report_t *report);
/* Core0 task only, with a parked camera reservation and settled LCD. Inherits
 * the live 20 MHz reference; writes and verifies the SC2356 profile's D-PHY
 * HS-frequency test code while shutdown/reset remain asserted, and leaves the
 * ISP in reset and CSI reception off. On success the camera retains the
 * effect-started lease. On refusal before the first write it can still be
 * cancelled; any later failure quarantines it. */
maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_camera_prepare_csi(
    maia_esp32p4_camera_csi_report_t *report);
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
