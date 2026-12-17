#include <assert.h>
#include <stdint.h>

#include <maia/drivers/sc2356.h>

#define EXPECTED_WRITES 130U
#define EXPECTED_FNV1A64 UINT64_C(0x2e28d3cea2a39687)

static unsigned write_attempts;
static unsigned fail_at_attempt;
static unsigned stream_start_writes;
static uint16_t first_register;
static uint8_t first_value;
static uint16_t second_register;
static uint8_t second_value;
static uint16_t last_register;
static uint8_t last_value;
static uint64_t register_hash;

maia_i2c_result_t maia_i2c_bus_write16_retry_contention(
    maia_i2c_bus_t *bus, uint8_t address, uint16_t reg, uint8_t value,
    uint32_t retries, maia_i2c_wait_fn wait, void *context) {
    assert(retries == 20U && wait != NULL);
    (void)context;
    return maia_i2c_bus_write16(bus, address, reg, value);
}

void maia_task_delay_ticks(uint32_t ticks) {
    (void)ticks;
}

maia_i2c_result_t maia_i2c_bus_write16(maia_i2c_bus_t *bus, uint8_t address,
                                       uint16_t reg, uint8_t value) {
    assert(bus != NULL && address == 0x36U);
    ++write_attempts;
    if (write_attempts == 1U) {
        first_register = reg;
        first_value = value;
    } else if (write_attempts == 2U) {
        second_register = reg;
        second_value = value;
    }

    if (reg == 0x0100U && value == 0x01U) ++stream_start_writes;
    if (write_attempts == fail_at_attempt) return MAIA_I2C_BUSY;

    const uint8_t bytes[] = {
        (uint8_t)(reg >> 8U), (uint8_t)reg, value
    };
    for (unsigned i = 0U; i < sizeof(bytes); ++i) {
        register_hash ^= bytes[i];
        register_hash *= UINT64_C(1099511628211);
    }
    last_register = reg;
    last_value = value;
    return MAIA_I2C_OK;
}

static void reset_fixture(void) {
    write_attempts = 0U;
    fail_at_attempt = 0U;
    stream_start_writes = 0U;
    first_register = 0U;
    first_value = 0U;
    second_register = 0U;
    second_value = 0U;
    last_register = 0U;
    last_value = 0U;
    register_hash = UINT64_C(14695981039346656037);
}

int main(void) {
    maia_i2c_bus_t bus = {0};
    uint16_t writes_completed = 0xFFFFU;

    reset_fixture();
    assert(maia_sc2356_apply_raw8_1280x720_30fps(NULL, &writes_completed) ==
           MAIA_I2C_INVALID);
    assert(writes_completed == 0U && write_attempts == 0U);
    assert(maia_sc2356_apply_raw8_1280x720_30fps(&bus, NULL) == MAIA_I2C_INVALID);
    assert(write_attempts == 0U);

    writes_completed = 0U;
    assert(maia_sc2356_apply_raw8_1280x720_30fps(&bus, &writes_completed) ==
           MAIA_I2C_OK);
    assert(writes_completed == EXPECTED_WRITES && write_attempts == EXPECTED_WRITES);
    assert(first_register == 0x0103U && first_value == 0x01U);
    assert(second_register == 0x0100U && second_value == 0x00U);
    assert(last_register == 0x450dU && last_value == 0x61U);
    assert(stream_start_writes == 0U);
    assert(register_hash == EXPECTED_FNV1A64);

    reset_fixture();
    fail_at_attempt = 50U;
    writes_completed = 0xFFFFU;
    assert(maia_sc2356_apply_raw8_1280x720_30fps(&bus, &writes_completed) ==
           MAIA_I2C_BUSY);
    assert(write_attempts == fail_at_attempt && writes_completed == 49U);

    return 0;
}
