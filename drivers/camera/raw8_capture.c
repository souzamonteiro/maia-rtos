/* Native MaiaRTOS diagnostic port referencing Espressif ESP-IDF v5.4.2,
 * commit f5c3654a1c2d2a01f7f67def7a0dc48e691f63c0 (Apache-2.0):
 * esp_cam_ctlr_csi.c, mipi_csi_hal.c, mipi_csi_ll.h, dw_gdma_ll.h, isp_core.c
 * and isp_ll.h, plus the Tab5 esp_video ISP start order from preserved
 * baseline bf044d3 (esp_video_isp_device.c, Apache-2.0). Sensor RAW8 enters
 * the ISP, which emits RGB565 to the CSI bridge as in the reference desktop.
 * No vendor runtime or FreeRTOS compatibility code is linked. */
#include <maia/boards/tab5_camera.h>
#include <maia/arch/irq.h>
#include <maia/console.h>
#include <maia/kernel.h>
#include <maia/services/lcd_output.h>
#include <maia/soc/esp32p4_regs.h>
#ifdef MAIA_DIAGNOSTIC_CAMERA_VISUAL
#include <maia/soc/esp32p4_display.h>
#endif

#include "raw8_frame_plan.h"
#ifdef MAIA_TAB5_CAMERA_APP
#include "camera_frame.h"
#include "preview_rgb565.h"
#ifdef MAIA_CAMERA_PREVIEW_EXTENT
#include "lcd_frame_layout.h"
#endif
#endif
#include "psram_dma_owner.h"
#include "mipi_owner_runtime_internal.h"
#include "native_camera_dma_stop_gate.h"
#if defined(MAIA_DIAGNOSTIC_CAMERA_SD_FRAME) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_JPEG)
#include <maia/services/fatfs.h>
#include <maia/soc/esp32p4_sram.h>
#include <maia/services/vfs.h>
#endif
#ifdef MAIA_DIAGNOSTIC_CAMERA_JPEG
#include <maia/boards/tab5_usb_storage.h>
#include <maia/runtime/newlib_heap.h>
#include <maia/services/image_awb.h>
#include <maia/services/jpeg_encoder.h>
#ifdef MAIA_DIAGNOSTIC_CAMERA_MJPEG
#include <maia/services/avi_mjpeg.h>
#endif
#endif

#define CAMERA_DMA_CHANNEL 1U
#define CAMERA_DMA_CHANNEL_BIT (1U << CAMERA_DMA_CHANNEL)
#define CAMERA_DMA_CHANNEL_STATE_MASK \
    (CAMERA_DMA_CHANNEL_BIT | (CAMERA_DMA_CHANNEL_BIT << 16U))
#define CAMERA_DMA_CHANNEL_BASE (MAIA_ESP32P4_GDMA_BASE + 0x200U)
#define CAMERA_DMA_CFG0 (MAIA_ESP32P4_GDMA_BASE + 0x10U)
#define CAMERA_DMA_CHEN0 (MAIA_ESP32P4_GDMA_BASE + 0x18U)
#define CAMERA_DMA_ABORT (MAIA_ESP32P4_GDMA_BASE + 0x1CU)
#define CAMERA_DMA_GLOBAL_INTSTATUS0 (MAIA_ESP32P4_GDMA_BASE + 0x30U)
#define CAMERA_DMA_COMPLETED_ITEMS (CAMERA_DMA_CHANNEL_BASE + 0x30U)
#define CAMERA_DMA_FIFO (CAMERA_DMA_CHANNEL_BASE + 0x34U)
#define CAMERA_DMA_STATUS_ENABLE (CAMERA_DMA_CHANNEL_BASE + 0x80U)
#define CAMERA_DMA_CHANNEL_INTSTATUS0 (CAMERA_DMA_CHANNEL_BASE + 0x88U)
#define CAMERA_DMA_CHANNEL_INTSTATUS1 (CAMERA_DMA_CHANNEL_BASE + 0x8CU)
#define CAMERA_DMA_SIGNAL (CAMERA_DMA_CHANNEL_BASE + 0x90U)
#define CAMERA_DMA_CLEAR (CAMERA_DMA_CHANNEL_BASE + 0x98U)
#define CAMERA_DMA_OBSERVED (CAMERA_DMA_DONE | CAMERA_DMA_DISABLED | CAMERA_DMA_ERRORS)
#define CAMERA_DMA_CLEARABLE (0x4000001BU | CAMERA_DMA_ERRORS)
#define CAMERA_DMA_COMPLETED_ITEMS_MASK 0x003FFFFFU
#define CAMERA_DMA_FIFO_REMAINING_MASK 0x00007FFFU
#define CAMERA_DMA_TRANSFER_BYTES_PER_ITEM 8U
#define CAMERA_DMA_EXPECTED_OUTPUT_ITEMS \
    (CAMERA_FRAME_BYTES / CAMERA_DMA_TRANSFER_BYTES_PER_ITEM)
#ifdef MAIA_DIAGNOSTIC_CAMERA_TAIL_SWEEP
#define CAMERA_DMA_TAIL_PATTERN_BYTES 64U
#else
#define CAMERA_DMA_TAIL_PATTERN_BYTES \
    (2U * CAMERA_DMA_TRANSFER_BYTES_PER_ITEM)
#endif
#define CAMERA_DMA_WAIT_TICKS 500U
#define CAMERA_DMA_DRAIN_TICKS 100U
#define CAMERA_DMA_CHEN_ENABLE (0x101U << CAMERA_DMA_CHANNEL)
#define CAMERA_DMA_CHEN_DISABLE (0x100U << CAMERA_DMA_CHANNEL)

#define CSI_BRIDGE_BASE 0x5009F800U
#define CSI_BRIDGE_ENABLE (CSI_BRIDGE_BASE + 0x04U)
#define CSI_BRIDGE_DMA_REQ_CFG (CSI_BRIDGE_BASE + 0x08U)
#define CSI_BRIDGE_DMA_CFG_UPD_BY_BLK (1U << 12U)
#define CSI_BRIDGE_BUF_FLOW_CTL (CSI_BRIDGE_BASE + 0x0CU)
#define CSI_BRIDGE_FLOW_AFULL_MASK 0x00003FFFU
#define CSI_BRIDGE_FLOW_DEPTH_MASK 0x3FFF0000U
#define CSI_BRIDGE_DATA_TYPE_CFG (CSI_BRIDGE_BASE + 0x10U)
#define CSI_BRIDGE_FRAME_CFG (CSI_BRIDGE_BASE + 0x14U)
#define CSI_BRIDGE_DMABLK_SIZE (CSI_BRIDGE_BASE + 0x30U)
#define CSI_BRIDGE_MEM_BASE 0x50104000U
#define CSI_HOST_BASE 0x5009F000U
#define CSI_HOST_PHY_STOPSTATE 0x5009F04CU
#define CSI_BRIDGE_INT_RAW (CSI_BRIDGE_BASE + 0x1CU)
/* ESP32-P4 CSI_BRG_INT_CLR, DISCARD bit. See Studio discard evidence. */
#define CSI_BRIDGE_INT_CLR (CSI_BRIDGE_BASE + 0x20U)
#define CSI_BRIDGE_DISCARD (1U << 2)
#define CSI_HOST_STOPSTATE_MASK ((1U << 0U) | (1U << 16U))

#define CAMERA_FRAME_BYTES MAIA_CAMERA_LCD_FRAME_BYTES
#define CAMERA_BRIDGE_HADR MAIA_CAMERA_RAW8_WIDTH

#define CLKRST_REF_CLK_CTRL2 (MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0x2CU)
#define CLKRST_REF_160M_EN (1U << 0U)
#define CLKRST_ISP_CTRL25 (MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xA8U)
#define CLKRST_ISP_CTRL26 (MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xACU)
#define CLKRST_RESET0 (MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xC0U)
#define CLKRST_ISP_FIELDS 0x03800000U
#define CLKRST_ISP_PLL160_ENABLED ((1U << 25U) | (1U << 23U))
#define CLKRST_ISP_DIV_MASK 0xFFU
#define CLKRST_ISP_DIV_80MHZ 1U
#define CLKRST_ISP_RESET (1U << 29U)

#define ISP_BASE 0x500A1000U
#define ISP_CLK_EN (ISP_BASE + 0x04U)
#define ISP_CNTL (ISP_BASE + 0x08U)
#define ISP_FRAME_CFG (ISP_BASE + 0x10U)
#define ISP_INT_RAW (ISP_BASE + 0x64U)
#define ISP_INT_ENA (ISP_BASE + 0x6CU)
#define ISP_INT_CLR (ISP_BASE + 0x70U)
#define ISP_YUV_FORMAT (ISP_BASE + 0x234U)
#define ISP_INT_ALL 0x1FFFFFFFU
#define ISP_CNTL_EN (1U << 1U)
/* RAW8 in, RGB565 out, demosaic/rgb2yuv/yuv2rgb, CSI source, MIPI data. */
#define ISP_CNTL_RAW8_TO_RGB565 \
    ((4U << 29U) | (1U << 13U) | (1U << 10U) | (1U << 6U) | (1U << 0U))
/* hadr=1279, vadr=719, BGGR, no line start/end packets. */
#define ISP_FRAME_CFG_1280X720 ((1279U << 12U) | 719U)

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
    CAMERA_CAPTURE_STAGE_ISP_STARTED,
    CAMERA_CAPTURE_STAGE_ISP_START_FAILED,
    CAMERA_CAPTURE_STAGE_ISP_RESTORE_FAILED,
    CAMERA_CAPTURE_STAGE_ACTIVE_STOP_VERIFIED,
    CAMERA_CAPTURE_STAGE_ACTIVE_STOP_NOT_EXERCISED,
    CAMERA_CAPTURE_STAGE_ACTIVE_STOP_REJECTED,
} camera_capture_stage_t;

typedef struct {
    uint32_t ref_clk;
    uint32_t ctrl25;
    uint32_t ctrl26;
    uint32_t reset;
    int touched;
} camera_isp_saved_t;

#ifdef MAIA_DIAGNOSTIC_CAMERA_TAIL_SWEEP
typedef struct {
    uint32_t tick;
    uint32_t intstatus0;
    uint32_t completed_items;
    uint32_t fifo;
    uint32_t chen0;
    uint32_t abort;
    uint32_t bridge_flow;
} camera_dma_snapshot_t;
#endif

static const uint32_t channel_config_offsets[] = {
    0x00U, 0x04U, 0x08U, 0x0CU, 0x10U, 0x18U,
    0x1CU, 0x20U, 0x24U, 0x28U, 0x2CU,
};

static const struct {
    const char *label;
    uintptr_t address;
} camera_csi_snapshot[] = {
    {"csi_int_main", CSI_HOST_BASE + 0x0CU},
    {"csi_int_phy_fatal", CSI_HOST_BASE + 0xE0U},
    {"csi_int_pkt_fatal", CSI_HOST_BASE + 0xF0U},
    {"csi_int_phy", CSI_HOST_BASE + 0x110U},
    {"csi_int_bndry", CSI_HOST_BASE + 0x280U},
    {"csi_int_seq", CSI_HOST_BASE + 0x290U},
    {"csi_int_data_id", CSI_HOST_BASE + 0x2C0U},
    {"csi_resetn", CSI_HOST_BASE + 0x08U},
    {"csi_shutdownz", CSI_HOST_BASE + 0x40U},
    {"csi_dphy_rstz", CSI_HOST_BASE + 0x44U},
    {"brg_int_raw", CSI_BRIDGE_INT_RAW},
    {"brg_host_ctrl", CSI_BRIDGE_BASE + 0x40U},
    {"brg_clk_en", CSI_BRIDGE_BASE + 0x00U},
};

/* The last two DMA items distinguish the reported short extent from capacity. */
#ifndef MAIA_DIAGNOSTIC_CAMERA_TAIL_SWEEP
static const uint8_t
camera_dma_tail_pattern[2U * CAMERA_DMA_TRANSFER_BYTES_PER_ITEM] = {
    0x3DU, 0xA7U, 0xE2U, 0x5BU, 0x96U, 0x1CU, 0xF0U, 0x48U,
    0x71U, 0xCEU, 0x2AU, 0xB5U, 0x0FU, 0x63U, 0xD4U, 0x89U,
};
#endif

static uint32_t camera_read(uintptr_t address) {
    return MAIA_MMIO32(address);
}

static void camera_write(uintptr_t address, uint32_t value) {
    MAIA_MMIO32(address) = value;
    __asm__ volatile("fence iorw, iorw" ::: "memory");
}

static void camera_log_hex(const char *label, uint32_t value) {
#ifdef MAIA_TAB5_CAMERA_APP
    (void)label;
    (void)value;
#else
    static const char digits[] = "0123456789abcdef";
    char text[11] = {'0', 'x'};
    for (unsigned i = 0U; i < 8U; ++i) {
        text[2U + i] = digits[(value >> (28U - 4U * i)) & 0xFU];
    }
    text[10] = '\0';
    maia_console_puts("camera.capture: ");
    maia_console_puts(label);
    maia_console_puts("=");
    maia_console_puts(text);
    maia_console_puts("\n");
#endif
}

#ifdef MAIA_DIAGNOSTIC_CAMERA_TAIL_SWEEP
static void camera_log_phase_hex(const char *phase, const char *label,
                                 uint32_t value) {
    static const char digits[] = "0123456789abcdef";
    char text[11] = {'0', 'x'};
    for (unsigned i = 0U; i < 8U; ++i) {
        text[2U + i] = digits[(value >> (28U - 4U * i)) & 0xFU];
    }
    text[10] = '\0';
    maia_console_puts("camera.tail_snapshot: ");
    maia_console_puts(phase);
    maia_console_puts(" ");
    maia_console_puts(label);
    maia_console_puts("=");
    maia_console_puts(text);
    maia_console_puts("\n");
}

static void camera_dma_snapshot(camera_dma_snapshot_t *snapshot) {
    snapshot->tick = (uint32_t)maia_tick_get();
    snapshot->intstatus0 = camera_read(CAMERA_DMA_CHANNEL_INTSTATUS0);
    snapshot->completed_items =
        camera_read(CAMERA_DMA_COMPLETED_ITEMS) &
        CAMERA_DMA_COMPLETED_ITEMS_MASK;
    snapshot->fifo =
        camera_read(CAMERA_DMA_FIFO) & CAMERA_DMA_FIFO_REMAINING_MASK;
    snapshot->chen0 = camera_read(CAMERA_DMA_CHEN0);
    snapshot->abort = camera_read(CAMERA_DMA_ABORT);
    snapshot->bridge_flow = camera_read(CSI_BRIDGE_BUF_FLOW_CTL);
}

static void camera_log_dma_snapshot(const char *phase,
                                    const camera_dma_snapshot_t *snapshot) {
    camera_log_phase_hex(phase, "tick", snapshot->tick);
    camera_log_phase_hex(phase, "intstatus0", snapshot->intstatus0);
    camera_log_phase_hex(phase, "completed_items",
                         snapshot->completed_items);
    camera_log_phase_hex(phase, "fifo_remaining", snapshot->fifo);
    camera_log_phase_hex(phase, "chen0", snapshot->chen0);
    camera_log_phase_hex(phase, "abort", snapshot->abort);
    camera_log_phase_hex(phase, "bridge_flow", snapshot->bridge_flow);
}

static void camera_log_tail_byte(unsigned offset, uint8_t expected,
                                 uint8_t observed) {
    static const char digits[] = "0123456789abcdef";
    char text[] = "camera.tail_byte: offset=00 expected=00 observed=00\n";
    text[25] = digits[(offset >> 4U) & 0xFU];
    text[26] = digits[offset & 0xFU];
    text[37] = digits[expected >> 4U];
    text[38] = digits[expected & 0xFU];
    text[49] = digits[observed >> 4U];
    text[50] = digits[observed & 0xFU];
    maia_console_puts(text);
}
#endif

static void camera_tail_pattern_fill(uint8_t *pattern, uint32_t *seed_out) {
#ifdef MAIA_DIAGNOSTIC_CAMERA_TAIL_SWEEP
    uint32_t state =
        0x4D414941U ^
        ((uint32_t)MAIA_CAMERA_TAIL_PATTERN_VARIANT * 0x9E3779B9U);
    *seed_out = state;
    for (unsigned i = 0U; i < CAMERA_DMA_TAIL_PATTERN_BYTES; ++i) {
        state ^= state >> 16U;
        state *= 0x7FEB352DU;
        state ^= state >> 15U;
        state *= 0x846CA68BU;
        state ^= state >> 16U;
        pattern[i] = (uint8_t)(state >> 24U);
    }
#else
    *seed_out = 0U;
    for (unsigned i = 0U; i < CAMERA_DMA_TAIL_PATTERN_BYTES; ++i) {
        pattern[i] = camera_dma_tail_pattern[i];
    }
#endif
}

static void camera_delay_ms(uint32_t milliseconds) {
    maia_task_delay_ticks(milliseconds);
}

#ifndef MAIA_TAB5_CAMERA_APP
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
#endif

#if defined(MAIA_DIAGNOSTIC_CAMERA_SD_FRAME) || \
    defined(MAIA_DIAGNOSTIC_CAMERA_JPEG)
#define CAMERA_SD_DIRECTORY "/sd/MCVS"
#define CAMERA_SD_CHUNK_BYTES 32768U
#define CAMERA_SD_BUSY_RETRIES 2000U

static maia_vfs_result_t camera_sd_retry_open(const char *path,
                                              uint32_t flags,
                                              maia_vfs_fd_t *fd) {
    maia_vfs_result_t result = MAIA_VFS_BUSY;
    for (unsigned i = 0U; i < CAMERA_SD_BUSY_RETRIES; ++i) {
        result = maia_vfs_open(path, flags, fd);
        if (result != MAIA_VFS_BUSY) break;
        maia_task_delay_ticks(1U);
    }
    return result;
}

static maia_vfs_result_t camera_sd_retry_close(maia_vfs_fd_t fd) {
    maia_vfs_result_t result = MAIA_VFS_BUSY;
    for (unsigned i = 0U; i < CAMERA_SD_BUSY_RETRIES; ++i) {
        result = maia_vfs_close(fd);
        if (result != MAIA_VFS_BUSY) break;
        maia_task_delay_ticks(1U);
    }
    return result;
}

/* One sector of readback scratch fits alongside the high-SRAM shell. */
static uint8_t g_camera_sd_buffer[512] MAIA_SRAM_HIGH_BSS;

static uint32_t camera_crc32_update(uint32_t crc, const uint8_t *bytes,
                                    uint32_t length) {
    for (uint32_t i = 0U; i < length; ++i) {
        crc ^= bytes[i];
        for (unsigned bit = 0U; bit < 8U; ++bit) {
            uint32_t mask = (uint32_t)-(int32_t)(crc & 1U);
            crc = (crc >> 1U) ^ (0xEDB88320U & mask);
        }
    }
    return crc;
}

static void camera_sd_set_index(char *path, unsigned digit, uint32_t index) {
    path[digit] = (char)('0' + index / 100U);
    path[digit + 1U] = (char)('0' + (index / 10U) % 10U);
    path[digit + 2U] = (char)('0' + index % 10U);
}

#ifdef MAIA_DIAGNOSTIC_CAMERA_SD_FRAME
static void camera_hex8(char *out, uint32_t value) {
    static const char digits[] = "0123456789abcdef";
    for (unsigned i = 0U; i < 8U; ++i) {
        out[i] = digits[(value >> (28U - 4U * i)) & 0xFU];
    }
}
#endif

/* Reads a whole file; on success returns its CRC-32 and size. */
static maia_vfs_result_t camera_sd_file_crc(const char *path, uint32_t *crc_out,
                                            uint32_t *size_out) {
    maia_vfs_fd_t fd = 0U;
    uint32_t crc = 0xFFFFFFFFU;
    uint32_t size = 0U;
    maia_vfs_result_t result =
        camera_sd_retry_open(path, MAIA_VFS_OPEN_READ, &fd);
    if (result != MAIA_VFS_OK) return result;
    for (;;) {
        uint32_t done = 0U;
        result = maia_vfs_read(fd, g_camera_sd_buffer,
                               sizeof(g_camera_sd_buffer), &done);
        if (result == MAIA_VFS_BUSY) {
            maia_task_delay_ticks(1U);
            continue;
        }
        if (result != MAIA_VFS_OK || done == 0U) break;
        crc = camera_crc32_update(crc, g_camera_sd_buffer, done);
        size += done;
    }
    (void)camera_sd_retry_close(fd);
    *crc_out = ~crc;
    *size_out = size;
    return result;
}

#ifdef MAIA_DIAGNOSTIC_CAMERA_SD_FRAME
/* Sidecar format: 8 lowercase hex digits of the CRC-32, then a newline. */
static int camera_sd_read_sidecar(const char *path, uint32_t *crc_out) {
    maia_vfs_fd_t fd = 0U;
    uint32_t done = 0U;
    uint32_t crc = 0U;
    char text[9];
    if (camera_sd_retry_open(path, MAIA_VFS_OPEN_READ, &fd) != MAIA_VFS_OK) {
        return 0;
    }
    maia_vfs_result_t result = MAIA_VFS_BUSY;
    for (unsigned i = 0U; i < CAMERA_SD_BUSY_RETRIES; ++i) {
        result = maia_vfs_read(fd, text, sizeof(text), &done);
        if (result != MAIA_VFS_BUSY) break;
        maia_task_delay_ticks(1U);
    }
    (void)camera_sd_retry_close(fd);
    if (result != MAIA_VFS_OK || done != sizeof(text) || text[8] != '\n') {
        return 0;
    }
    for (unsigned i = 0U; i < 8U; ++i) {
        char c = text[i];
        uint32_t nibble;
        if (c >= '0' && c <= '9') nibble = (uint32_t)(c - '0');
        else if (c >= 'a' && c <= 'f') nibble = (uint32_t)(c - 'a' + 10);
        else return 0;
        crc = (crc << 4U) | nibble;
    }
    *crc_out = crc;
    return 1;
}

static maia_vfs_result_t camera_sd_write_sidecar(const char *path,
                                                 uint32_t crc) {
    maia_vfs_fd_t fd = 0U;
    uint32_t done = 0U;
    char text[9];
    camera_hex8(text, crc);
    text[8] = '\n';
    maia_vfs_result_t result = camera_sd_retry_open(
        path, MAIA_VFS_OPEN_WRITE | MAIA_VFS_OPEN_CREATE_NEW, &fd);
    if (result != MAIA_VFS_OK) return result;
    for (unsigned i = 0U; i < CAMERA_SD_BUSY_RETRIES; ++i) {
        result = maia_vfs_write(fd, text, sizeof(text), &done);
        if (result != MAIA_VFS_BUSY) break;
        maia_task_delay_ticks(1U);
    }
    if (camera_sd_retry_close(fd) != MAIA_VFS_OK && result == MAIA_VFS_OK) {
        result = MAIA_VFS_IO_ERROR;
    }
    if (result == MAIA_VFS_OK && done != sizeof(text)) {
        result = MAIA_VFS_IO_ERROR;
    }
    return result;
}

/* Logs the last 68 pixels of the frame: 64 last-row neighbours followed by
 * the 4 tail pixels (the final 8 DMA bytes, UQ-031), as RGB565 hex. */
static void camera_log_tail_pixels(const uint8_t *raw, uint32_t bytes) {
    char text[4U * 68U + 1U];
    const uint8_t *first = raw + bytes - 2U * 68U;
    for (unsigned i = 0U; i < 68U; ++i) {
        uint32_t pixel = (uint32_t)first[2U * i] |
                         ((uint32_t)first[2U * i + 1U] << 8U);
        char word[8];
        camera_hex8(word, pixel);
        for (unsigned j = 0U; j < 4U; ++j) text[4U * i + j] = word[4U + j];
    }
    text[sizeof(text) - 1U] = '\0';
    maia_console_puts("camera.tail_pixels: ");
    maia_console_puts(text);
    maia_console_puts("\n");
}

/* Verifies every existing /sd/MCVS/frame_NNN.rgb565 against its .crc
 * sidecar, then returns the first free index. Files written before sidecars
 * existed only report their current CRC. */
static uint32_t camera_sd_check_existing(char *frame_path, char *crc_path,
                                         unsigned digit) {
    uint32_t index = 0U;
    for (; index < 1000U; ++index) {
        maia_vfs_info_t info = {0U, 0U};
        maia_vfs_result_t result = MAIA_VFS_BUSY;
        camera_sd_set_index(frame_path, digit, index);
        camera_sd_set_index(crc_path, digit, index);
        for (unsigned i = 0U; i < CAMERA_SD_BUSY_RETRIES; ++i) {
            result = maia_vfs_stat(frame_path, &info);
            if (result != MAIA_VFS_BUSY) break;
            maia_task_delay_ticks(1U);
        }
        if (result != MAIA_VFS_OK) break;
        uint32_t expected = 0U;
        uint32_t actual = 0U;
        uint32_t size = 0U;
        int has_sidecar = camera_sd_read_sidecar(crc_path, &expected);
        result = camera_sd_file_crc(frame_path, &actual, &size);
        char line[] = "camera.sd_check: frame_000 size=00000000 crc=00000000 "
                      "expected=00000000 ";
        camera_hex8(&line[sizeof("camera.sd_check: frame_000 size=") - 1U],
                    size);
        camera_hex8(&line[sizeof("camera.sd_check: frame_000 size=00000000 "
                                 "crc=") - 1U], actual);
        camera_hex8(&line[sizeof("camera.sd_check: frame_000 size=00000000 "
                                 "crc=00000000 expected=") - 1U], expected);
        camera_sd_set_index(line, sizeof("camera.sd_check: frame_") - 1U,
                            index);
        maia_console_puts(line);
        if (result != MAIA_VFS_OK) {
            maia_console_puts("READ_FAILED\n");
        } else if (!has_sidecar) {
            maia_console_puts("NO_SIDECAR\n");
        } else if (size != CAMERA_FRAME_BYTES || actual != expected) {
            maia_console_puts("MISMATCH\n");
        } else {
            maia_console_puts("OK\n");
        }
    }
    return index;
}

/* Writes the unaccepted raw RGB565 frame (DMA byte order, unrotated) to
 * /sd/MCVS/frame_NNN.rgb565 plus a frame_NNN.crc sidecar, and verifies it by
 * full readback. Existing frames are checked against their sidecars first.
 * Diagnostic export only; it never changes capture acceptance. */
static void camera_save_frame_to_sd(const uint8_t *raw, uint32_t bytes) {
    char path[] = CAMERA_SD_DIRECTORY "/frame_000.rgb565";
    char crc_path[] = CAMERA_SD_DIRECTORY "/frame_000.crc";
    const unsigned digit = sizeof(CAMERA_SD_DIRECTORY "/frame_") - 1U;
    const uint32_t frame_crc =
        ~camera_crc32_update(0xFFFFFFFFU, raw, bytes);
    maia_vfs_result_t result = MAIA_VFS_NOT_MOUNTED;
    maia_vfs_fd_t fd = 0U;
    uint32_t index = 0U;
    uint32_t written = 0U;
    uint32_t verified = 0U;
    maia_vfs_result_t sidecar = MAIA_VFS_FAILURE;

    camera_log_tail_pixels(raw, bytes);
    camera_log_hex("sd_frame_crc", frame_crc);
    if (!maia_fatfs_is_mounted()) goto report;
    for (unsigned i = 0U; i < CAMERA_SD_BUSY_RETRIES; ++i) {
        result = maia_vfs_mkdir(CAMERA_SD_DIRECTORY);
        if (result != MAIA_VFS_BUSY) break;
        maia_task_delay_ticks(1U);
    }
    if (result != MAIA_VFS_OK && result != MAIA_VFS_EXISTS) goto report;
    for (index = camera_sd_check_existing(path, crc_path, digit);
         index < 1000U; ++index) {
        camera_sd_set_index(path, digit, index);
        camera_sd_set_index(crc_path, digit, index);
        result = camera_sd_retry_open(
            path, MAIA_VFS_OPEN_WRITE | MAIA_VFS_OPEN_CREATE_NEW, &fd);
        if (result != MAIA_VFS_EXISTS) break;
    }
    if (result != MAIA_VFS_OK) goto report;
    while (written < bytes) {
        uint32_t chunk = bytes - written;
        uint32_t done = 0U;
        if (chunk > CAMERA_SD_CHUNK_BYTES) chunk = CAMERA_SD_CHUNK_BYTES;
        result = maia_vfs_write(fd, raw + written, chunk, &done);
        if (result == MAIA_VFS_BUSY) {
            maia_task_delay_ticks(1U);
            continue;
        }
        if (result != MAIA_VFS_OK || done == 0U) break;
        written += done;
    }
    if (camera_sd_retry_close(fd) != MAIA_VFS_OK && result == MAIA_VFS_OK) {
        result = MAIA_VFS_IO_ERROR;
    }
    if (result != MAIA_VFS_OK || written != bytes) goto report;
    result = camera_sd_retry_open(path, MAIA_VFS_OPEN_READ, &fd);
    if (result != MAIA_VFS_OK) goto report;
    while (verified < bytes) {
        uint32_t done = 0U;
        result = maia_vfs_read(fd, g_camera_sd_buffer,
                               sizeof(g_camera_sd_buffer), &done);
        if (result == MAIA_VFS_BUSY) {
            maia_task_delay_ticks(1U);
            continue;
        }
        if (result != MAIA_VFS_OK || done == 0U ||
            done > bytes - verified) break;
        uint32_t i = 0U;
        while (i < done && g_camera_sd_buffer[i] == raw[verified + i]) ++i;
        verified += i;
        if (i != done) break;
    }
    (void)camera_sd_retry_close(fd);
    if (result == MAIA_VFS_OK && verified == bytes) {
        sidecar = camera_sd_write_sidecar(crc_path, frame_crc);
    }

report:
    maia_console_puts("camera.sd_frame: path=");
    maia_console_puts(path);
    maia_console_puts("\n");
    camera_log_hex("sd_frame_result", (uint32_t)result);
    camera_log_hex("sd_frame_index", index);
    camera_log_hex("sd_frame_written", written);
    camera_log_hex("sd_frame_verified", verified);
    camera_log_hex("sd_frame_sidecar", (uint32_t)sidecar);
    maia_console_puts(result == MAIA_VFS_OK && verified == bytes &&
                              sidecar == MAIA_VFS_OK
                          ? "MAIA_CAMERA_SD_FRAME_SAVED\n"
                          : "MAIA_CAMERA_SD_FRAME_FAILED\n");
}
#endif /* MAIA_DIAGNOSTIC_CAMERA_SD_FRAME */
#ifdef MAIA_DIAGNOSTIC_CAMERA_JPEG
#define CAMERA_JPEG_QUALITY 85U
#define CAMERA_USB_DIRECTORY "/usb/Temp"
#define CAMERA_USB_MOUNT_WAIT_MS 30000U

/* Both static SRAM windows are full, so the ~8.7 KiB encoder state comes
 * from the high-SRAM heap for the duration of one export. */
static maia_jpeg_encoder_t *g_camera_jpeg;

typedef struct camera_jpeg_sink {
    maia_vfs_fd_t fd;
    uint32_t crc;
    maia_vfs_result_t result;
} camera_jpeg_sink_t;

static maia_vfs_result_t camera_vfs_write_all(maia_vfs_fd_t fd,
                                              const uint8_t *data,
                                              uint32_t length) {
    uint32_t written = 0U;
    unsigned busy = 0U;
    while (written < length) {
        uint32_t done = 0U;
        maia_vfs_result_t result =
            maia_vfs_write(fd, data + written, length - written, &done);
        if (result == MAIA_VFS_BUSY) {
            if (++busy > CAMERA_SD_BUSY_RETRIES) return result;
            maia_task_delay_ticks(1U);
            continue;
        }
        if (result != MAIA_VFS_OK) return result;
        if (done == 0U) return MAIA_VFS_IO_ERROR;
        written += done;
    }
    return MAIA_VFS_OK;
}

static int camera_jpeg_write(void *context, const uint8_t *data,
                             uint32_t length) {
    camera_jpeg_sink_t *sink = (camera_jpeg_sink_t *)context;
    sink->result = camera_vfs_write_all(sink->fd, data, length);
    if (sink->result != MAIA_VFS_OK) return -1;
    sink->crc = camera_crc32_update(sink->crc, data, length);
    return 0;
}

static maia_vfs_result_t camera_retry_mkdir(const char *path) {
    maia_vfs_result_t result = MAIA_VFS_BUSY;
    for (unsigned i = 0U; i < CAMERA_SD_BUSY_RETRIES; ++i) {
        result = maia_vfs_mkdir(path);
        if (result != MAIA_VFS_BUSY) break;
        maia_task_delay_ticks(1U);
    }
    return result == MAIA_VFS_EXISTS ? MAIA_VFS_OK : result;
}

/* Creates the first free <name>_NNN file; never overwrites old photos. */
static maia_vfs_result_t camera_create_indexed(char *path, unsigned digit,
                                               maia_vfs_fd_t *fd) {
    maia_vfs_result_t result = MAIA_VFS_EXISTS;
    for (uint32_t index = 0U; index < 1000U; ++index) {
        camera_sd_set_index(path, digit, index);
        result = camera_sd_retry_open(
            path, MAIA_VFS_OPEN_WRITE | MAIA_VFS_OPEN_CREATE_NEW, fd);
        if (result != MAIA_VFS_EXISTS) break;
    }
    return result;
}

static int camera_wait_usb_mounted(void) {
    maia_tab5_usb_status_t status;
    for (uint32_t waited = 0U;; waited += 100U) {
        maia_tab5_usb_storage_get_status(&status);
        if (status.state == MAIA_TAB5_USB_MOUNTED) break;
        if (waited >= CAMERA_USB_MOUNT_WAIT_MS) {
            maia_console_puts("camera.jpeg_usb: state=");
            maia_console_puts(maia_tab5_usb_state_name(status.state));
            maia_console_puts("\n");
            return 0;
        }
        camera_delay_ms(100U);
    }
    return 1;
}

static maia_vfs_result_t camera_copy_file(const char *source,
                                          maia_vfs_fd_t target) {
    maia_vfs_fd_t fd = 0U;
    maia_vfs_result_t result =
        camera_sd_retry_open(source, MAIA_VFS_OPEN_READ, &fd);
    if (result != MAIA_VFS_OK) return result;
    for (;;) {
        uint32_t done = 0U;
        /* The encoder output buffer is idle once the JPEG is closed. */
        result = maia_vfs_read(fd, g_camera_jpeg->out,
                               sizeof(g_camera_jpeg->out), &done);
        if (result == MAIA_VFS_BUSY) {
            maia_task_delay_ticks(1U);
            continue;
        }
        if (result != MAIA_VFS_OK || done == 0U) break;
        result = camera_vfs_write_all(target, g_camera_jpeg->out, done);
        if (result != MAIA_VFS_OK) break;
    }
    if (camera_sd_retry_close(fd) != MAIA_VFS_OK && result == MAIA_VFS_OK) {
        result = MAIA_VFS_IO_ERROR;
    }
    return result;
}

#ifdef MAIA_DIAGNOSTIC_CAMERA_MJPEG
#define CAMERA_MJPEG_QUALITY 80U
#define CAMERA_MJPEG_SCALE_SHIFT 1U
#define CAMERA_MJPEG_WIDTH (MAIA_CAMERA_RAW8_WIDTH >> CAMERA_MJPEG_SCALE_SHIFT)
#define CAMERA_MJPEG_HEIGHT \
    (MAIA_CAMERA_RAW8_HEIGHT >> CAMERA_MJPEG_SCALE_SHIFT)
#define CAMERA_MJPEG_PROVISIONAL_US 200000U

/* Heap-backed like the photo encoder; static SRAM stays untouched. */
typedef struct camera_mjpeg_heap {
    maia_jpeg_encoder_t encoder;
    uint32_t sizes[MAIA_CAMERA_MJPEG_FRAMES];
} camera_mjpeg_heap_t;

static struct {
    camera_mjpeg_heap_t *heap;
    maia_vfs_fd_t fd;
    int open;
    int have_gain;
    uint16_t gain[3];
    maia_vfs_result_t result;
    maia_jpeg_result_t encoded;
    uint32_t frames;
    uint32_t movi_bytes;
    uint32_t max_frame_bytes;
    uint32_t encode_us;
    uint64_t first_us;
    uint64_t last_us;
    char path[sizeof(CAMERA_SD_DIRECTORY "/clip_000.avi")];
} g_camera_mjpeg;

static maia_vfs_result_t camera_vfs_seek(maia_vfs_fd_t fd, uint32_t offset) {
    maia_vfs_result_t result = MAIA_VFS_BUSY;
    for (unsigned i = 0U; i < CAMERA_SD_BUSY_RETRIES; ++i) {
        result = maia_vfs_seek(fd, offset);
        if (result != MAIA_VFS_BUSY) break;
        maia_task_delay_ticks(1U);
    }
    return result;
}

static maia_vfs_result_t camera_mjpeg_begin(void) {
    static const char path[] = CAMERA_SD_DIRECTORY "/clip_000.avi";
    for (unsigned i = 0U; i < sizeof(path); ++i) {
        g_camera_mjpeg.path[i] = path[i];
    }
    g_camera_mjpeg.heap =
        maia_newlib_heap_alloc(sizeof(*g_camera_mjpeg.heap));
    if (g_camera_mjpeg.heap == 0) return MAIA_VFS_NO_MEMORY;
    if (!maia_fatfs_is_mounted()) return MAIA_VFS_NOT_MOUNTED;
    maia_vfs_result_t result = camera_retry_mkdir(CAMERA_SD_DIRECTORY);
    if (result != MAIA_VFS_OK) return result;
    result = camera_create_indexed(
        g_camera_mjpeg.path, sizeof(CAMERA_SD_DIRECTORY "/clip_") - 1U,
        &g_camera_mjpeg.fd);
    if (result != MAIA_VFS_OK) return result;
    g_camera_mjpeg.open = 1;
    uint8_t header[MAIA_AVI_HEADER_BYTES];
    const maia_avi_mjpeg_info_t info = {
        CAMERA_MJPEG_WIDTH, CAMERA_MJPEG_HEIGHT, CAMERA_MJPEG_PROVISIONAL_US,
        0U, 0U, 0U};
    if (maia_avi_mjpeg_header(header, &info) != 0) return MAIA_VFS_INVALID;
    return camera_vfs_write_all(g_camera_mjpeg.fd, header, sizeof(header));
}

/* Appends one half-scale JPEG chunk to /sd/MCVS/clip_NNN.avi. The chunk size
 * is patched after streaming, so no full JPEG buffer is needed. Returns 1 on
 * success; the first failure is latched and stops later appends. */
static int camera_mjpeg_append(const uint8_t *raw) {
    if (g_camera_mjpeg.result != MAIA_VFS_OK ||
        g_camera_mjpeg.encoded != MAIA_JPEG_OK ||
        g_camera_mjpeg.frames >= MAIA_CAMERA_MJPEG_FRAMES) {
        return 0;
    }
    uint64_t now = maia_time_us();
    if (g_camera_mjpeg.frames == 0U) {
        g_camera_mjpeg.first_us = now;
        if (g_camera_mjpeg.heap == 0) {
            g_camera_mjpeg.result = camera_mjpeg_begin();
            if (g_camera_mjpeg.result != MAIA_VFS_OK) return 0;
        }
    }
    g_camera_mjpeg.last_us = now;
    const uint32_t stride = CAMERA_FRAME_BYTES / MAIA_CAMERA_RAW8_HEIGHT;
    if (!g_camera_mjpeg.have_gain) {
        uint32_t samples = 0U;
        g_camera_mjpeg.have_gain =
            maia_awb_grayworld_rgb565(raw, MAIA_CAMERA_RAW8_WIDTH,
                                      MAIA_CAMERA_RAW8_HEIGHT, stride, 4U,
                                      g_camera_mjpeg.gain,
                                      &samples) == MAIA_AWB_OK;
        camera_log_hex("mjpeg_awb_ok", (uint32_t)g_camera_mjpeg.have_gain);
        camera_log_hex("mjpeg_awb_gain_r_q8", g_camera_mjpeg.gain[0]);
        camera_log_hex("mjpeg_awb_gain_b_q8", g_camera_mjpeg.gain[2]);
    }
    const uint32_t chunk_offset =
        MAIA_AVI_HEADER_BYTES + g_camera_mjpeg.movi_bytes;
    uint8_t chunk[MAIA_AVI_CHUNK_HEADER_BYTES];
    maia_avi_chunk_header(chunk, 0U);
    maia_vfs_result_t result =
        camera_vfs_write_all(g_camera_mjpeg.fd, chunk, sizeof(chunk));
    camera_jpeg_sink_t sink = {g_camera_mjpeg.fd, 0xFFFFFFFFU, MAIA_VFS_OK};
    uint32_t jpeg_bytes = 0U;
    uint64_t started = maia_time_us();
    if (result == MAIA_VFS_OK) {
        g_camera_mjpeg.encoded = maia_jpeg_encode_rgb565_scaled(
            &g_camera_mjpeg.heap->encoder, raw, MAIA_CAMERA_RAW8_WIDTH,
            MAIA_CAMERA_RAW8_HEIGHT, stride, CAMERA_MJPEG_SCALE_SHIFT,
            CAMERA_MJPEG_QUALITY,
            g_camera_mjpeg.have_gain ? g_camera_mjpeg.gain : NULL,
            camera_jpeg_write, &sink, &jpeg_bytes);
        result = sink.result;
    }
    g_camera_mjpeg.encode_us += (uint32_t)(maia_time_us() - started);
    if (result == MAIA_VFS_OK && g_camera_mjpeg.encoded == MAIA_JPEG_OK) {
        maia_avi_chunk_header(chunk, jpeg_bytes);
        result = camera_vfs_seek(g_camera_mjpeg.fd, chunk_offset);
        if (result == MAIA_VFS_OK) {
            result = camera_vfs_write_all(g_camera_mjpeg.fd, chunk,
                                          sizeof(chunk));
        }
        if (result == MAIA_VFS_OK) {
            result = camera_vfs_seek(
                g_camera_mjpeg.fd,
                chunk_offset + MAIA_AVI_CHUNK_HEADER_BYTES + jpeg_bytes);
        }
        if (result == MAIA_VFS_OK && (jpeg_bytes & 1U) != 0U) {
            static const uint8_t pad = 0U;
            result = camera_vfs_write_all(g_camera_mjpeg.fd, &pad, 1U);
        }
    }
    g_camera_mjpeg.result = result;
    if (result != MAIA_VFS_OK || g_camera_mjpeg.encoded != MAIA_JPEG_OK) {
        return 0;
    }
    g_camera_mjpeg.heap->sizes[g_camera_mjpeg.frames++] = jpeg_bytes;
    g_camera_mjpeg.movi_bytes += maia_avi_chunk_bytes(jpeg_bytes);
    if (jpeg_bytes > g_camera_mjpeg.max_frame_bytes) {
        g_camera_mjpeg.max_frame_bytes = jpeg_bytes;
    }
    camera_log_hex("mjpeg_frame_bytes", jpeg_bytes);
    return 1;
}

/* Writes idx1, rewrites the header with the measured frame period, verifies
 * the clip by readback and copies it to /usb/Temp/clip_NNN.avi. */
void maia_camera_mjpeg_finish(void) {
    char usb_path[] = CAMERA_USB_DIRECTORY "/clip_000.avi";
    maia_vfs_result_t result = g_camera_mjpeg.result;
    maia_vfs_result_t usb = MAIA_VFS_NOT_MOUNTED;
    uint32_t us_per_frame = CAMERA_MJPEG_PROVISIONAL_US;
    uint32_t file_bytes = 0U;
    uint32_t sd_crc = 0U;
    uint32_t sd_bytes = 0U;
    uint32_t usb_crc = 0U;
    uint32_t usb_bytes = 0U;
    int saved = 0;
    int copied = 0;

    if (g_camera_mjpeg.frames > 1U) {
        uint64_t span = g_camera_mjpeg.last_us - g_camera_mjpeg.first_us;
        uint64_t period = span / (g_camera_mjpeg.frames - 1U);
        if (period > 0U && period <= UINT32_MAX) us_per_frame = (uint32_t)period;
    }
    if (g_camera_mjpeg.open) {
        if (result == MAIA_VFS_OK && g_camera_mjpeg.frames == 0U) {
            result = MAIA_VFS_INVALID;
        }
        uint8_t entry[MAIA_AVI_INDEX_ENTRY_BYTES];
        if (result == MAIA_VFS_OK) {
            maia_avi_index_header(entry, g_camera_mjpeg.frames);
            result = camera_vfs_write_all(g_camera_mjpeg.fd, entry,
                                          MAIA_AVI_INDEX_HEADER_BYTES);
        }
        uint32_t movi_offset = 4U;
        for (uint32_t i = 0U;
             result == MAIA_VFS_OK && i < g_camera_mjpeg.frames; ++i) {
            uint32_t size = g_camera_mjpeg.heap->sizes[i];
            maia_avi_index_entry(entry, movi_offset, size);
            result = camera_vfs_write_all(g_camera_mjpeg.fd, entry,
                                          sizeof(entry));
            movi_offset += maia_avi_chunk_bytes(size);
        }
        if (result == MAIA_VFS_OK) {
            uint8_t header[MAIA_AVI_HEADER_BYTES];
            const maia_avi_mjpeg_info_t info = {
                CAMERA_MJPEG_WIDTH, CAMERA_MJPEG_HEIGHT, us_per_frame,
                g_camera_mjpeg.frames, g_camera_mjpeg.movi_bytes,
                g_camera_mjpeg.max_frame_bytes};
            result = maia_avi_mjpeg_header(header, &info) == 0
                         ? camera_vfs_seek(g_camera_mjpeg.fd, 0U)
                         : MAIA_VFS_INVALID;
            if (result == MAIA_VFS_OK) {
                result = camera_vfs_write_all(g_camera_mjpeg.fd, header,
                                              sizeof(header));
            }
        }
        if (camera_sd_retry_close(g_camera_mjpeg.fd) != MAIA_VFS_OK &&
            result == MAIA_VFS_OK) {
            result = MAIA_VFS_IO_ERROR;
        }
        g_camera_mjpeg.open = 0;
    }
    file_bytes = MAIA_AVI_HEADER_BYTES + g_camera_mjpeg.movi_bytes +
                 MAIA_AVI_INDEX_HEADER_BYTES +
                 g_camera_mjpeg.frames * MAIA_AVI_INDEX_ENTRY_BYTES;
    if (result != MAIA_VFS_OK || g_camera_mjpeg.encoded != MAIA_JPEG_OK) {
        goto report;
    }
    result = camera_sd_file_crc(g_camera_mjpeg.path, &sd_crc, &sd_bytes);
    saved = result == MAIA_VFS_OK && sd_bytes == file_bytes;
    if (!saved) goto report;

    /* camera_copy_file() borrows the idle encoder output buffer. */
    g_camera_jpeg = &g_camera_mjpeg.heap->encoder;
    if (!camera_wait_usb_mounted()) goto report;
    usb = camera_retry_mkdir(CAMERA_USB_DIRECTORY);
    if (usb != MAIA_VFS_OK) goto report;
    maia_vfs_fd_t target = 0U;
    usb = camera_create_indexed(
        usb_path, sizeof(CAMERA_USB_DIRECTORY "/clip_") - 1U, &target);
    if (usb != MAIA_VFS_OK) goto report;
    usb = camera_copy_file(g_camera_mjpeg.path, target);
    if (camera_sd_retry_close(target) != MAIA_VFS_OK && usb == MAIA_VFS_OK) {
        usb = MAIA_VFS_IO_ERROR;
    }
    if (usb != MAIA_VFS_OK) goto report;
    usb = camera_sd_file_crc(usb_path, &usb_crc, &usb_bytes);
    copied = usb == MAIA_VFS_OK && usb_crc == sd_crc && usb_bytes == sd_bytes;

report:
    g_camera_jpeg = 0;
    maia_newlib_heap_free(g_camera_mjpeg.heap);
    g_camera_mjpeg.heap = 0;
    maia_console_puts("camera.mjpeg: path=");
    maia_console_puts(g_camera_mjpeg.path);
    maia_console_puts(" usb_path=");
    maia_console_puts(usb_path);
    maia_console_puts("\n");
    camera_log_hex("mjpeg_frames", g_camera_mjpeg.frames);
    camera_log_hex("mjpeg_encode_result", (uint32_t)g_camera_mjpeg.encoded);
    camera_log_hex("mjpeg_sd_result", (uint32_t)result);
    camera_log_hex("mjpeg_file_bytes", file_bytes);
    camera_log_hex("mjpeg_readback_bytes", sd_bytes);
    camera_log_hex("mjpeg_crc", sd_crc);
    camera_log_hex("mjpeg_us_per_frame", us_per_frame);
    camera_log_hex("mjpeg_encode_write_us_total", g_camera_mjpeg.encode_us);
    camera_log_hex("mjpeg_usb_result", (uint32_t)usb);
    camera_log_hex("mjpeg_usb_bytes", usb_bytes);
    camera_log_hex("mjpeg_usb_crc", usb_crc);
    maia_console_puts(saved ? "MAIA_CAMERA_MJPEG_SAVED\n"
                            : "MAIA_CAMERA_MJPEG_FAILED\n");
    if (saved) {
        maia_console_puts(copied ? "MAIA_CAMERA_MJPEG_USB_COPIED\n"
                                 : "MAIA_CAMERA_MJPEG_USB_FAILED\n");
    }
}
#else
/* Encodes the unaccepted RGB565 frame (unrotated 1280x720) as a baseline
 * JPEG on /sd/MCVS/photo_NNN.jpg, verifies it by readback, then copies it to
 * /usb/Temp/photo_NNN.jpg and verifies the copy. Diagnostic export only. */
static void camera_save_jpeg(const uint8_t *raw) {
    char path[] = CAMERA_SD_DIRECTORY "/photo_000.jpg";
    char usb_path[] = CAMERA_USB_DIRECTORY "/photo_000.jpg";
    const unsigned digit = sizeof(CAMERA_SD_DIRECTORY "/photo_") - 1U;
    const unsigned usb_digit = sizeof(CAMERA_USB_DIRECTORY "/photo_") - 1U;
    camera_jpeg_sink_t sink = {0U, 0xFFFFFFFFU, MAIA_VFS_OK};
    maia_jpeg_result_t encoded = MAIA_JPEG_INVALID;
    maia_vfs_result_t result = MAIA_VFS_NOT_MOUNTED;
    maia_vfs_result_t usb = MAIA_VFS_NOT_MOUNTED;
    uint32_t jpeg_bytes = 0U;
    uint32_t jpeg_crc = 0U;
    uint32_t check_crc = 0U;
    uint32_t check_bytes = 0U;
    uint32_t usb_crc = 0U;
    uint32_t usb_bytes = 0U;
    uint32_t encode_us = 0U;
    int saved = 0;
    int copied = 0;

    g_camera_jpeg = maia_newlib_heap_alloc(sizeof(*g_camera_jpeg));
    if (g_camera_jpeg == 0) {
        result = MAIA_VFS_NO_MEMORY;
        goto report;
    }
    if (!maia_fatfs_is_mounted()) goto report;
    result = camera_retry_mkdir(CAMERA_SD_DIRECTORY);
    if (result != MAIA_VFS_OK) goto report;
    result = camera_create_indexed(path, digit, &sink.fd);
    if (result != MAIA_VFS_OK) goto report;
    /* The ISP CCM is off, so white balance is applied while encoding. */
    uint16_t awb_gain[3];
    uint32_t awb_samples = 0U;
    maia_awb_result_t awb = maia_awb_grayworld_rgb565(
        raw, MAIA_CAMERA_RAW8_WIDTH, MAIA_CAMERA_RAW8_HEIGHT,
        CAMERA_FRAME_BYTES / MAIA_CAMERA_RAW8_HEIGHT, 4U, awb_gain,
        &awb_samples);
    camera_log_hex("jpeg_awb_result", (uint32_t)awb);
    camera_log_hex("jpeg_awb_samples", awb_samples);
    camera_log_hex("jpeg_awb_gain_r_q8", awb_gain[0]);
    camera_log_hex("jpeg_awb_gain_b_q8", awb_gain[2]);
    uint64_t started = maia_time_us();
    encoded = maia_jpeg_encode_rgb565_gain(
        g_camera_jpeg, raw, MAIA_CAMERA_RAW8_WIDTH, MAIA_CAMERA_RAW8_HEIGHT,
        CAMERA_FRAME_BYTES / MAIA_CAMERA_RAW8_HEIGHT, CAMERA_JPEG_QUALITY,
        awb == MAIA_AWB_OK ? awb_gain : NULL, camera_jpeg_write, &sink,
        &jpeg_bytes);
    encode_us = (uint32_t)(maia_time_us() - started);
    result = sink.result;
    if (camera_sd_retry_close(sink.fd) != MAIA_VFS_OK &&
        result == MAIA_VFS_OK) {
        result = MAIA_VFS_IO_ERROR;
    }
    if (encoded != MAIA_JPEG_OK || result != MAIA_VFS_OK) goto report;
    jpeg_crc = ~sink.crc;
    result = camera_sd_file_crc(path, &check_crc, &check_bytes);
    saved = result == MAIA_VFS_OK && check_crc == jpeg_crc &&
            check_bytes == jpeg_bytes;
    if (!saved) goto report;

    if (!camera_wait_usb_mounted()) goto report;
    usb = camera_retry_mkdir(CAMERA_USB_DIRECTORY);
    if (usb != MAIA_VFS_OK) goto report;
    maia_vfs_fd_t target = 0U;
    usb = camera_create_indexed(usb_path, usb_digit, &target);
    if (usb != MAIA_VFS_OK) goto report;
    usb = camera_copy_file(path, target);
    if (camera_sd_retry_close(target) != MAIA_VFS_OK && usb == MAIA_VFS_OK) {
        usb = MAIA_VFS_IO_ERROR;
    }
    if (usb != MAIA_VFS_OK) goto report;
    usb = camera_sd_file_crc(usb_path, &usb_crc, &usb_bytes);
    copied = usb == MAIA_VFS_OK && usb_crc == jpeg_crc &&
             usb_bytes == jpeg_bytes;

report:
    maia_newlib_heap_free(g_camera_jpeg);
    g_camera_jpeg = 0;
    maia_console_puts("camera.jpeg: path=");
    maia_console_puts(path);
    maia_console_puts(" usb_path=");
    maia_console_puts(usb_path);
    maia_console_puts("\n");
    camera_log_hex("jpeg_encode_result", (uint32_t)encoded);
    camera_log_hex("jpeg_sd_result", (uint32_t)result);
    camera_log_hex("jpeg_bytes", jpeg_bytes);
    camera_log_hex("jpeg_crc", jpeg_crc);
    camera_log_hex("jpeg_readback_crc", check_crc);
    camera_log_hex("jpeg_encode_us", encode_us);
    camera_log_hex("jpeg_usb_result", (uint32_t)usb);
    camera_log_hex("jpeg_usb_bytes", usb_bytes);
    camera_log_hex("jpeg_usb_crc", usb_crc);
    maia_console_puts(saved ? "MAIA_CAMERA_JPEG_SAVED\n"
                            : "MAIA_CAMERA_JPEG_FAILED\n");
    if (saved) {
        maia_console_puts(copied ? "MAIA_CAMERA_JPEG_USB_COPIED\n"
                                 : "MAIA_CAMERA_JPEG_USB_FAILED\n");
    }
}
#endif /* MAIA_DIAGNOSTIC_CAMERA_MJPEG */
#endif /* MAIA_DIAGNOSTIC_CAMERA_JPEG */
#endif

#if !defined(MAIA_DIAGNOSTIC_CAMERA_MJPEG) && !defined(MAIA_TAB5_CAMERA_APP)
static void camera_log_row(uint32_t row, uint32_t crc, uint32_t samples,
                           uint32_t range) {
    static const char digits[] = "0123456789abcdef";
    char text[] = "camera.row: 00000000 00000000 00000000 00000000\n";
    const uint32_t values[] = {row, crc, samples, range};
    const unsigned offsets[] = {12U, 21U, 30U, 39U};
    for (unsigned field = 0U; field < 4U; ++field) {
        for (unsigned i = 0U; i < 8U; ++i) {
            text[offsets[field] + i] =
                digits[(values[field] >> (28U - 4U * i)) & 0xFU];
        }
    }
    maia_console_puts(text);
}
#endif

static int camera_channel_state_active(uint32_t chen0, uint32_t abort) {
    return (chen0 & CAMERA_DMA_CHANNEL_STATE_MASK) != 0U ||
           (abort & CAMERA_DMA_CHANNEL_BIT) != 0U;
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
        (camera_read(CAMERA_DMA_ABORT) & CAMERA_DMA_CHANNEL_BIT) != 0U ||
        (camera_read(CAMERA_DMA_GLOBAL_INTSTATUS0) &
         CAMERA_DMA_CHANNEL_BIT) != 0U ||
        camera_read(CAMERA_DMA_CHANNEL_INTSTATUS0) != 0U ||
        camera_read(CAMERA_DMA_CHANNEL_INTSTATUS1) != 0U ||
        (camera_read(CAMERA_DMA_FIFO) &
         CAMERA_DMA_FIFO_REMAINING_MASK) != 0U) {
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
    uint32_t status = camera_read(CAMERA_DMA_CHANNEL_INTSTATUS0);
    uint32_t clear = status & CAMERA_DMA_CLEARABLE;
    if (clear != 0U) camera_write(CAMERA_DMA_CLEAR, clear);
    if (camera_read(CAMERA_DMA_CHANNEL_INTSTATUS0) != 0U ||
        (camera_read(CAMERA_DMA_GLOBAL_INTSTATUS0) &
         CAMERA_DMA_CHANNEL_BIT) != 0U ||
        camera_read(CAMERA_DMA_CHANNEL_INTSTATUS1) != 0U ||
        (camera_read(CAMERA_DMA_CHEN0) & CAMERA_DMA_CHANNEL_STATE_MASK) != 0U ||
        (camera_read(CAMERA_DMA_ABORT) & CAMERA_DMA_CHANNEL_BIT) != 0U ||
        (camera_read(CAMERA_DMA_FIFO) &
         CAMERA_DMA_FIFO_REMAINING_MASK) != 0U) {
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
    camera_log_hex("brg_dma_req_cfg_before", *old_dma_req);
    camera_log_hex("brg_dma_cfg_upd_by_blk_before",
                   (*old_dma_req & CSI_BRIDGE_DMA_CFG_UPD_BY_BLK) >> 12U);
    camera_log_hex("brg_dmablk_size_before",
                   camera_read(CSI_BRIDGE_DMABLK_SIZE));
    uint32_t buffer_depth =
        (*old_flow & CSI_BRIDGE_FLOW_DEPTH_MASK) >> 16U;
    camera_log_hex("brg_buffer_depth_before", buffer_depth);
    if (buffer_depth != 0U) return 0;
    *changed = 1;

    uint32_t frame = (*old_frame & ~0x00FFFFFFU) |
                     (CAMERA_BRIDGE_HADR << 12U) | plan->vadr_rows;
    uint32_t type = (*old_type & ~0x00003F3FU) | 0x00002F12U;
    uint32_t flow = 960U;
    uint32_t dma_req = (*old_dma_req & ~0xFFFU) | 512U;
    camera_write(CSI_BRIDGE_FRAME_CFG, frame);
    camera_write(CSI_BRIDGE_DATA_TYPE_CFG, type);
    camera_write(CSI_BRIDGE_BUF_FLOW_CTL, flow);
    camera_write(CSI_BRIDGE_DMA_REQ_CFG, dma_req);
    uint32_t configured_dma_req = camera_read(CSI_BRIDGE_DMA_REQ_CFG);
    camera_log_hex("brg_dma_req_cfg_configured", configured_dma_req);
    camera_log_hex("brg_dma_cfg_upd_by_blk_configured",
                   (configured_dma_req & CSI_BRIDGE_DMA_CFG_UPD_BY_BLK) >>
                       12U);
    camera_log_hex("brg_dmablk_size_configured",
                   camera_read(CSI_BRIDGE_DMABLK_SIZE));
    return camera_read(CSI_BRIDGE_FRAME_CFG) == frame &&
           camera_read(CSI_BRIDGE_DATA_TYPE_CFG) == type &&
           (camera_read(CSI_BRIDGE_BUF_FLOW_CTL) &
            CSI_BRIDGE_FLOW_AFULL_MASK) == flow &&
           (camera_read(CSI_BRIDGE_BUF_FLOW_CTL) &
            CSI_BRIDGE_FLOW_DEPTH_MASK) == 0U &&
           camera_read(CSI_BRIDGE_DMA_REQ_CFG) == dma_req;
}

static int camera_restore_bridge(uint32_t old_frame, uint32_t old_type,
                                 uint32_t old_flow, uint32_t old_dma_req) {
    camera_write(CSI_BRIDGE_FRAME_CFG, old_frame);
    camera_write(CSI_BRIDGE_DATA_TYPE_CFG, old_type);
    camera_write(CSI_BRIDGE_BUF_FLOW_CTL,
                 old_flow & CSI_BRIDGE_FLOW_AFULL_MASK);
    camera_write(CSI_BRIDGE_DMA_REQ_CFG, old_dma_req);
    uint32_t enable = camera_read(CSI_BRIDGE_ENABLE);
    uint32_t frame = camera_read(CSI_BRIDGE_FRAME_CFG);
    uint32_t type = camera_read(CSI_BRIDGE_DATA_TYPE_CFG);
    uint32_t flow = camera_read(CSI_BRIDGE_BUF_FLOW_CTL);
    uint32_t dma_req = camera_read(CSI_BRIDGE_DMA_REQ_CFG);
    int restored = enable == 0U && frame == old_frame && type == old_type &&
                   (flow & CSI_BRIDGE_FLOW_AFULL_MASK) ==
                       (old_flow & CSI_BRIDGE_FLOW_AFULL_MASK) &&
                   (flow & CSI_BRIDGE_FLOW_DEPTH_MASK) == 0U &&
                   dma_req == old_dma_req;
    if (!restored) {
        camera_log_hex("restore_brg_enable", enable);
        camera_log_hex("restore_brg_frame_expected", old_frame);
        camera_log_hex("restore_brg_frame_observed", frame);
        camera_log_hex("restore_brg_type_expected", old_type);
        camera_log_hex("restore_brg_type_observed", type);
        camera_log_hex("restore_brg_flow_expected",
                       old_flow & CSI_BRIDGE_FLOW_AFULL_MASK);
        camera_log_hex("restore_brg_flow_observed", flow);
        camera_log_hex("restore_brg_depth_observed",
                       (flow & CSI_BRIDGE_FLOW_DEPTH_MASK) >> 16U);
        camera_log_hex("restore_brg_dma_expected", old_dma_req);
        camera_log_hex("restore_brg_dma_observed", dma_req);
    }
    return restored;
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
#ifdef MAIA_TAB5_CAMERA_APP
    if (edit_lease && maia_lcd_output_edit_abort() != MAIA_OK) {
#else
    if (edit_lease && maia_lcd_output_edit_publish() != MAIA_OK) {
#endif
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

#ifdef MAIA_CAMERA_BURST_TEST
/* Follow the pinned esp_cam_ctlr_csi.c single-block reconfiguration order.
 * Core 0 only. The IRQ probe enables CH2 signaling before CHEN.
 * On any failure fall through to the existing bounded stop and quarantine. */
static int camera_burst_rearm(camera_burst_t *b, uint32_t destination) {
    if (b->fault || b->done != b->rearmed + 1U || burst_finished(b)) return 0;
    uint32_t offset, expected, actual;
    camera_write(CAMERA_DMA_CLEAR, b->status);
    if (camera_read(CAMERA_DMA_CHANNEL_INTSTATUS0) ||
        camera_read(CAMERA_DMA_CHANNEL_INTSTATUS1) ||
        (camera_read(CAMERA_DMA_GLOBAL_INTSTATUS0) & CAMERA_DMA_CHANNEL_BIT) ||
        camera_channel_state_active(camera_read(CAMERA_DMA_CHEN0), camera_read(CAMERA_DMA_ABORT)) ||
        camera_read(CSI_BRIDGE_ENABLE) != 1U ||
        !camera_configure_dma(destination, &offset, &expected, &actual)) return 0;
    uintptr_t irq = maia_arch_irq_save_local();
    int ready = !camera_read(CAMERA_DMA_CHANNEL_INTSTATUS0) &&
                !(camera_read(CSI_BRIDGE_BUF_FLOW_CTL) & CSI_BRIDGE_FLOW_DEPTH_MASK) &&
                !(camera_read(CSI_BRIDGE_INT_RAW) & ~0x20U);
#ifdef MAIA_CAMERA_IRQ_TEST
    if (ready) {
        camera_write(CAMERA_DMA_SIGNAL, CAMERA_DMA_DONE | CAMERA_DMA_ERRORS);
        ready = (camera_read(CAMERA_DMA_SIGNAL) & (CAMERA_DMA_DONE | CAMERA_DMA_ERRORS))
                == (CAMERA_DMA_DONE | CAMERA_DMA_ERRORS);
    }
#endif
    if (ready) camera_write(CAMERA_DMA_CHEN0, CAMERA_DMA_CHEN_ENABLE);
    int armed = ready && (camera_read(CAMERA_DMA_CHEN0) & CAMERA_DMA_CHANNEL_BIT);
    maia_arch_irq_restore_local(irq);
    if (armed) ++b->rearmed;
    return armed;
}

static int camera_burst_check(camera_burst_t *b, uint64_t start, uint32_t status) {
    b->status = status;
    b->raw = camera_read(CAMERA_DMA_COMPLETED_ITEMS) & CAMERA_DMA_COMPLETED_ITEMS_MASK;
    b->bridge = camera_read(CSI_BRIDGE_INT_RAW);
    b->depth = (camera_read(CSI_BRIDGE_BUF_FLOW_CTL) & CSI_BRIDGE_FLOW_DEPTH_MASK) >> 16;
    int active = camera_channel_state_active(camera_read(CAMERA_DMA_CHEN0),
                                             camera_read(CAMERA_DMA_ABORT));
    return burst_accept(b, (unsigned)(maia_time_us() - start),
                      CAMERA_DMA_EXPECTED_OUTPUT_ITEMS, active,
                      camera_read(CAMERA_DMA_FIFO) & CAMERA_DMA_FIFO_REMAINING_MASK,
                      camera_read(CAMERA_DMA_CHANNEL_INTSTATUS1));
}

#ifdef MAIA_CAMERA_OVERLAP_TEST
#include "preview_overlap_p4.h"
#endif
#ifdef MAIA_CAMERA_IRQ_TEST
#include "preview_irq_p4.h"
#elif !defined(MAIA_CAMERA_OVERLAP_TEST)
static uint32_t camera_burst_run(camera_burst_t *b, uint32_t destination,
                                  uint64_t start, uint32_t status) {
    for (unsigned i = 0; i < BURST_LIMIT; ++i) {
        if (!camera_burst_check(b, start, status)) break;
        if (b->done == BURST_LIMIT) break;
        if (!camera_burst_rearm(b, destination)) {
            b->fault = 2;
            break;
        }
        for (unsigned tick = 0; tick < CAMERA_DMA_WAIT_TICKS; ++tick) {
            status = camera_read(CAMERA_DMA_CHANNEL_INTSTATUS0);
            if (status & CAMERA_DMA_OBSERVED) break;
            maia_task_delay_ticks(1U);
        }
    }
    return status;
}
#endif
#endif

/* esp_isp_new_processor + esp_isp_enable order (isp_core.c, isp_ll.h). */
static int camera_isp_start(camera_isp_saved_t *saved) {
    saved->ref_clk = camera_read(CLKRST_REF_CLK_CTRL2);
    saved->ctrl25 = camera_read(CLKRST_ISP_CTRL25);
    saved->ctrl26 = camera_read(CLKRST_ISP_CTRL26);
    saved->reset = camera_read(CLKRST_RESET0);
    saved->touched = 1;
    camera_log_hex("isp_saved_ref_clk", saved->ref_clk);
    camera_log_hex("isp_saved_ctrl25", saved->ctrl25);
    camera_log_hex("isp_saved_ctrl26", saved->ctrl26);
    camera_log_hex("isp_saved_reset0", saved->reset);
    if ((saved->reset & CLKRST_ISP_RESET) == 0U) return 0;

    camera_write(CLKRST_ISP_CTRL25,
                 (saved->ctrl25 & ~CLKRST_ISP_FIELDS) |
                     CLKRST_ISP_PLL160_ENABLED);
    camera_write(CLKRST_RESET0, saved->reset & ~CLKRST_ISP_RESET);
    if ((camera_read(CLKRST_RESET0) & CLKRST_ISP_RESET) != 0U) return 0;

    camera_write(ISP_CNTL, 0U);
    camera_write(ISP_INT_CLR, ISP_INT_ALL);
    /* Deviation: vendor writes ~ALL_MASK; no ISP interrupt is routed here. */
    camera_write(ISP_INT_ENA, 0U);
    camera_write(CLKRST_REF_CLK_CTRL2, saved->ref_clk | CLKRST_REF_160M_EN);
    camera_write(CLKRST_ISP_CTRL26,
                 (saved->ctrl26 & ~CLKRST_ISP_DIV_MASK) |
                     CLKRST_ISP_DIV_80MHZ);
    camera_write(ISP_CNTL, ISP_CNTL_RAW8_TO_RGB565);
    camera_write(ISP_CLK_EN, 1U);
    camera_write(ISP_FRAME_CFG, ISP_FRAME_CFG_1280X720);
    camera_write(ISP_YUV_FORMAT, 0U);
    camera_write(ISP_CNTL, ISP_CNTL_RAW8_TO_RGB565 | ISP_CNTL_EN);
    camera_log_hex("isp_cntl", camera_read(ISP_CNTL));
    camera_log_hex("isp_frame_cfg", camera_read(ISP_FRAME_CFG));
    camera_log_hex("isp_clk_en", camera_read(ISP_CLK_EN));
    camera_log_hex("isp_ctrl26", camera_read(CLKRST_ISP_CTRL26));
    camera_log_hex("isp_reset0", camera_read(CLKRST_RESET0));
    return camera_read(ISP_CNTL) == (ISP_CNTL_RAW8_TO_RGB565 | ISP_CNTL_EN) &&
           (camera_read(ISP_FRAME_CFG) & 0x7FFFFFFFU) ==
               ISP_FRAME_CFG_1280X720 &&
           (camera_read(ISP_CLK_EN) & 1U) == 1U &&
           (camera_read(CLKRST_ISP_CTRL26) & CLKRST_ISP_DIV_MASK) ==
               CLKRST_ISP_DIV_80MHZ;
}

/* esp_isp_disable + declaim, then re-park the ISP in reset with the
 * inherited clock fields so the owner parked-state checks still hold. */
static int camera_isp_stop(const camera_isp_saved_t *saved,
                           uint32_t *isp_int_raw) {
    if (!saved->touched) return 1;
    if ((camera_read(CLKRST_RESET0) & CLKRST_ISP_RESET) == 0U) {
        *isp_int_raw = camera_read(ISP_INT_RAW);
        camera_write(ISP_CNTL, 0U);
        camera_write(ISP_INT_CLR, ISP_INT_ALL);
        camera_write(ISP_CLK_EN, 0U);
    }
    camera_write(CLKRST_RESET0,
                 camera_read(CLKRST_RESET0) | CLKRST_ISP_RESET);
    camera_write(CLKRST_ISP_CTRL26, saved->ctrl26);
    camera_write(CLKRST_ISP_CTRL25, saved->ctrl25);
    camera_write(CLKRST_REF_CLK_CTRL2, saved->ref_clk);
    return camera_read(CLKRST_RESET0) == saved->reset &&
           camera_read(CLKRST_ISP_CTRL25) == saved->ctrl25 &&
           camera_read(CLKRST_ISP_CTRL26) == saved->ctrl26 &&
           camera_read(CLKRST_REF_CLK_CTRL2) == saved->ref_clk;
}

static int camera_stopstate_ready(void) {
    for (unsigned tick = 0U; tick < CAMERA_DMA_DRAIN_TICKS; ++tick) {
        if ((camera_read(CSI_HOST_PHY_STOPSTATE) & CSI_HOST_STOPSTATE_MASK) ==
            CSI_HOST_STOPSTATE_MASK) {
            return 1;
        }
        maia_task_delay_ticks(1U);
    }
    return 0;
}

#ifndef MAIA_TAB5_CAMERA_APP
static void camera_fill_black(uint16_t *pixels) {
    for (uint32_t i = 0U;
         i < MAIA_CAMERA_LCD_FRAME_BYTES / sizeof(uint16_t); ++i) {
        pixels[i] = 0U;
    }
}

#endif
#ifdef MAIA_DIAGNOSTIC_CAMERA_VISUAL
/* Magenta marks pixels the camera DMA did not overwrite. */
#define CAMERA_VISUAL_SENTINEL 0xF81FU
#define CAMERA_VISUAL_PIXELS (MAIA_CAMERA_LCD_FRAME_BYTES / sizeof(uint16_t))
#define CAMERA_VISUAL_HOLD_MS 25000U

static void camera_visual_fill_sentinel(uint16_t *pixels) {
    for (uint32_t i = 0U; i < CAMERA_VISUAL_PIXELS; ++i) {
        pixels[i] = CAMERA_VISUAL_SENTINEL;
    }
}

static uint32_t camera_visual_next(uint32_t source) {
    return (1279U - source % 1280U) * 720U + source / 1280U;
}

/*
 * Rotates sensor rows (1280x720, landscape) in place into the physical
 * 720x1280 panel order used by the desktop: (x,y) -> (1279-x)*720+y.
 * Each cycle is rotated once, from its smallest index; leader checks use
 * index arithmetic only. The step budget bounds a pathological cycle walk.
 */
static int camera_visual_rotate(uint16_t *pixels) {
    uint32_t budget = 400000000U;
    for (uint32_t start = 0U; start < CAMERA_VISUAL_PIXELS; ++start) {
        uint32_t probe = camera_visual_next(start);
        while (probe > start) {
            if (budget-- == 0U) {
                return 0;
            }
            probe = camera_visual_next(probe);
        }
        if (probe != start) {
            continue;
        }
        uint16_t carried = pixels[start];
        uint32_t source = start;
        do {
            uint32_t destination = camera_visual_next(source);
            uint16_t displaced = pixels[destination];
            pixels[destination] = carried;
            carried = displaced;
            source = destination;
        } while (source != start);
    }
    return 1;
}

static void camera_visual_show(uint16_t *pixels) {
    uint32_t untouched = 0U;
    uint32_t untouched_rows = 0U;
    for (uint32_t row = 0U; row < 720U; ++row) {
        uint32_t row_untouched = 0U;
        for (uint32_t x = 0U; x < 1280U; ++x) {
            if (pixels[row * 1280U + x] == CAMERA_VISUAL_SENTINEL) {
                ++row_untouched;
            }
        }
        untouched += row_untouched;
        if (row_untouched == 1280U) {
            ++untouched_rows;
        }
    }
    camera_log_hex("visual_sentinel_pixels", untouched);
    camera_log_hex("visual_sentinel_full_rows", untouched_rows);
    int rotated = camera_visual_rotate(pixels);
    camera_log_hex("visual_rotated", (uint32_t)rotated);
    maia_display_set_exclusive(1);
    if (maia_lcd_output_edit_publish() != MAIA_OK) {
        maia_display_set_exclusive(0);
        camera_log_hex("visual_publish_failed", 1U);
        return;
    }
    maia_console_puts("MAIA_CAMERA_VISUAL_DIAGNOSTIC_SHOWN (not accepted)\n");
    camera_delay_ms(CAMERA_VISUAL_HOLD_MS);
    maia_display_set_exclusive(0);
    maia_console_puts("MAIA_CAMERA_VISUAL_DIAGNOSTIC_RELEASED\n");
}
#endif

#ifdef MAIA_TAB5_CAMERA_APP
static
#endif
int maia_camera_raw8_capture_probe(
#ifdef MAIA_TAB5_CAMERA_APP
    tab5_camera_sample_t *preview,
#endif
    maia_esp32p4_camera_csi_report_t *dphy_report,
    uint32_t *dma_intstatus_out, uint32_t *bytes_out, uint32_t *crc_out,
    uint32_t *range_out, uint32_t *stage_out, uint32_t *config_offset_out,
    uint32_t *config_expected_out, uint32_t *config_observed_out) {
    if (stage_out != 0) *stage_out = 0U;
    if (dphy_report == 0 || dma_intstatus_out == 0 || bytes_out == 0 ||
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
    *dma_intstatus_out = 0U;
    *bytes_out = 0U;
    *crc_out = 0U;
    *range_out = 0U;
#ifdef MAIA_DIAGNOSTIC_CAMERA_TAIL_SWEEP
    camera_dma_snapshot_t tail_snapshots[5];
    unsigned tail_snapshot_count = 0U;
#endif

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
#ifdef MAIA_TAB5_CAMERA_APP
    if (maia_lcd_output_replace_begin(&pixels) != MAIA_OK) {
#else
    if (maia_lcd_output_edit_begin(&pixels) != MAIA_OK) {
#endif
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
    uint32_t sync_start = destination, sync_bytes = CAMERA_FRAME_BYTES;
    if ((uintptr_t)pixels > UINT32_MAX || (destination & 127U) != 0U
#ifdef MAIA_CAMERA_PREVIEW_EXTENT
        || (destination != DSI_FB_SOURCE && destination != DSI_FB_BACK_SOURCE)
#endif
        ) {
        if (!camera_restore_pre_enable(
                0, saved_config, saved_status_enable, saved_signal,
                global_cfg, chen0, old_frame, old_type, old_flow,
                old_dma_req, 1)) {
            *stage_out = CAMERA_CAPTURE_STAGE_SETUP_RESTORE_FAILED;
        }
        return 0;
    }
#ifdef MAIA_CAMERA_PREVIEW_EXTENT
    _Static_assert(PREVIEW_ITEMS * 8U == CAMERA_FRAME_BYTES, "preview extent");
    static uint32_t marker_sequence; /* Serialized by the camera worker. */
#endif
    uint8_t tail_pattern[CAMERA_DMA_TAIL_PATTERN_BYTES];
    uint8_t tail_saved[CAMERA_DMA_TAIL_PATTERN_BYTES];
    uint32_t tail_pattern_seed = 0U;
    camera_tail_pattern_fill(tail_pattern, &tail_pattern_seed);
#ifdef MAIA_TAB5_CAMERA_APP
    /* Vary the marker on consecutive previews. A match may also be a
     * coincidentally equal pixel byte. Never use this to approve DMA reuse. */
    if (preview) {
        static uint8_t sequence;
        ++sequence;
        for (unsigned i = 0; i < CAMERA_DMA_TAIL_PATTERN_BYTES; ++i)
            tail_pattern[i] ^= sequence;
    }
#endif
    uint8_t *tail = (uint8_t *)pixels + CAMERA_FRAME_BYTES -
                    CAMERA_DMA_TAIL_PATTERN_BYTES;
#ifdef MAIA_DIAGNOSTIC_CAMERA_VISUAL
    camera_visual_fill_sentinel(pixels);
#endif
    for (unsigned i = 0U; i < CAMERA_DMA_TAIL_PATTERN_BYTES; ++i) {
        tail_saved[i] = tail[i];
        tail[i] = tail_pattern[i];
    }
#ifdef MAIA_CAMERA_PREVIEW_EXTENT
#ifdef MAIA_CAMERA_STUDIO_PPA
    /* Recording packs one corrected frame and owns staging for JPEG. */
    int burst_preview = preview && preview->burst.duration_us;
#else
    int burst_preview = preview != NULL;
#endif
    if (burst_preview) {
        _Static_assert(DSI_FB_GUARD == 2U * PREVIEW_GUARD_WORDS &&
                       DSI_FB_BYTES == CAMERA_FRAME_BYTES, "guard layout");
        sync_start -= DSI_FB_GUARD;
        sync_bytes += 2U * DSI_FB_GUARD;
        preview_mark(pixels, ++marker_sequence);
        preview_guards((uint16_t *)(uintptr_t)sync_start, marker_sequence, 1);
        for (unsigned i = 0; i < CAMERA_DMA_TAIL_PATTERN_BYTES; ++i)
            tail_pattern[i] = tail[i];
    }
#endif
#ifdef MAIA_CAMERA_OVERLAP_TEST
    overlap_t overlap;
    overlap = (overlap_t){0};
    int overlap_ready = !burst_preview || overlap_begin(&overlap, pixels, marker_sequence);
#endif
    if (
#ifdef MAIA_CAMERA_OVERLAP_TEST
        !overlap_ready ||
#endif
        !maia_psram_window_edit_prepare_dma_write(sync_start, sync_bytes)) {
        /* Do not touch or publish the marked buffer after a failed handoff. */
        *stage_out = CAMERA_CAPTURE_STAGE_SETUP_RESTORE_FAILED;
        int bridge_restored =
            camera_restore_bridge(old_frame, old_type, old_flow, old_dma_req);
        maia_status_t edit_abort = maia_lcd_output_edit_abort();
        camera_log_hex("lcd_edit_abort_status", (uint32_t)edit_abort);
        if (!bridge_restored || edit_abort != MAIA_OK) {
            *stage_out = CAMERA_CAPTURE_STAGE_SETUP_RESTORE_FAILED;
        }
        return 0;
    }
    *stage_out = CAMERA_CAPTURE_STAGE_CACHE_PREPARED;
    if (!camera_configure_dma(destination, config_offset_out,
                              config_expected_out, config_observed_out)) {
        for (unsigned i = 0U; i < CAMERA_DMA_TAIL_PATTERN_BYTES; ++i) {
            tail[i] = tail_saved[i];
        }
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

    camera_isp_saved_t isp_saved = {0U, 0U, 0U, 0U, 0};
    int isp_started = camera_isp_start(&isp_saved);
    *stage_out = isp_started ? CAMERA_CAPTURE_STAGE_ISP_STARTED
                             : CAMERA_CAPTURE_STAGE_ISP_START_FAILED;
#ifdef MAIA_TAB5_CAMERA_APP
    uint64_t start_wait = maia_time_us();
#endif
    maia_i2c_result_t stream_on = MAIA_I2C_INVALID;
    if (isp_started) {
        stream_on = maia_tab5_camera_stream_set(camera_delay_ms, 1);
    }
    int stream_started = isp_started && stream_on == MAIA_I2C_OK;
    if (stream_started) {
        *stage_out = CAMERA_CAPTURE_STAGE_SENSOR_STREAMING;
    }
    uint32_t status = 0U;
    uint32_t phy_rx_seen = 0U;
    uint32_t stopstate_low = 0xFFFFFFFFU;
#ifdef MAIA_DIAGNOSTIC_CAMERA_ACTIVE_STOP
    uint32_t active_stop_witness_items = 0U;
    int active_stop_witnessed = 0;
#endif
    if (stream_started) {
        for (unsigned tick = 0U; tick < CAMERA_DMA_WAIT_TICKS; ++tick) {
            phy_rx_seen |= camera_read(CSI_HOST_BASE + 0x48U);
            stopstate_low &= camera_read(CSI_HOST_PHY_STOPSTATE);
            status = camera_read(CAMERA_DMA_CHANNEL_INTSTATUS0);
            if ((status & (CAMERA_DMA_DONE | CAMERA_DMA_ERRORS)) != 0U) break;
#ifdef MAIA_DIAGNOSTIC_CAMERA_ACTIVE_STOP
            uint32_t chen0 = camera_read(CAMERA_DMA_CHEN0);
            uint32_t abort = camera_read(CAMERA_DMA_ABORT);
            uint32_t progress_items =
                camera_read(CAMERA_DMA_COMPLETED_ITEMS) &
                CAMERA_DMA_COMPLETED_ITEMS_MASK;
            int transfer_active =
                camera_channel_state_active(chen0, abort) &&
                (abort & CAMERA_DMA_CHANNEL_BIT) == 0U;
            if (camera_dma_active_partial_transfer(
                    status, transfer_active, progress_items,
                    CAMERA_DMA_EXPECTED_OUTPUT_ITEMS)) {
                active_stop_witnessed = 1;
                active_stop_witness_items = progress_items;
                break;
            }
#endif
            maia_task_delay_ticks(1U);
        }
    }
#ifdef MAIA_DIAGNOSTIC_CAMERA_TAIL_SWEEP
    camera_dma_snapshot(&tail_snapshots[tail_snapshot_count++]);
#endif
#ifdef MAIA_TAB5_CAMERA_APP
#ifdef MAIA_CAMERA_BURST_TEST
    if (burst_preview && stream_started) {
#ifdef MAIA_CAMERA_IRQ_TEST
        preview_irq_t session = {.burst = &preview->burst, .start = start_wait,
                                 .destination = destination};
#ifdef MAIA_CAMERA_OVERLAP_TEST
        session.overlap = &overlap;
#endif
        status = preview_irq_run(&session, status);
#elif defined(MAIA_CAMERA_OVERLAP_TEST)
        status = overlap_run(&overlap, &preview->burst, start_wait);
#else
        status = camera_burst_run(&preview->burst, destination, start_wait, status);
#endif
    }
#endif
    if (preview) preview->wait_us = (uint32_t)(maia_time_us() - start_wait);
#endif
    /* Sample the live registers without delaying teardown on console output. */
    uint32_t csi_values[sizeof(camera_csi_snapshot) /
                        sizeof(camera_csi_snapshot[0])];
    for (unsigned i = 0U; i < sizeof(csi_values) / sizeof(csi_values[0]); ++i) {
        csi_values[i] = camera_read(camera_csi_snapshot[i].address);
    }
    uint32_t bridge_dma_req_after = camera_read(CSI_BRIDGE_DMA_REQ_CFG);
    uint32_t bridge_dmablk_size_after =
        camera_read(CSI_BRIDGE_DMABLK_SIZE);
    uint32_t bridge_flow_after_dma_done =
        camera_read(CSI_BRIDGE_BUF_FLOW_CTL);
#ifndef MAIA_DIAGNOSTIC_CAMERA_ACTIVE_STOP
    int stream_value = -1;
    (void)maia_tab5_camera_stream_get(camera_delay_ms, &stream_value);
#endif

    uint32_t status_after_wait = status;
    uint32_t dma_completed_items =
        camera_read(CAMERA_DMA_COMPLETED_ITEMS) &
        CAMERA_DMA_COMPLETED_ITEMS_MASK;
    uint32_t dma_fifo_remaining =
        camera_read(CAMERA_DMA_FIFO) & CAMERA_DMA_FIFO_REMAINING_MASK;
    *bytes_out = dma_completed_items * CAMERA_DMA_TRANSFER_BYTES_PER_ITEM;
    maia_i2c_result_t stream_off =
        maia_tab5_camera_stream_set(camera_delay_ms, 0);
#ifdef MAIA_DIAGNOSTIC_CAMERA_ACTIVE_STOP
    uint32_t dma_progress_items_before_stop =
        camera_read(CAMERA_DMA_COMPLETED_ITEMS) &
        CAMERA_DMA_COMPLETED_ITEMS_MASK;
    dma_completed_items = dma_progress_items_before_stop;
    dma_fifo_remaining =
        camera_read(CAMERA_DMA_FIFO) & CAMERA_DMA_FIFO_REMAINING_MASK;
    *bytes_out = dma_completed_items * CAMERA_DMA_TRANSFER_BYTES_PER_ITEM;
#endif
#ifdef MAIA_DIAGNOSTIC_CAMERA_TAIL_SWEEP
    camera_dma_snapshot(&tail_snapshots[tail_snapshot_count++]);
#endif
    uint32_t bridge_flow_after_stream_off =
        camera_read(CSI_BRIDGE_BUF_FLOW_CTL);
    uint32_t dma_block_ts = camera_read(CAMERA_DMA_CHANNEL_BASE + 0x10U);
    uint32_t dma_ctl0 = camera_read(CAMERA_DMA_CHANNEL_BASE + 0x18U);
    uint32_t dma_ctl1 = camera_read(CAMERA_DMA_CHANNEL_BASE + 0x1CU);
    uint32_t status_before_dma_stop =
        camera_read(CAMERA_DMA_CHANNEL_INTSTATUS0);
    uint32_t chen0_before_dma_stop = camera_read(CAMERA_DMA_CHEN0);
    uint32_t abort_before_dma_stop = camera_read(CAMERA_DMA_ABORT);
    uint32_t chen0_after_dma_stop = chen0_before_dma_stop;
    uint32_t abort_after_dma_stop = abort_before_dma_stop;
    int channel_active_before_dma_stop =
        camera_channel_state_active(chen0_before_dma_stop,
                                    abort_before_dma_stop);
#ifdef MAIA_DIAGNOSTIC_CAMERA_ACTIVE_STOP
    int active_stop_armed =
        active_stop_witnessed && stream_off == MAIA_I2C_OK &&
        (abort_before_dma_stop & CAMERA_DMA_CHANNEL_BIT) == 0U &&
        camera_dma_active_partial_transfer(
            status_before_dma_stop,
            camera_channel_state_active(chen0_before_dma_stop,
                                        abort_before_dma_stop),
            dma_progress_items_before_stop,
            CAMERA_DMA_EXPECTED_OUTPUT_ITEMS);
#endif
    /* A clean DONE is accepted only if it predates the stop request. */
    int drained = camera_dma_destination_stable(
        status_before_dma_stop, channel_active_before_dma_stop);
    int dma_stop_requested = 0;
    status = status_before_dma_stop;
    if (!drained) {
#ifdef MAIA_DIAGNOSTIC_CAMERA_ACTIVE_STOP
        if (!active_stop_armed) {
            uint32_t dma_state_before_stop =
                ((chen0_before_dma_stop & CAMERA_DMA_CHANNEL_STATE_MASK) !=
                         0U
                     ? 1U
                     : 0U) |
                ((abort_before_dma_stop & CAMERA_DMA_CHANNEL_BIT) != 0U
                     ? 2U
                     : 0U);
            *dma_intstatus_out = status_before_dma_stop;
            camera_log_hex("dma_state_before_stop", dma_state_before_stop);
            camera_log_hex("active_stop_witnessed",
                           (uint32_t)active_stop_witnessed);
            camera_log_hex("active_stop_witness_items",
                           active_stop_witness_items);
            camera_log_hex("dma_progress_items_before_stop",
                           dma_progress_items_before_stop);
            camera_log_hex("active_stop_armed", 0U);
            camera_log_hex("stream_off_status", (uint32_t)stream_off);
            camera_log_hex("dma_stop_requested", 0U);
            camera_log_hex("dma_status_before_stop",
                           status_before_dma_stop);
            camera_log_hex("dma_drained", 0U);
            *stage_out = CAMERA_CAPTURE_STAGE_ACTIVE_STOP_NOT_EXERCISED;
            return 0;
        }
#endif
        camera_write(CAMERA_DMA_CHEN0, CAMERA_DMA_CHEN_DISABLE);
        dma_stop_requested = 1;
        for (unsigned tick = 0U; tick < CAMERA_DMA_DRAIN_TICKS; ++tick) {
            status = camera_read(CAMERA_DMA_CHANNEL_INTSTATUS0);
            chen0_after_dma_stop = camera_read(CAMERA_DMA_CHEN0);
            abort_after_dma_stop = camera_read(CAMERA_DMA_ABORT);
            int channel_active = camera_channel_state_active(
                chen0_after_dma_stop, abort_after_dma_stop);
            if (camera_dma_stop_acknowledged(status, channel_active)) {
                drained = 1;
                break;
            }
            maia_task_delay_ticks(1U);
        }
    }
#ifdef MAIA_DIAGNOSTIC_CAMERA_TAIL_SWEEP
    camera_dma_snapshot(&tail_snapshots[tail_snapshot_count++]);
#endif
    *dma_intstatus_out = status;
    uint32_t bridge_flow_after_dma_stop =
        camera_read(CSI_BRIDGE_BUF_FLOW_CTL);
    uint32_t dma_state_before_stop =
        ((chen0_before_dma_stop & CAMERA_DMA_CHANNEL_STATE_MASK) != 0U
             ? 1U
             : 0U) |
        ((abort_before_dma_stop & CAMERA_DMA_CHANNEL_BIT) != 0U ? 2U : 0U);
    camera_log_hex("dma_state_before_stop", dma_state_before_stop);
#ifdef MAIA_DIAGNOSTIC_CAMERA_ACTIVE_STOP
    camera_log_hex("active_stop_witnessed",
                   (uint32_t)active_stop_witnessed);
    camera_log_hex("active_stop_witness_items", active_stop_witness_items);
    camera_log_hex("dma_progress_items_before_stop",
                   dma_progress_items_before_stop);
    camera_log_hex("active_stop_armed", (uint32_t)active_stop_armed);
#endif
    if (!drained) {
        camera_log_hex("isp_started", (uint32_t)isp_started);
        camera_log_hex("stream_on", (uint32_t)stream_on);
#ifdef MAIA_DIAGNOSTIC_CAMERA_ACTIVE_STOP
        camera_log_hex("sensor_stream_readback_skipped", 1U);
#else
        camera_log_hex("sensor_stream", (uint32_t)stream_value);
#endif
        camera_log_hex("stream_off_status", (uint32_t)stream_off);
        camera_log_hex("dma_stop_requested", (uint32_t)dma_stop_requested);
        camera_log_hex("dma_status_before_stop", status_before_dma_stop);
        camera_log_hex("dma_status_final", status);
        camera_log_hex("dma_chen0_after_stop", chen0_after_dma_stop);
        camera_log_hex("dma_abort_after_stop", abort_after_dma_stop);
        camera_log_hex("dma_drained", 0U);
        camera_log_hex("brg_buf_flow_ctl_after_dma_stop",
                       bridge_flow_after_dma_stop);
#ifdef MAIA_DIAGNOSTIC_CAMERA_ACTIVE_STOP
        camera_log_hex("active_gdma_stop_pass", 0U);
#endif
        *stage_out = CAMERA_CAPTURE_STAGE_DMA_STOP_UNVERIFIED;
        return 0;
    }

    camera_write(CSI_BRIDGE_ENABLE, 0U);
#ifdef MAIA_DIAGNOSTIC_CAMERA_TAIL_SWEEP
    camera_dma_snapshot(&tail_snapshots[tail_snapshot_count++]);
#endif
    uint32_t bridge_flow_after_bridge_disable =
        camera_read(CSI_BRIDGE_BUF_FLOW_CTL);
    uint32_t isp_int_raw = 0U;
    int isp_parked = camera_isp_stop(&isp_saved, &isp_int_raw);
#ifdef MAIA_DIAGNOSTIC_CAMERA_TAIL_SWEEP
    camera_dma_snapshot(&tail_snapshots[tail_snapshot_count++]);
#endif
    uint32_t bridge_flow_after_isp_stop =
        camera_read(CSI_BRIDGE_BUF_FLOW_CTL);
    camera_log_hex("isp_started", (uint32_t)isp_started);
    camera_log_hex("stream_on", (uint32_t)stream_on);
    camera_log_hex("csi_phy_rx_or", phy_rx_seen);
    camera_log_hex("csi_stopstate_and", stopstate_low);
    for (unsigned i = 0U; i < sizeof(csi_values) / sizeof(csi_values[0]); ++i) {
        camera_log_hex(camera_csi_snapshot[i].label, csi_values[i]);
    }
#ifdef MAIA_DIAGNOSTIC_CAMERA_ACTIVE_STOP
    camera_log_hex("sensor_stream_readback_skipped", 1U);
#else
    camera_log_hex("sensor_stream", (uint32_t)stream_value);
#endif
    camera_log_hex("dma_intstatus0", status_after_wait);
    camera_log_hex("dma_completed_items", dma_completed_items);
    camera_log_hex("dma_transfer_bytes", *bytes_out);
    camera_log_hex("dma_expected_items", CAMERA_DMA_EXPECTED_OUTPUT_ITEMS);
    camera_log_hex("dma_block_ts", dma_block_ts);
    camera_log_hex("dma_ctl0", dma_ctl0);
    camera_log_hex("dma_ctl1", dma_ctl1);
    camera_log_hex("dma_fifo_remaining", dma_fifo_remaining);
    camera_log_hex("isp_int_raw", isp_int_raw);
    camera_log_hex("brg_dma_req_cfg_after", bridge_dma_req_after);
    camera_log_hex("brg_dma_cfg_upd_by_blk_after",
                   (bridge_dma_req_after &
                    CSI_BRIDGE_DMA_CFG_UPD_BY_BLK) >> 12U);
    camera_log_hex("brg_dmablk_size_after", bridge_dmablk_size_after);
    camera_log_hex("brg_buf_flow_ctl_after_dma_done",
                   bridge_flow_after_dma_done);
    camera_log_hex("brg_buf_flow_ctl_after_stream_off",
                   bridge_flow_after_stream_off);
    camera_log_hex("brg_buf_flow_ctl_after_isp_stop",
                   bridge_flow_after_isp_stop);
    camera_log_hex("brg_buf_flow_ctl_after_bridge_disable",
                   bridge_flow_after_bridge_disable);
    camera_log_hex("brg_buf_flow_ctl_after_dma_drain",
                   bridge_flow_after_dma_stop);
    camera_log_hex("dma_stop_requested", (uint32_t)dma_stop_requested);
    camera_log_hex("dma_status_before_stop", status_before_dma_stop);
    camera_log_hex("dma_chen0_after_stop", chen0_after_dma_stop);
    camera_log_hex("dma_abort_after_stop", abort_after_dma_stop);
    if (!isp_parked) {
        *stage_out = CAMERA_CAPTURE_STAGE_ISP_RESTORE_FAILED;
        return 0;
    }

    int completed = stream_started && stream_off == MAIA_I2C_OK &&
                    (status & CAMERA_DMA_DONE) != 0U &&
                    (status & CAMERA_DMA_ERRORS) == 0U &&
                    dma_completed_items == CAMERA_DMA_EXPECTED_OUTPUT_ITEMS &&
                    dma_fifo_remaining == 0U;
    camera_log_hex("dma_status_final", status);
    camera_log_hex("dma_drained", (uint32_t)drained);
    camera_log_hex("stream_off_status", (uint32_t)stream_off);
    if (!camera_restore_channel(saved_config, saved_status_enable,
                                saved_signal, global_cfg, chen0)) {
        return 0;
    }
    *stage_out = CAMERA_CAPTURE_STAGE_DMA_DRAINED;
    if (!camera_restore_bridge(old_frame, old_type, old_flow, old_dma_req)) {
        return 0;
    }
    *stage_out = CAMERA_CAPTURE_STAGE_REGISTERS_RESTORED;

#ifdef MAIA_DIAGNOSTIC_CAMERA_ACTIVE_STOP
    maia_status_t edit_abort = maia_lcd_output_edit_abort();
    int active_gdma_stop_pass =
        dma_stop_requested && active_stop_armed && active_stop_witnessed &&
        stream_off == MAIA_I2C_OK &&
        (status & CAMERA_DMA_DISABLED) != 0U &&
        (status & (CAMERA_DMA_DONE | CAMERA_DMA_ERRORS)) == 0U &&
        !camera_channel_state_active(chen0_after_dma_stop,
                                     abort_after_dma_stop) &&
        dma_progress_items_before_stop != 0U &&
        dma_progress_items_before_stop < CAMERA_DMA_EXPECTED_OUTPUT_ITEMS &&
        edit_abort == MAIA_OK;
    camera_log_hex("lcd_edit_abort_status", (uint32_t)edit_abort);
    camera_log_hex("active_gdma_stop_pass",
                   (uint32_t)active_gdma_stop_pass);
    if (edit_abort != MAIA_OK) {
        *stage_out = CAMERA_CAPTURE_STAGE_SETUP_RESTORE_FAILED;
        return 0;
    }
    if (active_gdma_stop_pass) {
        *stage_out = CAMERA_CAPTURE_STAGE_ACTIVE_STOP_VERIFIED;
        return 1;
    }
    *stage_out = dma_stop_requested
                     ? CAMERA_CAPTURE_STAGE_ACTIVE_STOP_REJECTED
                     : CAMERA_CAPTURE_STAGE_ACTIVE_STOP_NOT_EXERCISED;
    return 0;
#endif

#ifdef MAIA_CAMERA_PPA_OVERLAP
    /* Do not return either surface to the CPU after a failed DMA2D handoff. */
    if (overlap.ppa_error) return 0;
#endif
    if (stream_off != MAIA_I2C_OK ||
        !maia_psram_window_edit_sync_dma_write(
            sync_start, sync_bytes)) {
        return 0;
    }
    *stage_out = CAMERA_CAPTURE_STAGE_CACHE_SYNCED;
#ifdef MAIA_TAB5_CAMERA_APP
#ifdef MAIA_CAMERA_PREVIEW_EXTENT
    /* Quarantine on either boundary mismatch. Never release a suspect lease. */
    if (burst_preview && !preview_guards((uint16_t *)(uintptr_t)sync_start, marker_sequence, 0)) {
        *stage_out = CAMERA_CAPTURE_STAGE_SETUP_RESTORE_FAILED;
        return 0;
    }
#endif
    /* UQ-031: the validated clip path can be one DMA item short. Never
     * encode marker bytes or leftovers from the previous LCD frame. */
    int valid = stream_started && (status & CAMERA_DMA_DONE) &&
        !(status & CAMERA_DMA_ERRORS) && !dma_fifo_remaining &&
        (completed || dma_completed_items == CAMERA_DMA_EXPECTED_OUTPUT_ITEMS - 1U);
#ifdef MAIA_CAMERA_BURST_TEST
    if (burst_preview && (preview->burst.fault || !burst_finished(&preview->burst) ||
                    preview->burst.rearmed + 1U != preview->burst.done ||
                    (camera_read(CSI_BRIDGE_INT_RAW) & ~0x20U))) valid = 0;
#endif
#ifdef MAIA_CAMERA_OVERLAP_TEST
    if (burst_preview) {
        if (!overlap_sync(&overlap, 1)) return 0;
        if (!valid) {
            (void)maia_lcd_output_edit_abort();
            return 0;
        }
        /* A prior flush (16 chunks) and one reader can still be pending.
         * Allow 30 chunks per source pass, one color setup and a final flush. */
        for (unsigned i = 0; i < 93 + PREVIEW_STRIPS && overlap_pending(&overlap); ++i)
            if (!overlap_step(&overlap)) return 0;
        preview->burst.rendered = overlap.pair.rendered;
        preview->burst.dropped = overlap.pair.dropped;
        if (overlap_pending(&overlap) || !overlap.pair.rendered ||
            overlap.pair.rendered + overlap.pair.dropped != preview->burst.done) return 0;
    } else
#endif
    if (valid) {
        unsigned count = dma_completed_items * CAMERA_DMA_TRANSFER_BYTES_PER_ITEM / 2U;
        if (preview) {
#if defined(MAIA_CAMERA_PREVIEW_EXTENT) && !defined(MAIA_CAMERA_STUDIO_PPA)
            preview->unchanged = preview_unchanged(pixels, marker_sequence);
            preview->color = preview_color(pixels, CAMERA_FRAME_BYTES / 2U);
            const uint32_t flow[] = {bridge_flow_after_dma_done, bridge_flow_after_stream_off,
                                     bridge_flow_after_dma_stop, bridge_flow_after_bridge_disable,
                                     bridge_flow_after_isp_stop};
            _Static_assert(sizeof flow / sizeof flow[0] == PREVIEW_DEPTH_SAMPLES, "bridge samples");
            for (unsigned i = 0; i < PREVIEW_DEPTH_SAMPLES; ++i)
                preview->depth[i] = (flow[i] & CSI_BRIDGE_FLOW_DEPTH_MASK) >> 16U;
#endif
            preview->short_count = !completed;
            preview->bridge_busy = !!(bridge_flow_after_dma_done & CSI_BRIDGE_FLOW_DEPTH_MASK);
            preview->all_changed = 1;
            for (unsigned i = CAMERA_DMA_TAIL_PATTERN_BYTES - CAMERA_DMA_TRANSFER_BYTES_PER_ITEM;
                 i < CAMERA_DMA_TAIL_PATTERN_BYTES; ++i) {
                if (tail[i] == tail_pattern[i]) preview->all_changed = 0;
            }
            uint64_t start_copy = maia_time_us();
            valid = camera_preview_pack(pixels, count, __maia_camera_frame,
                                        preview->colors, preview->first_frame);
            preview->copy_us = (uint32_t)(maia_time_us() - start_copy);
        } else {
            uint16_t lo = UINT16_MAX, hi = 0;
            for (unsigned i = 0; i < count; ++i) {
                uint16_t v = pixels[i];
                __maia_camera_frame[i] = v;
                if (v < lo) lo = v;
                if (v > hi) hi = v;
            }
            while (count < CAMERA_FRAME_BYTES / 2U) {
                __maia_camera_frame[count] = __maia_camera_frame[count - 1U];
                ++count;
            }
            valid = lo != hi;
        }
    }
    if (maia_lcd_output_edit_abort() != MAIA_OK || !valid ||
        !camera_stopstate_ready()) return 0;
    *stage_out = CAMERA_CAPTURE_STAGE_STOPSTATE_VERIFIED;
    return 1;
#else
    if (*bytes_out == 0U || *bytes_out > CAMERA_FRAME_BYTES) {
        *stage_out = CAMERA_CAPTURE_STAGE_FRAME_VALIDATED;
        camera_fill_black(pixels);
        if (maia_lcd_output_edit_publish() != MAIA_OK) {
            *stage_out = CAMERA_CAPTURE_STAGE_SETUP_RESTORE_FAILED;
        }
        return 0;
    }
    const uint8_t *raw = (const uint8_t *)pixels;
#ifdef MAIA_DIAGNOSTIC_CAMERA_TAIL_SWEEP
    camera_log_hex("tail_pattern_variant",
                   MAIA_CAMERA_TAIL_PATTERN_VARIANT);
    camera_log_hex("tail_pattern_seed", tail_pattern_seed);
    camera_log_hex("tail_pattern_bytes", CAMERA_DMA_TAIL_PATTERN_BYTES);
    static const char *const tail_snapshot_phases[] = {
        "wait_exit", "stream_off", "dma_drain", "bridge_disable", "isp_stop",
    };
    for (unsigned i = 0U; i < tail_snapshot_count; ++i) {
        camera_log_dma_snapshot(tail_snapshot_phases[i], &tail_snapshots[i]);
    }
    uint32_t tail_changed_low = 0U;
    uint32_t tail_changed_high = 0U;
    for (unsigned i = 0U; i < CAMERA_DMA_TAIL_PATTERN_BYTES; ++i) {
        uint8_t observed = tail[i];
        if (observed != tail_pattern[i]) {
            if (i < 32U) {
                tail_changed_low |= 1U << i;
            } else {
                tail_changed_high |= 1U << (i - 32U);
            }
        }
        camera_log_tail_byte(i, tail_pattern[i], observed);
    }
    camera_log_hex("tail_changed_mask_low", tail_changed_low);
    camera_log_hex("tail_changed_mask_high", tail_changed_high);
#endif
#ifndef MAIA_DIAGNOSTIC_CAMERA_TAIL_SWEEP
    uint32_t tail_changed = 0U;
    for (unsigned i = 0U; i < CAMERA_DMA_TAIL_PATTERN_BYTES; ++i) {
        if (tail[i] != tail_pattern[i]) {
            tail_changed |= 1U << i;
        }
    }
    camera_log_hex("dma_tail_changed_mask", tail_changed);
#endif
#ifndef MAIA_DIAGNOSTIC_CAMERA_MJPEG
    /* MJPEG recording skips the 720 per-row lines to keep the frame rate. */
    const uint32_t row_bytes = CAMERA_FRAME_BYTES / MAIA_CAMERA_RAW8_HEIGHT;
    for (uint32_t row = 0U; row < MAIA_CAMERA_RAW8_HEIGHT; ++row) {
        const uint8_t *row_data = raw + row * row_bytes;
        uint8_t row_minimum = 0U;
        uint8_t row_maximum = 0U;
        uint32_t row_crc =
            camera_crc32(row_data, row_bytes, &row_minimum, &row_maximum);
        uint32_t first_pixel =
            (uint32_t)row_data[0] | ((uint32_t)row_data[1] << 8U);
        uint32_t middle_offset = (row_bytes / 2U) & ~1U;
        uint32_t middle_pixel =
            (uint32_t)row_data[middle_offset] |
            ((uint32_t)row_data[middle_offset + 1U] << 8U);
        uint32_t last_offset = row_bytes - 2U;
        uint32_t last_pixel =
            (uint32_t)row_data[last_offset] |
            ((uint32_t)row_data[last_offset + 1U] << 8U);
        uint32_t samples = first_pixel | (middle_pixel << 16U);
        uint32_t range = last_pixel | ((uint32_t)row_minimum << 16U) |
                         ((uint32_t)row_maximum << 24U);
        camera_log_row(row, row_crc, samples, range);
    }
#endif
    uint8_t minimum = 0U;
    uint8_t maximum = 0U;
    *crc_out = camera_crc32(raw, *bytes_out, &minimum, &maximum);
    *range_out = ((uint32_t)minimum << 8U) | maximum;
    *stage_out = CAMERA_CAPTURE_STAGE_FRAME_VALIDATED;
#ifdef MAIA_DIAGNOSTIC_CAMERA_SD_FRAME
    camera_save_frame_to_sd(raw, CAMERA_FRAME_BYTES);
#endif
#ifdef MAIA_DIAGNOSTIC_CAMERA_MJPEG
    /* Diagnostic MJPEG acceptance only (UQ-031 stays open): one missing
     * trailing DMA item is tolerated, which leaves the last 8 bytes (two
     * bottom-right half-scale pixels) at the tail pattern. */
    int appended = camera_mjpeg_append(raw);
    camera_fill_black(pixels);
    if (maia_lcd_output_edit_publish() != MAIA_OK) {
        *stage_out = CAMERA_CAPTURE_STAGE_SETUP_RESTORE_FAILED;
        return 0;
    }
    if (!appended || !stream_started || stream_off != MAIA_I2C_OK ||
        (status & CAMERA_DMA_DONE) == 0U ||
        (status & CAMERA_DMA_ERRORS) != 0U ||
        dma_completed_items + 1U < CAMERA_DMA_EXPECTED_OUTPUT_ITEMS ||
        dma_fifo_remaining != 0U || minimum == maximum) {
        return 0;
    }
    *stage_out = CAMERA_CAPTURE_STAGE_FRAME_PUBLISHED;
    dphy_report->dphy_stopstate = camera_read(CSI_HOST_PHY_STOPSTATE);
    if (!camera_stopstate_ready()) return 0;
    *stage_out = CAMERA_CAPTURE_STAGE_STOPSTATE_VERIFIED;
    (void)completed;
    return 1;
#elif defined(MAIA_DIAGNOSTIC_CAMERA_JPEG)
    camera_save_jpeg(raw);
#endif
#ifdef MAIA_DIAGNOSTIC_CAMERA_VISUAL
    /* Visual inspection only; never counts as an accepted capture. */
    camera_visual_show(pixels);
    return 0;
#endif
    /* RGB565 1280x720 rows are published unrotated into the 720x1280 LCD. */
    if (completed && minimum != maximum) {
        if (maia_lcd_output_edit_publish() == MAIA_OK) {
            *stage_out = CAMERA_CAPTURE_STAGE_FRAME_PUBLISHED;
            dphy_report->dphy_stopstate = camera_read(CSI_HOST_PHY_STOPSTATE);
            if (!camera_stopstate_ready()) {
                return 0;
            }
            *stage_out = CAMERA_CAPTURE_STAGE_STOPSTATE_VERIFIED;
            return 1;
        }
    }

    camera_fill_black(pixels);
    (void)maia_lcd_output_edit_publish();
    return 0;
#endif
}

#ifdef MAIA_TAB5_CAMERA_APP
int tab5_capture_frame(maia_esp32p4_camera_csi_report_t *dphy, uint32_t *stage,
                       tab5_camera_sample_t *preview) {
    uint32_t status, bytes, crc, range, offset, expected, actual;
    return maia_camera_raw8_capture_probe(preview, dphy, &status, &bytes, &crc,
                                          &range, stage, &offset, &expected, &actual);
}
#endif
