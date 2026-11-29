#ifndef MAIA_BOARDS_TAB5_AUDIO_H
#define MAIA_BOARDS_TAB5_AUDIO_H

#include <maia/boards/tab5_i2s.h>
#include <maia/services/i2c_bus.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MAIA_TAB5_AUDIO_OK = 0,
    MAIA_TAB5_AUDIO_INVALID,
    MAIA_TAB5_AUDIO_I2C_ERROR,
    MAIA_TAB5_AUDIO_I2S_ERROR,
    MAIA_TAB5_AUDIO_NOT_INITIALIZED,
    MAIA_TAB5_AUDIO_TIMEOUT
} maia_tab5_audio_result_t;

typedef enum {
    MAIA_TAB5_AUDIO_RECORD_OK = 0,
    MAIA_TAB5_AUDIO_RECORD_INVALID = -1,
    MAIA_TAB5_AUDIO_RECORD_BUSY = -2,
    MAIA_TAB5_AUDIO_RECORD_NOT_READY = -3,
    MAIA_TAB5_AUDIO_RECORD_TASK_ERROR = -4,
    MAIA_TAB5_AUDIO_RECORD_CAPTURE_ERROR = -5,
    MAIA_TAB5_AUDIO_RECORD_STORAGE_ERROR = -6,
    MAIA_TAB5_AUDIO_RECORD_BUFFER_OVERFLOW = -7,
    MAIA_TAB5_AUDIO_RECORD_MEMORY_ERROR = -8
} maia_tab5_audio_record_result_t;

/* Core-0 task context only. Error outputs may be NULL. */
maia_tab5_audio_result_t maia_tab5_audio_init(
    maia_i2c_bus_t *bus,
    maia_i2c_result_t *bus_error,
    maia_tab5_i2s_result_t *i2s_error);

/* Plays a bounded 300ms, low-level 1kHz tone and stops I2S TX. */
maia_tab5_audio_result_t maia_tab5_audio_probe_tone(
    maia_tab5_i2s_result_t *i2s_error);

/* One serialized core-0 task owns capture. Read via maia_tab5_i2s_rx_read().
 * Call stop when done, including after a read error. A failed shutdown can be
 * retried with stop before attempting another start. */
maia_tab5_audio_result_t maia_tab5_audio_capture_start(
    maia_i2c_result_t *bus_error, maia_tab5_i2s_result_t *i2s_error);
maia_tab5_audio_result_t maia_tab5_audio_capture_stop(
    maia_i2c_result_t *bus_error, maia_tab5_i2s_result_t *i2s_error);

#if defined(MAIA_PRODUCT_FATFS)
/* Synchronously records stereo PCM WAV to /sd. Capture and VFS writes run in
 * separate core-0 tasks; a bounded 640ms queue aborts visibly rather than
 * dropping samples if storage cannot keep up. */
maia_tab5_audio_record_result_t maia_tab5_audio_record_wav(
    const char *path, uint32_t duration_seconds, uint32_t *out_data_bytes);
#endif

/* Starts the product audio initialization task; it never blocks the caller. */
maia_status_t maia_tab5_audio_start(maia_i2c_bus_t *bus);

#ifdef __cplusplus
}
#endif

#endif
