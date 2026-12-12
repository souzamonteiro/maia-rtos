#include <maia/arch/irq.h>
#include <maia/console.h>
#include <maia/kernel.h>

#include "mipi_owner_runtime_internal.h"

#ifdef MAIA_DIAGNOSTIC_CAMERA_CSI_ACCESS
#include <maia/services/lcd_output.h>
#include "lcd_async.h"
#endif

#ifdef MAIA_DIAGNOSTIC_CAMERA_IRQ_OWNERSHIP
int maia_camera_irq_ownership_probe(uint32_t *line, uint32_t *signal,
                                    uint32_t *callbacks);
#endif
#ifdef MAIA_DIAGNOSTIC_CAMERA_IRQ_EVENT
int maia_camera_irq_event_probe(uint32_t *line, uint32_t *intstatus,
                                uint32_t *channel_status,
                                uint32_t *status_enable,
                                uint32_t *signal,
                                uint32_t *callback_intstatus,
                                uint32_t *callback_channel_status,
                                uint32_t *callbacks, uint32_t *matched,
                                uint32_t *source, uint32_t *destination,
                                uint32_t *preflight_failures,
                                uint32_t *config_mask,
                                uint32_t config_values[11],
                                uint32_t *stage,
                                uint32_t *effect_started);
#endif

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

#ifdef MAIA_DIAGNOSTIC_CAMERA_CSI_ACCESS
static int camera_probe_lcd_running(const maia_lcd_output_stats_t *stats) {
    return stats->frames != 0U && stats->errors == 0U &&
           stats->timeouts == 0U && stats->stop_requested == 0U &&
           stats->stopped == 0U;
}

static void camera_probe_log_lcd_fault(void) {
    maia_lcd_async_report_t lcd = {0};
    uintptr_t irq = maia_arch_irq_save();
    maia_lcd_async_report(&lcd);
    maia_arch_irq_restore(irq);

    maia_console_puts("[CAMERA_CSI_LCD] irqs=");
    print_hex32(lcd.irqs);
    maia_console_puts(" spurious=");
    print_hex32(lcd.spurious);
    maia_console_puts(" dma=");
    print_hex32(lcd.last.channel_status);
    maia_console_puts(" common=");
    print_hex32(lcd.last.common_status);
    maia_console_puts(" bridge=");
    print_hex32(lcd.last.bridge_status);
    maia_console_puts(" dsi0=");
    print_hex32(lcd.last.observation.error0);
    maia_console_puts(" dsi1=");
    print_hex32(lcd.last.observation.error1);
    maia_console_puts(" cleanup=");
    print_hex32((uint32_t)lcd.last.recovery_result);
    maia_console_puts("\n");
}

static void camera_csi_access_probe(void) {
    const maia_esp32p4_mipi_owner_id_t camera = MAIA_ESP32P4_MIPI_OWNER_CAMERA;
    maia_esp32p4_camera_preflight_report_t preflight = {0};
    maia_esp32p4_camera_csi_report_t report = {0};
    maia_esp32p4_mipi_owner_result_t claim = MAIA_ESP32P4_MIPI_OWNER_STATE;
    maia_esp32p4_mipi_owner_result_t access = MAIA_ESP32P4_MIPI_OWNER_STATE;
    maia_esp32p4_mipi_owner_result_t finish = MAIA_ESP32P4_MIPI_OWNER_STATE;
    maia_lcd_output_stats_t before = {0};
    maia_lcd_output_stats_t after = {0};
    maia_task_delay_ticks(2000U);
    int lcd_before = maia_lcd_output_stats(&before) == MAIA_OK &&
                     camera_probe_lcd_running(&before);
    if (lcd_before) {
        claim = maia_esp32p4_mipi_owner_camera_reserve_parked(&preflight);
    }
    if (claim == MAIA_ESP32P4_MIPI_OWNER_OK) {
        access = maia_esp32p4_mipi_owner_camera_prepare_csi(&report);
        if (access == MAIA_ESP32P4_MIPI_OWNER_OK) {
            finish = maia_esp32p4_mipi_owner_quarantine(camera);
            maia_task_delay_ticks(5000U);
        } else if (report.stage == MAIA_ESP32P4_CAMERA_CSI_NOT_STARTED) {
            finish = maia_esp32p4_mipi_owner_cancel(camera);
        }
    }
    int lcd_after = maia_lcd_output_stats(&after) == MAIA_OK &&
                    camera_probe_lcd_running(&after) &&
                    after.frames > before.frames;
    maia_console_puts("[CAMERA_CSI_DPHY] claim=");
    print_result(claim);
    maia_console_puts(" access=");
    print_result(access);
    maia_console_puts(" finish=");
    print_result(finish);
    maia_console_puts(" preflight=");
    print_hex32(preflight.failure_flags);
    maia_console_puts(" stage=");
    print_hex32((uint32_t)report.stage);
    maia_console_puts(" host_version=");
    print_hex32(report.host_version);
    maia_console_puts(" dphy_test_dout=");
    print_hex32(report.dphy_test_dout);
    maia_console_puts(" lcd_frames_before=");
    print_hex32(before.frames);
    maia_console_puts(" lcd_frames_after=");
    print_hex32(after.frames);
    maia_console_puts(" lcd_errors=");
    print_hex32(after.errors);
    maia_console_puts(" lcd_timeouts=");
    print_hex32(after.timeouts);
    maia_console_puts(" lcd_stopped=");
    print_hex32(after.stopped);
    maia_console_puts("\n");
    if (!lcd_before || !lcd_after) {
        camera_probe_log_lcd_fault();
    }
    maia_console_puts(lcd_before && lcd_after &&
                              access == MAIA_ESP32P4_MIPI_OWNER_OK &&
                              finish == MAIA_ESP32P4_MIPI_OWNER_OK
                          ? "MAIA_CAMERA_CSI_DPHY_CONFIG_PASS\n"
                          : "MAIA_CAMERA_CSI_DPHY_CONFIG_FAIL\n");
}
#endif

void maia_camera_owner_preflight_task(void *arg) {
    (void)arg;
#ifdef MAIA_DIAGNOSTIC_CAMERA_CSI_ACCESS
    camera_csi_access_probe();
#else
    maia_esp32p4_camera_preflight_report_t report = {0};
    maia_esp32p4_mipi_owner_result_t claim =
        maia_esp32p4_mipi_owner_camera_reserve_parked(&report);
#ifdef MAIA_DIAGNOSTIC_CAMERA_IRQ_OWNERSHIP
    uint32_t irq_line = 0U;
    uint32_t irq_signal = 0U;
    uint32_t irq_callbacks = 0U;
    maia_esp32p4_mipi_owner_result_t quarantine =
        MAIA_ESP32P4_MIPI_OWNER_STATE;
    int irq_probe =
        claim == MAIA_ESP32P4_MIPI_OWNER_OK
            ? maia_camera_irq_ownership_probe(
                  &irq_line, &irq_signal, &irq_callbacks)
            : 0;
#ifdef MAIA_DIAGNOSTIC_CAMERA_IRQ_EVENT
    uint32_t event_line = 0U;
    uint32_t event_intstatus = 0U;
    uint32_t event_channel_status = 0U;
    uint32_t event_status_enable = 0U;
    uint32_t event_signal = 0U;
    uint32_t event_callback_intstatus = 0U;
    uint32_t event_callback_channel_status = 0U;
    uint32_t event_callbacks = 0U;
    uint32_t event_matched = 0U;
    uint32_t event_source = 0U;
    uint32_t event_destination = 0U;
    uint32_t event_preflight_failures = 0U;
    uint32_t event_config_mask = 0U;
    uint32_t event_config_values[11] = {0U};
    uint32_t event_stage = 0U;
    uint32_t event_effect_started = 0U;
    int irq_event_probe = 0;
    irq_event_probe =
        claim == MAIA_ESP32P4_MIPI_OWNER_OK && irq_probe
            ? maia_camera_irq_event_probe(
                  &event_line, &event_intstatus, &event_channel_status,
                  &event_status_enable, &event_signal,
                  &event_callback_intstatus, &event_callback_channel_status,
                  &event_callbacks, &event_matched, &event_source,
                  &event_destination, &event_preflight_failures,
                  &event_config_mask, event_config_values,
                  &event_stage, &event_effect_started)
            : 0;
#endif
    if (claim == MAIA_ESP32P4_MIPI_OWNER_OK &&
        (!irq_probe
#ifdef MAIA_DIAGNOSTIC_CAMERA_IRQ_EVENT
         || event_effect_started
#endif
         )) {
        quarantine = maia_esp32p4_mipi_owner_quarantine(
            MAIA_ESP32P4_MIPI_OWNER_CAMERA);
    }
#endif
    maia_esp32p4_mipi_owner_result_t cancel =
        claim == MAIA_ESP32P4_MIPI_OWNER_OK
#ifdef MAIA_DIAGNOSTIC_CAMERA_IRQ_OWNERSHIP
            && irq_probe
#endif
#ifdef MAIA_DIAGNOSTIC_CAMERA_IRQ_EVENT
            && !event_effect_started
#endif
            ? maia_esp32p4_mipi_owner_cancel(
                  MAIA_ESP32P4_MIPI_OWNER_CAMERA)
            : MAIA_ESP32P4_MIPI_OWNER_STATE;

    /* Let one-shot shell/SDMMC startup diagnostics finish before this report. */
    maia_task_delay_ticks(5000U);

    maia_console_puts("[CAMERA_OWNER_PREFLIGHT] claim=");
    print_result(claim);
    maia_console_puts(" cancel=");
    if (claim == MAIA_ESP32P4_MIPI_OWNER_OK) {
#ifdef MAIA_DIAGNOSTIC_CAMERA_IRQ_EVENT
        if (event_effect_started != 0U) {
            maia_console_puts("quarantined");
        } else
#endif
        {
        print_result(cancel);
        }
    } else {
        maia_console_puts("skipped");
    }
    maia_console_puts(" core=");
    maia_console_putc((char)('0' + maia_arch_core_id()));
    maia_console_puts(" reason=");
    print_hex32(report.failure_flags);
    maia_console_puts(" ch1_signal=");
    print_hex32(report.dma_ch1_signal);
#ifdef MAIA_DIAGNOSTIC_CAMERA_IRQ_EVENT
    maia_console_puts(" effect=");
    maia_console_puts(event_effect_started != 0U
                          ? "channel1-m2m-effect-boundary\n"
                          : "not-started\n");
#else
    maia_console_puts(" effect=not-started\n");
#endif

#ifdef MAIA_DIAGNOSTIC_CAMERA_IRQ_OWNERSHIP
    maia_console_puts("[CAMERA_IRQ_OWNERSHIP] line=");
    print_hex32(irq_line);
    maia_console_puts(" signal_before=");
    print_hex32(irq_signal);
    maia_console_puts(" callbacks=");
    print_hex32(irq_callbacks);
    maia_console_puts(" result=");
    maia_console_puts(irq_probe ? "PASS\n" : "FAIL\n");
    if (quarantine == MAIA_ESP32P4_MIPI_OWNER_OK) {
        maia_console_puts("[CAMERA_IRQ_OWNERSHIP] owner=quarantined-until-reset\n");
    }
#endif

    if (claim == MAIA_ESP32P4_MIPI_OWNER_OK &&
#ifdef MAIA_DIAGNOSTIC_CAMERA_IRQ_EVENT
        ((event_effect_started != 0U && quarantine == MAIA_ESP32P4_MIPI_OWNER_OK) ||
         (event_effect_started == 0U && irq_probe &&
          cancel == MAIA_ESP32P4_MIPI_OWNER_OK))) {
#else
        cancel == MAIA_ESP32P4_MIPI_OWNER_OK) {
#endif
        maia_console_puts("MAIA_CAMERA_OWNER_PREFLIGHT_PASS\n");
    } else {
        maia_console_puts("MAIA_CAMERA_OWNER_PREFLIGHT_FAIL\n");
    }
#ifdef MAIA_DIAGNOSTIC_CAMERA_IRQ_OWNERSHIP
    if (irq_probe &&
#ifdef MAIA_DIAGNOSTIC_CAMERA_IRQ_EVENT
        ((event_effect_started != 0U &&
          quarantine == MAIA_ESP32P4_MIPI_OWNER_OK) ||
         (event_effect_started == 0U &&
          cancel == MAIA_ESP32P4_MIPI_OWNER_OK))) {
#else
        cancel == MAIA_ESP32P4_MIPI_OWNER_OK) {
#endif
        maia_console_puts("MAIA_CAMERA_IRQ_OWNERSHIP_PASS\n");
    } else {
        maia_console_puts("MAIA_CAMERA_IRQ_OWNERSHIP_FAIL\n");
    }
#endif
#ifdef MAIA_DIAGNOSTIC_CAMERA_IRQ_EVENT
    maia_console_puts("[CAMERA_IRQ_EVENT] line=");
    print_hex32(event_line);
    maia_console_puts(" callbacks=");
    print_hex32(event_callbacks);
    maia_console_puts(" intstatus_after_callback=");
    print_hex32(event_intstatus);
    maia_console_puts(" irq_status=");
    print_hex32(event_channel_status);
    maia_console_puts(" callback_intstatus=");
    print_hex32(event_callback_intstatus);
    maia_console_puts(" callback_irq_status=");
    print_hex32(event_callback_channel_status);
    maia_console_puts(" status_enable=");
    print_hex32(event_status_enable);
    maia_console_puts(" signal=");
    print_hex32(event_signal);
    maia_console_puts(" bytes=");
    print_hex32(event_matched);
    maia_console_puts(" source=");
    print_hex32(event_source);
    maia_console_puts(" destination=");
    print_hex32(event_destination);
    maia_console_puts(" preflight=");
    print_hex32(event_preflight_failures);
    maia_console_puts(" config_mask=");
    print_hex32(event_config_mask);
    if (event_config_mask != 0U) {
        maia_console_puts(" config=");
        for (unsigned i = 0U; i < 11U; ++i) {
            if (i != 0U) maia_console_putc(',');
            print_hex32(event_config_values[i]);
        }
    }
    maia_console_puts(" stage=");
    print_hex32(event_stage);
    maia_console_puts(" effect_started=");
    print_hex32(event_effect_started);
    maia_console_puts(" result=");
    maia_console_puts(irq_event_probe ? "PASS\n" : "FAIL\n");
    if (irq_event_probe && event_effect_started != 0U &&
        quarantine == MAIA_ESP32P4_MIPI_OWNER_OK) {
        maia_console_puts("MAIA_CAMERA_IRQ_EVENT_PASS\n");
    } else {
        maia_console_puts("MAIA_CAMERA_IRQ_EVENT_FAIL\n");
    }
#endif
#endif
    maia_console_flush();
}
