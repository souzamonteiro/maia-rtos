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
#define RESET_SETTLE_MS 50U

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
