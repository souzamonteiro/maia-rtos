#include <maia/boards/tab5_audio.h>
#include <maia/console.h>
#include <maia/kernel.h>
#include <maia/soc/esp32p4_sram.h>
#if defined(MAIA_PRODUCT_FATFS)
#include <maia/services/vfs.h>
#endif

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
#define AUDIO_TONE_PERIOD_FRAMES 48U
#define AUDIO_TONE_PEAK 8192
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
static maia_i2c_bus_t *s_initialized_bus;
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

static maia_tab5_audio_result_t acquire_buffer(unsigned *index, int16_t **samples,
                                                maia_tab5_i2s_result_t *i2s_error) {
    for (unsigned tick = 0U; tick < AUDIO_ACQUIRE_TIMEOUT_TICKS; ++tick) {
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
        return;
    }

    maia_console_puts("[AUDIO] ES8388 playback and speaker amp ready\n");
#if defined(MAIA_DIAGNOSTIC_AUDIO_CAPTURE)
    /* Boot console rendering can hold the core longer than the RX ring. */
    maia_task_delay_ticks(250U);
    if (!probe_capture()) return;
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
}

#if defined(MAIA_PRODUCT_FATFS)
#define AUDIO_RECORD_MAX_SECONDS 60U

static uint8_t s_audio_record_capture_stack[4096U]
    MAIA_SRAM_HIGH_BSS __attribute__((aligned(16)));
static uint8_t s_audio_record_writer_stack[8192U]
    MAIA_SRAM_HIGH_BSS __attribute__((aligned(16)));
static char s_audio_record_path[MAIA_VFS_PATH_MAX + 1U];
static atomic_uint s_audio_record_active;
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

typedef maia_vfs_result_t (*audio_record_vfs_fn)(void *argument);

typedef struct audio_record_open_args {
    const char *path;
    maia_vfs_fd_t *fd;
} audio_record_open_args_t;

typedef struct audio_record_write_args {
    maia_vfs_fd_t fd;
    const void *buffer;
    uint32_t count;
    uint32_t written;
} audio_record_write_args_t;

typedef struct audio_record_seek_args {
    maia_vfs_fd_t fd;
    uint32_t offset;
} audio_record_seek_args_t;

static maia_vfs_result_t audio_record_open_call(void *argument) {
    audio_record_open_args_t *args = argument;
    return maia_vfs_open(args->path,
                         MAIA_VFS_OPEN_WRITE | MAIA_VFS_OPEN_CREATE |
                             MAIA_VFS_OPEN_TRUNCATE,
                         args->fd);
}

static maia_vfs_result_t audio_record_write_call(void *argument) {
    audio_record_write_args_t *args = argument;
    args->written = 0U;
    return maia_vfs_write(args->fd, args->buffer, args->count, &args->written);
}

static maia_vfs_result_t audio_record_seek_call(void *argument) {
    audio_record_seek_args_t *args = argument;
    return maia_vfs_seek(args->fd, args->offset);
}

static maia_vfs_result_t audio_record_sync_call(void *argument) {
    return maia_vfs_sync(*(maia_vfs_fd_t *)argument);
}

static maia_vfs_result_t audio_record_close_call(void *argument) {
    return maia_vfs_close(*(maia_vfs_fd_t *)argument);
}

static maia_vfs_result_t audio_record_retry(audio_record_vfs_fn operation,
                                            void *argument) {
    for (uint32_t attempt = 0U;; ++attempt) {
        maia_vfs_result_t result = operation(argument);
        if (result != MAIA_VFS_BUSY || attempt == AUDIO_RECORD_VFS_RETRY_TICKS) {
            return result;
        }
        maia_task_delay_ticks(1U);
    }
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
            audio_record_retry(audio_record_write_call, &args);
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
    audio_record_open_args_t open_args = {s_audio_record_path, &fd};
    maia_vfs_result_t result =
        audio_record_retry(audio_record_open_call, &open_args);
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
        audio_record_seek_args_t seek_args = {fd, 0U};
        build_wav_header(header, s_audio_record_data_bytes);
        result = audio_record_retry(audio_record_seek_call, &seek_args);
        if (result == MAIA_VFS_OK) {
            result = audio_record_write_all(fd, header, sizeof(header), NULL);
        }
        if (result == MAIA_VFS_OK) {
            result = audio_record_retry(audio_record_sync_call, &fd);
        }
        if (result != MAIA_VFS_OK) {
            atomic_store_explicit(&s_audio_record_writer_status, result,
                                  memory_order_release);
        }
    }

    if (opened) {
        maia_vfs_result_t close_result = MAIA_VFS_FAILURE;
        for (unsigned attempt = 0U; attempt < 3U; ++attempt) {
            close_result = audio_record_retry(audio_record_close_call, &fd);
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
            &s_audio_record_active, &expected, 1U,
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
        atomic_store_explicit(&s_audio_record_active, 0U, memory_order_release);
        return MAIA_TAB5_AUDIO_RECORD_TASK_ERROR;
    }
    if (audio_record_reserve_spill() != MAIA_OK) {
        print_error_code("[AUDIO] WAV ring allocation failed bytes=",
                         (int32_t)(AUDIO_RECORD_SPILL_BLOCKS *
                                   AUDIO_RECORD_BLOCK_BYTES));
        atomic_store_explicit(&s_audio_record_active, 0U, memory_order_release);
        return MAIA_TAB5_AUDIO_RECORD_MEMORY_ERROR;
    }
    if (maia_task_set_affinity(caller_id, (uint8_t)(1U << 0U)) != MAIA_OK) {
        maia_status_t release_result = audio_record_release_spill();
        if (release_result != MAIA_OK) {
            print_error_code("[AUDIO] WAV ring cleanup failed=", release_result);
        }
        atomic_store_explicit(&s_audio_record_active, 0U, memory_order_release);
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
    atomic_store_explicit(&s_audio_record_active, 0U, memory_order_release);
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
    if (bus == NULL) return MAIA_ERR_INVALID;
    maia_task_id_t task_id = -1;
    return maia_task_create("tab5_audio", audio_init_task, bus, MAIA_PRIO_NORMAL,
                            s_audio_task_stack, sizeof(s_audio_task_stack), &task_id);
}
