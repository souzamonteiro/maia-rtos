#ifndef MAIA_CAMERA_RAW8_FRAME_PLAN_H
#define MAIA_CAMERA_RAW8_FRAME_PLAN_H

#include <stddef.h>
#include <stdint.h>

/* Diagnostic candidate only: the pinned RAW8 transfer sizing and TRM HADR
 * units disagree with the RGB565 geometry candidate; target extent is unknown. */
#define MAIA_CAMERA_RAW8_WIDTH 1280U
#define MAIA_CAMERA_RAW8_HEIGHT 720U
#define MAIA_CAMERA_RAW8_FRAME_BYTES 921600U
#define MAIA_CAMERA_RAW8_HADR_UNITS 160U
#define MAIA_CAMERA_RAW8_VADR_ROWS 720U
#define MAIA_CAMERA_RAW8_GDMA_ITEMS 115200U
#define MAIA_CAMERA_RAW8_GDMA_BLOCK_TS 115199U
#define MAIA_CAMERA_LCD_WIDTH 720U
#define MAIA_CAMERA_LCD_HEIGHT 1280U
#define MAIA_CAMERA_LCD_FRAME_BYTES 1843200U

typedef struct {
    uint32_t hadr_units;
    uint32_t vadr_rows;
    uint32_t gdma_items;
    uint32_t block_ts;
    size_t raw_bytes;
    size_t lcd_bytes;
} maia_camera_raw8_frame_plan_t;

int maia_camera_raw8_frame_plan(size_t lcd_capacity,
                                maia_camera_raw8_frame_plan_t *plan);
int maia_camera_raw8_to_lcd_rgb565(uint16_t *storage, size_t capacity);

#endif
