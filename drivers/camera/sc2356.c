#include <maia/drivers/sc2356.h>

#define SC2356_SCCB_ADDRESS 0x36U
#define SC2356_CHIP_ID_HIGH_REGISTER 0x3107U
#define SC2356_CHIP_ID_LOW_REGISTER 0x3108U
#define SC2356_EXPECTED_CHIP_ID 0xEB52U

maia_i2c_result_t maia_sc2356_probe(maia_i2c_bus_t *bus, uint16_t *chip_id) {
    if (bus == NULL || chip_id == NULL) return MAIA_I2C_INVALID;

    uint8_t high = 0U;
    uint8_t low = 0U;
    maia_i2c_result_t result = maia_i2c_bus_read16_repeated(
        bus, SC2356_SCCB_ADDRESS, SC2356_CHIP_ID_HIGH_REGISTER, &high);
    if (result != MAIA_I2C_OK) return result;

    result = maia_i2c_bus_read16_repeated(
        bus, SC2356_SCCB_ADDRESS, SC2356_CHIP_ID_LOW_REGISTER, &low);
    if (result != MAIA_I2C_OK) return result;

    uint16_t detected = (uint16_t)(((uint16_t)high << 8U) | low);
    *chip_id = detected;
    return detected == SC2356_EXPECTED_CHIP_ID ? MAIA_I2C_OK : MAIA_I2C_VERIFY;
}
