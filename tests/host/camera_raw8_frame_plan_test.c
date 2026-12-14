#include <assert.h>
#include <stdint.h>

#include "raw8_frame_plan.h"

static uint16_t framebuffer[MAIA_CAMERA_LCD_FRAME_BYTES / sizeof(uint16_t)];

static uint16_t gray565(uint8_t value) {
    return (uint16_t)(((value >> 3U) << 11U) |
                      ((value >> 2U) << 5U) | (value >> 3U));
}

static void test_plan(void) {
    maia_camera_raw8_frame_plan_t plan;
    assert(!maia_camera_raw8_frame_plan(MAIA_CAMERA_LCD_FRAME_BYTES - 1U,
                                        &plan));
    assert(plan.lcd_bytes == 0U);
    assert(!maia_camera_raw8_frame_plan(MAIA_CAMERA_LCD_FRAME_BYTES, 0));
    assert(maia_camera_raw8_frame_plan(MAIA_CAMERA_LCD_FRAME_BYTES, &plan));
    assert(plan.hadr_units == 160U);
    assert(plan.vadr_rows == 720U);
    assert(plan.gdma_items == 115200U);
    assert(plan.block_ts == 115199U);
    assert(plan.raw_bytes == 921600U);
    assert(plan.lcd_bytes == 1843200U);
}

static void test_in_place_grayscale_conversion(void) {
    uint8_t *raw = (uint8_t *)framebuffer;
    for (uint32_t i = 0U; i < MAIA_CAMERA_RAW8_FRAME_BYTES; ++i) {
        raw[i] = (uint8_t)(i * 37U + 11U);
    }

    assert(maia_camera_raw8_to_lcd_rgb565(
        framebuffer, sizeof(framebuffer)));
    assert(!maia_camera_raw8_to_lcd_rgb565(framebuffer,
                                           sizeof(framebuffer) - 1U));
    assert(!maia_camera_raw8_to_lcd_rgb565(0, sizeof(framebuffer)));

    for (uint32_t y = 0U; y < 280U; ++y) {
        for (uint32_t x = 0U; x < MAIA_CAMERA_LCD_WIDTH; ++x) {
            assert(framebuffer[y * MAIA_CAMERA_LCD_WIDTH + x] == 0U);
            assert(framebuffer[(y + 1000U) * MAIA_CAMERA_LCD_WIDTH + x] ==
                   0U);
        }
    }
    for (uint32_t y = 0U; y < MAIA_CAMERA_RAW8_HEIGHT; ++y) {
        for (uint32_t x = 0U; x < MAIA_CAMERA_LCD_WIDTH; ++x) {
            uint8_t value =
                (uint8_t)((y * MAIA_CAMERA_RAW8_WIDTH + x + 280U) * 37U +
                          11U);
            assert(framebuffer[(y + 280U) * MAIA_CAMERA_LCD_WIDTH + x] ==
                   gray565(value));
        }
    }
}

int main(void) {
    test_plan();
    test_in_place_grayscale_conversion();
    return 0;
}
