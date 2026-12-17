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

/* Manually apply Espressif's SC202CS/SC2356 MIPI 1-lane RAW8 1280x720
 * 30-fps register sequence. Requires a powered, identified sensor with its
 * required 24 MHz input clock, out of hardware reset, and not streaming.
 * Writes the software-reset and standby entries in the source sequence; it
 * does not enable streaming, MCLK, CSI, or ISP. On failure, earlier writes
 * remain applied; writes_completed counts only transactions reported OK and
 * is set to zero before the first write. Retries only pre-transaction software
 * bus-lock contention (bounded to 20 one-tick waits per write); wire failures
 * are returned without retry. Core0 task context per bus contract. */
maia_i2c_result_t maia_sc2356_apply_raw8_1280x720_30fps(
    maia_i2c_bus_t *bus, uint16_t *writes_completed);

#ifdef __cplusplus
}
#endif
#endif
