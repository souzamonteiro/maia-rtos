#ifndef MAIA_SOC_ESP32P4_RANDOM_H
#define MAIA_SOC_ESP32P4_RANDOM_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Return 32 bits from the ESP32-P4 hardware RNG register.
 *
 * Port of ESP-IDF v5.4.2 esp_random() for the P4: rate-limited reads of
 * WDEV_RND_REG mixed with the LP timer counter. The SAR ADC entropy source is
 * not enabled, so, as ESP-IDF documents for application runtime, the output
 * must be treated as pseudo-random and is not suitable for cryptographic keys.
 *
 * Thread safety: callable from tasks on either core; rate-limit state is per
 * hart. ISR: allowed but busy-waits up to (mem*sys*apb dividers)*5040 CPU
 * cycles; avoid in latency-critical ISRs. Never fails.
 */
uint32_t maia_esp32p4_random(void);

/**
 * @brief Fill @p buf with @p len bytes from maia_esp32p4_random().
 *
 * Error contract: a NULL @p buf with non-zero @p len is ignored.
 * Same thread/ISR constraints as maia_esp32p4_random().
 */
void maia_esp32p4_fill_random(void *buf, size_t len);

#ifdef __cplusplus
}
#endif

#endif
