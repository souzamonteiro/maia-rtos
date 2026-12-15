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
    uint32_t sys_fields;
    uint32_t phy_fields;
    uint32_t isp_fields;
    uint32_t reset_fields;
    uint32_t norst_fields;
} maia_esp32p4_camera_preflight_report_t;

typedef enum {
    MAIA_ESP32P4_CAMERA_RESET_PROBE_STAGE_NONE = 0,
    MAIA_ESP32P4_CAMERA_RESET_PROBE_STAGE_PREFLIGHT,
    MAIA_ESP32P4_CAMERA_RESET_PROBE_STAGE_RESET_RELEASED,
    MAIA_ESP32P4_CAMERA_RESET_PROBE_STAGE_RESET_RESTORED,
    MAIA_ESP32P4_CAMERA_RESET_PROBE_STAGE_QUARANTINED,
    MAIA_ESP32P4_CAMERA_RESET_PROBE_STAGE_COMPLETE
} maia_esp32p4_camera_reset_probe_stage_t;

typedef struct {
    maia_esp32p4_camera_reset_probe_stage_t stage;
    maia_esp32p4_camera_preflight_report_t preflight;
    uint32_t reset_before;
    uint32_t reset_release_readback;
    uint32_t reset_restore_readback;
    maia_esp32p4_mipi_owner_result_t lease_result;
    uint8_t write_attempted;
    uint8_t restore_verified;
} maia_esp32p4_camera_reset_probe_report_t;

typedef enum {
    MAIA_ESP32P4_CAMERA_CSI_NOT_STARTED = 0,
    MAIA_ESP32P4_CAMERA_CSI_PREFLIGHT_VERIFIED,
    MAIA_ESP32P4_CAMERA_CSI_EFFECT_STARTED,
    MAIA_ESP32P4_CAMERA_CSI_HOST_ACCESS,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_RESET_ASSERTED,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_RESET_RELEASED,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_ACCESS,
    MAIA_ESP32P4_CAMERA_CSI_PHY_CLOCK,
    MAIA_ESP32P4_CAMERA_CSI_SYSTEM_CLOCK_VERIFIED,
    MAIA_ESP32P4_CAMERA_CSI_SYSTEM_RESET_VERIFIED,
    MAIA_ESP32P4_CAMERA_CSI_PHY_CONFIG_CLOCK_VERIFIED,
    MAIA_ESP32P4_CAMERA_CSI_HOST_VERSION_VERIFIED,
    MAIA_ESP32P4_CAMERA_CSI_HOST_RESET_VERIFIED,
    MAIA_ESP32P4_CAMERA_CSI_HOST_ENABLE_VERIFIED,
    MAIA_ESP32P4_CAMERA_CSI_HOST_SHUTDOWN_VERIFIED,
    MAIA_ESP32P4_CAMERA_CSI_PARKED_ACCESS,
    MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_RESET,
    MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_ACCESS_VERIFIED,
    MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_RESET_ASSERTED,
    MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_RESET_RELEASED,
    MAIA_ESP32P4_CAMERA_CSI_DPHY_TEST_IDLE,
    MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_CODE,
    MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_CODE_LATCH_ASSERTED,
    MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_CODE_LATCHED,
    MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_DATA_REGISTER_WRITTEN,
    MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_DATA_LATCH_ASSERTED,
    MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_DATA_WRITTEN,
    MAIA_ESP32P4_CAMERA_CSI_DPHY_HS_FREQ_VERIFIED,
    MAIA_ESP32P4_CAMERA_CSI_DPHY_LANES_CONFIGURED,
    MAIA_ESP32P4_CAMERA_CSI_DPHY_SHUTDOWN_RELEASED,
    MAIA_ESP32P4_CAMERA_CSI_DPHY_RESET_RELEASED,
    MAIA_ESP32P4_CAMERA_CSI_HOST_RESET_RELEASED,
    MAIA_ESP32P4_CAMERA_CSI_DPHY_STOPSTATE_WAIT,
    MAIA_ESP32P4_CAMERA_CSI_DPHY_STOPSTATE_READY,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_PREFLIGHT_VERIFIED,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_HOST_ACCESS,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_BRIDGE_CLOCK,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_PHY_CLOCK,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_READBACK_VERIFIED,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_HOST_VERSION_PENDING,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_HOST_VERSION_VERIFIED,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_PREFLIGHT_VERIFIED,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_HOST_ACCESS,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_MODULE_CLOCK,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_RESET_ASSERTED,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_RESET_RELEASED,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_CLOCK_LANE_OFF,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_PHY_CLOCK,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_READBACK_VERIFIED,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_HOST_VERSION_PENDING,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_HOST_VERSION_VERIFIED,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_PREFLIGHT_VERIFIED,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_HOST_ACCESS,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_MODULE_CLOCK,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_RESET_ASSERTED,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_RESET_RELEASED,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_CLOCK_CONFIG_OFF,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_PHY_CLOCK,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_READBACK_VERIFIED,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_HOST_VERSION_PENDING,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_HOST_VERSION_VERIFIED,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_CONFIG_CLOCK_OFF_CONFIRMED,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_CLOCKS_OFF,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_READBACK_VERIFIED,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_HOST_VERSION_PENDING,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_HOST_VERSION_VERIFIED,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_DPHY_CONFIG_CLOCK_OFF,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_DPHY_READBACK_VERIFIED,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_DPHY_HOST_VERSION_PENDING,
    MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_DPHY_HOST_VERSION_VERIFIED
} maia_esp32p4_camera_csi_stage_t;

typedef struct {
    maia_esp32p4_camera_csi_stage_t stage;
    uint32_t system_clock;
    uint32_t system_reset;
    uint32_t phy_clock;
    uint32_t bridge_host_control;
    uint32_t host_version;
    uint32_t dphy_test_dout;
    uint32_t active_lanes;
    uint32_t dphy_stopstate;
    uint32_t dphy_elapsed_us;
    uint32_t dphy_poll_count;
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
 * report is required and records failed checks, masked camera clock/reset
 * fields, and the observed CH1 signal register from the same read-only
 * snapshot. ISP camera clock fields must also be clear as part of the parked
 * state. */
maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_camera_reserve_parked(
    maia_esp32p4_camera_preflight_report_t *report);
/* Complete one parked bridge-reset field pulse for an already reserved
 * camera lease. Revalidates all parked clocks/resets and GDMA state under the
 * coordinator lock, begins the effect only after that read-only preflight,
 * writes only RST_EN_CSI_BRG, restores its asserted state, and quarantines the
 * lease after any write attempt. A valid-context pre-write refusal cancels the
 * reservation; invalid-context calls do not mutate lease state. */
maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_camera_reset_field_probe(
    maia_esp32p4_camera_reset_probe_report_t *report);
/* Core0 task only, with a parked camera reservation and settled LCD. Inherits
 * the live 20 MHz reference; writes and verifies the SC2356 profile's D-PHY
 * HS-frequency test code while shutdown/reset remain asserted, and leaves the
 * ISP in reset and CSI reception off. On success the camera retains the
 * effect-started lease. On refusal before the first write it can still be
 * cancelled; any later failure quarantines it. */
maia_esp32p4_mipi_owner_result_t maia_esp32p4_mipi_owner_camera_prepare_csi(
    maia_esp32p4_camera_csi_report_t *report);
/* Diagnostic-only setup from a reserved, effect-started camera lease. The
 * caller must put the sensor in stream-off standby first. Follows the pinned
 * bridge clock/reset claim sequence, keeps ISP reset and CSI reception/DMA
 * inactive, and releases only the host D-PHY. On success, report is left at
 * STOPSTATE_WAIT and the camera lease remains effect-started; call
 * wait_stopstate next, or use camera_dphy_ready when no phase marker is needed.
 * The first call requires a zero-initialized report. */
maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_camera_dphy_setup_advance(
    maia_esp32p4_camera_csi_report_t *report);
maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_camera_dphy_setup(
    maia_esp32p4_camera_csi_report_t *report);
/* Wait outside the coordinator lock for lane-0 and clock STOPSTATE. Requires
 * a successful setup report. A 100-scheduler-tick timeout plus a finite poll
 * ceiling are diagnostic policies, not silicon timing guarantees. Any
 * post-effect failure quarantines the lease until reset. */
maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_camera_dphy_wait_stopstate(
    maia_esp32p4_camera_csi_report_t *report);
/* Compose setup and STOPSTATE wait as one call. */
maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_camera_dphy_ready(
    maia_esp32p4_camera_csi_report_t *report);
/* Diagnostic-only staged host-version probe. Requires a reserved camera
 * lease after begin_effect and sensor standby. Enables host, bridge-module,
 * and D-PHY configuration clocks while keeping bridge/ISP resets asserted;
 * it does not enable the bridge data path, host RX, D-PHY lanes, or DMA.
 * The first call requires a zero-initialized report. */
maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_camera_bridge_clock_probe_advance(
    maia_esp32p4_camera_csi_report_t *report);
/* Diagnostic-only probe of host access after the pinned bridge reset pulse.
 * Clears and verifies CSI_BRG_CSI_ENABLECLK while requiring the bridge's
 * CSI_CFG_CLK_EN gate to remain set. CSI bridge data enable, host RX, D-PHY
 * lanes, ISP operation and DMA remain disabled. */
maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_camera_bridge_clock_lane_off_probe_advance(
    maia_esp32p4_camera_csi_report_t *report);
/* Diagnostic-only probe of host access with the bridge PHY clock lane enabled
 * but its host configuration-clock gate disabled. Keeps bridge data enable,
 * host RX, D-PHY lanes, ISP operation and DMA disabled. A stalled host read
 * is recovered by the protected diagnostic runner. */
maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_camera_bridge_config_clock_off_probe_advance(
    maia_esp32p4_camera_csi_report_t *report);
/* Continues the config-clock-off probe by also clearing CSI_ENABLECLK and
 * testing host-version access with both HOST_CTRL gates off. */
maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_camera_bridge_both_clocks_off_probe_advance(
    maia_esp32p4_camera_csi_report_t *report);
/* Continues the both-HOST_CTRL-gates-off probe by disabling the D-PHY
 * configuration clock and testing host-version access again. */
maia_esp32p4_mipi_owner_result_t
maia_esp32p4_mipi_owner_camera_bridge_and_phy_config_clocks_off_probe_advance(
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
