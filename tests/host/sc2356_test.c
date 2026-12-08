#include <assert.h>
#include <maia/drivers/sc2356.h>

static unsigned reads;
static unsigned fail_at;
static uint16_t wrong_id;

maia_i2c_result_t maia_i2c_bus_read16_repeated(
    maia_i2c_bus_t *bus, uint8_t address, uint16_t reg, uint8_t *value) {
    assert(bus != NULL && address == 0x36U && value != NULL);
    ++reads;
    assert((reads == 1U && reg == 0x3107U) ||
           (reads == 2U && reg == 0x3108U));
    if (fail_at == reads) return MAIA_I2C_NACK;
    if (reads == 1U) *value = wrong_id == 0U ? 0xEBU : (uint8_t)(wrong_id >> 8U);
    else *value = wrong_id == 0U ? 0x52U : (uint8_t)wrong_id;
    return MAIA_I2C_OK;
}

int main(void) {
    maia_i2c_bus_t bus = {0};
    uint16_t id = 0x1234U;
    assert(maia_sc2356_probe(&bus, &id) == MAIA_I2C_OK);
    assert(id == 0xEB52U && reads == 2U);

    reads = 0U;
    fail_at = 2U;
    id = 0x1234U;
    assert(maia_sc2356_probe(&bus, &id) == MAIA_I2C_NACK);
    assert(id == 0x1234U && reads == 2U);

    reads = 0U;
    fail_at = 0U;
    wrong_id = 0x1234U;
    id = 0U;
    assert(maia_sc2356_probe(&bus, &id) == MAIA_I2C_VERIFY);
    assert(id == 0x1234U && reads == 2U);

    reads = 0U;
    id = 0xABCDU;
    assert(maia_sc2356_probe(NULL, &id) == MAIA_I2C_INVALID);
    assert(maia_sc2356_probe(&bus, NULL) == MAIA_I2C_INVALID);
    assert(id == 0xABCDU && reads == 0U);
}
