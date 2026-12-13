#include <maia/boards/tab5_audio.h>
#include <maia/console.h>
#include <maia/kernel.h>
#include <maia/soc/esp32p4_sram.h>
#if defined(MAIA_PRODUCT_FATFS)
#include <maia/services/vfs.h>
#include <mp3dec.h>
#endif

#include <stddef.h>
#include <stdatomic.h>
#include <stdint.h>
#include <string.h>

#define ES8388_ADDRESS_7BIT 0x10U
#define ES8388_REG_CONTROL1 0x00U
#define ES8388_REG_CONTROL2 0x01U
#define ES8388_REG_CHIPPOWER 0x02U
#define ES8388_REG_DACPOWER 0x04U
#define ES8388_REG_MASTERMODE 0x08U
#define ES8388_REG_DACCONTROL1 0x17U
#define ES8388_REG_DACCONTROL2 0x18U
#define ES8388_REG_DACCONTROL3 0x19U
#define ES8388_REG_DACCONTROL4 0x1AU
#define ES8388_REG_DACCONTROL5 0x1BU
#define ES8388_REG_DACCONTROL16 0x26U
#define ES8388_REG_DACCONTROL17 0x27U
#define ES8388_REG_DACCONTROL20 0x2AU
#define ES8388_REG_DACCONTROL21 0x2BU
#define ES8388_REG_DACCONTROL23 0x2DU
#define ES8388_REG_DACCONTROL24 0x2EU
#define ES8388_REG_DACCONTROL25 0x2FU
#define ES8388_REG_DACCONTROL26 0x30U
#define ES8388_REG_DACCONTROL27 0x31U

#define PI4IOE1_ADDRESS 0x43U
#define PI4IOE_OUTPUT_REG 0x05U
#define PI4IOE_SPEAKER_ENABLE (1U << 1U)

#define ES7210_ADDRESS_7BIT 0x40U
#define ES7210_RESET 0x00U
#define ES7210_CLOCK_OFF 0x01U
#define ES7210_MAIN_CLOCK 0x02U
#define ES7210_POWER_DOWN 0x06U
#define ES7210_OVERSAMPLING 0x07U
#define ES7210_MODE 0x08U
#define ES7210_STARTUP_TIME 0x09U
#define ES7210_POWERUP_TIME 0x0AU
#define ES7210_SERIAL_FORMAT 0x11U
#define ES7210_SERIAL_OUTPUT 0x12U
#define ES7210_I2S_16_BIT 0x60U
#define ES7210_TDM_ON_SDOUT1 0x02U
#define ES7210_ANALOG_POWER 0x40U
#define ES7210_MIC12_BIAS 0x41U
#define ES7210_MIC34_BIAS 0x42U
#define ES7210_MIC1_GAIN 0x43U
#define ES7210_MIC1_POWER 0x47U
#define ES7210_MIC12_POWER 0x4BU
#define ES7210_MIC34_POWER 0x4CU

#define AUDIO_TASK_STACK_BYTES 4096U
#define AUDIO_I2C_BUSY_RETRY_LIMIT 16U
#define AUDIO_PROBE_CYCLES 30U
#define AUDIO_ACQUIRE_TIMEOUT_TICKS 1000U
#define AUDIO_ACQUIRE_TIMEOUT_US UINT64_C(1000000)
#define AUDIO_TONE_PERIOD_FRAMES 48U
#define AUDIO_TONE_PEAK 8192
#define AUDIO_BEEP_MIN_HZ 100U
#define AUDIO_BEEP_MAX_HZ 12000U
#define AUDIO_BEEP_MAX_DURATION_MS 5000U
#define AUDIO_BEEP_ACQUIRE_TIMEOUT_US UINT64_C(100000)
#define AUDIO_BEEP_FADE_FRAMES 240U
#define AUDIO_BOOT_CHIME_TONES 3U
#define AUDIO_RECORD_STATIC_RING_BLOCKS 56U
#define AUDIO_RECORD_RING_BLOCKS 128U
#define AUDIO_RECORD_SPILL_BLOCKS \
    (AUDIO_RECORD_RING_BLOCKS - AUDIO_RECORD_STATIC_RING_BLOCKS)
#define AUDIO_RECORD_WRITE_BLOCKS 4U
#define AUDIO_RECORD_BLOCK_BYTES \
    (MAIA_TAB5_I2S_RX_BLOCK_FRAMES * 2U * sizeof(int16_t))
#define AUDIO_RECORD_WRITE_BYTES \
    (AUDIO_RECORD_WRITE_BLOCKS * AUDIO_RECORD_BLOCK_BYTES)
#define AUDIO_RECORD_VFS_RETRY_TICKS 2000U
#if defined(MAIA_PRODUCT_FATFS)
#define AUDIO_MP3_INPUT_BUFFER_BYTES (2U * MAINBUF_SIZE)
#define AUDIO_MP3_DECODED_SAMPLES (MAX_NGRAN * MAX_NSAMP * MAX_NCHAN)
#define AUDIO_MP3_OUTPUT_SAMPLES \
    (MAIA_TAB5_I2S_TX_BUFFER_FRAMES * 2U)
#define AUDIO_MP3_WORKSPACE_BYTES \
    (AUDIO_MP3_INPUT_BUFFER_BYTES + \
     AUDIO_MP3_DECODED_SAMPLES * sizeof(int16_t) + \
     AUDIO_MP3_OUTPUT_SAMPLES * sizeof(int16_t))
#endif

_Static_assert(AUDIO_RECORD_RING_BLOCKS > AUDIO_RECORD_WRITE_BLOCKS,
               "audio record ring must hold more than one write batch");

typedef struct codec_register {
    uint8_t address;
    uint8_t value;
} codec_register_t;

static const codec_register_t s_es8388_playback_config[] = {
    {ES8388_REG_DACCONTROL3, 0x04U},
    {ES8388_REG_CONTROL2, 0x50U},
    {ES8388_REG_CHIPPOWER, 0x00U},
    {ES8388_REG_MASTERMODE, 0x00U},
    {ES8388_REG_DACPOWER, 0xC0U},
    {ES8388_REG_CONTROL1, 0x12U},
    {ES8388_REG_DACCONTROL1, 0x18U},
    {ES8388_REG_DACCONTROL2, 0x02U},
    {ES8388_REG_DACCONTROL16, 0x00U},
    {ES8388_REG_DACCONTROL17, 0x90U},
    {ES8388_REG_DACCONTROL20, 0x90U},
    {ES8388_REG_DACCONTROL21, 0x80U},
    {ES8388_REG_DACCONTROL23, 0x00U},
    {ES8388_REG_DACCONTROL4, 0x24U},
    {ES8388_REG_DACCONTROL5, 0x24U},
    {ES8388_REG_DACCONTROL24, 0x1EU},
    {ES8388_REG_DACCONTROL25, 0x1EU},
    {ES8388_REG_DACCONTROL26, 0x00U},
    {ES8388_REG_DACCONTROL27, 0x00U},
    {ES8388_REG_DACPOWER, 0x3CU},
};

static uint8_t s_audio_task_stack[AUDIO_TASK_STACK_BYTES]
    MAIA_SRAM_HIGH_BSS __attribute__((aligned(16)));
static uint8_t s_audio_record_ring[AUDIO_RECORD_STATIC_RING_BLOCKS][AUDIO_RECORD_BLOCK_BYTES]
    MAIA_SRAM_HIGH_BSS __attribute__((aligned(16)));
static uint8_t *s_audio_record_spill_ring;
static uint8_t s_audio_record_write_buffer[AUDIO_RECORD_WRITE_BYTES]
    MAIA_SRAM_HIGH_BSS __attribute__((aligned(16)));
static atomic_uint s_audio_record_head;
static atomic_uint s_audio_record_tail;
static atomic_uint s_audio_startup_done;
static maia_i2c_bus_t *s_initialized_bus;
#if defined(MAIA_PRODUCT_FATFS)
static atomic_uint s_audio_file_active;
#endif
static unsigned s_capture_powered;
static unsigned s_capture_running;

static void print_error_code(const char *prefix, int32_t code);

static void store_le16(uint8_t *out, uint16_t value) {
    out[0] = (uint8_t)value;
    out[1] = (uint8_t)(value >> 8U);
}

static void store_le32(uint8_t *out, uint32_t value) {
    out[0] = (uint8_t)value;
    out[1] = (uint8_t)(value >> 8U);
    out[2] = (uint8_t)(value >> 16U);
    out[3] = (uint8_t)(value >> 24U);
}

static void build_wav_header(uint8_t header[44], uint32_t data_bytes) {
    memset(header, 0, 44U);
    memcpy(header, "RIFF", 4U);
    store_le32(header + 4U, data_bytes + 36U);
    memcpy(header + 8U, "WAVEfmt ", 8U);
    store_le32(header + 16U, 16U);
    store_le16(header + 20U, 1U);
    store_le16(header + 22U, 2U);
    store_le32(header + 24U, MAIA_TAB5_I2S_TX_SAMPLE_RATE_HZ);
    store_le32(header + 28U, MAIA_TAB5_I2S_TX_SAMPLE_RATE_HZ * 4U);
    store_le16(header + 32U, 4U);
    store_le16(header + 34U, 16U);
    memcpy(header + 36U, "data", 4U);
    store_le32(header + 40U, data_bytes);
}

static void downmix_wav_block(const int16_t *input, uint8_t *output) {
    for (uint32_t frame = 0U; frame < MAIA_TAB5_I2S_RX_BLOCK_FRAMES; ++frame) {
        store_le16(output + frame * 4U, (uint16_t)input[frame * 4U]);
        store_le16(output + frame * 4U + 2U, (uint16_t)input[frame * 4U + 2U]);
    }
}

static void reset_record_ring(void) {
    atomic_store_explicit(&s_audio_record_head, 0U, memory_order_relaxed);
    atomic_store_explicit(&s_audio_record_tail, 0U, memory_order_relaxed);
}

static uint8_t *record_ring_block(uint32_t index) {
    if (index < AUDIO_RECORD_STATIC_RING_BLOCKS) {
        return s_audio_record_ring[index];
    }
    if (s_audio_record_spill_ring == NULL) return NULL;
    return s_audio_record_spill_ring +
           (index - AUDIO_RECORD_STATIC_RING_BLOCKS) * AUDIO_RECORD_BLOCK_BYTES;
}

static int push_record_block(const int16_t *input) {
    uint32_t tail = atomic_load_explicit(&s_audio_record_tail, memory_order_relaxed);
    uint32_t head = atomic_load_explicit(&s_audio_record_head, memory_order_acquire);
    if (tail - head >= AUDIO_RECORD_RING_BLOCKS) return 0;
    uint8_t *block = record_ring_block(tail % AUDIO_RECORD_RING_BLOCKS);
    if (block == NULL) return 0;
    downmix_wav_block(input, block);
    atomic_store_explicit(&s_audio_record_tail, tail + 1U, memory_order_release);
    return 1;
}

static uint32_t record_ring_count(void) {
    uint32_t head = atomic_load_explicit(&s_audio_record_head, memory_order_relaxed);
    uint32_t tail = atomic_load_explicit(&s_audio_record_tail, memory_order_acquire);
    return tail - head;
}

static uint32_t pop_record_blocks(uint8_t *output, uint32_t max_blocks) {
    uint32_t head = atomic_load_explicit(&s_audio_record_head, memory_order_relaxed);
    uint32_t tail = atomic_load_explicit(&s_audio_record_tail, memory_order_acquire);
    uint32_t available = tail - head;
    uint32_t count = available < max_blocks ? available : max_blocks;
    for (uint32_t block = 0U; block < count; ++block) {
        uint8_t *source = record_ring_block((head + block) % AUDIO_RECORD_RING_BLOCKS);
        if (source == NULL) return 0U;
        memcpy(output + block * AUDIO_RECORD_BLOCK_BYTES,
               source, AUDIO_RECORD_BLOCK_BYTES);
    }
    atomic_store_explicit(&s_audio_record_head, head + count, memory_order_release);
    return count;
}

#ifdef MAIA_TAB5_AUDIO_TEST
void maia_tab5_audio_test_reset(void) {
    s_initialized_bus = NULL;
#if defined(MAIA_PRODUCT_FATFS)
    atomic_store_explicit(&s_audio_file_active, 0U, memory_order_relaxed);
#endif
    s_capture_powered = 0U;
    s_capture_running = 0U;
    s_audio_record_spill_ring = NULL;
    reset_record_ring();
}

void maia_tab5_audio_test_build_wav_header(uint8_t header[44], uint32_t data_bytes) {
    build_wav_header(header, data_bytes);
}

void maia_tab5_audio_test_downmix_block(const int16_t *input, uint8_t *output) {
    downmix_wav_block(input, output);
}

int maia_tab5_audio_test_push_record_block(const int16_t *input) {
    return push_record_block(input);
}

uint32_t maia_tab5_audio_test_pop_record_blocks(uint8_t *output, uint32_t max_blocks) {
    return pop_record_blocks(output, max_blocks);
}

int maia_tab5_audio_test_reserve_record_spill(void) {
    if (s_audio_record_spill_ring != NULL) return 1;
    s_audio_record_spill_ring = maia_mem_alloc_aligned(
        AUDIO_RECORD_SPILL_BLOCKS * AUDIO_RECORD_BLOCK_BYTES, 16U);
    return s_audio_record_spill_ring != NULL;
}

int maia_tab5_audio_test_release_record_spill(void) {
    if (s_audio_record_spill_ring == NULL) return 1;
    if (maia_mem_free(s_audio_record_spill_ring) != MAIA_OK) return 0;
    s_audio_record_spill_ring = NULL;
    return 1;
}
#endif

static maia_i2c_result_t bus_read_retry(maia_i2c_bus_t *bus, uint8_t address,
                                        uint8_t reg, uint8_t *value) {
    maia_i2c_result_t result;
    for (unsigned attempt = 0U;; ++attempt) {
        result = maia_i2c_bus_read8(bus, address, reg, value, 1U);
        if (result != MAIA_I2C_BUSY || attempt == 2U) return result;
        maia_task_yield();
    }
}

static maia_i2c_result_t bus_write_retry(maia_i2c_bus_t *bus, uint8_t address,
                                         uint8_t reg, uint8_t value) {
    maia_i2c_result_t result;
    for (unsigned attempt = 0U;; ++attempt) {
        result = maia_i2c_bus_write8(bus, address, reg, value);
        if (result != MAIA_I2C_BUSY ||
            attempt == AUDIO_I2C_BUSY_RETRY_LIMIT) return result;
        maia_task_delay_ticks(1U);
    }
}

static maia_i2c_result_t set_speaker_enabled(maia_i2c_bus_t *bus, unsigned enabled) {
    uint8_t output;
    maia_i2c_result_t result = bus_read_retry(
        bus, PI4IOE1_ADDRESS, PI4IOE_OUTPUT_REG, &output);
    if (result != MAIA_I2C_OK) return result;

    uint8_t desired = (uint8_t)(enabled ?
        output | PI4IOE_SPEAKER_ENABLE :
        output & (uint8_t)~PI4IOE_SPEAKER_ENABLE);
    if (desired != output) {
        result = bus_write_retry(bus, PI4IOE1_ADDRESS, PI4IOE_OUTPUT_REG, desired);
        if (result != MAIA_I2C_OK) return result;
    }

    result = bus_read_retry(bus, PI4IOE1_ADDRESS, PI4IOE_OUTPUT_REG, &output);
    if (result != MAIA_I2C_OK) return result;
    return (output & PI4IOE_SPEAKER_ENABLE) == (desired & PI4IOE_SPEAKER_ENABLE) ?
        MAIA_I2C_OK : MAIA_I2C_VERIFY;
}

static maia_i2c_result_t es8388_write(maia_i2c_bus_t *bus, uint8_t reg, uint8_t value) {
    return bus_write_retry(bus, ES8388_ADDRESS_7BIT, reg, value);
}

static maia_i2c_result_t es7210_write(const codec_register_t *config, unsigned count) {
    for (unsigned i = 0U; i < count; ++i) {
        maia_i2c_result_t result = bus_write_retry(s_initialized_bus, ES7210_ADDRESS_7BIT,
                                                   config[i].address, config[i].value);
        if (result != MAIA_I2C_OK) return result;
    }
    return MAIA_I2C_OK;
}

static maia_i2c_result_t es7210_enable(void) {
    static const codec_register_t config[] = {
        {ES7210_RESET, 0xFFU},
        {ES7210_RESET, 0x41U},
        {ES7210_CLOCK_OFF, 0x3FU},
        {ES7210_STARTUP_TIME, 0x30U},
        {ES7210_POWERUP_TIME, 0x30U},
        {0x20U, 0x0AU}, {0x21U, 0x2AU}, {0x22U, 0x0AU}, {0x23U, 0x2AU}, /* ADC HPFs */
        {ES7210_MODE, 0x00U}, /* External MCLK, BCLK and WS. */
        {ES7210_ANALOG_POWER, 0x43U},
        {ES7210_MIC12_BIAS, 0x70U},
        {ES7210_MIC34_BIAS, 0x70U},
        {ES7210_OVERSAMPLING, 0x20U},
        {ES7210_MAIN_CLOCK, 0xC1U}, /* 256 x 48 kHz MCLK. */
        {ES7210_SERIAL_FORMAT, ES7210_I2S_16_BIT},
        {ES7210_SERIAL_OUTPUT, ES7210_TDM_ON_SDOUT1},
        {ES7210_POWER_DOWN, 0x00U},
        {ES7210_MIC1_POWER, 0x08U}, {ES7210_MIC1_POWER + 1U, 0x08U},
        {ES7210_MIC1_POWER + 2U, 0x08U}, {ES7210_MIC1_POWER + 3U, 0x08U},
        {ES7210_MIC12_POWER, 0x00U},
        {ES7210_MIC34_POWER, 0x00U},
        {ES7210_MIC1_GAIN, 0x1AU}, {ES7210_MIC1_GAIN + 1U, 0x1AU},
        {ES7210_MIC1_GAIN + 2U, 0x1AU}, {ES7210_MIC1_GAIN + 3U, 0x1AU},
        {ES7210_CLOCK_OFF, 0x20U},
        {ES7210_RESET, 0x71U},
        {ES7210_RESET, 0x41U},
        {0x14U, 0x00U}, {0x15U, 0x00U}, /* Unmute both ADC pairs. */
    };
    maia_i2c_result_t result = es7210_write(config, sizeof config / sizeof config[0]);
    if (result != MAIA_I2C_OK) return result;

    uint8_t value;
    result = bus_read_retry(s_initialized_bus, ES7210_ADDRESS_7BIT, ES7210_SERIAL_OUTPUT, &value);
    if (result != MAIA_I2C_OK) return result;
    return value == ES7210_TDM_ON_SDOUT1 ? MAIA_I2C_OK : MAIA_I2C_VERIFY;
}

static maia_i2c_result_t es7210_standby(void) {
    static const codec_register_t config[] = {
        {ES7210_POWER_DOWN, 0x07U},
        {ES7210_CLOCK_OFF, 0x7FU},
        {ES7210_MIC12_POWER, 0xFFU},
        {ES7210_MIC34_POWER, 0xFFU},
        {ES7210_ANALOG_POWER, 0xC0U},
    };
    maia_i2c_result_t first_error = MAIA_I2C_OK;
    for (unsigned i = 0U; i < sizeof config / sizeof config[0]; ++i) {
        maia_i2c_result_t result = bus_write_retry(s_initialized_bus, ES7210_ADDRESS_7BIT,
                                                   config[i].address, config[i].value);
        if (first_error == MAIA_I2C_OK) first_error = result;
    }
    if (first_error == MAIA_I2C_OK) s_capture_powered = 0U;
    return first_error;
}

maia_tab5_audio_result_t maia_tab5_audio_capture_start(
    maia_i2c_result_t *bus_error, maia_tab5_i2s_result_t *i2s_error) {
    if (bus_error != NULL) *bus_error = MAIA_I2C_OK;
    if (i2s_error != NULL) *i2s_error = MAIA_TAB5_I2S_OK;
    if (s_initialized_bus == NULL) return MAIA_TAB5_AUDIO_NOT_INITIALIZED;
    if (s_capture_powered || s_capture_running) {
        if (i2s_error != NULL) *i2s_error = MAIA_TAB5_I2S_BUSY;
        return MAIA_TAB5_AUDIO_I2S_ERROR;
    }

    s_capture_powered = 1U;
    maia_i2c_result_t bus_result = es7210_enable();
    maia_tab5_i2s_result_t rx_result = MAIA_TAB5_I2S_OK;
    if (bus_result == MAIA_I2C_OK) rx_result = maia_tab5_i2s_rx_start();
    if (bus_result == MAIA_I2C_OK && rx_result == MAIA_TAB5_I2S_OK) {
        s_capture_running = 1U;
        return MAIA_TAB5_AUDIO_OK;
    }
    maia_i2c_result_t cleanup = es7210_standby();
    if (cleanup != MAIA_I2C_OK) {
        print_error_code("[AUDIO] ES7210 standby error=", cleanup);
        if (bus_result == MAIA_I2C_OK) bus_result = cleanup;
    }
    if (bus_error != NULL) *bus_error = bus_result;
    if (i2s_error != NULL) *i2s_error = rx_result;
    return bus_result != MAIA_I2C_OK ? MAIA_TAB5_AUDIO_I2C_ERROR : MAIA_TAB5_AUDIO_I2S_ERROR;
}

maia_tab5_audio_result_t maia_tab5_audio_capture_stop(
    maia_i2c_result_t *bus_error, maia_tab5_i2s_result_t *i2s_error) {
    maia_tab5_i2s_result_t rx_result = MAIA_TAB5_I2S_OK;
    if (s_capture_running) {
        rx_result = maia_tab5_i2s_rx_stop();
        if (rx_result == MAIA_TAB5_I2S_OK) s_capture_running = 0U;
    }
    maia_i2c_result_t bus_result = s_capture_powered ? es7210_standby() : MAIA_I2C_OK;
    if (bus_error != NULL) *bus_error = bus_result;
    if (i2s_error != NULL) *i2s_error = rx_result;
    if (rx_result != MAIA_TAB5_I2S_OK) return MAIA_TAB5_AUDIO_I2S_ERROR;
    return bus_result == MAIA_I2C_OK ? MAIA_TAB5_AUDIO_OK : MAIA_TAB5_AUDIO_I2C_ERROR;
}

maia_tab5_audio_result_t maia_tab5_audio_init(
    maia_i2c_bus_t *bus,
    maia_i2c_result_t *bus_error,
    maia_tab5_i2s_result_t *i2s_error) {
    if (bus_error != NULL) *bus_error = MAIA_I2C_OK;
    if (i2s_error != NULL) *i2s_error = MAIA_TAB5_I2S_OK;
    if (bus == NULL) return MAIA_TAB5_AUDIO_INVALID;
    if (s_initialized_bus != NULL) {
        return s_initialized_bus == bus ? MAIA_TAB5_AUDIO_OK : MAIA_TAB5_AUDIO_INVALID;
    }

    maia_i2c_result_t result = set_speaker_enabled(bus, 0U);
    if (result != MAIA_I2C_OK) {
        if (bus_error != NULL) *bus_error = result;
        return MAIA_TAB5_AUDIO_I2C_ERROR;
    }

    for (unsigned i = 0U;
         i < sizeof(s_es8388_playback_config) / sizeof(s_es8388_playback_config[0]);
         ++i) {
        result = es8388_write(bus, s_es8388_playback_config[i].address,
                              s_es8388_playback_config[i].value);
        if (result != MAIA_I2C_OK) {
            if (bus_error != NULL) *bus_error = result;
            (void)set_speaker_enabled(bus, 0U);
            return MAIA_TAB5_AUDIO_I2C_ERROR;
        }
    }

    maia_tab5_i2s_result_t tx_result = maia_tab5_i2s_tx_init();
    if (tx_result != MAIA_TAB5_I2S_OK) {
        if (i2s_error != NULL) *i2s_error = tx_result;
        (void)set_speaker_enabled(bus, 0U);
        return MAIA_TAB5_AUDIO_I2S_ERROR;
    }

    result = set_speaker_enabled(bus, 1U);
    if (result != MAIA_I2C_OK) {
        if (bus_error != NULL) *bus_error = result;
        (void)set_speaker_enabled(bus, 0U);
        return MAIA_TAB5_AUDIO_I2C_ERROR;
    }

    result = es8388_write(bus, ES8388_REG_DACCONTROL3, 0x00U);
    if (result != MAIA_I2C_OK) {
        if (bus_error != NULL) *bus_error = result;
        (void)set_speaker_enabled(bus, 0U);
        return MAIA_TAB5_AUDIO_I2C_ERROR;
    }

    s_initialized_bus = bus;
    return MAIA_TAB5_AUDIO_OK;
}

static maia_tab5_audio_result_t acquire_buffer_timeout(
    unsigned *index, int16_t **samples, maia_tab5_i2s_result_t *i2s_error,
    unsigned timeout_ticks) {
    for (unsigned tick = 0U; tick < timeout_ticks; ++tick) {
        maia_tab5_i2s_result_t result = maia_tab5_i2s_tx_acquire(index, samples);
        if (result == MAIA_TAB5_I2S_OK) return MAIA_TAB5_AUDIO_OK;
        if (result != MAIA_TAB5_I2S_BUSY) {
            if (i2s_error != NULL) *i2s_error = result;
            return MAIA_TAB5_AUDIO_I2S_ERROR;
        }
        maia_task_delay_ticks(1U);
    }
    if (i2s_error != NULL) *i2s_error = MAIA_TAB5_I2S_TIMEOUT;
    return MAIA_TAB5_AUDIO_TIMEOUT;
}

static maia_tab5_audio_result_t acquire_buffer(
    unsigned *index, int16_t **samples,
    maia_tab5_i2s_result_t *i2s_error) {
    return acquire_buffer_timeout(index, samples, i2s_error,
                                  AUDIO_ACQUIRE_TIMEOUT_TICKS);
}

static maia_tab5_audio_result_t acquire_buffer_us(
    unsigned *index, int16_t **samples, maia_tab5_i2s_result_t *i2s_error,
    uint64_t timeout_us) {
    uint64_t start_us = maia_time_us();
    for (;;) {
        maia_tab5_i2s_result_t result = maia_tab5_i2s_tx_acquire(index, samples);
        if (result == MAIA_TAB5_I2S_OK) return MAIA_TAB5_AUDIO_OK;
        if (result != MAIA_TAB5_I2S_BUSY) {
            if (i2s_error != NULL) *i2s_error = result;
            return MAIA_TAB5_AUDIO_I2S_ERROR;
        }
        if (maia_time_us() - start_us >= timeout_us) break;
        maia_task_yield();
    }
    if (i2s_error != NULL) *i2s_error = MAIA_TAB5_I2S_TIMEOUT;
    return MAIA_TAB5_AUDIO_TIMEOUT;
}

static maia_tab5_audio_result_t audio_drain_buffers(
    uint32_t pending_mask, uint64_t timeout_us,
    maia_tab5_i2s_result_t *i2s_error) {
    uint64_t start_us = maia_time_us();
    while (pending_mask != 0U) {
        unsigned index;
        int16_t *samples;
        maia_tab5_i2s_result_t tx_result =
            maia_tab5_i2s_tx_acquire(&index, &samples);
        if (tx_result == MAIA_TAB5_I2S_BUSY) {
            if (maia_time_us() - start_us >= timeout_us) {
                if (i2s_error != NULL) *i2s_error = MAIA_TAB5_I2S_TIMEOUT;
                return MAIA_TAB5_AUDIO_TIMEOUT;
            }
            maia_task_yield();
            continue;
        }
        if (tx_result != MAIA_TAB5_I2S_OK) {
            if (i2s_error != NULL) *i2s_error = tx_result;
            return MAIA_TAB5_AUDIO_I2S_ERROR;
        }
        uint32_t bit = 1UL << index;
        int completed_pending = (pending_mask & bit) != 0U;
        if (completed_pending) {
            pending_mask &= ~bit;
        }
        if (pending_mask == 0U) {
            tx_result = maia_tab5_i2s_tx_release(index);
            if (tx_result != MAIA_TAB5_I2S_OK) {
                if (i2s_error != NULL) *i2s_error = tx_result;
                return MAIA_TAB5_AUDIO_I2S_ERROR;
            }
            continue;
        }

        memset(samples, 0, MAIA_TAB5_I2S_TX_BUFFER_FRAMES * 2U *
                           sizeof(int16_t));
        tx_result = maia_tab5_i2s_tx_submit(
            index, MAIA_TAB5_I2S_TX_BUFFER_FRAMES);
        if (tx_result != MAIA_TAB5_I2S_OK) {
            if (i2s_error != NULL) *i2s_error = tx_result;
            return MAIA_TAB5_AUDIO_I2S_ERROR;
        }
        if (completed_pending) start_us = maia_time_us();
        if (maia_time_us() - start_us >= timeout_us) {
            if (i2s_error != NULL) *i2s_error = MAIA_TAB5_I2S_TIMEOUT;
            return MAIA_TAB5_AUDIO_TIMEOUT;
        }
        maia_task_yield();
    }
    return MAIA_TAB5_AUDIO_OK;
}

static int16_t tone_sample(uint32_t frame) {
    unsigned phase = frame % AUDIO_TONE_PERIOD_FRAMES;
    int32_t sample;
    if (phase < 12U) {
        sample = (int32_t)phase * AUDIO_TONE_PEAK / 12;
    } else if (phase < 24U) {
        sample = (int32_t)(24U - phase) * AUDIO_TONE_PEAK / 12;
    } else if (phase < 36U) {
        sample = -(int32_t)(phase - 24U) * AUDIO_TONE_PEAK / 12;
    } else {
        sample = -(int32_t)(48U - phase) * AUDIO_TONE_PEAK / 12;
    }

    int32_t envelope = AUDIO_TONE_PEAK;
    uint32_t total_frames = AUDIO_PROBE_CYCLES * MAIA_TAB5_I2S_TX_BUFFER_FRAMES;
    if (frame < AUDIO_TONE_PERIOD_FRAMES) {
        envelope = envelope * (int32_t)frame / AUDIO_TONE_PERIOD_FRAMES;
    } else if (frame >= total_frames - AUDIO_TONE_PERIOD_FRAMES) {
        envelope = envelope * (int32_t)(total_frames - frame) / AUDIO_TONE_PERIOD_FRAMES;
    }
    return (int16_t)(sample * envelope / AUDIO_TONE_PEAK);
}

maia_tab5_audio_result_t maia_tab5_audio_probe_tone(
    maia_tab5_i2s_result_t *i2s_error) {
    if (i2s_error != NULL) *i2s_error = MAIA_TAB5_I2S_OK;
    if (s_initialized_bus == NULL) return MAIA_TAB5_AUDIO_NOT_INITIALIZED;

    uint32_t total_frames = AUDIO_PROBE_CYCLES * MAIA_TAB5_I2S_TX_BUFFER_FRAMES;
    for (uint32_t offset = 0U; offset < total_frames;
         offset += MAIA_TAB5_I2S_TX_BUFFER_FRAMES) {
        unsigned index;
        int16_t *samples;
        maia_tab5_audio_result_t result = acquire_buffer(&index, &samples, i2s_error);
        if (result != MAIA_TAB5_AUDIO_OK) {
            (void)maia_tab5_i2s_tx_stop();
            return result;
        }
        for (uint32_t frame = 0U; frame < MAIA_TAB5_I2S_TX_BUFFER_FRAMES; ++frame) {
            int16_t sample = tone_sample(offset + frame);
            samples[frame * 2U] = sample;
            samples[frame * 2U + 1U] = sample;
        }
        maia_tab5_i2s_result_t tx_result =
            maia_tab5_i2s_tx_submit(index, MAIA_TAB5_I2S_TX_BUFFER_FRAMES);
        if (tx_result != MAIA_TAB5_I2S_OK) {
            if (i2s_error != NULL) *i2s_error = tx_result;
            (void)maia_tab5_i2s_tx_stop();
            return MAIA_TAB5_AUDIO_I2S_ERROR;
        }
    }

    unsigned completed_mask = 0U;
    while (completed_mask != ((1U << MAIA_TAB5_I2S_TX_BUFFER_COUNT) - 1U)) {
        unsigned index;
        int16_t *samples;
        maia_tab5_audio_result_t result = acquire_buffer(&index, &samples, i2s_error);
        if (result != MAIA_TAB5_AUDIO_OK) {
            (void)maia_tab5_i2s_tx_stop();
            return result;
        }
        completed_mask |= 1U << index;
    }

    maia_tab5_i2s_result_t tx_result = maia_tab5_i2s_tx_stop();
    if (tx_result != MAIA_TAB5_I2S_OK) {
        if (i2s_error != NULL) *i2s_error = tx_result;
        return MAIA_TAB5_AUDIO_I2S_ERROR;
    }
    return MAIA_TAB5_AUDIO_OK;
}

#if defined(MAIA_PRODUCT_FATFS)
static int16_t beep_sample(uint32_t frame, uint32_t phase,
                           uint32_t period_frames, uint32_t total_frames) {
    uint32_t rising_frames = period_frames / 2U;
    uint32_t falling_frames = period_frames - rising_frames;
    int32_t sample;
    if (phase < rising_frames) {
        sample = -AUDIO_TONE_PEAK +
                 (2 * AUDIO_TONE_PEAK * (int32_t)phase) /
                     (int32_t)rising_frames;
    } else {
        sample = AUDIO_TONE_PEAK -
                 (2 * AUDIO_TONE_PEAK *
                  (int32_t)(phase - rising_frames)) /
                     (int32_t)falling_frames;
    }

    uint32_t fade_frames = AUDIO_BEEP_FADE_FRAMES;
    if (fade_frames > total_frames / 2U) fade_frames = total_frames / 2U;
    int32_t envelope = AUDIO_TONE_PEAK;
    if (frame < fade_frames) {
        envelope = (int32_t)(AUDIO_TONE_PEAK * frame / fade_frames);
    } else if (frame >= total_frames - fade_frames) {
        envelope = (int32_t)(AUDIO_TONE_PEAK *
                             (total_frames - frame - 1U) / fade_frames);
    }
    return (int16_t)(sample * envelope / AUDIO_TONE_PEAK);
}

static maia_tab5_audio_result_t audio_play_tone_core0(
    uint32_t frequency_hz, uint32_t duration_ms,
    maia_tab5_i2s_result_t *i2s_error) {
    if (s_capture_powered || s_capture_running) {
        return MAIA_TAB5_AUDIO_BUSY;
    }

    uint32_t total_frames =
        MAIA_TAB5_I2S_TX_SAMPLE_RATE_HZ * duration_ms / 1000U;
    uint32_t period_frames =
        (MAIA_TAB5_I2S_TX_SAMPLE_RATE_HZ + frequency_hz / 2U) / frequency_hz;
    uint32_t phase = 0U;
    uint32_t pending_mask = 0U;
    int tx_touched = 0;
    maia_tab5_audio_result_t result = MAIA_TAB5_AUDIO_OK;
    for (uint32_t offset = 0U; offset < total_frames;
         offset += MAIA_TAB5_I2S_TX_BUFFER_FRAMES) {
        unsigned index;
        int16_t *samples;
        result = acquire_buffer_us(
            &index, &samples, i2s_error, AUDIO_BEEP_ACQUIRE_TIMEOUT_US);
        if (result != MAIA_TAB5_AUDIO_OK) {
            break;
        }

        tx_touched = 1;
        uint32_t bit = 1UL << index;
        pending_mask &= ~bit;
        uint32_t frames = total_frames - offset;
        if (frames > MAIA_TAB5_I2S_TX_BUFFER_FRAMES) {
            frames = MAIA_TAB5_I2S_TX_BUFFER_FRAMES;
        }
        for (uint32_t frame = 0U; frame < frames; ++frame) {
            int16_t sample =
                beep_sample(offset + frame, phase, period_frames, total_frames);
            samples[frame * 2U] = sample;
            samples[frame * 2U + 1U] = sample;
            phase = phase + 1U == period_frames ? 0U : phase + 1U;
        }
        maia_tab5_i2s_result_t tx_result =
            maia_tab5_i2s_tx_submit(index, frames);
        if (tx_result != MAIA_TAB5_I2S_OK) {
            if (i2s_error != NULL) *i2s_error = tx_result;
            result = MAIA_TAB5_AUDIO_I2S_ERROR;
            break;
        }
        pending_mask |= bit;
    }

    if (result == MAIA_TAB5_AUDIO_OK && pending_mask != 0U) {
        result = audio_drain_buffers(
            pending_mask, AUDIO_BEEP_ACQUIRE_TIMEOUT_US, i2s_error);
        if (result != MAIA_TAB5_AUDIO_OK) {
            print_error_code("[AUDIO] Beep drain pending=", pending_mask);
        }
    }

    if (tx_touched || result != MAIA_TAB5_AUDIO_OK) {
        maia_tab5_i2s_result_t stop_result = maia_tab5_i2s_tx_stop();
        if (stop_result != MAIA_TAB5_I2S_OK) {
            print_error_code("[AUDIO] Beep stop I2S=", stop_result);
            if (i2s_error != NULL) *i2s_error = stop_result;
            if (result == MAIA_TAB5_AUDIO_OK) {
                result = MAIA_TAB5_AUDIO_I2S_ERROR;
            }
        }
    }
    return result;
}

maia_tab5_audio_result_t maia_tab5_audio_beep(
    uint32_t frequency_hz, uint32_t duration_ms,
    maia_tab5_i2s_result_t *i2s_error) {
    if (i2s_error != NULL) *i2s_error = MAIA_TAB5_I2S_OK;
    if (s_initialized_bus == NULL) return MAIA_TAB5_AUDIO_NOT_INITIALIZED;
    if (frequency_hz == 0U) frequency_hz = 800U;
    if (duration_ms == 0U) duration_ms = 60U;
    if (frequency_hz < AUDIO_BEEP_MIN_HZ ||
        frequency_hz > AUDIO_BEEP_MAX_HZ) {
        return MAIA_TAB5_AUDIO_INVALID;
    }
    if (duration_ms > AUDIO_BEEP_MAX_DURATION_MS) {
        duration_ms = AUDIO_BEEP_MAX_DURATION_MS;
    }

    maia_task_id_t caller_id = maia_task_current_id();
    if (caller_id < 0 || caller_id >= (maia_task_id_t)MAIA_MAX_TASKS) {
        return MAIA_TAB5_AUDIO_TASK_ERROR;
    }
    maia_task_info_t caller_info;
    int found_caller = 0;
    for (uint32_t i = 0U; i < MAIA_MAX_TASKS; ++i) {
        if (maia_task_get_info(i, &caller_info) == MAIA_OK &&
            caller_info.id == caller_id) {
            found_caller = 1;
            break;
        }
    }
    if (!found_caller) return MAIA_TAB5_AUDIO_TASK_ERROR;

    unsigned expected = 0U;
    if (!atomic_compare_exchange_strong_explicit(
            &s_audio_file_active, &expected, 1U,
            memory_order_acq_rel, memory_order_acquire)) {
        return MAIA_TAB5_AUDIO_BUSY;
    }
    if (maia_task_set_affinity(caller_id, (uint8_t)(1U << 0U)) != MAIA_OK) {
        atomic_store_explicit(&s_audio_file_active, 0U, memory_order_release);
        return MAIA_TAB5_AUDIO_TASK_ERROR;
    }

    maia_tab5_audio_result_t result =
        audio_play_tone_core0(frequency_hz, duration_ms, i2s_error);
    maia_status_t affinity_result =
        maia_task_set_affinity(caller_id, caller_info.affinity);
    if (affinity_result != MAIA_OK) {
        print_error_code("[AUDIO] Beep affinity restore=", affinity_result);
        if (result == MAIA_TAB5_AUDIO_OK) {
            result = MAIA_TAB5_AUDIO_TASK_ERROR;
        }
    }
    atomic_store_explicit(&s_audio_file_active, 0U, memory_order_release);
    return result;
}

static maia_tab5_audio_result_t audio_play_boot_chime(
    maia_tab5_i2s_result_t *i2s_error) {
    static const uint32_t frequencies[AUDIO_BOOT_CHIME_TONES] = {
        523U, 659U, 784U
    };
    static const uint32_t durations[AUDIO_BOOT_CHIME_TONES] = {
        70U, 70U, 140U
    };
    unsigned expected = 0U;
    if (!atomic_compare_exchange_strong_explicit(
            &s_audio_file_active, &expected, 1U,
            memory_order_acq_rel, memory_order_acquire)) {
        return MAIA_TAB5_AUDIO_BUSY;
    }

    maia_tab5_audio_result_t result = MAIA_TAB5_AUDIO_OK;
    for (unsigned tone = 0U; tone < AUDIO_BOOT_CHIME_TONES; ++tone) {
        result = audio_play_tone_core0(frequencies[tone], durations[tone],
                                       i2s_error);
        if (result != MAIA_TAB5_AUDIO_OK) break;
    }
    atomic_store_explicit(&s_audio_file_active, 0U, memory_order_release);
    return result;
}

int32_t host_play_beep(uint32_t frequency_hz, uint32_t duration_ms) {
    maia_tab5_i2s_result_t i2s_error = MAIA_TAB5_I2S_OK;
    maia_tab5_audio_result_t result =
        maia_tab5_audio_beep(frequency_hz, duration_ms, &i2s_error);
    if (result != MAIA_TAB5_AUDIO_OK) {
        print_error_code("[AUDIO] Beep failed, stage=", result);
        if (i2s_error != MAIA_TAB5_I2S_OK) {
            print_error_code("[AUDIO] Beep I2S error=", i2s_error);
        }
        return -(int32_t)result;
    }
    return 0;
}

static void audio_report_boot_chime(void) {
    maia_tab5_i2s_result_t i2s_error = MAIA_TAB5_I2S_OK;
    maia_tab5_audio_result_t result = audio_play_boot_chime(&i2s_error);
    if (result == MAIA_TAB5_AUDIO_OK) {
        maia_console_puts("[AUDIO] Boot chime completed\n");
        return;
    }
    print_error_code("[AUDIO] Boot chime failed, stage=", result);
    if (i2s_error != MAIA_TAB5_I2S_OK) {
        print_error_code("[AUDIO] Boot chime I2S error=", i2s_error);
    }
}
#endif

static void print_unsigned(uint32_t value) {
    char digits[10];
    unsigned count = 0U;
    do {
        digits[count++] = (char)('0' + value % 10U);
        value /= 10U;
    } while (value != 0U && count < sizeof(digits));
    while (count != 0U) {
        char text[2] = {digits[--count], '\0'};
        maia_console_puts(text);
    }
}

static void print_error_code(const char *prefix, int32_t code) {
    maia_console_puts(prefix);
    if (code < 0) {
        maia_console_puts("-");
        print_unsigned(0U - (uint32_t)code);
    } else {
        print_unsigned((uint32_t)code);
    }
    maia_console_puts("\n");
}

#if defined(MAIA_DIAGNOSTIC_AUDIO_CAPTURE)
static int probe_capture(void) {
    enum {
        WARMUP_BLOCKS = 40, MEASURED_BLOCKS = 60, WAIT_TICKS = 100,
        MIN_CAPTURE_US = 480000, MAX_CAPTURE_US = 520000
    };
    int16_t samples[MAIA_TAB5_I2S_RX_BLOCK_FRAMES * MAIA_TAB5_I2S_RX_CHANNELS];
    int16_t min[MAIA_TAB5_I2S_RX_CHANNELS];
    int16_t max[MAIA_TAB5_I2S_RX_CHANNELS];
    for (unsigned slot = 0U; slot < MAIA_TAB5_I2S_RX_CHANNELS; ++slot) {
        min[slot] = INT16_MAX;
        max[slot] = INT16_MIN;
    }

    maia_i2c_result_t bus_error;
    maia_tab5_i2s_result_t rx_error;
    if (maia_tab5_audio_capture_start(&bus_error, &rx_error) != MAIA_TAB5_AUDIO_OK) {
        print_error_code("[AUDIO] ES7210 start I2C=", bus_error);
        print_error_code("[AUDIO] ES7210 start I2S=", rx_error);
        return 0;
    }

    uint64_t began = maia_time_us();
    uint64_t previous = began;
    uint64_t max_gap = 0U;
    unsigned blocks = 0U;
    while (blocks < WARMUP_BLOCKS + MEASURED_BLOCKS) {
        unsigned waits = 0U;
        do {
            rx_error = maia_tab5_i2s_rx_read(samples, MAIA_TAB5_I2S_RX_BLOCK_FRAMES);
            if (rx_error != MAIA_TAB5_I2S_BUSY) break;
            maia_task_delay_ticks(1U);
        } while (++waits < WAIT_TICKS);
        uint64_t now = maia_time_us();
        if (now - previous > max_gap) max_gap = now - previous;
        previous = now;
        if (rx_error != MAIA_TAB5_I2S_OK) {
            print_error_code("[AUDIO] RX max gap us=", (int32_t)max_gap);
            print_error_code("[AUDIO] ES7210 read I2S=",
                             rx_error == MAIA_TAB5_I2S_BUSY ? MAIA_TAB5_I2S_TIMEOUT : rx_error);
            print_error_code("[AUDIO] ES7210 blocks before error=", (int32_t)blocks);
            break;
        }
        if (blocks++ < WARMUP_BLOCKS) continue;
        for (unsigned frame = 0U; frame < MAIA_TAB5_I2S_RX_BLOCK_FRAMES; ++frame) {
            for (unsigned slot = 0U; slot < MAIA_TAB5_I2S_RX_CHANNELS; ++slot) {
                int16_t sample = samples[frame * MAIA_TAB5_I2S_RX_CHANNELS + slot];
                if (sample < min[slot]) min[slot] = sample;
                if (sample > max[slot]) max[slot] = sample;
            }
        }
    }

    if (maia_tab5_audio_capture_stop(&bus_error, &rx_error) != MAIA_TAB5_AUDIO_OK) {
        print_error_code("[AUDIO] ES7210 stop I2C=", bus_error);
        print_error_code("[AUDIO] ES7210 stop I2S=", rx_error);
        return 0;
    }
    if (blocks != WARMUP_BLOCKS + MEASURED_BLOCKS) return 0;
    uint64_t elapsed = previous - began;
    print_error_code("[AUDIO] RX captured frames=", (int32_t)(blocks * MAIA_TAB5_I2S_RX_BLOCK_FRAMES));
    print_error_code("[AUDIO] RX elapsed us=", (int32_t)elapsed);
    print_error_code("[AUDIO] RX max gap us=", (int32_t)max_gap);
    if (elapsed < MIN_CAPTURE_US || elapsed > MAX_CAPTURE_US) {
        maia_console_puts("[AUDIO] ES7210 capture duration out of range\n");
        return 0;
    }

    unsigned varying_slots = 0U;
    for (unsigned slot = 0U; slot < MAIA_TAB5_I2S_RX_CHANNELS; ++slot) {
        int32_t span = (int32_t)max[slot] - (int32_t)min[slot];
        print_error_code("[AUDIO] ES7210 slot peak-to-peak=", span);
        if (span > 0) ++varying_slots;
    }
    if (varying_slots != MAIA_TAB5_I2S_RX_CHANNELS) {
        print_error_code("[AUDIO] ES7210 varying slots=", (int32_t)varying_slots);
        return 0;
    }
    maia_console_puts("[AUDIO] ES7210 capture completed\n");
    return 1;
}
#endif

static void audio_init_task(void *arg) {
    maia_i2c_result_t bus_error = MAIA_I2C_OK;
    maia_tab5_i2s_result_t i2s_error = MAIA_TAB5_I2S_OK;
    maia_tab5_audio_result_t result =
        maia_tab5_audio_init((maia_i2c_bus_t *)arg, &bus_error, &i2s_error);
    if (result != MAIA_TAB5_AUDIO_OK) {
        print_error_code("[AUDIO] Init failed, stage=", result);
        if (bus_error != MAIA_I2C_OK) {
            print_error_code("[AUDIO] I2C error=", bus_error);
        }
        if (i2s_error != MAIA_TAB5_I2S_OK) {
            print_error_code("[AUDIO] I2S error=", i2s_error);
        }
        atomic_store_explicit(&s_audio_startup_done, 1U,
                              memory_order_release);
        return;
    }

    maia_console_puts("[AUDIO] ES8388 playback and speaker amp ready\n");
#if defined(MAIA_DIAGNOSTIC_AUDIO_CAPTURE)
    /* Boot console rendering can hold the core longer than the RX ring. */
    maia_task_delay_ticks(250U);
    if (!probe_capture()) {
        atomic_store_explicit(&s_audio_startup_done, 1U,
                              memory_order_release);
        return;
    }
#endif
#ifdef MAIA_DIAGNOSTIC_AUDIO_PROBE
    result = maia_tab5_audio_probe_tone(&i2s_error);
    if (result == MAIA_TAB5_AUDIO_OK) {
        maia_console_puts("[AUDIO] 1kHz probe tone completed\n");
    } else {
        print_error_code("[AUDIO] Probe failed, stage=", result);
        if (i2s_error != MAIA_TAB5_I2S_OK) {
            print_error_code("[AUDIO] I2S error=", i2s_error);
        }
    }
#endif
#if defined(MAIA_PRODUCT_FATFS) && \
    !defined(MAIA_DIAGNOSTIC_AUDIO_CAPTURE) && \
    !defined(MAIA_DIAGNOSTIC_AUDIO_PROBE)
    audio_report_boot_chime();
#endif
    atomic_store_explicit(&s_audio_startup_done, 1U, memory_order_release);
}

#if defined(MAIA_PRODUCT_FATFS)
#define AUDIO_RECORD_MAX_SECONDS 60U

static uint8_t s_audio_record_capture_stack[4096U]
    MAIA_SRAM_HIGH_BSS __attribute__((aligned(16)));
static uint8_t s_audio_record_writer_stack[8192U]
    MAIA_SRAM_HIGH_BSS __attribute__((aligned(16)));
static char s_audio_record_path[MAIA_VFS_PATH_MAX + 1U];
static atomic_uint s_audio_record_start;
static atomic_uint s_audio_record_setup_failed;
static atomic_uint s_audio_record_writer_ready;
static atomic_uint s_audio_record_writer_done;
static atomic_uint s_audio_record_capture_done;
static atomic_int s_audio_record_writer_status;
static atomic_int s_audio_record_capture_status;
static uint32_t s_audio_record_seconds;
static uint32_t s_audio_record_data_bytes;
static uint32_t s_audio_record_queue_high_water;
static uint32_t s_audio_record_max_write_us;
static maia_task_id_t s_audio_record_capture_id = -1;
static maia_task_id_t s_audio_record_writer_id = -1;

static maia_status_t audio_record_reserve_spill(void) {
    if (s_audio_record_spill_ring != NULL) return MAIA_OK;
    s_audio_record_spill_ring = maia_mem_alloc_aligned(
        AUDIO_RECORD_SPILL_BLOCKS * AUDIO_RECORD_BLOCK_BYTES, 16U);
    return s_audio_record_spill_ring != NULL ? MAIA_OK : MAIA_ERR_NOMEM;
}

static maia_status_t audio_record_release_spill(void) {
    if (s_audio_record_spill_ring == NULL) return MAIA_OK;
    maia_status_t result = maia_mem_free(s_audio_record_spill_ring);
    if (result == MAIA_OK) s_audio_record_spill_ring = NULL;
    return result;
}

typedef maia_vfs_result_t (*audio_vfs_fn)(void *argument);

typedef struct audio_vfs_open_args {
    const char *path;
    uint32_t flags;
    maia_vfs_fd_t *fd;
} audio_vfs_open_args_t;

typedef struct audio_record_write_args {
    maia_vfs_fd_t fd;
    const void *buffer;
    uint32_t count;
    uint32_t written;
} audio_record_write_args_t;

typedef struct audio_vfs_seek_args {
    maia_vfs_fd_t fd;
    uint32_t offset;
} audio_vfs_seek_args_t;

typedef struct audio_vfs_read_args {
    maia_vfs_fd_t fd;
    void *buffer;
    uint32_t count;
    uint32_t read;
} audio_vfs_read_args_t;

typedef struct audio_vfs_info_args {
    maia_vfs_fd_t fd;
    maia_vfs_info_t info;
    uint32_t position;
} audio_vfs_info_args_t;

static maia_vfs_result_t audio_vfs_open_call(void *argument) {
    audio_vfs_open_args_t *args = argument;
    return maia_vfs_open(args->path, args->flags, args->fd);
}

static maia_vfs_result_t audio_record_write_call(void *argument) {
    audio_record_write_args_t *args = argument;
    args->written = 0U;
    return maia_vfs_write(args->fd, args->buffer, args->count, &args->written);
}

static maia_vfs_result_t audio_vfs_seek_call(void *argument) {
    audio_vfs_seek_args_t *args = argument;
    return maia_vfs_seek(args->fd, args->offset);
}

static maia_vfs_result_t audio_vfs_read_call(void *argument) {
    audio_vfs_read_args_t *args = argument;
    args->read = 0U;
    return maia_vfs_read(args->fd, args->buffer, args->count, &args->read);
}

static maia_vfs_result_t audio_vfs_info_call(void *argument) {
    audio_vfs_info_args_t *args = argument;
    return maia_vfs_file_info(args->fd, &args->info, &args->position);
}

static maia_vfs_result_t audio_record_sync_call(void *argument) {
    return maia_vfs_sync(*(maia_vfs_fd_t *)argument);
}

static maia_vfs_result_t audio_record_close_call(void *argument) {
    return maia_vfs_close(*(maia_vfs_fd_t *)argument);
}

static maia_vfs_result_t audio_vfs_retry(audio_vfs_fn operation,
                                         void *argument) {
    for (uint32_t attempt = 0U;; ++attempt) {
        maia_vfs_result_t result = operation(argument);
        if (result != MAIA_VFS_BUSY || attempt == AUDIO_RECORD_VFS_RETRY_TICKS) {
            return result;
        }
        maia_task_delay_ticks(1U);
    }
}

static maia_vfs_result_t audio_vfs_read_exact(maia_vfs_fd_t fd, void *buffer,
                                              uint32_t count) {
    uint32_t offset = 0U;
    while (offset < count) {
        audio_vfs_read_args_t args = {
            fd, (uint8_t *)buffer + offset, count - offset, 0U
        };
        maia_vfs_result_t result = audio_vfs_retry(audio_vfs_read_call, &args);
        if (result != MAIA_VFS_OK) return result;
        if (args.read == 0U || args.read > count - offset) {
            return MAIA_VFS_IO_ERROR;
        }
        offset += args.read;
    }
    return MAIA_VFS_OK;
}

static maia_vfs_result_t audio_record_write_all(maia_vfs_fd_t fd,
                                                const void *buffer,
                                                uint32_t count,
                                                uint32_t *out_written) {
    uint32_t offset = 0U;
    if (out_written != NULL) *out_written = 0U;
    while (offset < count) {
        audio_record_write_args_t args = {
            fd, (const uint8_t *)buffer + offset, count - offset, 0U
        };
        maia_vfs_result_t result =
            audio_vfs_retry(audio_record_write_call, &args);
        if (result != MAIA_VFS_OK) {
            if (out_written != NULL) *out_written = offset;
            return result;
        }
        if (args.written == 0U || args.written > count - offset) {
            if (out_written != NULL) *out_written = offset;
            return MAIA_VFS_IO_ERROR;
        }
        offset += args.written;
    }
    if (out_written != NULL) *out_written = offset;
    return MAIA_VFS_OK;
}

static uint16_t audio_load_le16(const uint8_t *data) {
    return (uint16_t)data[0] | (uint16_t)((uint16_t)data[1] << 8U);
}

static uint32_t audio_load_le32(const uint8_t *data) {
    return (uint32_t)data[0] | ((uint32_t)data[1] << 8U) |
           ((uint32_t)data[2] << 16U) | ((uint32_t)data[3] << 24U);
}

typedef struct audio_wav_info {
    uint16_t channels;
    uint16_t block_align;
    uint32_t data_offset;
    uint32_t data_bytes;
} audio_wav_info_t;

static maia_tab5_audio_play_result_t audio_parse_wav(
    maia_vfs_fd_t fd, audio_wav_info_t *wav) {
    audio_vfs_info_args_t file_info = {fd, {0U, 0U}, 0U};
    maia_vfs_result_t vfs_result =
        audio_vfs_retry(audio_vfs_info_call, &file_info);
    if (vfs_result != MAIA_VFS_OK || file_info.info.is_directory != 0U) {
        return MAIA_TAB5_AUDIO_PLAY_STORAGE_ERROR;
    }

    uint8_t header[12];
    if (file_info.info.size < sizeof(header) ||
        audio_vfs_read_exact(fd, header, sizeof(header)) != MAIA_VFS_OK ||
        memcmp(header, "RIFF", 4U) != 0 ||
        memcmp(header + 8U, "WAVE", 4U) != 0) {
        return MAIA_TAB5_AUDIO_PLAY_FORMAT_ERROR;
    }
    uint64_t riff_end = (uint64_t)audio_load_le32(header + 4U) + 8U;
    if (riff_end < sizeof(header) || riff_end > file_info.info.size) {
        return MAIA_TAB5_AUDIO_PLAY_FORMAT_ERROR;
    }

    uint32_t cursor = sizeof(header);
    int have_format = 0;
    int have_data = 0;
    uint32_t data_offset = 0U;
    uint32_t data_bytes = 0U;
    uint16_t channels = 0U;
    uint16_t block_align = 0U;
    while ((uint64_t)cursor < riff_end) {
        if (riff_end - cursor < 8U) return MAIA_TAB5_AUDIO_PLAY_FORMAT_ERROR;
        audio_vfs_seek_args_t seek_args = {fd, cursor};
        vfs_result = audio_vfs_retry(audio_vfs_seek_call, &seek_args);
        if (vfs_result != MAIA_VFS_OK) {
            return MAIA_TAB5_AUDIO_PLAY_STORAGE_ERROR;
        }

        uint8_t chunk_header[8];
        if (audio_vfs_read_exact(fd, chunk_header, sizeof(chunk_header)) !=
            MAIA_VFS_OK) {
            return MAIA_TAB5_AUDIO_PLAY_STORAGE_ERROR;
        }
        uint32_t chunk_bytes = audio_load_le32(chunk_header + 4U);
        uint64_t chunk_data = (uint64_t)cursor + sizeof(chunk_header);
        uint64_t chunk_end = chunk_data + chunk_bytes;
        uint64_t next_chunk = chunk_end + (chunk_bytes & 1U);
        if (chunk_end > riff_end || next_chunk > riff_end) {
            return MAIA_TAB5_AUDIO_PLAY_FORMAT_ERROR;
        }

        if (memcmp(chunk_header, "fmt ", 4U) == 0 && !have_format) {
            if (chunk_bytes < 16U) return MAIA_TAB5_AUDIO_PLAY_FORMAT_ERROR;
            uint8_t format[16];
            if (audio_vfs_read_exact(fd, format, sizeof(format)) != MAIA_VFS_OK) {
                return MAIA_TAB5_AUDIO_PLAY_STORAGE_ERROR;
            }
            uint16_t encoding = audio_load_le16(format);
            channels = audio_load_le16(format + 2U);
            uint32_t sample_rate = audio_load_le32(format + 4U);
            uint32_t byte_rate = audio_load_le32(format + 8U);
            block_align = audio_load_le16(format + 12U);
            uint16_t bits_per_sample = audio_load_le16(format + 14U);
            if (encoding != 1U || (channels != 1U && channels != 2U) ||
                sample_rate != MAIA_TAB5_I2S_TX_SAMPLE_RATE_HZ ||
                bits_per_sample != 16U ||
                block_align != channels * sizeof(int16_t) ||
                byte_rate != sample_rate * block_align) {
                return MAIA_TAB5_AUDIO_PLAY_FORMAT_ERROR;
            }
            have_format = 1;
        } else if (memcmp(chunk_header, "data", 4U) == 0 && !have_data) {
            data_offset = (uint32_t)chunk_data;
            data_bytes = chunk_bytes;
            have_data = 1;
        }
        cursor = (uint32_t)next_chunk;
        if (have_format && have_data) break;
    }

    if (!have_format || !have_data || data_bytes % block_align != 0U) {
        return MAIA_TAB5_AUDIO_PLAY_FORMAT_ERROR;
    }
    audio_vfs_seek_args_t seek_args = {fd, data_offset};
    vfs_result = audio_vfs_retry(audio_vfs_seek_call, &seek_args);
    if (vfs_result != MAIA_VFS_OK) {
        return MAIA_TAB5_AUDIO_PLAY_STORAGE_ERROR;
    }
    wav->channels = channels;
    wav->block_align = block_align;
    wav->data_offset = data_offset;
    wav->data_bytes = data_bytes;
    return MAIA_TAB5_AUDIO_PLAY_OK;
}

static maia_tab5_audio_play_result_t audio_play_wait_buffer(
    unsigned *index, int16_t **samples) {
    maia_tab5_i2s_result_t i2s_error = MAIA_TAB5_I2S_OK;
    maia_tab5_audio_result_t result = acquire_buffer(index, samples, &i2s_error);
    if (result == MAIA_TAB5_AUDIO_OK) return MAIA_TAB5_AUDIO_PLAY_OK;
    return result == MAIA_TAB5_AUDIO_TIMEOUT ?
        MAIA_TAB5_AUDIO_PLAY_TIMEOUT : MAIA_TAB5_AUDIO_PLAY_I2S_ERROR;
}

static maia_tab5_audio_play_result_t audio_play_drain(uint32_t pending_mask) {
    maia_tab5_i2s_result_t i2s_error = MAIA_TAB5_I2S_OK;
    maia_tab5_audio_result_t result = audio_drain_buffers(
        pending_mask, AUDIO_ACQUIRE_TIMEOUT_US, &i2s_error);
    if (result == MAIA_TAB5_AUDIO_OK) return MAIA_TAB5_AUDIO_PLAY_OK;
    return result == MAIA_TAB5_AUDIO_TIMEOUT ?
        MAIA_TAB5_AUDIO_PLAY_TIMEOUT : MAIA_TAB5_AUDIO_PLAY_I2S_ERROR;
}

#if defined(MAIA_PRODUCT_FATFS)
typedef struct audio_mp3_output {
    unsigned buffer_index;
    int16_t *buffer;
    uint32_t buffered_frames;
    uint32_t pending_mask;
    uint32_t rate_remainder;
    uint32_t sample_rate;
    int tx_touched;
} audio_mp3_output_t;

static maia_tab5_audio_play_result_t audio_mp3_skip_id3(
    maia_vfs_fd_t fd, uint32_t file_size, uint32_t *out_offset) {
    *out_offset = 0U;
    if (file_size < 10U) return MAIA_TAB5_AUDIO_PLAY_OK;

    uint8_t header[10];
    if (audio_vfs_read_exact(fd, header, sizeof(header)) != MAIA_VFS_OK) {
        return MAIA_TAB5_AUDIO_PLAY_STORAGE_ERROR;
    }
    if (memcmp(header, "ID3", 3U) != 0) {
        audio_vfs_seek_args_t seek_args = {fd, 0U};
        return audio_vfs_retry(audio_vfs_seek_call, &seek_args) == MAIA_VFS_OK ?
            MAIA_TAB5_AUDIO_PLAY_OK : MAIA_TAB5_AUDIO_PLAY_STORAGE_ERROR;
    }

    if (header[3] < 2U || header[3] > 4U || header[4] == 0xFFU ||
        (header[3] == 4U && (header[5] & 0x0FU) != 0U) ||
        (header[3] != 4U && (header[5] & 0x1FU) != 0U)) {
        return MAIA_TAB5_AUDIO_PLAY_FORMAT_ERROR;
    }
    uint32_t tag_size = 0U;
    for (uint32_t i = 6U; i < 10U; ++i) {
        if ((header[i] & 0x80U) != 0U) {
            return MAIA_TAB5_AUDIO_PLAY_FORMAT_ERROR;
        }
        tag_size = (tag_size << 7U) | header[i];
    }
    uint64_t tag_end = 10U + (uint64_t)tag_size;
    if (tag_end > file_size ||
        ((header[5] & 0x10U) != 0U &&
         (header[3] != 4U || tag_size < 10U))) {
        return MAIA_TAB5_AUDIO_PLAY_FORMAT_ERROR;
    }
    *out_offset = (uint32_t)tag_end;
    audio_vfs_seek_args_t seek_args = {fd, *out_offset};
    return audio_vfs_retry(audio_vfs_seek_call, &seek_args) == MAIA_VFS_OK ?
        MAIA_TAB5_AUDIO_PLAY_OK : MAIA_TAB5_AUDIO_PLAY_STORAGE_ERROR;
}

static maia_tab5_audio_play_result_t audio_mp3_read_to(
    maia_vfs_fd_t fd, uint8_t *input, uint32_t capacity,
    uint32_t *input_bytes, uint32_t target_bytes, int *eof) {
    while (*input_bytes < target_bytes && *eof == 0) {
        if (target_bytes > capacity || *input_bytes > capacity) {
            return MAIA_TAB5_AUDIO_PLAY_FORMAT_ERROR;
        }
        uint32_t request = target_bytes - *input_bytes;
        if (request > capacity - *input_bytes) {
            request = capacity - *input_bytes;
        }
        audio_vfs_read_args_t args = {
            fd, input + *input_bytes, request, 0U
        };
        maia_vfs_result_t result = audio_vfs_retry(audio_vfs_read_call, &args);
        if (result != MAIA_VFS_OK) {
            return MAIA_TAB5_AUDIO_PLAY_STORAGE_ERROR;
        }
        if (args.read == 0U) {
            *eof = 1;
            break;
        }
        if (args.read > request) {
            return MAIA_TAB5_AUDIO_PLAY_STORAGE_ERROR;
        }
        *input_bytes += args.read;
    }
    return MAIA_TAB5_AUDIO_PLAY_OK;
}

static int audio_mp3_frame_size(HMP3Decoder decoder, const uint8_t *input,
                                MP3FrameInfo *frame_info,
                                uint32_t *out_frame_bytes) {
    if (MP3GetNextFrameInfo(decoder, frame_info, (unsigned char *)input) !=
        ERR_MP3_NONE) {
        return 0;
    }
    if (frame_info->layer != 3 || frame_info->bitrate <= 0 ||
        frame_info->samprate <= 0 ||
        (frame_info->version != MPEG1 && frame_info->version != MPEG2 &&
         frame_info->version != MPEG25)) {
        return -1;
    }

    uint32_t coefficient = frame_info->version == MPEG1 ? 144U : 72U;
    uint32_t padding = (input[2] >> 1U) & 1U;
    uint64_t frame_bytes =
        (uint64_t)coefficient * (uint32_t)frame_info->bitrate /
        (uint32_t)frame_info->samprate + padding;
    if (frame_bytes < 4U || frame_bytes > AUDIO_MP3_INPUT_BUFFER_BYTES) {
        return -1;
    }
    *out_frame_bytes = (uint32_t)frame_bytes;
    return 1;
}

static void audio_mp3_drop_input(uint8_t *input, uint32_t *input_bytes,
                                 uint32_t bytes) {
    if (bytes >= *input_bytes) {
        *input_bytes = 0U;
        return;
    }
    memmove(input, input + bytes, *input_bytes - bytes);
    *input_bytes -= bytes;
}

static maia_tab5_audio_play_result_t audio_mp3_submit_buffer(
    audio_mp3_output_t *output) {
    if (output->buffer == NULL || output->buffered_frames == 0U) {
        return MAIA_TAB5_AUDIO_PLAY_OK;
    }
    if (maia_tab5_i2s_tx_submit(output->buffer_index,
                                output->buffered_frames) != MAIA_TAB5_I2S_OK) {
        return MAIA_TAB5_AUDIO_PLAY_I2S_ERROR;
    }
    output->pending_mask |= 1UL << output->buffer_index;
    output->buffer = NULL;
    output->buffered_frames = 0U;
    return MAIA_TAB5_AUDIO_PLAY_OK;
}

static maia_tab5_audio_play_result_t audio_mp3_emit_frame(
    audio_mp3_output_t *output, const MP3FrameInfo *frame_info,
    const int16_t *decoded) {
    if (frame_info->samprate < 8000 ||
        frame_info->samprate > (int)MAIA_TAB5_I2S_TX_SAMPLE_RATE_HZ ||
        (frame_info->nChans != 1 && frame_info->nChans != 2) ||
        frame_info->bitsPerSample != 16 || frame_info->outputSamps <= 0 ||
        frame_info->outputSamps > AUDIO_MP3_DECODED_SAMPLES ||
        frame_info->outputSamps % frame_info->nChans != 0) {
        return MAIA_TAB5_AUDIO_PLAY_FORMAT_ERROR;
    }

    uint32_t source_frames =
        (uint32_t)frame_info->outputSamps / (uint32_t)frame_info->nChans;
    uint32_t sample_rate = (uint32_t)frame_info->samprate;
    if (output->sample_rate != sample_rate) {
        output->sample_rate = sample_rate;
        output->rate_remainder = 0U;
    }
    uint64_t output_numerator =
        (uint64_t)source_frames * MAIA_TAB5_I2S_TX_SAMPLE_RATE_HZ +
        output->rate_remainder;
    uint32_t output_frames = (uint32_t)(output_numerator / sample_rate);
    output->rate_remainder = (uint32_t)(output_numerator % sample_rate);

    for (uint32_t out_frame = 0U; out_frame < output_frames; ++out_frame) {
        uint64_t position = (uint64_t)out_frame * source_frames;
        uint32_t source_index = (uint32_t)(position / output_frames);
        uint32_t fraction = (uint32_t)(position % output_frames);
        uint32_t next_index = source_index + 1U < source_frames ?
            source_index + 1U : source_index;

        if (output->buffer == NULL) {
            maia_tab5_audio_play_result_t result =
                audio_play_wait_buffer(&output->buffer_index, &output->buffer);
            if (result != MAIA_TAB5_AUDIO_PLAY_OK) return result;
            output->tx_touched = 1;
            output->pending_mask &= ~(1UL << output->buffer_index);
        }

        for (uint32_t channel = 0U; channel < 2U; ++channel) {
            uint32_t source_channel =
                frame_info->nChans == 1 ? 0U : channel;
            int32_t first = decoded[source_index *
                (uint32_t)frame_info->nChans + source_channel];
            int32_t second = decoded[next_index *
                (uint32_t)frame_info->nChans + source_channel];
            int32_t interpolated = first + (int32_t)(
                (int64_t)(second - first) * fraction / output_frames);
            output->buffer[output->buffered_frames * 2U + channel] =
                (int16_t)interpolated;
        }
        ++output->buffered_frames;
        if (output->buffered_frames == MAIA_TAB5_I2S_TX_BUFFER_FRAMES) {
            maia_tab5_audio_play_result_t result =
                audio_mp3_submit_buffer(output);
            if (result != MAIA_TAB5_AUDIO_PLAY_OK) return result;
        }
    }
    return MAIA_TAB5_AUDIO_PLAY_OK;
}

static maia_tab5_audio_play_result_t audio_mp3_decode_file(
    maia_vfs_fd_t fd, uint32_t file_size, uint8_t *workspace,
    HMP3Decoder decoder, audio_mp3_output_t *output) {
    uint8_t *input = workspace;
    int16_t *decoded = (int16_t *)(void *)(workspace +
        AUDIO_MP3_INPUT_BUFFER_BYTES);
    uint32_t input_bytes = 0U;
    uint32_t offset = 0U;
    int eof = 0;
    int decoded_frame = 0;

    maia_tab5_audio_play_result_t result =
        audio_mp3_skip_id3(fd, file_size, &offset);
    if (result != MAIA_TAB5_AUDIO_PLAY_OK) return result;

    while (result == MAIA_TAB5_AUDIO_PLAY_OK) {
        if (input_bytes < 4U && eof == 0) {
            result = audio_mp3_read_to(fd, input, AUDIO_MP3_INPUT_BUFFER_BYTES,
                                       &input_bytes, 4U, &eof);
            if (result != MAIA_TAB5_AUDIO_PLAY_OK) break;
        }
        if (eof != 0 && decoded_frame != 0 && input_bytes >= 128U &&
            memcmp(input + input_bytes - 128U, "TAG", 3U) == 0) {
            input_bytes -= 128U;
        }
        if (eof != 0 && decoded_frame != 0 && input_bytes == 128U &&
            memcmp(input, "TAG", 3U) == 0) {
            input_bytes = 0U;
        }
        if (input_bytes == 0U && eof != 0) break;

        int sync_offset = MP3FindSyncWord(input, (int)input_bytes);
        if (sync_offset < 0) {
            if (eof != 0) {
                result = MAIA_TAB5_AUDIO_PLAY_FORMAT_ERROR;
                break;
            }
            if (input_bytes >= 3U && input_bytes < 129U &&
                memcmp(input, "TAG", 3U) == 0) {
                result = audio_mp3_read_to(
                    fd, input, AUDIO_MP3_INPUT_BUFFER_BYTES, &input_bytes,
                    129U, &eof);
                continue;
            }
            if (input_bytes > 3U) {
                audio_mp3_drop_input(input, &input_bytes, input_bytes - 3U);
            }
            uint32_t target = input_bytes + 512U;
            if (target > AUDIO_MP3_INPUT_BUFFER_BYTES) {
                target = AUDIO_MP3_INPUT_BUFFER_BYTES;
            }
            result = audio_mp3_read_to(fd, input, AUDIO_MP3_INPUT_BUFFER_BYTES,
                                       &input_bytes, target, &eof);
            continue;
        }
        if (sync_offset > 0) {
            audio_mp3_drop_input(input, &input_bytes, (uint32_t)sync_offset);
        }
        if (input_bytes < 4U) {
            if (eof != 0) {
                result = MAIA_TAB5_AUDIO_PLAY_FORMAT_ERROR;
            }
            continue;
        }

        MP3FrameInfo frame_info;
        uint32_t frame_bytes = 0U;
        int frame_status = audio_mp3_frame_size(
            decoder, input, &frame_info, &frame_bytes);
        if (frame_status == 0) {
            audio_mp3_drop_input(input, &input_bytes, 1U);
            continue;
        }
        if (frame_status < 0) {
            result = MAIA_TAB5_AUDIO_PLAY_FORMAT_ERROR;
            break;
        }
        if (input_bytes < frame_bytes) {
            if (eof != 0) {
                result = MAIA_TAB5_AUDIO_PLAY_FORMAT_ERROR;
                break;
            }
            result = audio_mp3_read_to(
                fd, input, AUDIO_MP3_INPUT_BUFFER_BYTES, &input_bytes,
                frame_bytes, &eof);
            continue;
        }

        unsigned char *read_ptr = input;
        int bytes_left = (int)input_bytes;
        int decode_status = MP3Decode(
            decoder, &read_ptr, &bytes_left, decoded, 0);
        if (decode_status == ERR_MP3_MAINDATA_UNDERFLOW) {
            uint32_t consumed = (uint32_t)(read_ptr - input);
            if (consumed == 0U || consumed > input_bytes) {
                result = MAIA_TAB5_AUDIO_PLAY_FORMAT_ERROR;
                break;
            }
            audio_mp3_drop_input(input, &input_bytes, consumed);
            continue;
        }
        if (decode_status == ERR_MP3_OUT_OF_MEMORY) {
            result = MAIA_TAB5_AUDIO_PLAY_MEMORY_ERROR;
            break;
        }
        if (decode_status != ERR_MP3_NONE) {
            if (decode_status == ERR_MP3_INDATA_UNDERFLOW) {
                result = MAIA_TAB5_AUDIO_PLAY_FORMAT_ERROR;
                break;
            }
            audio_mp3_drop_input(input, &input_bytes, 1U);
            continue;
        }

        MP3GetLastFrameInfo(decoder, &frame_info);
        result = audio_mp3_emit_frame(output, &frame_info, decoded);
        if (result != MAIA_TAB5_AUDIO_PLAY_OK) break;
        uint32_t consumed = (uint32_t)(read_ptr - input);
        if (consumed == 0U || consumed > input_bytes) {
            result = MAIA_TAB5_AUDIO_PLAY_FORMAT_ERROR;
            break;
        }
        audio_mp3_drop_input(input, &input_bytes, consumed);
        decoded_frame = 1;
    }

    if (result == MAIA_TAB5_AUDIO_PLAY_OK && decoded_frame == 0) {
        result = MAIA_TAB5_AUDIO_PLAY_FORMAT_ERROR;
    }
    if (result == MAIA_TAB5_AUDIO_PLAY_OK) {
        result = audio_mp3_submit_buffer(output);
    }
    if (result == MAIA_TAB5_AUDIO_PLAY_OK) {
        result = audio_play_drain(output->pending_mask);
    }
    return result;
}

maia_tab5_audio_play_result_t maia_tab5_audio_play_mp3(const char *path) {
    uint32_t path_length = 0U;
    unsigned expected = 0U;
    maia_task_info_t caller_info;
    maia_task_id_t caller_id = maia_task_current_id();
    int found_caller = 0;
    int affinity_changed = 0;
    if (path == NULL || s_initialized_bus == NULL) {
        return path == NULL ? MAIA_TAB5_AUDIO_PLAY_INVALID :
                              MAIA_TAB5_AUDIO_PLAY_NOT_READY;
    }
    if (caller_id < 0 || caller_id >= (maia_task_id_t)MAIA_MAX_TASKS) {
        return MAIA_TAB5_AUDIO_PLAY_TASK_ERROR;
    }
    while (path_length <= MAIA_VFS_PATH_MAX && path[path_length] != '\0') {
        ++path_length;
    }
    if (path_length == 0U || path_length > MAIA_VFS_PATH_MAX) {
        return MAIA_TAB5_AUDIO_PLAY_INVALID;
    }
    if (!atomic_compare_exchange_strong_explicit(
            &s_audio_file_active, &expected, 1U,
            memory_order_acq_rel, memory_order_acquire)) {
        return MAIA_TAB5_AUDIO_PLAY_BUSY;
    }
    for (uint32_t i = 0U; i < MAIA_MAX_TASKS; ++i) {
        if (maia_task_get_info(i, &caller_info) == MAIA_OK &&
            caller_info.id == caller_id) {
            found_caller = 1;
            break;
        }
    }
    maia_tab5_audio_play_result_t result = MAIA_TAB5_AUDIO_PLAY_OK;
    if (!found_caller ||
        maia_task_set_affinity(caller_id, (uint8_t)(1U << 0U)) != MAIA_OK) {
        result = MAIA_TAB5_AUDIO_PLAY_TASK_ERROR;
    } else {
        affinity_changed = 1;
    }

    maia_vfs_fd_t fd = 0U;
    int opened = 0;
    HMP3Decoder decoder = NULL;
    uint8_t *workspace = NULL;
    audio_mp3_output_t output = {0U, NULL, 0U, 0U, 0U, 0U, 0};
    if (result == MAIA_TAB5_AUDIO_PLAY_OK) {
        audio_vfs_open_args_t open_args = {
            path, MAIA_VFS_OPEN_READ, &fd
        };
        maia_vfs_result_t vfs_result =
            audio_vfs_retry(audio_vfs_open_call, &open_args);
        if (vfs_result != MAIA_VFS_OK) {
            result = MAIA_TAB5_AUDIO_PLAY_STORAGE_ERROR;
        } else {
            opened = 1;
        }
    }

    uint32_t file_size = 0U;
    if (result == MAIA_TAB5_AUDIO_PLAY_OK) {
        audio_vfs_info_args_t file_info = {fd, {0U, 0U}, 0U};
        if (audio_vfs_retry(audio_vfs_info_call, &file_info) != MAIA_VFS_OK ||
            file_info.info.is_directory != 0U) {
            result = MAIA_TAB5_AUDIO_PLAY_STORAGE_ERROR;
        } else {
            file_size = file_info.info.size;
        }
    }
    if (result == MAIA_TAB5_AUDIO_PLAY_OK) {
        decoder = MP3InitDecoder();
        if (decoder == NULL) result = MAIA_TAB5_AUDIO_PLAY_MEMORY_ERROR;
    }
    if (result == MAIA_TAB5_AUDIO_PLAY_OK) {
        workspace = maia_mem_alloc_aligned(AUDIO_MP3_WORKSPACE_BYTES, 16U);
        if (workspace == NULL) result = MAIA_TAB5_AUDIO_PLAY_MEMORY_ERROR;
    }
    if (result == MAIA_TAB5_AUDIO_PLAY_OK) {
        result = audio_mp3_decode_file(fd, file_size, workspace, decoder,
                                       &output);
    }

    if (output.buffer != NULL) {
        maia_tab5_i2s_result_t release_result =
            maia_tab5_i2s_tx_release(output.buffer_index);
        if (release_result != MAIA_TAB5_I2S_OK) {
            print_error_code("[AUDIO] MP3 playback buffer release I2S=",
                             release_result);
            if (result == MAIA_TAB5_AUDIO_PLAY_OK) {
                result = MAIA_TAB5_AUDIO_PLAY_I2S_ERROR;
            }
        }
    }
    if (output.tx_touched != 0 || output.pending_mask != 0U) {
        maia_tab5_i2s_result_t stop_result = maia_tab5_i2s_tx_stop();
        if (stop_result != MAIA_TAB5_I2S_OK) {
            print_error_code("[AUDIO] MP3 playback stop I2S=", stop_result);
            if (result == MAIA_TAB5_AUDIO_PLAY_OK) {
                result = MAIA_TAB5_AUDIO_PLAY_I2S_ERROR;
            }
        }
    }
    if (decoder != NULL) MP3FreeDecoder(decoder);
    if (workspace != NULL) {
        maia_status_t free_result = maia_mem_free(workspace);
        if (free_result != MAIA_OK) {
            print_error_code("[AUDIO] MP3 workspace free error=", free_result);
            if (result == MAIA_TAB5_AUDIO_PLAY_OK) {
                result = MAIA_TAB5_AUDIO_PLAY_MEMORY_ERROR;
            }
        }
    }
    if (opened) {
        maia_vfs_result_t close_result = MAIA_VFS_FAILURE;
        for (unsigned attempt = 0U; attempt < 3U; ++attempt) {
            close_result = audio_vfs_retry(audio_record_close_call, &fd);
            if (close_result == MAIA_VFS_OK) break;
            if (close_result != MAIA_VFS_BUSY && attempt < 2U) {
                maia_task_delay_ticks(1U);
            }
        }
        if (close_result != MAIA_VFS_OK) {
            print_error_code("[AUDIO] MP3 playback close error=", close_result);
            if (result == MAIA_TAB5_AUDIO_PLAY_OK) {
                result = MAIA_TAB5_AUDIO_PLAY_STORAGE_ERROR;
            }
        }
    }
    if (result != MAIA_TAB5_AUDIO_PLAY_OK) {
        print_error_code("[AUDIO] MP3 playback error=", result);
    }
    if (affinity_changed != 0) {
        maia_status_t affinity_result =
            maia_task_set_affinity(caller_id, caller_info.affinity);
        if (affinity_result != MAIA_OK) {
            print_error_code("[AUDIO] MP3 playback affinity restore=",
                             affinity_result);
            if (result == MAIA_TAB5_AUDIO_PLAY_OK) {
                result = MAIA_TAB5_AUDIO_PLAY_TASK_ERROR;
            }
        }
    }
    atomic_store_explicit(&s_audio_file_active, 0U, memory_order_release);
    return result;
}
#endif

maia_tab5_audio_play_result_t maia_tab5_audio_play_wav(const char *path) {
    uint32_t path_length = 0U;
    unsigned expected = 0U;
    maia_task_info_t caller_info;
    maia_task_id_t caller_id = maia_task_current_id();
    int found_caller = 0;
    if (path == NULL || s_initialized_bus == NULL) {
        return path == NULL ? MAIA_TAB5_AUDIO_PLAY_INVALID :
                              MAIA_TAB5_AUDIO_PLAY_NOT_READY;
    }
    if (caller_id < 0 || caller_id >= (maia_task_id_t)MAIA_MAX_TASKS) {
        return MAIA_TAB5_AUDIO_PLAY_TASK_ERROR;
    }
    while (path_length <= MAIA_VFS_PATH_MAX && path[path_length] != '\0') {
        ++path_length;
    }
    if (path_length == 0U || path_length > MAIA_VFS_PATH_MAX) {
        return MAIA_TAB5_AUDIO_PLAY_INVALID;
    }
    if (!atomic_compare_exchange_strong_explicit(
            &s_audio_file_active, &expected, 1U,
            memory_order_acq_rel, memory_order_acquire)) {
        return MAIA_TAB5_AUDIO_PLAY_BUSY;
    }
    for (uint32_t i = 0U; i < MAIA_MAX_TASKS; ++i) {
        if (maia_task_get_info(i, &caller_info) == MAIA_OK &&
            caller_info.id == caller_id) {
            found_caller = 1;
            break;
        }
    }
    if (!found_caller ||
        maia_task_set_affinity(caller_id, (uint8_t)(1U << 0U)) != MAIA_OK) {
        atomic_store_explicit(&s_audio_file_active, 0U, memory_order_release);
        return MAIA_TAB5_AUDIO_PLAY_TASK_ERROR;
    }

    maia_vfs_fd_t fd = 0U;
    audio_vfs_open_args_t open_args = {
        path, MAIA_VFS_OPEN_READ, &fd
    };
    maia_vfs_result_t vfs_result =
        audio_vfs_retry(audio_vfs_open_call, &open_args);
    maia_tab5_audio_play_result_t result =
        vfs_result == MAIA_VFS_OK ? MAIA_TAB5_AUDIO_PLAY_OK :
                                    MAIA_TAB5_AUDIO_PLAY_STORAGE_ERROR;
    int opened = vfs_result == MAIA_VFS_OK;
    audio_wav_info_t wav = {0U, 0U, 0U, 0U};
    if (result == MAIA_TAB5_AUDIO_PLAY_OK) {
        result = audio_parse_wav(fd, &wav);
    }

    uint32_t pending_mask = 0U;
    int tx_touched = 0;
    uint32_t remaining = wav.data_bytes;
    uint8_t pcm[MAIA_TAB5_I2S_TX_BUFFER_FRAMES * 2U * sizeof(int16_t)];
    while (result == MAIA_TAB5_AUDIO_PLAY_OK && remaining != 0U) {
        uint32_t frames = remaining / wav.block_align;
        if (frames > MAIA_TAB5_I2S_TX_BUFFER_FRAMES) {
            frames = MAIA_TAB5_I2S_TX_BUFFER_FRAMES;
        }
        uint32_t read_bytes = frames * wav.block_align;
        vfs_result = audio_vfs_read_exact(fd, pcm, read_bytes);
        if (vfs_result != MAIA_VFS_OK) {
            result = MAIA_TAB5_AUDIO_PLAY_STORAGE_ERROR;
            break;
        }

        unsigned index;
        int16_t *samples;
        result = audio_play_wait_buffer(&index, &samples);
        if (result != MAIA_TAB5_AUDIO_PLAY_OK) break;
        tx_touched = 1;
        uint32_t bit = 1UL << index;
        pending_mask &= ~bit;
        for (uint32_t frame = 0U; frame < frames; ++frame) {
            const uint8_t *sample = pcm + frame * wav.block_align;
            int16_t left = (int16_t)audio_load_le16(sample);
            int16_t right = wav.channels == 1U ?
                left : (int16_t)audio_load_le16(sample + sizeof(int16_t));
            samples[frame * 2U] = left;
            samples[frame * 2U + 1U] = right;
        }
        if (maia_tab5_i2s_tx_submit(index, frames) != MAIA_TAB5_I2S_OK) {
            result = MAIA_TAB5_AUDIO_PLAY_I2S_ERROR;
            break;
        }
        pending_mask |= bit;
        remaining -= read_bytes;
    }

    if (result == MAIA_TAB5_AUDIO_PLAY_OK) {
        result = audio_play_drain(pending_mask);
    }
    if (tx_touched || pending_mask != 0U) {
        maia_tab5_i2s_result_t stop_result = maia_tab5_i2s_tx_stop();
        if (stop_result != MAIA_TAB5_I2S_OK) {
            print_error_code("[AUDIO] WAV playback stop I2S=", stop_result);
            if (result == MAIA_TAB5_AUDIO_PLAY_OK) {
                result = MAIA_TAB5_AUDIO_PLAY_I2S_ERROR;
            }
        }
    }

    if (opened) {
        maia_vfs_result_t close_result = MAIA_VFS_FAILURE;
        for (unsigned attempt = 0U; attempt < 3U; ++attempt) {
            close_result = audio_vfs_retry(audio_record_close_call, &fd);
            if (close_result == MAIA_VFS_OK) break;
            if (close_result != MAIA_VFS_BUSY && attempt < 2U) {
                maia_task_delay_ticks(1U);
            }
        }
        if (close_result != MAIA_VFS_OK) {
            print_error_code("[AUDIO] WAV playback close error=", close_result);
            if (result == MAIA_TAB5_AUDIO_PLAY_OK) {
                result = MAIA_TAB5_AUDIO_PLAY_STORAGE_ERROR;
            }
        }
    }
    if (result != MAIA_TAB5_AUDIO_PLAY_OK) {
        print_error_code("[AUDIO] WAV playback error=", result);
    }
    maia_status_t affinity_result =
        maia_task_set_affinity(caller_id, caller_info.affinity);
    if (affinity_result != MAIA_OK) {
        print_error_code("[AUDIO] WAV playback affinity restore=", affinity_result);
        if (result == MAIA_TAB5_AUDIO_PLAY_OK) {
            result = MAIA_TAB5_AUDIO_PLAY_TASK_ERROR;
        }
    }
    atomic_store_explicit(&s_audio_file_active, 0U, memory_order_release);
    return result;
}

int32_t host_play_wav(const char *path) {
    return (int32_t)maia_tab5_audio_play_wav(path);
}

int32_t host_play_mp3(const char *path) {
    return (int32_t)maia_tab5_audio_play_mp3(path);
}

static void audio_record_capture_exit(maia_tab5_audio_record_result_t result) {
    atomic_store_explicit(&s_audio_record_capture_status, result,
                          memory_order_relaxed);
    atomic_store_explicit(&s_audio_record_capture_done, 1U, memory_order_release);
    maia_task_exit_current();
}

static void audio_record_writer_exit(void) {
    atomic_store_explicit(&s_audio_record_writer_done, 1U, memory_order_release);
    maia_task_exit_current();
}

static void audio_record_capture_task(void *argument) {
    (void)argument;
    while (atomic_load_explicit(&s_audio_record_start, memory_order_acquire) == 0U) {
        maia_task_delay_ticks(1U);
    }
    if (atomic_load_explicit(&s_audio_record_setup_failed, memory_order_acquire) != 0U) {
        audio_record_capture_exit(MAIA_TAB5_AUDIO_RECORD_TASK_ERROR);
    }

    while (atomic_load_explicit(&s_audio_record_writer_ready,
                                memory_order_acquire) == 0U) {
        maia_task_delay_ticks(1U);
    }
    if (atomic_load_explicit(&s_audio_record_writer_status,
                             memory_order_acquire) != MAIA_VFS_OK) {
        audio_record_capture_exit(MAIA_TAB5_AUDIO_RECORD_STORAGE_ERROR);
    }

    maia_i2c_result_t bus_error = MAIA_I2C_OK;
    maia_tab5_i2s_result_t i2s_error = MAIA_TAB5_I2S_OK;
    if (maia_tab5_audio_capture_start(&bus_error, &i2s_error) !=
        MAIA_TAB5_AUDIO_OK) {
        audio_record_capture_exit(MAIA_TAB5_AUDIO_RECORD_CAPTURE_ERROR);
    }

    int16_t input[MAIA_TAB5_I2S_RX_BLOCK_FRAMES * MAIA_TAB5_I2S_RX_CHANNELS];
    uint32_t target_blocks =
        s_audio_record_seconds * MAIA_TAB5_I2S_TX_SAMPLE_RATE_HZ /
        MAIA_TAB5_I2S_RX_BLOCK_FRAMES;
    uint32_t captured_blocks = 0U;
    maia_tab5_audio_record_result_t capture_status = MAIA_TAB5_AUDIO_RECORD_OK;

    while (captured_blocks < target_blocks) {
        if (atomic_load_explicit(&s_audio_record_writer_status,
                                 memory_order_acquire) != MAIA_VFS_OK) {
            capture_status = MAIA_TAB5_AUDIO_RECORD_STORAGE_ERROR;
            break;
        }
        i2s_error = maia_tab5_i2s_rx_read(input, MAIA_TAB5_I2S_RX_BLOCK_FRAMES);
        if (i2s_error == MAIA_TAB5_I2S_BUSY) {
            maia_task_delay_ticks(1U);
            continue;
        }
        if (i2s_error != MAIA_TAB5_I2S_OK) {
            print_error_code("[AUDIO] WAV capture I2S error=", i2s_error);
            capture_status = MAIA_TAB5_AUDIO_RECORD_CAPTURE_ERROR;
            break;
        }
        if (!push_record_block(input)) {
            capture_status = MAIA_TAB5_AUDIO_RECORD_BUFFER_OVERFLOW;
            break;
        }
        uint32_t tail =
            atomic_load_explicit(&s_audio_record_tail, memory_order_acquire);
        uint32_t head =
            atomic_load_explicit(&s_audio_record_head, memory_order_acquire);
        uint32_t queued = tail - head;
        if (queued > s_audio_record_queue_high_water) {
            s_audio_record_queue_high_water = queued;
        }
        ++captured_blocks;
    }

    maia_tab5_audio_result_t stop_result =
        maia_tab5_audio_capture_stop(&bus_error, &i2s_error);
    if (stop_result != MAIA_TAB5_AUDIO_OK &&
        capture_status == MAIA_TAB5_AUDIO_RECORD_OK) {
        print_error_code("[AUDIO] WAV capture stop result=", stop_result);
        print_error_code("[AUDIO] WAV capture stop I2S=", i2s_error);
        print_error_code("[AUDIO] WAV capture stop I2C=", bus_error);
        capture_status = MAIA_TAB5_AUDIO_RECORD_CAPTURE_ERROR;
    }
    audio_record_capture_exit(capture_status);
}

static void audio_record_writer_task(void *argument) {
    (void)argument;
    while (atomic_load_explicit(&s_audio_record_start, memory_order_acquire) == 0U) {
        maia_task_delay_ticks(1U);
    }
    if (atomic_load_explicit(&s_audio_record_setup_failed, memory_order_acquire) != 0U) {
        audio_record_writer_exit();
    }

    maia_vfs_fd_t fd = 0U;
    int opened = 0;
    audio_vfs_open_args_t open_args = {
        s_audio_record_path,
        MAIA_VFS_OPEN_WRITE | MAIA_VFS_OPEN_CREATE | MAIA_VFS_OPEN_TRUNCATE,
        &fd
    };
    maia_vfs_result_t result =
        audio_vfs_retry(audio_vfs_open_call, &open_args);
    if (result == MAIA_VFS_OK) {
        opened = 1;
        uint8_t header[44];
        build_wav_header(header, 0U);
        result = audio_record_write_all(fd, header, sizeof(header), NULL);
    }
    atomic_store_explicit(&s_audio_record_writer_status, result,
                          memory_order_release);
    atomic_store_explicit(&s_audio_record_writer_ready, 1U, memory_order_release);
    if (result != MAIA_VFS_OK) {
        atomic_store_explicit(&s_audio_record_writer_status, result,
                              memory_order_release);
    } else {
        for (;;) {
            uint32_t queued = record_ring_count();
            int capture_done =
                atomic_load_explicit(&s_audio_record_capture_done,
                                     memory_order_acquire) != 0U;
            if (queued >= AUDIO_RECORD_WRITE_BLOCKS ||
                (capture_done && queued != 0U)) {
                uint32_t blocks = pop_record_blocks(
                    s_audio_record_write_buffer, AUDIO_RECORD_WRITE_BLOCKS);
                uint32_t bytes = blocks * AUDIO_RECORD_BLOCK_BYTES;
                uint32_t written = 0U;
                uint64_t write_started = maia_time_us();
                result = audio_record_write_all(
                    fd, s_audio_record_write_buffer, bytes, &written);
                uint64_t write_elapsed = maia_time_us() - write_started;
                if (write_elapsed > s_audio_record_max_write_us) {
                    s_audio_record_max_write_us =
                        write_elapsed > UINT32_MAX ? UINT32_MAX :
                        (uint32_t)write_elapsed;
                }
                if (result != MAIA_VFS_OK) {
                    atomic_store_explicit(&s_audio_record_writer_status, result,
                                          memory_order_release);
                    break;
                }
                s_audio_record_data_bytes += written;
                continue;
            }
            if (capture_done) {
                break;
            }
            maia_task_delay_ticks(1U);
        }
    }

    if (result == MAIA_VFS_OK) {
        uint8_t header[44];
        audio_vfs_seek_args_t seek_args = {fd, 0U};
        build_wav_header(header, s_audio_record_data_bytes);
        result = audio_vfs_retry(audio_vfs_seek_call, &seek_args);
        if (result == MAIA_VFS_OK) {
            result = audio_record_write_all(fd, header, sizeof(header), NULL);
        }
        if (result == MAIA_VFS_OK) {
            result = audio_vfs_retry(audio_record_sync_call, &fd);
        }
        if (result != MAIA_VFS_OK) {
            atomic_store_explicit(&s_audio_record_writer_status, result,
                                  memory_order_release);
        }
    }

    if (opened) {
        maia_vfs_result_t close_result = MAIA_VFS_FAILURE;
        for (unsigned attempt = 0U; attempt < 3U; ++attempt) {
            close_result = audio_vfs_retry(audio_record_close_call, &fd);
            if (close_result == MAIA_VFS_OK) break;
            if (close_result != MAIA_VFS_BUSY && attempt < 2U) {
                maia_task_delay_ticks(1U);
            }
        }
        if (close_result != MAIA_VFS_OK &&
            atomic_load_explicit(&s_audio_record_writer_status,
                                 memory_order_acquire) == MAIA_VFS_OK) {
            atomic_store_explicit(&s_audio_record_writer_status, close_result,
                                  memory_order_release);
        }
    }
    audio_record_writer_exit();
}

maia_tab5_audio_record_result_t maia_tab5_audio_record_wav(
    const char *path, uint32_t duration_seconds, uint32_t *out_data_bytes) {
    maia_task_info_t caller_info;
    maia_task_id_t caller_id = maia_task_current_id();
    uint32_t path_length = 0U;
    unsigned expected = 0U;
    int found_caller = 0;
    if (out_data_bytes != NULL) *out_data_bytes = 0U;
    if (path == NULL || duration_seconds == 0U ||
        duration_seconds > AUDIO_RECORD_MAX_SECONDS ||
        caller_id < 0 || caller_id >= (maia_task_id_t)MAIA_MAX_TASKS) {
        return MAIA_TAB5_AUDIO_RECORD_INVALID;
    }
    while (path_length <= MAIA_VFS_PATH_MAX && path[path_length] != '\0') {
        ++path_length;
    }
    if (path_length == 0U || path_length > MAIA_VFS_PATH_MAX) {
        return MAIA_TAB5_AUDIO_RECORD_INVALID;
    }
    if (s_initialized_bus == NULL) return MAIA_TAB5_AUDIO_RECORD_NOT_READY;
    if (!atomic_compare_exchange_strong_explicit(
            &s_audio_file_active, &expected, 1U,
            memory_order_acq_rel, memory_order_acquire)) {
        return MAIA_TAB5_AUDIO_RECORD_BUSY;
    }

    for (uint32_t i = 0U; i < MAIA_MAX_TASKS; ++i) {
        if (maia_task_get_info(i, &caller_info) == MAIA_OK &&
            caller_info.id == caller_id) {
            found_caller = 1;
            break;
        }
    }
    if (!found_caller) {
        atomic_store_explicit(&s_audio_file_active, 0U, memory_order_release);
        return MAIA_TAB5_AUDIO_RECORD_TASK_ERROR;
    }
    if (audio_record_reserve_spill() != MAIA_OK) {
        print_error_code("[AUDIO] WAV ring allocation failed bytes=",
                         (int32_t)(AUDIO_RECORD_SPILL_BLOCKS *
                                   AUDIO_RECORD_BLOCK_BYTES));
        atomic_store_explicit(&s_audio_file_active, 0U, memory_order_release);
        return MAIA_TAB5_AUDIO_RECORD_MEMORY_ERROR;
    }
    if (maia_task_set_affinity(caller_id, (uint8_t)(1U << 0U)) != MAIA_OK) {
        maia_status_t release_result = audio_record_release_spill();
        if (release_result != MAIA_OK) {
            print_error_code("[AUDIO] WAV ring cleanup failed=", release_result);
        }
        atomic_store_explicit(&s_audio_file_active, 0U, memory_order_release);
        return MAIA_TAB5_AUDIO_RECORD_TASK_ERROR;
    }

    memcpy(s_audio_record_path, path, path_length);
    s_audio_record_path[path_length] = '\0';
    s_audio_record_seconds = duration_seconds;
    s_audio_record_data_bytes = 0U;
    s_audio_record_queue_high_water = 0U;
    s_audio_record_max_write_us = 0U;
    s_audio_record_capture_id = -1;
    s_audio_record_writer_id = -1;
    reset_record_ring();
    atomic_store_explicit(&s_audio_record_start, 0U, memory_order_relaxed);
    atomic_store_explicit(&s_audio_record_setup_failed, 0U, memory_order_relaxed);
    atomic_store_explicit(&s_audio_record_writer_ready, 0U, memory_order_relaxed);
    atomic_store_explicit(&s_audio_record_writer_done, 0U, memory_order_relaxed);
    atomic_store_explicit(&s_audio_record_capture_done, 0U, memory_order_relaxed);
    atomic_store_explicit(&s_audio_record_writer_status, MAIA_VFS_OK,
                          memory_order_relaxed);
    atomic_store_explicit(&s_audio_record_capture_status,
                          MAIA_TAB5_AUDIO_RECORD_OK, memory_order_relaxed);

    maia_status_t task_result = maia_task_create(
        "audio_rx", audio_record_capture_task, NULL, MAIA_PRIO_HIGH,
        s_audio_record_capture_stack, sizeof(s_audio_record_capture_stack),
        &s_audio_record_capture_id);
    if (task_result == MAIA_OK) {
        task_result = maia_task_create(
            "wav_writer", audio_record_writer_task, NULL, MAIA_PRIO_NORMAL,
            s_audio_record_writer_stack, sizeof(s_audio_record_writer_stack),
            &s_audio_record_writer_id);
    }
    if (task_result != MAIA_OK) {
        atomic_store_explicit(&s_audio_record_setup_failed, 1U,
                              memory_order_release);
    }
    atomic_store_explicit(&s_audio_record_start, 1U, memory_order_release);

    while ((s_audio_record_capture_id >= 0 &&
            atomic_load_explicit(&s_audio_record_capture_done,
                                 memory_order_acquire) == 0U) ||
           (s_audio_record_writer_id >= 0 &&
            atomic_load_explicit(&s_audio_record_writer_done,
                                 memory_order_acquire) == 0U)) {
        maia_task_delay_ticks(1U);
    }

    maia_status_t affinity_result =
        maia_task_set_affinity(caller_id, caller_info.affinity);
    maia_tab5_audio_record_result_t record_result =
        MAIA_TAB5_AUDIO_RECORD_OK;
    int writer_status = atomic_load_explicit(&s_audio_record_writer_status,
                                             memory_order_acquire);
    int capture_status = atomic_load_explicit(&s_audio_record_capture_status,
                                              memory_order_acquire);
    if (out_data_bytes != NULL) *out_data_bytes = s_audio_record_data_bytes;
    if (task_result != MAIA_OK || affinity_result != MAIA_OK) {
        record_result = MAIA_TAB5_AUDIO_RECORD_TASK_ERROR;
    } else if (writer_status != MAIA_VFS_OK) {
        record_result = MAIA_TAB5_AUDIO_RECORD_STORAGE_ERROR;
    } else if (capture_status != MAIA_TAB5_AUDIO_RECORD_OK) {
        record_result = (maia_tab5_audio_record_result_t)capture_status;
    } else if (s_audio_record_data_bytes !=
               duration_seconds * MAIA_TAB5_I2S_TX_SAMPLE_RATE_HZ * 4U) {
        record_result = MAIA_TAB5_AUDIO_RECORD_CAPTURE_ERROR;
    }
    maia_status_t release_result = audio_record_release_spill();
    if (release_result != MAIA_OK) {
        print_error_code("[AUDIO] WAV ring cleanup failed=", release_result);
        if (record_result == MAIA_TAB5_AUDIO_RECORD_OK) {
            record_result = MAIA_TAB5_AUDIO_RECORD_MEMORY_ERROR;
        }
    }
    if (record_result != MAIA_TAB5_AUDIO_RECORD_OK) {
        print_error_code("[AUDIO] WAV recording error=", record_result);
        print_error_code("[AUDIO] WAV data bytes=",
                         (int32_t)s_audio_record_data_bytes);
    }
    print_error_code("[AUDIO] WAV queue high-water blocks=",
                     (int32_t)s_audio_record_queue_high_water);
    print_error_code("[AUDIO] WAV max write time us=",
                     (int32_t)s_audio_record_max_write_us);
    atomic_store_explicit(&s_audio_file_active, 0U, memory_order_release);
    return record_result;
}

int32_t host_record_wav(const char *path, uint32_t duration_seconds) {
    uint32_t data_bytes = 0U;
    maia_tab5_audio_record_result_t result =
        maia_tab5_audio_record_wav(path, duration_seconds, &data_bytes);
    return result == MAIA_TAB5_AUDIO_RECORD_OK ? (int32_t)data_bytes : result;
}

#if defined(MAIA_TAB5_AUDIO_TEST)
maia_vfs_result_t maia_tab5_audio_test_write_all(maia_vfs_fd_t fd,
                                                 const void *buffer,
                                                 uint32_t count,
                                                 uint32_t *out_written) {
    return audio_record_write_all(fd, buffer, count, out_written);
}
#endif
#endif

maia_status_t maia_tab5_audio_start(maia_i2c_bus_t *bus) {
    atomic_store_explicit(&s_audio_startup_done, 0U, memory_order_relaxed);
    if (bus == NULL) {
        atomic_store_explicit(&s_audio_startup_done, 1U,
                              memory_order_release);
        return MAIA_ERR_INVALID;
    }
    maia_task_id_t task_id = -1;
    maia_status_t result =
        maia_task_create("tab5_audio", audio_init_task, bus, MAIA_PRIO_NORMAL,
                         s_audio_task_stack, sizeof(s_audio_task_stack),
                         &task_id);
    if (result != MAIA_OK) {
        atomic_store_explicit(&s_audio_startup_done, 1U,
                              memory_order_release);
    }
    return result;
}

int maia_tab5_audio_startup_complete(void) {
    return atomic_load_explicit(&s_audio_startup_done,
                                memory_order_acquire) != 0U;
}
