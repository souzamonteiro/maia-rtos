#ifndef MAIA_BOARDS_TAB5_CAMERA_H
#define MAIA_BOARDS_TAB5_CAMERA_H

#include <maia/services/i2c_bus.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MAIA_TAB5_CAMERA_OK = 0,
    MAIA_TAB5_CAMERA_BUS_ERROR = -1,
    MAIA_TAB5_CAMERA_INVALID = -2,
    MAIA_TAB5_CAMERA_ID_MISMATCH = -3
} maia_tab5_camera_result_t;

typedef enum {
    MAIA_TAB5_CAMERA_STAGE_NONE = 0,
    MAIA_TAB5_CAMERA_STAGE_RESET_CONFIG = 1,
    MAIA_TAB5_CAMERA_STAGE_RESET_SETTLED = 2,
    MAIA_TAB5_CAMERA_STAGE_ID_READ = 3
} maia_tab5_camera_stage_t;

typedef struct {
    maia_tab5_camera_stage_t stage;
    maia_i2c_result_t bus_error;
    uint8_t reset_changed;
    uint8_t id_valid;
    uint16_t chip_id;
} maia_tab5_camera_probe_report_t;

typedef enum {
    MAIA_TAB5_CAMERA_STANDBY_OK = 0,
    MAIA_TAB5_CAMERA_STANDBY_BUS_ERROR = -1,
    MAIA_TAB5_CAMERA_STANDBY_INVALID = -2,
    MAIA_TAB5_CAMERA_STANDBY_RESET_STATE = -3,
    MAIA_TAB5_CAMERA_STANDBY_ID_MISMATCH = -4,
    MAIA_TAB5_CAMERA_STANDBY_MODE_MISMATCH = -5
} maia_tab5_camera_standby_result_t;

typedef enum {
    MAIA_TAB5_CAMERA_STANDBY_STAGE_NONE = 0,
    MAIA_TAB5_CAMERA_STANDBY_STAGE_RESET_BEFORE = 1,
    MAIA_TAB5_CAMERA_STANDBY_STAGE_ID = 2,
    MAIA_TAB5_CAMERA_STANDBY_STAGE_MODE_WRITE = 3,
    MAIA_TAB5_CAMERA_STANDBY_STAGE_MODE_READBACK = 4,
    MAIA_TAB5_CAMERA_STANDBY_STAGE_RESET_AFTER = 5,
    MAIA_TAB5_CAMERA_STANDBY_STAGE_COMPLETE = 6
} maia_tab5_camera_standby_stage_t;

typedef struct {
    maia_tab5_camera_standby_stage_t stage;
    maia_i2c_result_t bus_error;
    uint16_t chip_id;
    uint16_t writes_completed;
    uint16_t mismatch_register;
    uint32_t mode_write_contentions;
    uint32_t mode_write_lock_retries;
    uint8_t mode_write_bus_lines;
    uint8_t expected;
    uint8_t observed;
} maia_tab5_camera_standby_report_t;

typedef void (*maia_tab5_camera_delay_fn)(uint32_t milliseconds);

/* Binds the shared System I2C bus adopted during native Tab5 bring-up. */
void maia_tab5_camera_bind(maia_i2c_bus_t *bus);

/* Native port of the CAM_RST (expander 0x43 P6) state left by the M5Stack
 * Tab5 BSP bsp_io_expander_pi4ioe_init(): pull-up selected/enabled, output
 * latch high, not high-Z, direction output. Only bit 6 of each register is
 * changed (masked read-modify-write-readback); if any bit changed, waits the
 * BSP's 50 ms before reading the SC2356/SC202CS chip ID via SCCB 0x36.
 * Does not drive GPIO36/MCLK, write sensor registers or touch CSI/ISP.
 * Core0 task context only; retries each bus access briefly on BUSY. The
 * read-modify-write is not atomic against other 0x43 clients.
 * report is always filled; on BUS_ERROR, stage tells the failing phase. */
maia_tab5_camera_result_t maia_tab5_camera_probe(maia_tab5_camera_delay_fn delay_ms,
                                                 maia_tab5_camera_probe_report_t *report);

/* Opt-in mode-table write through the already-bound shared System I2C bus.
 * Requires the sensor's 24 MHz input clock and reset/power preconditions;
 * does not start the sensor stream or CSI/ISP. A failed transfer can leave a
 * partial register sequence; writes_completed reports successful bus calls. */
maia_i2c_result_t maia_tab5_camera_apply_raw8_1280x720_30fps(
    uint16_t *writes_completed);

/* Diagnostic-only, bounded warm standby qualification. Requires the expander
 * P6 CAM_RST configuration already to match the BSP's steady-high output state;
 * it only reads P6 and never changes it. Then identifies the sensor, applies
 * the pinned RAW8 table, verifies format/window and stream-off registers, and
 * confirms P6 still matches. Does not configure GPIO36, CSI, ISP, DMA or power.
 * A failed table write may leave a partial sensor register sequence; the
 * report contains the successful write count and failure stage. Core0 task
 * context only; delay_ms must be the scheduler's bounded delay. */
maia_tab5_camera_standby_result_t maia_tab5_camera_standby_test(
    maia_tab5_camera_delay_fn delay_ms,
    maia_tab5_camera_standby_report_t *report);

/* Diagnostic-only SC202CS/SC2356 stream control, ported from the pinned
 * Espressif sensor driver. Writes 0x0100 (1=start, 0=stop) and verifies the
 * register. Core0 task context only; a failed write may have reached sensor. */
maia_i2c_result_t maia_tab5_camera_stream_set(
    maia_tab5_camera_delay_fn delay_ms, int enabled);

/* Read-only SC2356 stream-state query. Verifies the sensor ID and reads
 * register 0x0100 without writing sensor/expander registers. On success,
 * *enabled is set to 0 or 1; on failure it is unchanged. Core0 task context
 * only; requires the sensor powered, out of reset, and supplied with its
 * required input clock. */
maia_i2c_result_t maia_tab5_camera_stream_get(
    maia_tab5_camera_delay_fn delay_ms, int *enabled);

#ifdef __cplusplus
}
#endif
#endif
