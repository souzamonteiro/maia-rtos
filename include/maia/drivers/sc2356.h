#ifndef MAIA_DRIVERS_SC2356_H
#define MAIA_DRIVERS_SC2356_H

#include <maia/services/i2c_bus.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Read-only identity probe for the Tab5 SC2356 / SC202CS sensor family.
 * The caller must provide an initialized system I2C bus and ensure the sensor
 * is powered, out of reset/power-down, and supplied with its required input
 * clock. This function performs no sensor writes or power sequencing.
 *
 * On bus errors, chip_id is unchanged. After both ID bytes are read, chip_id
 * receives the observed value; return MAIA_I2C_VERIFY if it is not 0xEB52.
 * Caller context is limited by maia_i2c_bus_read16_repeated().
 */
maia_i2c_result_t maia_sc2356_probe(maia_i2c_bus_t *bus, uint16_t *chip_id);

#ifdef __cplusplus
}
#endif
#endif
