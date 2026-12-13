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
    MAIA_TAB5_AUDIO_TIMEOUT,
    MAIA_TAB5_AUDIO_BUSY,
    MAIA_TAB5_AUDIO_TASK_ERROR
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

typedef enum {
    MAIA_TAB5_AUDIO_PLAY_OK = 0,
    MAIA_TAB5_AUDIO_PLAY_INVALID = -1,
    MAIA_TAB5_AUDIO_PLAY_BUSY = -2,
    MAIA_TAB5_AUDIO_PLAY_NOT_READY = -3,
    MAIA_TAB5_AUDIO_PLAY_FORMAT_ERROR = -4,
    MAIA_TAB5_AUDIO_PLAY_STORAGE_ERROR = -5,
    MAIA_TAB5_AUDIO_PLAY_I2S_ERROR = -6,
    MAIA_TAB5_AUDIO_PLAY_TIMEOUT = -7,
    MAIA_TAB5_AUDIO_PLAY_TASK_ERROR = -8,
    MAIA_TAB5_AUDIO_PLAY_MEMORY_ERROR = -9
} maia_tab5_audio_play_result_t;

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
/* Plays a bounded 16-bit stereo tone through the native I2S TX path. */
maia_tab5_audio_result_t maia_tab5_audio_beep(
    uint32_t frequency_hz, uint32_t duration_ms,
    maia_tab5_i2s_result_t *i2s_error);

/* Plays PCM WAV (16-bit, 48 kHz, mono or stereo) from /sd. */
maia_tab5_audio_play_result_t maia_tab5_audio_play_wav(const char *path);

/* Plays MPEG Layer III audio from /sd, resampling decoded PCM to 48 kHz. */
maia_tab5_audio_play_result_t maia_tab5_audio_play_mp3(const char *path);

/* Synchronously records stereo PCM WAV to /sd. Capture and VFS writes run in
 * separate core-0 tasks; a bounded 640ms queue aborts visibly rather than
 * dropping samples if storage cannot keep up. */
maia_tab5_audio_record_result_t maia_tab5_audio_record_wav(
    const char *path, uint32_t duration_seconds, uint32_t *out_data_bytes);

int32_t host_play_wav(const char *path);
int32_t host_play_mp3(const char *path);
#endif

/* Starts the product audio initialization task; it never blocks the caller. */
maia_status_t maia_tab5_audio_start(maia_i2c_bus_t *bus);

/* True once the startup task exits, whether initialization succeeded or failed. */
int maia_tab5_audio_startup_complete(void);

#ifdef __cplusplus
}
#endif

#endif
