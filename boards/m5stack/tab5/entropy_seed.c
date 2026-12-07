/* Original MaiaRTOS (MIT). Tab5 binding of the SAR entropy route to the DRBG. */
#include <maia/boards/tab5_entropy.h>
#include <maia/soc/esp32p4_entropy.h>

static int sar_collect(void *context, uint8_t *buf, size_t len) {
    (void)context;
    maia_esp32p4_entropy_result_t result = maia_esp32p4_sar_entropy_fill(buf, len, NULL);
    return result == MAIA_ESP32P4_ENTROPY_OK ? 0 : -(int)result;
}

maia_entropy_result_t maia_tab5_entropy_seed(maia_entropy_seed_report_t *report) {
    static const maia_entropy_source_t source = {
        sar_collect, NULL, MAIA_ESP32P4_SAR_ENTROPY_MAX
    };
    return maia_entropy_seed(&source, report);
}
