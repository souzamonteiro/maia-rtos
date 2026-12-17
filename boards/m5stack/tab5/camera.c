/* CAM_RST release ported from the M5Stack Tab5 BSP bsp_io_expander_pi4ioe_init()
 * (M5Tab5-UserDemo fe8aa051beb9385468f7e46b909e764169df3f7a, m5stack_tab5.c),
 * MIT, Copyright (c) M5Stack: LICENSES/M5Stack-MIT.txt. Only expander 0x43 P6
 * is touched; uses the native MaiaRTOS shared System I2C bus. */
#include <maia/boards/tab5_camera.h>
#include <maia/drivers/pi4ioe5v6408.h>
#include <maia/drivers/sc2356.h>

#define TAB5_EXPANDER1_ADDRESS 0x43U
#define CAM_RST_BIT (1U << 6U)
#define BUSY_ATTEMPTS 20U
/* Tab5 hardware (2026-12-16): the SC2356 can NACK the 0x0100 stream-on
 * write while latching it; the readback, not the write ACK, decides. */
#define STREAM_READBACK_NACK_ATTEMPTS 10U
#define RESET_SETTLE_MS 50U
#define SC2356_ADDRESS 0x36U
#define SC2356_SLEEP_MODE_REGISTER 0x0100U

static maia_i2c_bus_t *system_bus;

void maia_tab5_camera_bind(maia_i2c_bus_t *bus) {
    system_bus = bus;
}

static maia_i2c_result_t read_reg(maia_tab5_camera_delay_fn delay_ms, uint8_t reg,
                                  uint8_t *value) {
    maia_i2c_result_t r = MAIA_I2C_BUSY;
    for (unsigned attempt = 0; attempt < BUSY_ATTEMPTS && r == MAIA_I2C_BUSY; ++attempt) {
        if (attempt) delay_ms(1U);
        r = maia_i2c_bus_read8(system_bus, TAB5_EXPANDER1_ADDRESS, reg, value, 1U);
    }
    return r;
}

static maia_i2c_result_t write_reg(maia_tab5_camera_delay_fn delay_ms, uint8_t reg,
                                   uint8_t value) {
    maia_i2c_result_t r = MAIA_I2C_BUSY;
    for (unsigned attempt = 0; attempt < BUSY_ATTEMPTS && r == MAIA_I2C_BUSY; ++attempt) {
        if (attempt) delay_ms(1U);
        r = maia_i2c_bus_write8(system_bus, TAB5_EXPANDER1_ADDRESS, reg, value);
    }
    return r;
}

static maia_i2c_result_t set_bit(maia_tab5_camera_delay_fn delay_ms, uint8_t reg,
                                 int high, uint8_t *changed) {
    uint8_t value;
    maia_i2c_result_t r = read_reg(delay_ms, reg, &value);
    if (r != MAIA_I2C_OK) return r;
    uint8_t desired = high ? (uint8_t)(value | CAM_RST_BIT)
                           : (uint8_t)(value & (uint8_t)~CAM_RST_BIT);
    if (desired == value) return MAIA_I2C_OK;
    *changed = 1U;
    r = write_reg(delay_ms, reg, desired);
    if (r != MAIA_I2C_OK) return r;
    r = read_reg(delay_ms, reg, &value);
    if (r != MAIA_I2C_OK) return r;
    return value == desired ? MAIA_I2C_OK : MAIA_I2C_VERIFY;
}

maia_tab5_camera_result_t maia_tab5_camera_probe(maia_tab5_camera_delay_fn delay_ms,
                                                 maia_tab5_camera_probe_report_t *report) {
    if (!report) return MAIA_TAB5_CAMERA_INVALID;
    report->stage = MAIA_TAB5_CAMERA_STAGE_NONE;
    report->bus_error = MAIA_I2C_INVALID;
    report->reset_changed = 0U;
    report->id_valid = 0U;
    report->chip_id = 0U;
    if (!system_bus || !delay_ms) return MAIA_TAB5_CAMERA_INVALID;

    /* Same register order as the BSP: pull select/enable, latch, high-Z, dir. */
    static const struct { uint8_t reg; uint8_t high; } steps[] = {
        {MAIA_PI4IO_PULL_SELECT, 1U}, {MAIA_PI4IO_PULL_ENABLE, 1U},
        {MAIA_PI4IO_OUTPUT, 1U}, {MAIA_PI4IO_HIGH_Z, 0U},
        {MAIA_PI4IO_DIRECTION, 1U}};
    report->stage = MAIA_TAB5_CAMERA_STAGE_RESET_CONFIG;
    for (unsigned i = 0; i < sizeof(steps) / sizeof(steps[0]); ++i) {
        maia_i2c_result_t r = set_bit(delay_ms, steps[i].reg, steps[i].high,
                                      &report->reset_changed);
        if (r != MAIA_I2C_OK) {
            report->bus_error = r;
            return MAIA_TAB5_CAMERA_BUS_ERROR;
        }
    }
    if (report->reset_changed) delay_ms(RESET_SETTLE_MS);
    report->stage = MAIA_TAB5_CAMERA_STAGE_RESET_SETTLED;

    uint16_t id = 0U;
    maia_i2c_result_t r = MAIA_I2C_BUSY;
    for (unsigned attempt = 0; attempt < BUSY_ATTEMPTS && r == MAIA_I2C_BUSY; ++attempt) {
        if (attempt) delay_ms(1U);
        r = maia_sc2356_probe(system_bus, &id);
    }
    report->bus_error = r;
    if (r != MAIA_I2C_OK && r != MAIA_I2C_VERIFY) return MAIA_TAB5_CAMERA_BUS_ERROR;
    report->stage = MAIA_TAB5_CAMERA_STAGE_ID_READ;
    report->id_valid = 1U;
    report->chip_id = id;
    return r == MAIA_I2C_OK ? MAIA_TAB5_CAMERA_OK : MAIA_TAB5_CAMERA_ID_MISMATCH;
}

maia_i2c_result_t maia_tab5_camera_apply_raw8_1280x720_30fps(
    uint16_t *writes_completed) {
    return maia_sc2356_apply_raw8_1280x720_30fps(system_bus, writes_completed);
}

typedef struct {
    uint8_t reg;
    uint8_t expected;
} tab5_camera_expander_check_t;

static maia_tab5_camera_standby_result_t verify_cam_rst_state(
    maia_tab5_camera_delay_fn delay_ms,
    maia_tab5_camera_standby_report_t *report,
    maia_tab5_camera_standby_stage_t stage) {
    static const tab5_camera_expander_check_t checks[] = {
        {MAIA_PI4IO_PULL_SELECT, 1U},
        {MAIA_PI4IO_PULL_ENABLE, 1U},
        {MAIA_PI4IO_OUTPUT, 1U},
        {MAIA_PI4IO_HIGH_Z, 0U},
        {MAIA_PI4IO_DIRECTION, 1U}
    };
    report->stage = stage;
    for (unsigned i = 0U; i < sizeof(checks) / sizeof(checks[0]); ++i) {
        uint8_t value = 0U;
        maia_i2c_result_t result = read_reg(delay_ms, checks[i].reg, &value);
        if (result != MAIA_I2C_OK) {
            report->bus_error = result;
            return MAIA_TAB5_CAMERA_STANDBY_BUS_ERROR;
        }
        if (((value >> 6U) & 1U) != checks[i].expected) {
            report->bus_error = MAIA_I2C_VERIFY;
            report->mismatch_register = checks[i].reg;
            report->expected = checks[i].expected;
            report->observed = (uint8_t)((value >> 6U) & 1U);
            return MAIA_TAB5_CAMERA_STANDBY_RESET_STATE;
        }
    }
    return MAIA_TAB5_CAMERA_STANDBY_OK;
}

static maia_i2c_result_t read_sensor_reg(maia_tab5_camera_delay_fn delay_ms,
                                        uint16_t reg, uint8_t *value) {
    maia_i2c_result_t result = MAIA_I2C_BUSY;
    for (unsigned attempt = 0U;
         attempt < BUSY_ATTEMPTS && result == MAIA_I2C_BUSY; ++attempt) {
        if (attempt != 0U) delay_ms(1U);
        result = maia_i2c_bus_read16_repeated(system_bus, SC2356_ADDRESS,
                                              reg, value);
    }
    return result;
}

static maia_i2c_result_t probe_sensor(maia_tab5_camera_delay_fn delay_ms,
                                      uint16_t *chip_id) {
    maia_i2c_result_t result = MAIA_I2C_BUSY;
    for (unsigned attempt = 0U;
         attempt < BUSY_ATTEMPTS && result == MAIA_I2C_BUSY; ++attempt) {
        if (attempt != 0U) delay_ms(1U);
        result = maia_sc2356_probe(system_bus, chip_id);
    }
    return result;
}

static maia_i2c_result_t write_sensor_reg(maia_tab5_camera_delay_fn delay_ms,
                                         uint16_t reg, uint8_t value) {
    maia_i2c_result_t result = MAIA_I2C_BUSY;
    for (unsigned attempt = 0U;
         attempt < BUSY_ATTEMPTS && result == MAIA_I2C_BUSY; ++attempt) {
        if (attempt != 0U) delay_ms(1U);
        result = maia_i2c_bus_write16(system_bus, SC2356_ADDRESS, reg, value);
    }
    return result;
}

/* Stream register semantics from Espressif esp_cam_sensor sc202cs.c,
 * revision 035775e81d911ebb6aee57e55fcb969c97331e54, Apache-2.0.
 * The native path retains only bounded I2C access and readback verification. */
maia_i2c_result_t maia_tab5_camera_stream_set(
    maia_tab5_camera_delay_fn delay_ms, int enabled) {
    if (!system_bus || !delay_ms || (enabled != 0 && enabled != 1)) {
        return MAIA_I2C_INVALID;
    }
    uint8_t expected = enabled ? 0x01U : 0x00U;
    maia_i2c_result_t written =
        write_sensor_reg(delay_ms, SC2356_SLEEP_MODE_REGISTER, expected);
    if (written != MAIA_I2C_OK && written != MAIA_I2C_NACK) return written;
    uint8_t observed = 0U;
    maia_i2c_result_t result = MAIA_I2C_NACK;
    for (unsigned attempt = 0U;
         attempt < STREAM_READBACK_NACK_ATTEMPTS && result == MAIA_I2C_NACK;
         ++attempt) {
        if (attempt != 0U) delay_ms(1U);
        result = read_sensor_reg(delay_ms, SC2356_SLEEP_MODE_REGISTER,
                                 &observed);
    }
    if (result == MAIA_I2C_OK && observed == expected) return MAIA_I2C_OK;
    if (written != MAIA_I2C_OK) return written;
    return result != MAIA_I2C_OK ? result : MAIA_I2C_VERIFY;
}

maia_i2c_result_t maia_tab5_camera_stream_get(
    maia_tab5_camera_delay_fn delay_ms, int *enabled) {
    if (!system_bus || !delay_ms || !enabled) return MAIA_I2C_INVALID;

    uint16_t chip_id = 0U;
    maia_i2c_result_t result = probe_sensor(delay_ms, &chip_id);
    if (result != MAIA_I2C_OK) return result;

    uint8_t observed = 0U;
    result = read_sensor_reg(delay_ms, SC2356_SLEEP_MODE_REGISTER, &observed);
    if (result != MAIA_I2C_OK) return result;
    if (observed > 1U) return MAIA_I2C_VERIFY;

    *enabled = (int)observed;
    return MAIA_I2C_OK;
}

static maia_tab5_camera_standby_result_t verify_sensor_reg(
    maia_tab5_camera_delay_fn delay_ms,
    maia_tab5_camera_standby_report_t *report,
    uint16_t reg, uint8_t expected) {
    uint8_t observed = 0U;
    maia_i2c_result_t result = read_sensor_reg(delay_ms, reg, &observed);
    if (result != MAIA_I2C_OK) {
        report->bus_error = result;
        return MAIA_TAB5_CAMERA_STANDBY_BUS_ERROR;
    }
    if (observed != expected) {
        report->bus_error = MAIA_I2C_VERIFY;
        report->mismatch_register = reg;
        report->expected = expected;
        report->observed = observed;
        return MAIA_TAB5_CAMERA_STANDBY_MODE_MISMATCH;
    }
    return MAIA_TAB5_CAMERA_STANDBY_OK;
}

maia_tab5_camera_standby_result_t maia_tab5_camera_standby_test(
    maia_tab5_camera_delay_fn delay_ms,
    maia_tab5_camera_standby_report_t *report) {
    if (!report) return MAIA_TAB5_CAMERA_STANDBY_INVALID;
    report->stage = MAIA_TAB5_CAMERA_STANDBY_STAGE_NONE;
    report->bus_error = MAIA_I2C_INVALID;
    report->chip_id = 0U;
    report->writes_completed = 0U;
    report->mismatch_register = 0U;
    report->mode_write_contentions = 0U;
    report->mode_write_lock_retries = 0U;
    report->mode_write_bus_lines = 0U;
    report->expected = 0U;
    report->observed = 0U;
    if (!system_bus || !delay_ms) return MAIA_TAB5_CAMERA_STANDBY_INVALID;

    maia_tab5_camera_standby_result_t result = verify_cam_rst_state(
        delay_ms, report, MAIA_TAB5_CAMERA_STANDBY_STAGE_RESET_BEFORE);
    if (result != MAIA_TAB5_CAMERA_STANDBY_OK) return result;

    report->stage = MAIA_TAB5_CAMERA_STANDBY_STAGE_ID;
    maia_i2c_result_t bus_result = probe_sensor(delay_ms, &report->chip_id);
    report->bus_error = bus_result;
    if (bus_result == MAIA_I2C_VERIFY) {
        return MAIA_TAB5_CAMERA_STANDBY_ID_MISMATCH;
    }
    if (bus_result != MAIA_I2C_OK) return MAIA_TAB5_CAMERA_STANDBY_BUS_ERROR;

    report->stage = MAIA_TAB5_CAMERA_STANDBY_STAGE_MODE_WRITE;
    uint32_t contentions_before = system_bus->contentions;
    uint32_t retries_before = system_bus->contention_retries;
    bus_result = maia_tab5_camera_apply_raw8_1280x720_30fps(
        &report->writes_completed);
    report->mode_write_contentions =
        system_bus->contentions - contentions_before;
    report->mode_write_lock_retries =
        system_bus->contention_retries - retries_before;
    if (system_bus->lines != NULL) {
        report->mode_write_bus_lines =
            (uint8_t)(system_bus->lines->sample(system_bus->lines->context) &
                      MAIA_I2C_BOTH);
    }
    report->bus_error = bus_result;
    if (bus_result != MAIA_I2C_OK) return MAIA_TAB5_CAMERA_STANDBY_BUS_ERROR;

    report->stage = MAIA_TAB5_CAMERA_STANDBY_STAGE_MODE_READBACK;
    static const struct {
        uint16_t reg;
        uint8_t expected;
    } mode_checks[] = {
        {SC2356_SLEEP_MODE_REGISTER, 0x00U},
        {0x3031U, 0x08U},
        {0x3208U, 0x05U}, {0x3209U, 0x00U},
        {0x320aU, 0x02U}, {0x320bU, 0xd0U}
    };
    for (unsigned i = 0U; i < sizeof(mode_checks) / sizeof(mode_checks[0]); ++i) {
        result = verify_sensor_reg(delay_ms, report, mode_checks[i].reg,
                                   mode_checks[i].expected);
        if (result != MAIA_TAB5_CAMERA_STANDBY_OK) return result;
    }

    result = verify_cam_rst_state(
        delay_ms, report, MAIA_TAB5_CAMERA_STANDBY_STAGE_RESET_AFTER);
    if (result != MAIA_TAB5_CAMERA_STANDBY_OK) return result;
    report->stage = MAIA_TAB5_CAMERA_STANDBY_STAGE_COMPLETE;
    report->bus_error = MAIA_I2C_OK;
    return MAIA_TAB5_CAMERA_STANDBY_OK;
}
