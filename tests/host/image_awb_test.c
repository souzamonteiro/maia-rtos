#include "maia/services/image_awb.h"

#include <stdio.h>
#include <stdlib.h>

#define W 32U
#define H 16U

static uint8_t frame[H * W * 2U];
static int failures;

#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) {                                                     \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
                    #cond);                                                \
            ++failures;                                                    \
        }                                                                  \
    } while (0)

static void fill(uint32_t r5, uint32_t g6, uint32_t b5) {
    uint16_t v = (uint16_t)((r5 << 11U) | (g6 << 5U) | b5);
    for (uint32_t i = 0U; i < W * H; ++i) {
        frame[i * 2U] = (uint8_t)v;
        frame[i * 2U + 1U] = (uint8_t)(v >> 8U);
    }
}

static int near(uint16_t value, uint32_t expected) {
    return abs((int)value - (int)expected) <= 3;
}

int main(void) {
    uint16_t gain[3] = {1U, 2U, 3U};
    uint32_t samples = 99U;

    /* Green cast like the first Tab5 photo: R 55, G 101, B 63 (8-bit). */
    fill(55U >> 3U, 101U >> 2U, 63U >> 3U);
    CHECK(maia_awb_grayworld_rgb565(frame, W, H, W * 2U, 1U, gain, &samples) ==
          MAIA_AWB_OK);
    CHECK(samples == W * H);
    CHECK(gain[1] == 256U);
    CHECK(near(gain[0], 256U * 101U / 49U)); /* r5=6 expands to 49 */
    CHECK(near(gain[2], 256U * 101U / 57U)); /* b5=7 expands to 57 */

    /* RGB565 grey (expands to 132, 130, 132) stays near unity; step 4
     * samples a sub-grid. */
    fill(16U, 32U, 16U);
    CHECK(maia_awb_grayworld_rgb565(frame, W, H, W * 2U, 4U, gain, &samples) ==
          MAIA_AWB_OK);
    CHECK(samples == (W / 4U) * (H / 4U));
    CHECK(near(gain[0], 256U * 130U / 132U) && near(gain[2], 256U * 130U / 132U));

    /* Extreme cast is clamped. */
    fill(1U, 50U, 10U);
    CHECK(maia_awb_grayworld_rgb565(frame, W, H, W * 2U, 1U, gain, NULL) ==
          MAIA_AWB_OK);
    CHECK(gain[0] == MAIA_AWB_GAIN_MAX_Q8);

    /* Clipped and black frames have no samples: unity gains. */
    fill(31U, 63U, 31U);
    gain[0] = 7U;
    CHECK(maia_awb_grayworld_rgb565(frame, W, H, W * 2U, 1U, gain, &samples) ==
          MAIA_AWB_NO_SAMPLES);
    CHECK(samples == 0U && gain[0] == 256U && gain[2] == 256U);
    fill(0U, 0U, 0U);
    CHECK(maia_awb_grayworld_rgb565(frame, W, H, W * 2U, 1U, gain, NULL) ==
          MAIA_AWB_NO_SAMPLES);

    /* Invalid arguments leave the gains untouched. */
    gain[0] = 11U;
    CHECK(maia_awb_grayworld_rgb565(NULL, W, H, W * 2U, 1U, gain, NULL) ==
          MAIA_AWB_INVALID);
    CHECK(maia_awb_grayworld_rgb565(frame, W, H, W, 1U, gain, NULL) ==
          MAIA_AWB_INVALID);
    CHECK(maia_awb_grayworld_rgb565(frame, W, H, W * 2U, 0U, gain, NULL) ==
          MAIA_AWB_INVALID);
    CHECK(maia_awb_grayworld_rgb565(frame, W, H, W * 2U, 1U, NULL, NULL) ==
          MAIA_AWB_INVALID);
    CHECK(gain[0] == 11U);

    if (failures == 0) puts("image_awb_test: PASS");
    return failures == 0 ? 0 : 1;
}
