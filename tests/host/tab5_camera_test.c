#include <assert.h>
#include <string.h>

#include <maia/boards/tab5_camera.h>
#include <maia/drivers/pi4ioe5v6408.h>

static maia_i2c_bus_t bus;
static uint8_t regs[0x10];
static uint8_t sensor_regs[0x10000];
static unsigned writes;
static unsigned delays[64];
static unsigned delay_count;
static unsigned busy_reads;
static unsigned busy_sensor_reads;
static unsigned nack_sensor_reads;
static int ignore_write_reg = -1;
static int fail_mode_write_at = -1;
static int sensor_read_mismatch_reg = -1;
static int nack_sensor;
static uint16_t sensor_id = 0xEB52U;
static unsigned sensor_reads;
static unsigned mode_writes;

maia_i2c_result_t maia_i2c_bus_write16_retry_contention(
    maia_i2c_bus_t *b, uint8_t address, uint16_t reg, uint8_t value,
    uint32_t retries, maia_i2c_wait_fn wait, void *context) {
    assert(retries == 20U && wait != NULL);
    (void)context;
    return maia_i2c_bus_write16(b, address, reg, value);
}

void maia_task_delay_ticks(uint32_t ticks) {
    (void)ticks;
}

maia_i2c_result_t maia_i2c_bus_read8(maia_i2c_bus_t *b, uint8_t address, uint8_t reg,
                                     uint8_t *out, uint32_t bytes) {
    assert(b == &bus && address == 0x43U && bytes == 1U && reg < sizeof(regs));
    if (busy_reads) {
        --busy_reads;
        return MAIA_I2C_BUSY;
    }
    *out = regs[reg];
    return MAIA_I2C_OK;
}

maia_i2c_result_t maia_i2c_bus_write8(maia_i2c_bus_t *b, uint8_t address, uint8_t reg,
                                      uint8_t value) {
    assert(b == &bus && address == 0x43U && reg < sizeof(regs));
    ++writes;
    if ((int)reg != ignore_write_reg) regs[reg] = value;
    return MAIA_I2C_OK;
}

maia_i2c_result_t maia_i2c_bus_read16_repeated(maia_i2c_bus_t *b, uint8_t address,
                                               uint16_t reg, uint8_t *value) {
    assert(b == &bus && address == 0x36U);
    /* Sensor must only be addressed once CAM_RST is fully released. */
    assert((regs[MAIA_PI4IO_DIRECTION] & 0x40U) && (regs[MAIA_PI4IO_OUTPUT] & 0x40U) &&
           !(regs[MAIA_PI4IO_HIGH_Z] & 0x40U));
    ++sensor_reads;
    if (busy_sensor_reads) {
        --busy_sensor_reads;
        return MAIA_I2C_BUSY;
    }
    if (nack_sensor) return MAIA_I2C_NACK;
    if (nack_sensor_reads) {
        --nack_sensor_reads;
        return MAIA_I2C_NACK;
    }
    if (reg == 0x3107U) *value = (uint8_t)(sensor_id >> 8U);
    else if (reg == 0x3108U) *value = (uint8_t)sensor_id;
    else if ((int)reg == sensor_read_mismatch_reg) *value = 0xFFU;
    else *value = sensor_regs[reg];
    return MAIA_I2C_OK;
}

maia_i2c_result_t maia_i2c_bus_write16(maia_i2c_bus_t *b, uint8_t address,
                                       uint16_t reg, uint8_t value) {
    assert(b == &bus && address == 0x36U && reg != 0xFFFFU);
    ++mode_writes;
    if ((int)mode_writes == fail_mode_write_at) return MAIA_I2C_NACK;
    sensor_regs[reg] = value;
    return MAIA_I2C_OK;
}

static void delay_ms(uint32_t ms) {
    assert(delay_count < sizeof(delays) / sizeof(delays[0]));
    delays[delay_count++] = ms;
}

static void reset(void) {
    memset(regs, 0, sizeof(regs));
    memset(sensor_regs, 0, sizeof(sensor_regs));
    writes = delay_count = busy_reads = busy_sensor_reads = sensor_reads =
        mode_writes = nack_sensor_reads = 0U;
    ignore_write_reg = -1;
    fail_mode_write_at = -1;
    sensor_read_mismatch_reg = -1;
    nack_sensor = 0;
    sensor_id = 0xEB52U;
}

static void set_expander_ready(void) {
    regs[MAIA_PI4IO_DIRECTION] |= 0x40U;
    regs[MAIA_PI4IO_OUTPUT] |= 0x40U;
    regs[MAIA_PI4IO_HIGH_Z] &= (uint8_t)~0x40U;
    regs[MAIA_PI4IO_PULL_ENABLE] |= 0x40U;
    regs[MAIA_PI4IO_PULL_SELECT] |= 0x40U;
}

int main(void) {
    maia_tab5_camera_probe_report_t report;
    assert(maia_tab5_camera_probe(delay_ms, NULL) == MAIA_TAB5_CAMERA_INVALID);
    assert(maia_tab5_camera_probe(delay_ms, &report) == MAIA_TAB5_CAMERA_INVALID);
    assert(report.stage == MAIA_TAB5_CAMERA_STAGE_NONE);
    int streaming = -1;
    assert(maia_tab5_camera_stream_get(delay_ms, &streaming) ==
           MAIA_I2C_INVALID);
    assert(streaming == -1);
    maia_tab5_camera_bind(&bus);
    assert(maia_tab5_camera_probe(NULL, &report) == MAIA_TAB5_CAMERA_INVALID);

    /* Expander POR-like state with unrelated bits set: only P6 changes. */
    reset();
    regs[MAIA_PI4IO_DIRECTION] = 0x2FU;
    regs[MAIA_PI4IO_OUTPUT] = 0x26U;
    regs[MAIA_PI4IO_HIGH_Z] = 0xFFU;
    regs[MAIA_PI4IO_PULL_ENABLE] = 0x3FU;
    regs[MAIA_PI4IO_PULL_SELECT] = 0x00U;
    assert(maia_tab5_camera_probe(delay_ms, &report) == MAIA_TAB5_CAMERA_OK);
    assert(report.stage == MAIA_TAB5_CAMERA_STAGE_ID_READ && report.id_valid &&
           report.chip_id == 0xEB52U && report.reset_changed);
    assert(regs[MAIA_PI4IO_DIRECTION] == 0x6FU && regs[MAIA_PI4IO_OUTPUT] == 0x66U &&
           regs[MAIA_PI4IO_HIGH_Z] == 0xBFU && regs[MAIA_PI4IO_PULL_ENABLE] == 0x7FU &&
           regs[MAIA_PI4IO_PULL_SELECT] == 0x40U);
    assert(writes == 5U && delay_count == 1U && delays[0] == 50U && sensor_reads == 2U);

    /* Already in the BSP state: no writes and no settle delay. */
    writes = delay_count = sensor_reads = 0U;
    assert(maia_tab5_camera_probe(delay_ms, &report) == MAIA_TAB5_CAMERA_OK);
    assert(!report.reset_changed && writes == 0U && delay_count == 0U);

    /* BUSY retries succeed with 1 ms pauses. */
    busy_reads = 2U;
    delay_count = 0U;
    assert(maia_tab5_camera_probe(delay_ms, &report) == MAIA_TAB5_CAMERA_OK);
    assert(delay_count == 2U && delays[0] == 1U && delays[1] == 1U);

    /* Readback mismatch stops before addressing the sensor. */
    reset();
    ignore_write_reg = MAIA_PI4IO_OUTPUT;
    assert(maia_tab5_camera_probe(delay_ms, &report) == MAIA_TAB5_CAMERA_BUS_ERROR);
    assert(report.stage == MAIA_TAB5_CAMERA_STAGE_RESET_CONFIG &&
           report.bus_error == MAIA_I2C_VERIFY && !report.id_valid && sensor_reads == 0U);

    /* Sensor NACK and wrong ID are reported distinctly. */
    reset();
    nack_sensor = 1;
    assert(maia_tab5_camera_probe(delay_ms, &report) == MAIA_TAB5_CAMERA_BUS_ERROR);
    assert(report.stage == MAIA_TAB5_CAMERA_STAGE_RESET_SETTLED &&
           report.bus_error == MAIA_I2C_NACK && !report.id_valid);
    reset();
    sensor_id = 0x1234U;
    assert(maia_tab5_camera_probe(delay_ms, &report) == MAIA_TAB5_CAMERA_ID_MISMATCH);
    assert(report.id_valid && report.chip_id == 0x1234U &&
           report.bus_error == MAIA_I2C_VERIFY);

    reset();
    maia_tab5_camera_bind(&bus);
    uint16_t mode_writes_completed = 0U;
    assert(maia_tab5_camera_apply_raw8_1280x720_30fps(&mode_writes_completed) ==
           MAIA_I2C_OK);
    assert(mode_writes_completed == 130U && mode_writes == 130U);

    reset();
    set_expander_ready();
    maia_tab5_camera_standby_report_t standby_report;
    assert(maia_tab5_camera_standby_test(delay_ms, &standby_report) ==
           MAIA_TAB5_CAMERA_STANDBY_OK);
    assert(standby_report.stage == MAIA_TAB5_CAMERA_STANDBY_STAGE_COMPLETE &&
           standby_report.chip_id == 0xEB52U &&
           standby_report.writes_completed == 130U &&
           sensor_regs[0x0100U] == 0x00U &&
           sensor_regs[0x3031U] == 0x08U &&
           sensor_regs[0x3208U] == 0x05U &&
           sensor_regs[0x3209U] == 0x00U &&
           sensor_regs[0x320aU] == 0x02U &&
           sensor_regs[0x320bU] == 0xd0U);
    assert(writes == 0U && mode_writes == 130U &&
           standby_report.mode_write_contentions == 0U &&
           standby_report.mode_write_lock_retries == 0U &&
           standby_report.mode_write_bus_lines == 0U);
    assert(maia_tab5_camera_stream_set(delay_ms, 1) == MAIA_I2C_OK);
    assert(sensor_regs[0x0100U] == 0x01U && mode_writes == 131U);
    assert(maia_tab5_camera_stream_set(delay_ms, 0) == MAIA_I2C_OK);
    assert(sensor_regs[0x0100U] == 0x00U && mode_writes == 132U);
    assert(maia_tab5_camera_stream_set(delay_ms, 2) == MAIA_I2C_INVALID);
    sensor_read_mismatch_reg = 0x0100;
    assert(maia_tab5_camera_stream_set(delay_ms, 1) == MAIA_I2C_VERIFY);

    reset();
    set_expander_ready();
    streaming = -1;
    assert(maia_tab5_camera_stream_get(delay_ms, &streaming) == MAIA_I2C_OK);
    assert(streaming == 0 && sensor_reads == 3U && mode_writes == 0U &&
           writes == 0U);
    sensor_regs[0x0100U] = 1U;
    assert(maia_tab5_camera_stream_get(delay_ms, &streaming) == MAIA_I2C_OK);
    assert(streaming == 1 && mode_writes == 0U && writes == 0U);
    sensor_regs[0x0100U] = 2U;
    streaming = -1;
    assert(maia_tab5_camera_stream_get(delay_ms, &streaming) == MAIA_I2C_VERIFY);
    assert(streaming == -1 && mode_writes == 0U && writes == 0U);

    reset();
    set_expander_ready();
    streaming = -1;
    sensor_id = 0x1234U;
    assert(maia_tab5_camera_stream_get(delay_ms, &streaming) ==
           MAIA_I2C_VERIFY);
    assert(streaming == -1 && sensor_reads == 2U && mode_writes == 0U &&
           writes == 0U);

    reset();
    set_expander_ready();
    streaming = -1;
    busy_sensor_reads = 2U;
    assert(maia_tab5_camera_stream_get(delay_ms, &streaming) == MAIA_I2C_OK);
    assert(streaming == 0 && busy_sensor_reads == 0U && delay_count == 2U &&
           mode_writes == 0U && writes == 0U);

    reset();
    set_expander_ready();
    streaming = -1;
    nack_sensor = 1;
    assert(maia_tab5_camera_stream_get(delay_ms, &streaming) == MAIA_I2C_NACK);
    assert(streaming == -1 && mode_writes == 0U && writes == 0U);

    reset();
    set_expander_ready();
    regs[MAIA_PI4IO_OUTPUT] &= (uint8_t)~0x40U;
    assert(maia_tab5_camera_standby_test(delay_ms, &standby_report) ==
           MAIA_TAB5_CAMERA_STANDBY_RESET_STATE);
    assert(standby_report.stage == MAIA_TAB5_CAMERA_STANDBY_STAGE_RESET_BEFORE &&
           standby_report.mismatch_register == MAIA_PI4IO_OUTPUT &&
           sensor_reads == 0U && mode_writes == 0U && writes == 0U);

    reset();
    set_expander_ready();
    sensor_id = 0x1234U;
    assert(maia_tab5_camera_standby_test(delay_ms, &standby_report) ==
           MAIA_TAB5_CAMERA_STANDBY_ID_MISMATCH);
    assert(standby_report.chip_id == 0x1234U && mode_writes == 0U &&
           writes == 0U);

    reset();
    set_expander_ready();
    fail_mode_write_at = 4;
    assert(maia_tab5_camera_standby_test(delay_ms, &standby_report) ==
           MAIA_TAB5_CAMERA_STANDBY_BUS_ERROR);
    assert(standby_report.stage == MAIA_TAB5_CAMERA_STANDBY_STAGE_MODE_WRITE &&
           standby_report.bus_error == MAIA_I2C_NACK &&
           standby_report.writes_completed == 3U && mode_writes == 4U &&
           writes == 0U);

    reset();
    set_expander_ready();
    fail_mode_write_at = 1;
    assert(maia_tab5_camera_stream_set(delay_ms, 1) == MAIA_I2C_NACK);
    assert(sensor_regs[0x0100U] == 0x00U && sensor_reads == 1U &&
           mode_writes == 1U);

    /* A NACKed write that the sensor latched is accepted by readback. */
    reset();
    set_expander_ready();
    fail_mode_write_at = 1;
    sensor_regs[0x0100U] = 0x01U;
    assert(maia_tab5_camera_stream_set(delay_ms, 1) == MAIA_I2C_OK);
    assert(sensor_reads == 1U && mode_writes == 1U);

    /* Stream-on readback tolerates bounded transient NACKs, not persistent. */
    reset();
    set_expander_ready();
    nack_sensor_reads = 3U;
    assert(maia_tab5_camera_stream_set(delay_ms, 1) == MAIA_I2C_OK);
    assert(sensor_regs[0x0100U] == 0x01U && sensor_reads == 4U &&
           delay_count == 3U);
    reset();
    set_expander_ready();
    nack_sensor_reads = 10U;
    assert(maia_tab5_camera_stream_set(delay_ms, 1) == MAIA_I2C_NACK);
    assert(sensor_reads == 10U && mode_writes == 1U);

    reset();
    set_expander_ready();
    sensor_read_mismatch_reg = 0x3208;
    assert(maia_tab5_camera_standby_test(delay_ms, &standby_report) ==
           MAIA_TAB5_CAMERA_STANDBY_MODE_MISMATCH);
    assert(standby_report.stage == MAIA_TAB5_CAMERA_STANDBY_STAGE_MODE_READBACK &&
           standby_report.mismatch_register == 0x3208U &&
           standby_report.expected == 0x05U &&
           standby_report.observed == 0xFFU && mode_writes == 130U &&
           writes == 0U);
    return 0;
}
