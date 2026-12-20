#include <maia/arch/irq.h>
#include <maia/boards/tab5_audio.h>
#include <maia/boards/tab5_camera.h>
#include <maia/console.h>
#include <maia/kernel.h>

#include "mipi_owner_runtime_internal.h"

#ifdef MAIA_DIAGNOSTIC_CAMERA_RAW8_FRAME
#include "raw8_frame_plan.h"
#endif

#if defined(MAIA_DIAGNOSTIC_CAMERA_CSI_ACCESS) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_DPHY_READY) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_RAW8_FRAME) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_CLOCK_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_CLOCK_LANE_OFF_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_CONFIG_CLOCK_OFF_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_BOTH_CLOCKS_OFF_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_AND_PHY_CONFIG_CLOCKS_OFF_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_RESET_FIELD_PROBE)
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
#ifdef MAIA_DIAGNOSTIC_CAMERA_RAW8_FRAME
#ifdef MAIA_DIAGNOSTIC_CAMERA_ACTIVE_STOP
#define CAMERA_CAPTURE_SEQUENCE_COUNT 1U
#elif defined(MAIA_DIAGNOSTIC_CAMERA_MJPEG)
#define CAMERA_CAPTURE_SEQUENCE_COUNT MAIA_CAMERA_MJPEG_FRAMES
#else
#define CAMERA_CAPTURE_SEQUENCE_COUNT 2U
#endif
#ifdef MAIA_DIAGNOSTIC_CAMERA_MJPEG
void maia_camera_mjpeg_finish(void);
#endif
int maia_camera_raw8_capture_probe(
    maia_esp32p4_camera_csi_report_t *dphy_report,
    uint32_t *dma_intstatus_out, uint32_t *bytes_out, uint32_t *crc_out,
    uint32_t *range_out, uint32_t *stage_out, uint32_t *config_offset_out,
    uint32_t *config_expected_out, uint32_t *config_observed_out);
#endif

static void print_integer(int result) {
    if (result < 0) {
        maia_console_putc('-');
        maia_console_putc((char)('0' + (uint32_t)(-result)));
    } else {
        maia_console_putc((char)('0' + (uint32_t)result));
    }
}

static void print_result(maia_esp32p4_mipi_owner_result_t result) {
    print_integer((int)result);
}

#ifdef MAIA_DIAGNOSTIC_CAMERA_RESET_FIELD_PROBE
static void print_i2c_result(maia_i2c_result_t result) {
    print_integer((int)result);
}
#endif

static void print_hex32(uint32_t value) {
    static const char digits[] = "0123456789ABCDEF";
    maia_console_puts("0x");
    for (int shift = 28; shift >= 0; shift -= 4) {
        maia_console_putc(digits[(value >> (uint32_t)shift) & 0x0FU]);
    }
}

#if defined(MAIA_DIAGNOSTIC_CAMERA_CSI_ACCESS) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_DPHY_READY) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_RAW8_FRAME) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_CLOCK_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_CLOCK_LANE_OFF_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_CONFIG_CLOCK_OFF_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_BOTH_CLOCKS_OFF_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_AND_PHY_CONFIG_CLOCKS_OFF_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_RESET_FIELD_PROBE)
static int camera_probe_lcd_running(const maia_lcd_output_stats_t *stats) {
    return stats->frames != 0U && stats->errors == 0U &&
           stats->timeouts == 0U && stats->stop_requested == 0U &&
           stats->stopped == 0U;
}

#if defined(MAIA_DIAGNOSTIC_CAMERA_CSI_ACCESS) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_DPHY_READY) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_RAW8_FRAME) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_CLOCK_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_CLOCK_LANE_OFF_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_CONFIG_CLOCK_OFF_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_BOTH_CLOCKS_OFF_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_AND_PHY_CONFIG_CLOCKS_OFF_PROBE)
static void camera_probe_log(const char *tag, const char *message) {
    maia_console_puts(tag);
    maia_console_puts(message);
}
#endif

#if defined(MAIA_DIAGNOSTIC_CAMERA_CSI_ACCESS) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_DPHY_READY) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_RAW8_FRAME) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_CLOCK_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_CLOCK_LANE_OFF_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_CONFIG_CLOCK_OFF_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_BOTH_CLOCKS_OFF_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_AND_PHY_CONFIG_CLOCKS_OFF_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_RESET_FIELD_PROBE)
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
#endif

#ifdef MAIA_DIAGNOSTIC_CAMERA_RESET_FIELD_PROBE
static void camera_probe_delay_ms(uint32_t milliseconds);

static void camera_reset_field_print_parked(
    const char *source,
    const maia_esp32p4_camera_preflight_report_t *preflight) {
    maia_console_puts("[CAMERA_RESET_FIELD_PARKED] source=");
    maia_console_puts(source);
    maia_console_puts(" flags=");
    print_hex32(preflight->failure_flags);
    maia_console_puts(" sys=");
    print_hex32(preflight->sys_fields);
    maia_console_puts(" phy=");
    print_hex32(preflight->phy_fields);
    maia_console_puts(" isp=");
    print_hex32(preflight->isp_fields);
    maia_console_puts(" reset=");
    print_hex32(preflight->reset_fields);
    maia_console_puts(" norst=");
    print_hex32(preflight->norst_fields);
    maia_console_puts("\n");
}

static void camera_reset_field_probe(void) {
    const maia_esp32p4_mipi_owner_id_t camera =
        MAIA_ESP32P4_MIPI_OWNER_CAMERA;
    maia_esp32p4_camera_preflight_report_t preflight = {0};
    maia_esp32p4_camera_reset_probe_report_t reset = {0};
    maia_lcd_output_stats_t before = {0};
    maia_lcd_output_stats_t after = {0};
    maia_esp32p4_mipi_owner_result_t claim =
        MAIA_ESP32P4_MIPI_OWNER_STATE;
    maia_esp32p4_mipi_owner_result_t reset_result =
        MAIA_ESP32P4_MIPI_OWNER_STATE;
    maia_esp32p4_mipi_owner_result_t lease_result =
        MAIA_ESP32P4_MIPI_OWNER_STATE;
    maia_i2c_result_t stream_result = MAIA_I2C_INVALID;
    int streaming = -1;

    maia_task_delay_ticks(2000U);
    int lcd_before = maia_lcd_output_stats(&before) == MAIA_OK &&
                     camera_probe_lcd_running(&before);
    if (lcd_before) {
        claim = maia_esp32p4_mipi_owner_camera_reserve_parked(&preflight);
    }
    if (claim == MAIA_ESP32P4_MIPI_OWNER_OK) {
        stream_result =
            maia_tab5_camera_stream_get(camera_probe_delay_ms, &streaming);
        if (stream_result == MAIA_I2C_OK && streaming == 0) {
            reset_result =
                maia_esp32p4_mipi_owner_camera_reset_field_probe(&reset);
            lease_result = reset.lease_result;
        } else {
            lease_result = maia_esp32p4_mipi_owner_cancel(camera);
        }
    }

    maia_task_delay_ticks(120U);
    int lcd_after = maia_lcd_output_stats(&after) == MAIA_OK &&
                    camera_probe_lcd_running(&after) &&
                    after.frames > before.frames;
    uint32_t preflight_failures =
        preflight.failure_flags | reset.preflight.failure_flags;
    maia_console_puts("[CAMERA_RESET_FIELD] claim=");
    print_result(claim);
    maia_console_puts(" stream_result=");
    print_i2c_result(stream_result);
    maia_console_puts(" stream=");
    print_integer(streaming);
    maia_console_puts(" reset_result=");
    print_result(reset_result);
    maia_console_puts(" lease=");
    print_result(lease_result);
    maia_console_puts(" preflight=");
    print_hex32(preflight_failures);
    maia_console_puts(" stage=");
    print_hex32((uint32_t)reset.stage);
    maia_console_puts(" reset_before=");
    print_hex32(reset.reset_before);
    maia_console_puts(" release_readback=");
    print_hex32(reset.reset_release_readback);
    maia_console_puts(" restore_readback=");
    print_hex32(reset.reset_restore_readback);
    maia_console_puts(" write_attempted=");
    print_hex32(reset.write_attempted);
    maia_console_puts(" restore_verified=");
    print_hex32(reset.restore_verified);
    if (reset.write_attempted != 0U && reset.restore_verified == 0U) {
        maia_console_puts(" MAIA_CAMERA_RESET_FIELD_REBOOT_REQUIRED");
    }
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
    camera_reset_field_print_parked("reserve", &preflight);
    if (reset.stage != MAIA_ESP32P4_CAMERA_RESET_PROBE_STAGE_NONE) {
        camera_reset_field_print_parked("revalidate", &reset.preflight);
    }
    if (!lcd_before || !lcd_after) {
        camera_probe_log_lcd_fault();
    }
    maia_console_puts(
        lcd_before && lcd_after && claim == MAIA_ESP32P4_MIPI_OWNER_OK &&
                stream_result == MAIA_I2C_OK && streaming == 0 &&
                reset_result == MAIA_ESP32P4_MIPI_OWNER_OK &&
                lease_result == MAIA_ESP32P4_MIPI_OWNER_OK &&
                reset.stage == MAIA_ESP32P4_CAMERA_RESET_PROBE_STAGE_COMPLETE &&
                reset.write_attempted != 0U && reset.restore_verified != 0U
            ? "MAIA_CAMERA_RESET_FIELD_PASS\n"
            : "MAIA_CAMERA_RESET_FIELD_FAIL\n");
}
#endif

#ifdef MAIA_DIAGNOSTIC_CAMERA_CSI_ACCESS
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

#if defined(MAIA_DIAGNOSTIC_CAMERA_DPHY_READY) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_RAW8_FRAME) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_CLOCK_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_CLOCK_LANE_OFF_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_CONFIG_CLOCK_OFF_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_BOTH_CLOCKS_OFF_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_AND_PHY_CONFIG_CLOCKS_OFF_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_RESET_FIELD_PROBE)
static void camera_probe_delay_ms(uint32_t milliseconds) {
    maia_task_delay_ticks(milliseconds);
}
#endif

#if defined(MAIA_DIAGNOSTIC_CAMERA_DPHY_READY) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_RAW8_FRAME) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_CLOCK_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_CLOCK_LANE_OFF_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_CONFIG_CLOCK_OFF_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_BOTH_CLOCKS_OFF_PROBE) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_AND_PHY_CONFIG_CLOCKS_OFF_PROBE)
static void camera_mipi_probe(int probe_mode) {
    const int capture_frame = probe_mode == 6;
    const int bridge_clock_only = probe_mode == 1;
    const int bridge_clock_lane_off = probe_mode == 2;
    const int bridge_config_clock_off = probe_mode == 3;
    const int bridge_both_clocks_off = probe_mode == 4;
    const int bridge_and_phy_config_clocks_off = probe_mode == 5;
    const int host_access_only = bridge_clock_only || bridge_clock_lane_off ||
                                 bridge_config_clock_off ||
                                 bridge_both_clocks_off ||
                                 bridge_and_phy_config_clocks_off;
    const char *tag =
        capture_frame
            ? "[CAMERA_RAW8_FRAME] "
            : bridge_and_phy_config_clocks_off
            ? "[CAMERA_BRIDGE_AND_PHY_CONFIG_CLOCKS_OFF_PROBE] "
            : bridge_both_clocks_off
            ? "[CAMERA_BRIDGE_BOTH_CLOCKS_OFF_PROBE] "
            : bridge_config_clock_off
                  ? "[CAMERA_BRIDGE_CONFIG_CLOCK_OFF_PROBE] "
                  : bridge_clock_lane_off
                  ? "[CAMERA_BRIDGE_CLOCK_LANE_OFF_PROBE] "
                  : bridge_clock_only ? "[CAMERA_BRIDGE_CLOCK_PROBE] "
                                      : "[CAMERA_DPHY_READY] ";
    const maia_esp32p4_camera_csi_stage_t target_stage =
        bridge_and_phy_config_clocks_off
            ? MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_DPHY_HOST_VERSION_VERIFIED
            : bridge_both_clocks_off
            ? MAIA_ESP32P4_CAMERA_CSI_BRIDGE_BOTH_CLOCKS_OFF_PROBE_HOST_VERSION_VERIFIED
            : bridge_config_clock_off
                  ? MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CONFIG_CLOCK_OFF_PROBE_HOST_VERSION_VERIFIED
                  : bridge_clock_lane_off
                  ? MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_LANE_OFF_PROBE_HOST_VERSION_VERIFIED
                  : bridge_clock_only
                        ? MAIA_ESP32P4_CAMERA_CSI_BRIDGE_CLOCK_PROBE_HOST_VERSION_VERIFIED
                        : MAIA_ESP32P4_CAMERA_CSI_DPHY_STOPSTATE_WAIT;
    const maia_esp32p4_mipi_owner_id_t camera =
        MAIA_ESP32P4_MIPI_OWNER_CAMERA;
    maia_esp32p4_camera_preflight_report_t preflight = {0};
    maia_esp32p4_camera_csi_report_t dphy = {0};
    maia_tab5_camera_standby_report_t sensor = {0};
    maia_esp32p4_mipi_owner_result_t claim =
        MAIA_ESP32P4_MIPI_OWNER_STATE;
    maia_esp32p4_mipi_owner_result_t effect =
        MAIA_ESP32P4_MIPI_OWNER_STATE;
    maia_esp32p4_mipi_owner_result_t access =
        MAIA_ESP32P4_MIPI_OWNER_STATE;
    maia_esp32p4_mipi_owner_result_t finish =
        MAIA_ESP32P4_MIPI_OWNER_STATE;
    maia_tab5_camera_standby_result_t sensor_result =
        MAIA_TAB5_CAMERA_STANDBY_INVALID;
    maia_lcd_output_stats_t before = {0};
    maia_lcd_output_stats_t after = {0};
    unsigned audio_wait_ticks = 0U;
    int capture_attempted = 0;
    unsigned capture_count = 0U;
    int capture_sequence_ok = 0;
    uint32_t capture_dma_intstatus[CAMERA_CAPTURE_SEQUENCE_COUNT] = {0U};
    uint32_t capture_bytes[CAMERA_CAPTURE_SEQUENCE_COUNT] = {0U};
    uint32_t capture_crc[CAMERA_CAPTURE_SEQUENCE_COUNT] = {0U};
    uint32_t capture_range[CAMERA_CAPTURE_SEQUENCE_COUNT] = {0U};
    uint32_t capture_stage[CAMERA_CAPTURE_SEQUENCE_COUNT] = {0U};
    uint32_t capture_config_offset = 0U;
    uint32_t capture_config_expected = 0U;
    uint32_t capture_config_observed = 0U;
    camera_probe_log(tag, "waiting_audio_startup\n");
    while (!maia_tab5_audio_startup_complete() && audio_wait_ticks < 600U) {
        maia_task_delay_ticks(1U);
        ++audio_wait_ticks;
    }
    int audio_ready = maia_tab5_audio_startup_complete();
    camera_probe_log(tag, "audio_startup=");
    maia_console_puts(audio_ready ? "complete\n" : "timeout\n");
    int lcd_before = audio_ready &&
                     maia_lcd_output_stats(&before) == MAIA_OK &&
                     camera_probe_lcd_running(&before);
    if (audio_ready && (!capture_frame || lcd_before)) {
        claim = maia_esp32p4_mipi_owner_camera_reserve_parked(&preflight);
    }
    if (claim == MAIA_ESP32P4_MIPI_OWNER_OK) {
        effect = maia_esp32p4_mipi_owner_begin_effect(camera);
        if (effect == MAIA_ESP32P4_MIPI_OWNER_OK) {
            camera_probe_log(tag, "sensor_standby_begin\n");
            sensor_result =
                maia_tab5_camera_standby_test(camera_probe_delay_ms, &sensor);
            camera_probe_log(tag, "sensor_standby_returned\n");
            if (sensor_result == MAIA_TAB5_CAMERA_STANDBY_OK) {
                camera_probe_log(tag, host_access_only
                                      ? "host_access_setup_begin\n"
                                      : "dphy_setup_begin\n");
                access = MAIA_ESP32P4_MIPI_OWNER_OK;
                while (access == MAIA_ESP32P4_MIPI_OWNER_OK &&
                       dphy.stage != target_stage) {
                    camera_probe_log(tag, "setup_step_begin stage=");
                    print_hex32((uint32_t)dphy.stage);
                    maia_console_puts("\n");
                    if (bridge_clock_only) {
                        access =
                            maia_esp32p4_mipi_owner_camera_bridge_clock_probe_advance(
                                &dphy);
                    } else if (bridge_clock_lane_off) {
                        access =
                            maia_esp32p4_mipi_owner_camera_bridge_clock_lane_off_probe_advance(
                                &dphy);
                    } else if (bridge_config_clock_off) {
                        access =
                            maia_esp32p4_mipi_owner_camera_bridge_config_clock_off_probe_advance(
                                &dphy);
                    } else if (bridge_both_clocks_off) {
                        access =
                            maia_esp32p4_mipi_owner_camera_bridge_both_clocks_off_probe_advance(
                                &dphy);
                    } else if (bridge_and_phy_config_clocks_off) {
                        access =
                            maia_esp32p4_mipi_owner_camera_bridge_and_phy_config_clocks_off_probe_advance(
                                &dphy);
                    } else {
                        access =
                            maia_esp32p4_mipi_owner_camera_dphy_setup_advance(
                                &dphy);
                    }
                    camera_probe_log(tag, "setup_step_returned result=");
                    print_result(access);
                    maia_console_puts(" stage=");
                    print_hex32((uint32_t)dphy.stage);
                    maia_console_puts(" sys_clock=");
                    print_hex32(dphy.system_clock);
                    maia_console_puts(" sys_reset=");
                    print_hex32(dphy.system_reset);
                    maia_console_puts(" phy_clock=");
                    print_hex32(dphy.phy_clock);
                    if (bridge_clock_lane_off || bridge_config_clock_off ||
                        bridge_both_clocks_off ||
                        bridge_and_phy_config_clocks_off) {
                        maia_console_puts(" bridge_host_control=");
                        print_hex32(dphy.bridge_host_control);
                    }
                    maia_console_puts("\n");
                }
                camera_probe_log(tag, host_access_only
                                      ? "host_access_setup_returned\n"
                                      : "dphy_setup_returned\n");
                if (!host_access_only &&
                    access == MAIA_ESP32P4_MIPI_OWNER_OK) {
                    camera_probe_log(tag, "stopstate_wait_begin\n");
                    access =
                        maia_esp32p4_mipi_owner_camera_dphy_wait_stopstate(
                            &dphy);
                }
                if (capture_frame &&
                    access == MAIA_ESP32P4_MIPI_OWNER_OK) {
                    capture_attempted = 1;
                    capture_sequence_ok = 1;
                    for (unsigned frame = 0U;
                         frame < CAMERA_CAPTURE_SEQUENCE_COUNT; ++frame) {
                        camera_probe_log(tag, "capture_begin frame=");
                        print_hex32(frame);
                        maia_console_puts("\n");
                        int captured = maia_camera_raw8_capture_probe(
                            &dphy, &capture_dma_intstatus[frame],
                            &capture_bytes[frame], &capture_crc[frame],
                            &capture_range[frame], &capture_stage[frame],
                            &capture_config_offset, &capture_config_expected,
                            &capture_config_observed);
                        camera_probe_log(tag, "capture_returned frame=");
                        print_hex32(frame);
                        maia_console_puts(" result=");
                        print_result(captured
                                         ? MAIA_ESP32P4_MIPI_OWNER_OK
                                         : MAIA_ESP32P4_MIPI_OWNER_VERIFY);
                        maia_console_puts(" bytes=");
                        print_hex32(capture_bytes[frame]);
                        maia_console_puts(" crc32=");
                        print_hex32(capture_crc[frame]);
                        maia_console_puts(" raw_range=");
                        print_hex32(capture_range[frame]);
                        maia_console_puts(" stage=");
                        print_hex32(capture_stage[frame]);
                        maia_console_puts("\n");
                        if (!captured) {
                            capture_sequence_ok = 0;
                            access = MAIA_ESP32P4_MIPI_OWNER_VERIFY;
                            break;
                        }
                        ++capture_count;
                    }
#if defined(MAIA_DIAGNOSTIC_CAMERA_MJPEG) && \
    !defined(MAIA_DIAGNOSTIC_CAMERA_ACTIVE_STOP)
                    maia_camera_mjpeg_finish();
#endif
                }
                camera_probe_log(tag, "probe_returned\n");
                if (access == MAIA_ESP32P4_MIPI_OWNER_OK ||
                    capture_attempted) {
                    camera_probe_log(tag, "quarantine_begin\n");
                    finish = maia_esp32p4_mipi_owner_quarantine(camera);
                    camera_probe_log(tag, "quarantine_returned\n");
                }
            } else {
                camera_probe_log(tag, "quarantine_begin\n");
                finish = maia_esp32p4_mipi_owner_quarantine(camera);
                camera_probe_log(tag, "quarantine_returned\n");
            }
        } else {
            finish = maia_esp32p4_mipi_owner_cancel(camera);
        }
    }
    int lcd_after = 0;
    if (capture_frame) {
        for (unsigned tick = 0U; tick < 120U; ++tick) {
            if (maia_lcd_output_stats(&after) != MAIA_OK ||
                !camera_probe_lcd_running(&after) ||
                after.frames > before.frames) {
                break;
            }
            maia_task_delay_ticks(1U);
        }
        lcd_after = maia_lcd_output_stats(&after) == MAIA_OK &&
                    camera_probe_lcd_running(&after) &&
                    after.frames > before.frames;
    } else {
        maia_task_delay_ticks(1U);
        lcd_after = maia_lcd_output_stats(&after) == MAIA_OK &&
                    camera_probe_lcd_running(&after) &&
                    after.frames > before.frames;
    }
    camera_probe_log(tag, "claim=");
    print_result(claim);
    maia_console_puts(" effect=");
    print_result(effect);
    maia_console_puts(" audio_ready=");
    print_hex32((uint32_t)audio_ready);
    maia_console_puts(" audio_wait_ticks=");
    print_hex32(audio_wait_ticks);
    maia_console_puts(" sensor=");
    print_hex32((uint32_t)sensor_result);
    maia_console_puts(" sensor_stage=");
    print_hex32((uint32_t)sensor.stage);
    maia_console_puts(" sensor_id=");
    print_hex32(sensor.chip_id);
    maia_console_puts(" sensor_writes=");
    print_hex32(sensor.writes_completed);
    maia_console_puts(" sensor_mode_contentions=");
    print_hex32(sensor.mode_write_contentions);
    maia_console_puts(" sensor_mode_lock_retries=");
    print_hex32(sensor.mode_write_lock_retries);
    maia_console_puts(" sensor_mode_bus_lines=");
    print_hex32(sensor.mode_write_bus_lines);
    maia_console_puts(" sensor_bus_error=");
    print_hex32((uint32_t)sensor.bus_error);
    maia_console_puts(" sensor_mismatch=");
    print_hex32(sensor.mismatch_register);
    maia_console_puts(" sensor_expected=");
    print_hex32(sensor.expected);
    maia_console_puts(" sensor_observed=");
    print_hex32(sensor.observed);
    maia_console_puts(" access=");
    print_result(access);
    maia_console_puts(" finish=");
    print_result(finish);
    maia_console_puts(" preflight=");
    print_hex32(preflight.failure_flags);
    maia_console_puts(" stage=");
    print_hex32((uint32_t)dphy.stage);
    maia_console_puts(" host_version=");
    print_hex32(dphy.host_version);
    maia_console_puts(" lanes=");
    print_hex32(dphy.active_lanes);
    maia_console_puts(" stopstate=");
    print_hex32(dphy.dphy_stopstate);
    maia_console_puts(" elapsed_us=");
    print_hex32(dphy.dphy_elapsed_us);
    maia_console_puts(" polls=");
    print_hex32(dphy.dphy_poll_count);
    maia_console_puts(" lcd_frames_before=");
    print_hex32(before.frames);
    maia_console_puts(" lcd_frames_after=");
    print_hex32(after.frames);
    maia_console_puts(" lcd_errors=");
    print_hex32(after.errors);
    maia_console_puts(" lcd_timeouts=");
    print_hex32(after.timeouts);
    if (capture_frame) {
        unsigned last_capture =
            capture_count == 0U ? 0U : capture_count - 1U;
        maia_console_puts(" isp_inherited=");
        print_hex32(preflight.isp_fields);
        maia_console_puts(" dma_intstatus0=");
        print_hex32(capture_dma_intstatus[last_capture]);
        maia_console_puts(" bytes=");
        print_hex32(capture_bytes[last_capture]);
        maia_console_puts(" crc32=");
        print_hex32(capture_crc[last_capture]);
        maia_console_puts(" raw_range=");
        print_hex32(capture_range[last_capture]);
        maia_console_puts(" capture_stage=");
        print_hex32(capture_stage[last_capture]);
        maia_console_puts(" capture_count=");
        print_hex32(capture_count);
        maia_console_puts(" dma_config_offset=");
        print_hex32(capture_config_offset);
        maia_console_puts(" dma_config_expected=");
        print_hex32(capture_config_expected);
        maia_console_puts(" dma_config_observed=");
        print_hex32(capture_config_observed);
    }
    maia_console_puts("\n");
    if (!lcd_before || !lcd_after) {
        camera_probe_log_lcd_fault();
    }
#ifdef MAIA_DIAGNOSTIC_CAMERA_ACTIVE_STOP
    int passed = sensor_result == MAIA_TAB5_CAMERA_STANDBY_OK &&
                 access == MAIA_ESP32P4_MIPI_OWNER_OK &&
                 finish == MAIA_ESP32P4_MIPI_OWNER_OK && capture_frame &&
                 lcd_before && lcd_after && capture_sequence_ok &&
                 capture_count == 1U && capture_bytes[0] > 0U &&
                 capture_bytes[0] < MAIA_CAMERA_LCD_FRAME_BYTES;
#else
    int passed = sensor_result == MAIA_TAB5_CAMERA_STANDBY_OK &&
                 access == MAIA_ESP32P4_MIPI_OWNER_OK &&
                 finish == MAIA_ESP32P4_MIPI_OWNER_OK &&
                 (!capture_frame ||
                  (lcd_before && lcd_after &&
                   capture_sequence_ok &&
                   capture_count == CAMERA_CAPTURE_SEQUENCE_COUNT &&
                   capture_bytes[0] == MAIA_CAMERA_LCD_FRAME_BYTES &&
                   capture_bytes[1] == MAIA_CAMERA_LCD_FRAME_BYTES));
#endif
#ifdef MAIA_DIAGNOSTIC_CAMERA_ACTIVE_STOP
    maia_console_puts(passed ? "MAIA_CAMERA_ACTIVE_GDMA_STOP_PASS\n"
                             : "MAIA_CAMERA_ACTIVE_GDMA_STOP_FAIL\n");
#else
    if (passed) {
        maia_console_puts(
            bridge_and_phy_config_clocks_off
                ? "MAIA_CAMERA_BRIDGE_AND_PHY_CONFIG_CLOCKS_OFF_ACCESS_PASS\n"
                : bridge_both_clocks_off
                ? "MAIA_CAMERA_BRIDGE_BOTH_CLOCKS_OFF_ACCESS_PASS\n"
                : bridge_config_clock_off
                      ? "MAIA_CAMERA_BRIDGE_CONFIG_CLOCK_OFF_ACCESS_PASS\n"
                      : bridge_clock_lane_off
                      ? "MAIA_CAMERA_BRIDGE_CLOCK_LANE_OFF_PASS\n"
                      : bridge_clock_only
                            ? "MAIA_CAMERA_BRIDGE_CLOCK_ACCESS_PASS\n"
                            : capture_frame
                                  ? "MAIA_CAMERA_RAW8_FRAME_PASS\n"
                                  : "MAIA_CAMERA_DPHY_READY_PASS\n");
    } else {
        maia_console_puts(
            bridge_and_phy_config_clocks_off
                ? "MAIA_CAMERA_BRIDGE_AND_PHY_CONFIG_CLOCKS_OFF_ACCESS_FAIL\n"
                : bridge_both_clocks_off
                ? "MAIA_CAMERA_BRIDGE_BOTH_CLOCKS_OFF_ACCESS_FAIL\n"
                : bridge_config_clock_off
                      ? "MAIA_CAMERA_BRIDGE_CONFIG_CLOCK_OFF_ACCESS_FAIL\n"
                      : bridge_clock_lane_off
                      ? "MAIA_CAMERA_BRIDGE_CLOCK_LANE_OFF_FAIL\n"
                      : bridge_clock_only
                            ? "MAIA_CAMERA_BRIDGE_CLOCK_ACCESS_FAIL\n"
                            : capture_frame
                                  ? "MAIA_CAMERA_RAW8_FRAME_FAIL\n"
                                  : "MAIA_CAMERA_DPHY_READY_FAIL\n");
    }
#endif
}
#endif
#endif

void maia_camera_owner_preflight_task(void *arg) {
    (void)arg;
#ifdef MAIA_DIAGNOSTIC_CAMERA_RESET_FIELD_PROBE
    camera_reset_field_probe();
#elif defined(MAIA_DIAGNOSTIC_CAMERA_CSI_ACCESS)
    camera_csi_access_probe();
#elif defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_CLOCK_PROBE)
    camera_mipi_probe(1);
#elif defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_CLOCK_LANE_OFF_PROBE)
    camera_mipi_probe(2);
#elif defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_CONFIG_CLOCK_OFF_PROBE)
    camera_mipi_probe(3);
#elif defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_BOTH_CLOCKS_OFF_PROBE)
    camera_mipi_probe(4);
#elif defined(MAIA_DIAGNOSTIC_CAMERA_BRIDGE_AND_PHY_CONFIG_CLOCKS_OFF_PROBE)
    camera_mipi_probe(5);
#elif defined(MAIA_DIAGNOSTIC_CAMERA_DPHY_READY)
    camera_mipi_probe(0);
#elif defined(MAIA_DIAGNOSTIC_CAMERA_RAW8_FRAME)
    camera_mipi_probe(6);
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
