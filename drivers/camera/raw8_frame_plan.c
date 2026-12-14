#include "raw8_frame_plan.h"

int maia_camera_raw8_frame_plan(size_t lcd_capacity,
                                maia_camera_raw8_frame_plan_t *plan) {
    if (plan == 0) return 0;
    *plan = (maia_camera_raw8_frame_plan_t){0};
    if (lcd_capacity < MAIA_CAMERA_LCD_FRAME_BYTES) return 0;
    *plan = (maia_camera_raw8_frame_plan_t){
        .hadr_units = MAIA_CAMERA_RAW8_HADR_UNITS,
        .vadr_rows = MAIA_CAMERA_RAW8_VADR_ROWS,
        .gdma_items = MAIA_CAMERA_RAW8_GDMA_ITEMS,
        .block_ts = MAIA_CAMERA_RAW8_GDMA_BLOCK_TS,
        .raw_bytes = MAIA_CAMERA_RAW8_FRAME_BYTES,
        .lcd_bytes = MAIA_CAMERA_LCD_FRAME_BYTES,
    };
    return 1;
}

int maia_camera_raw8_to_lcd_rgb565(uint16_t *storage, size_t capacity) {
    if (storage == 0 || capacity < MAIA_CAMERA_LCD_FRAME_BYTES) return 0;

    uint8_t *raw = (uint8_t *)storage;
    for (uint32_t y = MAIA_CAMERA_RAW8_HEIGHT; y-- > 0U;) {
        for (uint32_t x = MAIA_CAMERA_LCD_WIDTH; x-- > 0U;) {
            uint32_t source = y * MAIA_CAMERA_RAW8_WIDTH + x + 280U;
            uint32_t destination =
                (y + 280U) * MAIA_CAMERA_LCD_WIDTH + x;
            uint16_t value = raw[source];
            storage[destination] =
                (uint16_t)(((value >> 3U) << 11U) |
                           ((value >> 2U) << 5U) | (value >> 3U));
        }
    }

    for (uint32_t y = 0U; y < 280U; ++y) {
        for (uint32_t x = 0U; x < MAIA_CAMERA_LCD_WIDTH; ++x) {
            storage[y * MAIA_CAMERA_LCD_WIDTH + x] = 0U;
            storage[(y + 1000U) * MAIA_CAMERA_LCD_WIDTH + x] = 0U;
        }
    }
    return 1;
}
