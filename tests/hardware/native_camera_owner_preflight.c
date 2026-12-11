#include <maia/arch/irq.h>
#include <maia/console.h>
#include <maia/kernel.h>

#include "mipi_owner_runtime_internal.h"

static void print_result(maia_esp32p4_mipi_owner_result_t result) {
    if (result < 0) {
        maia_console_putc('-');
        maia_console_putc((char)('0' + (uint32_t)(-result)));
    } else {
        maia_console_putc((char)('0' + (uint32_t)result));
    }
}

static void print_hex32(uint32_t value) {
    static const char digits[] = "0123456789ABCDEF";
    maia_console_puts("0x");
    for (int shift = 28; shift >= 0; shift -= 4) {
        maia_console_putc(digits[(value >> (uint32_t)shift) & 0x0FU]);
    }
}

void maia_camera_owner_preflight_task(void *arg) {
    (void)arg;
    maia_esp32p4_camera_preflight_report_t report = {0};
    maia_esp32p4_mipi_owner_result_t claim =
        maia_esp32p4_mipi_owner_camera_reserve_parked(&report);
    maia_esp32p4_mipi_owner_result_t cancel =
        claim == MAIA_ESP32P4_MIPI_OWNER_OK
            ? maia_esp32p4_mipi_owner_cancel(
                  MAIA_ESP32P4_MIPI_OWNER_CAMERA)
            : MAIA_ESP32P4_MIPI_OWNER_STATE;

    /* Let one-shot shell/SDMMC startup diagnostics finish before this report. */
    maia_task_delay_ticks(5000U);

    maia_console_puts("[CAMERA_OWNER_PREFLIGHT] claim=");
    print_result(claim);
    maia_console_puts(" cancel=");
    if (claim == MAIA_ESP32P4_MIPI_OWNER_OK) {
        print_result(cancel);
    } else {
        maia_console_puts("skipped");
    }
    maia_console_puts(" core=");
    maia_console_putc((char)('0' + maia_arch_core_id()));
    maia_console_puts(" reason=");
    print_hex32(report.failure_flags);
    maia_console_puts(" ch1_signal=");
    print_hex32(report.dma_ch1_signal);
    maia_console_puts(" effect=not-started\n");

    if (claim == MAIA_ESP32P4_MIPI_OWNER_OK &&
        cancel == MAIA_ESP32P4_MIPI_OWNER_OK) {
        maia_console_puts("MAIA_CAMERA_OWNER_PREFLIGHT_PASS\n");
    } else {
        maia_console_puts("MAIA_CAMERA_OWNER_PREFLIGHT_FAIL\n");
    }
    maia_console_flush();
}
