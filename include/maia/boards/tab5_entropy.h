#ifndef MAIA_BOARDS_TAB5_ENTROPY_H
#define MAIA_BOARDS_TAB5_ENTROPY_H

/* Tab5 system DRBG seeding from the ESP32-P4 SAR ADC entropy route. */

#include <maia/services/entropy.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Seed the entropy service from maia_esp32p4_sar_entropy_fill() in 64-byte
 * collections (4 x ~1.2 ms with the global lock held).
 *
 * Boot-only, before the scheduler and core-1 launch, after PSRAM MPLL setup
 * (maia_display_init) and before any SAR ADC/REGI2C user starts. Must be
 * called at most once. @p report may be NULL. Returns the service result;
 * report->source_error holds -maia_esp32p4_entropy_result_t on source errors.
 */
maia_entropy_result_t maia_tab5_entropy_seed(maia_entropy_seed_report_t *report);

#ifdef __cplusplus
}
#endif

#endif
