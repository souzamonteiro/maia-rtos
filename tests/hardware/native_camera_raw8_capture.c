/* Native MaiaRTOS diagnostic port referencing Espressif ESP-IDF v5.4.2,
 * commit f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0 (Apache-2.0):
 * esp_cam_ctlr_csi.c, mipi_csi_ll.h, and dw_gdma_ll.h. No vendor runtime or
 * FreeRTOS compatibility code is linked. RAW8 geometry remains unqualified. */
#include <maia/boards/tab5_camera.h>
#include <maia/arch/irq.h>
#include <maia/console.h>
#include <maia/kernel.h>
#include <maia/services/lcd_output.h>
#include <maia/soc/esp32p4_regs.h>

#include "raw8_frame_plan.h"
#include "psram_dma_owner.h"
#include "mipi_owner_runtime_internal.h"

#define CAMERA_DMA_CHANNEL 1U
#define CAMERA_DMA_CHANNEL_BIT (1U << CAMERA_DMA_CHANNEL)
#define CAMERA_DMA_CHANNEL_STATE_MASK \
    (CAMERA_DMA_CHANNEL_BIT | (CAMERA_DMA_CHANNEL_BIT << 16U))
#define CAMERA_DMA_CHANNEL_BASE (MAIA_ESP32P4_GDMA_BASE + 0x200U)
#define CAMERA_DMA_CFG0 (MAIA_ESP32P4_GDMA_BASE + 0x10U)
#define CAMERA_DMA_CHEN0 (MAIA_ESP32P4_GDMA_BASE + 0x18U)
#define CAMERA_DMA_CHEN1 (MAIA_ESP32P4_GDMA_BASE + 0x1CU)
#define CAMERA_DMA_INTSTATUS0 (MAIA_ESP32P4_GDMA_BASE + 0x30U)
#define CAMERA_DMA_FIFO (CAMERA_DMA_CHANNEL_BASE + 0x34U)
#define CAMERA_DMA_STATUS_ENABLE (CAMERA_DMA_CHANNEL_BASE + 0x80U)
#define CAMERA_DMA_STATUS (CAMERA_DMA_CHANNEL_BASE + 0x88U)
#define CAMERA_DMA_STATUS1 (CAMERA_DMA_CHANNEL_BASE + 0x8CU)
#define CAMERA_DMA_SIGNAL (CAMERA_DMA_CHANNEL_BASE + 0x90U)
#define CAMERA_DMA_CLEAR (CAMERA_DMA_CHANNEL_BASE + 0x98U)
#define CAMERA_DMA_DONE (1U << 1U)
#define CAMERA_DMA_DISABLED (1U << 30U)
#define CAMERA_DMA_ERRORS 0x00003FE0U
#define CAMERA_DMA_OBSERVED (CAMERA_DMA_DONE | CAMERA_DMA_DISABLED | CAMERA_DMA_ERRORS)
#define CAMERA_DMA_CLEARABLE (0x4000001BU | CAMERA_DMA_ERRORS)
#define CAMERA_DMA_WAIT_TICKS 100U
#define CAMERA_DMA_CHEN_ENABLE (0x101U << CAMERA_DMA_CHANNEL)
#define CAMERA_DMA_CHEN_DISABLE (0x100U << CAMERA_DMA_CHANNEL)

#define CSI_BRIDGE_BASE 0x5009F800U
#define CSI_BRIDGE_ENABLE (CSI_BRIDGE_BASE + 0x04U)
#define CSI_BRIDGE_DMA_REQ_CFG (CSI_BRIDGE_BASE + 0x08U)
#define CSI_BRIDGE_BUF_FLOW_CTL (CSI_BRIDGE_BASE + 0x0CU)
#define CSI_BRIDGE_DATA_TYPE_CFG (CSI_BRIDGE_BASE + 0x10U)
#define CSI_BRIDGE_FRAME_CFG (CSI_BRIDGE_BASE + 0x14U)
#define CSI_BRIDGE_MEM_BASE 0x50104000U

typedef enum {
    CAMERA_CAPTURE_STAGE_ARGUMENTS_VALID = 1,
    CAMERA_CAPTURE_STAGE_FRAME_PLAN_READY,
    CAMERA_CAPTURE_STAGE_CHANNEL_IDLE,
    CAMERA_CAPTURE_STAGE_BRIDGE_CONFIGURED,
    CAMERA_CAPTURE_STAGE_EDIT_LEASE,
    CAMERA_CAPTURE_STAGE_CACHE_PREPARED,
    CAMERA_CAPTURE_STAGE_DMA_CONFIGURED,
    CAMERA_CAPTURE_STAGE_CHANNEL_ENABLED,
    CAMERA_CAPTURE_STAGE_BRIDGE_ENABLED,
    CAMERA_CAPTURE_STAGE_SENSOR_STREAMING,
    CAMERA_CAPTURE_STAGE_DMA_DRAINED,
    CAMERA_CAPTURE_STAGE_REGISTERS_RESTORED,
    CAMERA_CAPTURE_STAGE_CACHE_SYNCED,
    CAMERA_CAPTURE_STAGE_FRAME_VALIDATED,
    CAMERA_CAPTURE_STAGE_FRAME_PUBLISHED,
    CAMERA_CAPTURE_STAGE_STOPSTATE_VERIFIED,
    CAMERA_CAPTURE_STAGE_BRIDGE_CONFIG_FAILED,
    CAMERA_CAPTURE_STAGE_SETUP_RESTORE_FAILED,
    CAMERA_CAPTURE_STAGE_DMA_STOP_UNVERIFIED,
} camera_capture_stage_t;

static const uint32_t channel_config_offsets[] = {
    0x00U, 0x04U, 0x08U, 0x0CU, 0x10U, 0x18U,
    0x1CU, 0x20U, 0x24U, 0x28U, 0x2CU,
};

static uint32_t camera_read(uintptr_t address) {
    return MAIA_MMIO32(address);
}

static void camera_write(uintptr_t address, uint32_t value) {
    MAIA_MMIO32(address) = value;
    __asm__ volatile("fence iorw, iorw" ::: "memory");
}

static void camera_delay_ms(uint32_t milliseconds) {
    maia_task_delay_ticks(milliseconds);
}

static uint32_t camera_crc32(const uint8_t *bytes, uint32_t length,
                             uint8_t *minimum, uint8_t *maximum) {
    uint32_t crc = 0xFFFFFFFFU;
    *minimum = 0xFFU;
    *maximum = 0U;
    for (uint32_t i = 0U; i < length; ++i) {
        uint8_t value = bytes[i];
        if (value < *minimum) *minimum = value;
        if (value > *maximum) *maximum = value;
        crc ^= value;
        for (unsigned bit = 0U; bit < 8U; ++bit) {
            uint32_t mask = (uint32_t)-(int32_t)(crc & 1U);
            crc = (crc >> 1U) ^ (0xEDB88320U & mask);
        }
    }
    return ~crc;
}

static int camera_channel_idle(uint32_t saved_config[11],
                               uint32_t *saved_status_enable,
                               uint32_t *saved_signal,
                               uint32_t *global_cfg,
                               uint32_t *chen0) {
    *global_cfg = camera_read(CAMERA_DMA_CFG0);
    *chen0 = camera_read(CAMERA_DMA_CHEN0);
    *saved_status_enable = camera_read(CAMERA_DMA_STATUS_ENABLE);
    *saved_signal = camera_read(CAMERA_DMA_SIGNAL);
    if ((*global_cfg & 0x3U) != 0x3U ||
        (*chen0 & CAMERA_DMA_CHANNEL_STATE_MASK) != 0U ||
        (camera_read(CAMERA_DMA_CHEN1) & CAMERA_DMA_CHANNEL_BIT) != 0U ||
        (camera_read(CAMERA_DMA_INTSTATUS0) & CAMERA_DMA_CHANNEL_BIT) != 0U ||
        camera_read(CAMERA_DMA_STATUS) != 0U ||
        camera_read(CAMERA_DMA_STATUS1) != 0U ||
        (camera_read(CAMERA_DMA_FIFO) & 0x7FFFU) != 0U) {
        return 0;
    }
    for (unsigned i = 0U; i < 11U; ++i) {
        saved_config[i] =
            camera_read(CAMERA_DMA_CHANNEL_BASE + channel_config_offsets[i]);
    }
    return 1;
}

static int camera_restore_channel(const uint32_t saved_config[11],
                                  uint32_t saved_status_enable,
                                  uint32_t saved_signal,
                                  uint32_t global_cfg,
                                  uint32_t chen0) {
    uint32_t status = camera_read(CAMERA_DMA_STATUS);
    uint32_t clear = status & CAMERA_DMA_CLEARABLE;
    if (clear != 0U) camera_write(CAMERA_DMA_CLEAR, clear);
    if (camera_read(CAMERA_DMA_STATUS) != 0U ||
        (camera_read(CAMERA_DMA_INTSTATUS0) & CAMERA_DMA_CHANNEL_BIT) != 0U ||
        (camera_read(CAMERA_DMA_CHEN0) & CAMERA_DMA_CHANNEL_STATE_MASK) != 0U ||
        (camera_read(CAMERA_DMA_CHEN1) & CAMERA_DMA_CHANNEL_BIT) != 0U ||
        (camera_read(CAMERA_DMA_FIFO) & 0x7FFFU) != 0U) {
        return 0;
    }
    for (unsigned i = 0U; i < 11U; ++i) {
        uintptr_t address = CAMERA_DMA_CHANNEL_BASE + channel_config_offsets[i];
        camera_write(address, saved_config[i]);
        if (camera_read(address) != saved_config[i]) return 0;
    }
    camera_write(CAMERA_DMA_STATUS_ENABLE, saved_status_enable);
    camera_write(CAMERA_DMA_SIGNAL, saved_signal);
    return camera_read(CAMERA_DMA_CFG0) == global_cfg &&
           (camera_read(CAMERA_DMA_CHEN0) & 0x00030003U) ==
               (chen0 & 0x00030003U) &&
           camera_read(CAMERA_DMA_STATUS_ENABLE) == saved_status_enable &&
           camera_read(CAMERA_DMA_SIGNAL) == saved_signal;
}

static int camera_configure_bridge(const maia_camera_raw8_frame_plan_t *plan,
                                   uint32_t *old_frame,
                                   uint32_t *old_type,
                                   uint32_t *old_flow,
                                   uint32_t *old_dma_req,
                                   int *changed) {
    *changed = 0;
    if ((camera_read(CSI_BRIDGE_ENABLE) & 1U) != 0U) return 0;
    *old_frame = camera_read(CSI_BRIDGE_FRAME_CFG);
    *old_type = camera_read(CSI_BRIDGE_DATA_TYPE_CFG);
    *old_flow = camera_read(CSI_BRIDGE_BUF_FLOW_CTL);
    *old_dma_req = camera_read(CSI_BRIDGE_DMA_REQ_CFG);
    *changed = 1;

    uint32_t frame = (*old_frame & ~0x00FFFFFFU) |
                     (plan->hadr_units << 12U) | plan->vadr_rows;
    uint32_t type = (*old_type & ~0x00003F3FU) | 0x00002F12U;
    uint32_t flow = (*old_flow & ~0x3FFFU) | 960U;
    uint32_t dma_req = (*old_dma_req & ~0xFFFU) | 512U;
    camera_write(CSI_BRIDGE_FRAME_CFG, frame);
    camera_write(CSI_BRIDGE_DATA_TYPE_CFG, type);
    camera_write(CSI_BRIDGE_BUF_FLOW_CTL, flow);
    camera_write(CSI_BRIDGE_DMA_REQ_CFG, dma_req);
    return camera_read(CSI_BRIDGE_FRAME_CFG) == frame &&
           camera_read(CSI_BRIDGE_DATA_TYPE_CFG) == type &&
           camera_read(CSI_BRIDGE_BUF_FLOW_CTL) == flow &&
           camera_read(CSI_BRIDGE_DMA_REQ_CFG) == dma_req;
}

static int camera_restore_bridge(uint32_t old_frame, uint32_t old_type,
                                 uint32_t old_flow, uint32_t old_dma_req) {
    camera_write(CSI_BRIDGE_FRAME_CFG, old_frame);
    camera_write(CSI_BRIDGE_DATA_TYPE_CFG, old_type);
    camera_write(CSI_BRIDGE_BUF_FLOW_CTL, old_flow);
    camera_write(CSI_BRIDGE_DMA_REQ_CFG, old_dma_req);
    return camera_read(CSI_BRIDGE_ENABLE) == 0U &&
           camera_read(CSI_BRIDGE_FRAME_CFG) == old_frame &&
           camera_read(CSI_BRIDGE_DATA_TYPE_CFG) == old_type &&
           camera_read(CSI_BRIDGE_BUF_FLOW_CTL) == old_flow &&
           camera_read(CSI_BRIDGE_DMA_REQ_CFG) == old_dma_req;
}

static int camera_restore_pre_enable(
    int restore_channel, const uint32_t saved_config[11],
    uint32_t saved_status_enable, uint32_t saved_signal,
    uint32_t global_cfg, uint32_t chen0, uint32_t old_frame,
    uint32_t old_type, uint32_t old_flow, uint32_t old_dma_req,
    int edit_lease) {
    int restored = 1;
    if (restore_channel &&
        !camera_restore_channel(saved_config, saved_status_enable,
                                saved_signal, global_cfg, chen0)) {
        restored = 0;
    }
    if (!camera_restore_bridge(old_frame, old_type, old_flow, old_dma_req)) {
        restored = 0;
    }
    if (edit_lease && maia_lcd_output_edit_publish() != MAIA_OK) {
        restored = 0;
    }
    return restored;
}

static int camera_configure_dma(uint32_t destination,
                                uint32_t *failed_offset,
                                uint32_t *failed_expected,
                                uint32_t *failed_observed) {
    const uint32_t channel_values[11] = {
        CSI_BRIDGE_MEM_BASE,
        0U,
        destination,
        0U,
        MAIA_CAMERA_RAW8_GDMA_BLOCK_TS,
        0x00221B14U,
        0x000F87C0U, /* ARLEN/AWLEN field 15; matches prior Tab5 readback. */
        0U,
        0x2A820084U,
        0U,
        0U,
    };
    *failed_offset = 0U;
    *failed_expected = 0U;
    *failed_observed = 0U;
    for (unsigned i = 0U; i < 11U; ++i) {
        uintptr_t address = CAMERA_DMA_CHANNEL_BASE + channel_config_offsets[i];
        camera_write(address, channel_values[i]);
        uint32_t observed = camera_read(address);
        if (observed != channel_values[i]) {
            *failed_offset = channel_config_offsets[i];
            *failed_expected = channel_values[i];
            *failed_observed = observed;
            return 0;
        }
    }
    return 1;
}

static void camera_fill_black(uint16_t *pixels) {
    for (uint32_t i = 0U;
         i < MAIA_CAMERA_LCD_FRAME_BYTES / sizeof(uint16_t); ++i) {
        pixels[i] = 0U;
    }
}

int maia_camera_raw8_capture_probe(
    maia_esp32p4_camera_csi_report_t *dphy_report,
    uint32_t *dma_status_out, uint32_t *bytes_out, uint32_t *crc_out,
    uint32_t *range_out, uint32_t *stage_out, uint32_t *config_offset_out,
    uint32_t *config_expected_out, uint32_t *config_observed_out) {
    if (stage_out != 0) *stage_out = 0U;
    if (dphy_report == 0 || dma_status_out == 0 || bytes_out == 0 ||
        crc_out == 0 || range_out == 0 || stage_out == 0 ||
        config_offset_out == 0 || config_expected_out == 0 ||
        config_observed_out == 0 ||
        maia_arch_core_id() != 0U) {
        return 0;
    }
    *config_offset_out = 0U;
    *config_expected_out = 0U;
    *config_observed_out = 0U;
    *stage_out = CAMERA_CAPTURE_STAGE_ARGUMENTS_VALID;
    *dma_status_out = 0U;
    *bytes_out = 0U;
    *crc_out = 0U;
    *range_out = 0U;

    maia_camera_raw8_frame_plan_t plan;
    if (!maia_camera_raw8_frame_plan(MAIA_CAMERA_LCD_FRAME_BYTES, &plan)) {
        return 0;
    }
    *stage_out = CAMERA_CAPTURE_STAGE_FRAME_PLAN_READY;

    uint32_t saved_config[11] = {0U};
    uint32_t saved_status_enable = 0U;
    uint32_t saved_signal = 0U;
    uint32_t global_cfg = 0U;
    uint32_t chen0 = 0U;
    if (!camera_channel_idle(saved_config, &saved_status_enable,
                             &saved_signal, &global_cfg, &chen0)) {
        return 0;
    }
    *stage_out = CAMERA_CAPTURE_STAGE_CHANNEL_IDLE;

    uint32_t old_frame = 0U;
    uint32_t old_type = 0U;
    uint32_t old_flow = 0U;
    uint32_t old_dma_req = 0U;
    int bridge_changed = 0;
    if (!camera_configure_bridge(&plan, &old_frame, &old_type,
                                 &old_flow, &old_dma_req,
                                 &bridge_changed)) {
        *stage_out = CAMERA_CAPTURE_STAGE_BRIDGE_CONFIG_FAILED;
        if (bridge_changed &&
            !camera_restore_bridge(old_frame, old_type, old_flow,
                                   old_dma_req)) {
            *stage_out = CAMERA_CAPTURE_STAGE_SETUP_RESTORE_FAILED;
        }
        return 0;
    }
    *stage_out = CAMERA_CAPTURE_STAGE_BRIDGE_CONFIGURED;

    uint16_t *pixels = 0;
    if (maia_lcd_output_edit_begin(&pixels) != MAIA_OK) {
        if (!camera_restore_bridge(old_frame, old_type, old_flow,
                                   old_dma_req)) {
            *stage_out = CAMERA_CAPTURE_STAGE_SETUP_RESTORE_FAILED;
        }
        return 0;
    }
    *stage_out = CAMERA_CAPTURE_STAGE_EDIT_LEASE;
    if (pixels == 0) {
        if (!camera_restore_pre_enable(
                0, saved_config, saved_status_enable, saved_signal,
                global_cfg, chen0, old_frame, old_type, old_flow,
                old_dma_req, 1)) {
            *stage_out = CAMERA_CAPTURE_STAGE_SETUP_RESTORE_FAILED;
        }
        return 0;
    }
    uint32_t destination = (uint32_t)(uintptr_t)pixels;
    if ((uintptr_t)pixels > UINT32_MAX || (destination & 127U) != 0U) {
        if (!camera_restore_pre_enable(
                0, saved_config, saved_status_enable, saved_signal,
                global_cfg, chen0, old_frame, old_type, old_flow,
                old_dma_req, 1)) {
            *stage_out = CAMERA_CAPTURE_STAGE_SETUP_RESTORE_FAILED;
        }
        return 0;
    }
    if (!maia_psram_window_edit_prepare_dma_write(
            destination, (uint32_t)plan.raw_bytes)) {
        if (!camera_restore_pre_enable(
                0, saved_config, saved_status_enable, saved_signal,
                global_cfg, chen0, old_frame, old_type, old_flow,
                old_dma_req, 1)) {
            *stage_out = CAMERA_CAPTURE_STAGE_SETUP_RESTORE_FAILED;
        }
        return 0;
    }
    *stage_out = CAMERA_CAPTURE_STAGE_CACHE_PREPARED;
    if (!camera_configure_dma(destination, config_offset_out,
                              config_expected_out, config_observed_out)) {
        if (!camera_restore_pre_enable(
                1, saved_config, saved_status_enable, saved_signal,
                global_cfg, chen0, old_frame, old_type, old_flow,
                old_dma_req, 1)) {
            *stage_out = CAMERA_CAPTURE_STAGE_SETUP_RESTORE_FAILED;
        }
        return 0;
    }
    *stage_out = CAMERA_CAPTURE_STAGE_DMA_CONFIGURED;

    uintptr_t irq = maia_arch_irq_save_local();
    camera_write(CAMERA_DMA_STATUS_ENABLE,
                 saved_status_enable | CAMERA_DMA_OBSERVED);
    camera_write(CAMERA_DMA_SIGNAL, saved_signal & ~CAMERA_DMA_OBSERVED);
    camera_write(CAMERA_DMA_CHEN0, CAMERA_DMA_CHEN_ENABLE);
    if ((camera_read(CAMERA_DMA_CHEN0) & CAMERA_DMA_CHANNEL_BIT) == 0U) {
        maia_arch_irq_restore_local(irq);
        return 0;
    }
    *stage_out = CAMERA_CAPTURE_STAGE_CHANNEL_ENABLED;
    camera_write(CSI_BRIDGE_ENABLE, 1U);
    *stage_out = CAMERA_CAPTURE_STAGE_BRIDGE_ENABLED;
    maia_arch_irq_restore_local(irq);

    int stream_started =
        maia_tab5_camera_stream_set(camera_delay_ms, 1) == MAIA_I2C_OK;
    if (stream_started) {
        *stage_out = CAMERA_CAPTURE_STAGE_SENSOR_STREAMING;
    }
    uint32_t status = 0U;
    if (stream_started) {
        for (unsigned tick = 0U; tick < CAMERA_DMA_WAIT_TICKS; ++tick) {
            status = camera_read(CAMERA_DMA_STATUS);
            if ((status & (CAMERA_DMA_DONE | CAMERA_DMA_ERRORS)) != 0U) break;
            maia_task_delay_ticks(1U);
        }
    }

    maia_i2c_result_t stream_off =
        maia_tab5_camera_stream_set(camera_delay_ms, 0);
    camera_write(CSI_BRIDGE_ENABLE, 0U);
    camera_write(CAMERA_DMA_CHEN0, CAMERA_DMA_CHEN_DISABLE);
    int drained = 0;
    for (unsigned tick = 0U; tick < CAMERA_DMA_WAIT_TICKS; ++tick) {
        status = camera_read(CAMERA_DMA_STATUS);
        if ((status & CAMERA_DMA_DISABLED) != 0U &&
            (camera_read(CAMERA_DMA_CHEN0) &
             CAMERA_DMA_CHANNEL_STATE_MASK) == 0U &&
            (camera_read(CAMERA_DMA_CHEN1) & CAMERA_DMA_CHANNEL_BIT) == 0U) {
            drained = 1;
            break;
        }
        maia_task_delay_ticks(1U);
    }
    *dma_status_out = status;

    int completed = stream_started && stream_off == MAIA_I2C_OK &&
                    (status & CAMERA_DMA_DONE) != 0U &&
                    (status & CAMERA_DMA_ERRORS) == 0U &&
                    (status & CAMERA_DMA_DISABLED) != 0U;
    if (!drained) {
        *stage_out = CAMERA_CAPTURE_STAGE_DMA_STOP_UNVERIFIED;
        return 0;
    }
    if (!camera_restore_channel(saved_config, saved_status_enable,
                                saved_signal, global_cfg, chen0)) {
        return 0;
    }
    *stage_out = CAMERA_CAPTURE_STAGE_DMA_DRAINED;
    if (!camera_restore_bridge(old_frame, old_type, old_flow, old_dma_req)) {
        return 0;
    }
    *stage_out = CAMERA_CAPTURE_STAGE_REGISTERS_RESTORED;

    if (stream_off != MAIA_I2C_OK ||
        !maia_psram_window_edit_sync_dma_write(
            destination, (uint32_t)plan.raw_bytes)) {
        return 0;
    }
    *stage_out = CAMERA_CAPTURE_STAGE_CACHE_SYNCED;
    uint8_t minimum = 0U;
    uint8_t maximum = 0U;
    const uint8_t *raw = (const uint8_t *)pixels;
    *crc_out = camera_crc32(raw, (uint32_t)plan.raw_bytes,
                            &minimum, &maximum);
    *range_out = ((uint32_t)minimum << 8U) | maximum;
    *stage_out = CAMERA_CAPTURE_STAGE_FRAME_VALIDATED;
    if (completed && minimum != maximum &&
        maia_camera_raw8_to_lcd_rgb565(pixels,
                                       MAIA_CAMERA_LCD_FRAME_BYTES)) {
        if (maia_lcd_output_edit_publish() == MAIA_OK) {
            *bytes_out = (uint32_t)plan.raw_bytes;
            *stage_out = CAMERA_CAPTURE_STAGE_FRAME_PUBLISHED;
            if (maia_esp32p4_mipi_owner_camera_dphy_wait_stopstate(
                    dphy_report) != MAIA_ESP32P4_MIPI_OWNER_OK) {
                return 0;
            }
            *stage_out = CAMERA_CAPTURE_STAGE_STOPSTATE_VERIFIED;
            return 1;
        }
    }

    camera_fill_black(pixels);
    (void)maia_lcd_output_edit_publish();
    return 0;
}
