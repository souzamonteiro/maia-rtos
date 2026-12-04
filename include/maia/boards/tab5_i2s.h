#ifndef MAIA_BOARDS_TAB5_I2S_H
#define MAIA_BOARDS_TAB5_I2S_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* TX buffers contain interleaved signed 16-bit stereo frames. */
#define MAIA_TAB5_I2S_TX_SAMPLE_RATE_HZ 48000U
#define MAIA_TAB5_I2S_TX_BUFFER_COUNT 2U
#define MAIA_TAB5_I2S_TX_BUFFER_FRAMES 480U

#define MAIA_TAB5_I2S_RX_CHANNELS 4U
#define MAIA_TAB5_I2S_RX_BLOCK_FRAMES 240U

typedef enum {
    MAIA_TAB5_I2S_OK = 0,
    MAIA_TAB5_I2S_INVALID,
    MAIA_TAB5_I2S_BUSY,
    MAIA_TAB5_I2S_NOT_INITIALIZED,
    MAIA_TAB5_I2S_TIMEOUT,
    MAIA_TAB5_I2S_DMA_MEMORY_ERROR,
    MAIA_TAB5_I2S_DMA_ERROR
} maia_tab5_i2s_result_t;

maia_tab5_i2s_result_t maia_tab5_i2s_tx_init(void);
maia_tab5_i2s_result_t maia_tab5_i2s_tx_acquire(unsigned *buffer_index, int16_t **samples);
maia_tab5_i2s_result_t maia_tab5_i2s_tx_release(unsigned buffer_index);
maia_tab5_i2s_result_t maia_tab5_i2s_tx_submit(unsigned buffer_index, uint32_t frames);
maia_tab5_i2s_result_t maia_tab5_i2s_tx_stop(void);

/* Half-duplex, one consumer. Requires TX init and no active or leased TX buffers.
 * Read copies one block of interleaved signed 16-bit TDM slots at 48 kHz.
 * Drain approximately one block every 5 ms, independently of storage writes.
 * BUSY during read means no block is ready; DMA_ERROR requires stop/restart. */
maia_tab5_i2s_result_t maia_tab5_i2s_rx_start(void);
maia_tab5_i2s_result_t maia_tab5_i2s_rx_read(int16_t *samples, uint32_t capacity_frames);
maia_tab5_i2s_result_t maia_tab5_i2s_rx_stop(void);

#ifdef __cplusplus
}
#endif

#endif
