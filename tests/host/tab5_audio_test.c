#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <maia/boards/tab5_audio.h>
#include <maia/kernel.h>
#include <maia/services/vfs.h>

#define TEST_RECORD_BLOCK_BYTES \
    (MAIA_TAB5_I2S_RX_BLOCK_FRAMES * 2U * sizeof(int16_t))
#define TEST_RECORD_STATIC_RING_BLOCKS 56U
#define TEST_RECORD_SPILL_BLOCKS 72U
#define TEST_RECORD_RING_BLOCKS \
    (TEST_RECORD_STATIC_RING_BLOCKS + TEST_RECORD_SPILL_BLOCKS)
#define TEST_VFS_READ_CAPACITY 4096U
#define TEST_SUBMIT_CAPACITY 64U

#define ES8388_ADDRESS_7BIT 0x10U
#define ES7210_ADDRESS_7BIT 0x40U
#define PI4IOE1_ADDRESS 0x43U
#define PI4IOE_OUTPUT_REG 0x05U
#define SPEAKER_ENABLE (1U << 1U)
#define MAX_WRITES 128U

void maia_tab5_audio_test_reset(void);
void maia_tab5_audio_test_build_wav_header(uint8_t header[44], uint32_t data_bytes);
void maia_tab5_audio_test_downmix_block(const int16_t *input, uint8_t *output);
int maia_tab5_audio_test_push_record_block(const int16_t *input);
uint32_t maia_tab5_audio_test_pop_record_blocks(uint8_t *output, uint32_t max_blocks);
int maia_tab5_audio_test_reserve_record_spill(void);
int maia_tab5_audio_test_release_record_spill(void);
maia_vfs_result_t maia_tab5_audio_test_write_all(maia_vfs_fd_t fd,
                                                 const void *buffer,
                                                 uint32_t count,
                                                 uint32_t *out_written);

static maia_i2c_bus_t s_bus;
static maia_i2c_bus_t s_other_bus;
static uint8_t s_expander_output;
static uint8_t s_codec_registers[0x40];
static uint8_t s_adc_registers[0x4DU];
static uint8_t s_write_address[MAX_WRITES];
static uint8_t s_write_register[MAX_WRITES];
static uint8_t s_write_value[MAX_WRITES];
static unsigned s_write_count;
static unsigned s_busy_writes;
static unsigned s_i2s_init_count;
static unsigned s_acquire_count;
static unsigned s_release_count;
static unsigned s_submit_count;
static unsigned s_stop_count;
static unsigned s_rx_start_count;
static unsigned s_rx_stop_count;
static unsigned s_delay_count;
static unsigned s_console_count;
static unsigned s_task_count;
static unsigned s_task_priority;
static void *s_task_stack;
static size_t s_task_stack_size;
static maia_task_entry_fn s_task_entry;
static maia_i2c_result_t s_fail_codec_write;
static uint8_t s_fail_codec_reg;
static maia_tab5_i2s_result_t s_i2s_init_result;
static maia_tab5_i2s_result_t s_i2s_stop_result;
static maia_tab5_i2s_result_t s_rx_start_result;
static uint8_t s_vfs_written[64];
static uint8_t s_record_spill_buffer[
    TEST_RECORD_SPILL_BLOCKS * TEST_RECORD_BLOCK_BYTES] __attribute__((aligned(16)));
static uint32_t s_vfs_written_count;
static uint32_t s_vfs_max_chunk;
static uint8_t s_vfs_read_data[TEST_VFS_READ_CAPACITY];
static uint32_t s_vfs_read_size;
static uint32_t s_vfs_read_position;
static uint32_t s_vfs_max_read;
static unsigned s_vfs_busy_reads;
static unsigned s_vfs_open_count;
static unsigned s_vfs_close_count;
static uint32_t s_submitted_frames[TEST_SUBMIT_CAPACITY];
static unsigned s_vfs_busy_writes;
static unsigned s_vfs_zero_write;
static unsigned s_acquire_script[TEST_SUBMIT_CAPACITY];
static unsigned s_acquire_script_count;
static uint64_t s_fake_time_us;
static uint8_t s_fail_codec_address;
static unsigned s_always_busy_acquire;
static unsigned s_mem_alloc_fail;
static unsigned s_mem_alloc_count;
static unsigned s_mem_free_count;
static void *s_dynamic_audio_workspace;
static uint32_t s_submitted_total_frames;
static uint32_t s_submitted_nonzero_samples;
static unsigned s_submitted_channels_equal;
static int16_t s_samples[MAIA_TAB5_I2S_TX_BUFFER_COUNT]
                         [MAIA_TAB5_I2S_TX_BUFFER_FRAMES * 2U];
static int16_t s_first_buffer_samples[MAIA_TAB5_I2S_TX_BUFFER_FRAMES * 2U];

maia_i2c_result_t maia_i2c_bus_read8(maia_i2c_bus_t *bus, uint8_t address,
                                     uint8_t reg, uint8_t *out, uint32_t count) {
    assert(bus == &s_bus && out != NULL && count == 1U);
    if (address == PI4IOE1_ADDRESS && reg == PI4IOE_OUTPUT_REG) {
        *out = s_expander_output;
        return MAIA_I2C_OK;
    }
    if (address == ES7210_ADDRESS_7BIT && reg < sizeof(s_adc_registers)) {
        *out = s_adc_registers[reg];
        return MAIA_I2C_OK;
    }
    assert(0);
    return MAIA_I2C_INVALID;
}

maia_i2c_result_t maia_i2c_bus_write8(maia_i2c_bus_t *bus, uint8_t address,
                                      uint8_t reg, uint8_t value) {
    assert(bus == &s_bus);
    if (s_busy_writes != 0U) {
        --s_busy_writes;
        return MAIA_I2C_BUSY;
    }
    if (address == s_fail_codec_address && reg == s_fail_codec_reg &&
        s_fail_codec_write != MAIA_I2C_OK) {
        maia_i2c_result_t result = s_fail_codec_write;
        s_fail_codec_write = MAIA_I2C_OK;
        return result;
    }
    assert(s_write_count < MAX_WRITES);
    s_write_address[s_write_count] = address;
    s_write_register[s_write_count] = reg;
    s_write_value[s_write_count] = value;
    ++s_write_count;
    if (address == PI4IOE1_ADDRESS && reg == PI4IOE_OUTPUT_REG) {
        s_expander_output = value;
    } else if (address == ES8388_ADDRESS_7BIT && reg < sizeof(s_codec_registers)) {
        s_codec_registers[reg] = value;
    } else if (address == ES7210_ADDRESS_7BIT && reg < sizeof(s_adc_registers)) {
        s_adc_registers[reg] = value;
    } else {
        assert(0);
    }
    return MAIA_I2C_OK;
}

maia_tab5_i2s_result_t maia_tab5_i2s_tx_init(void) {
    ++s_i2s_init_count;
    return s_i2s_init_result;
}

maia_tab5_i2s_result_t maia_tab5_i2s_tx_acquire(unsigned *index, int16_t **samples) {
    if (s_always_busy_acquire != 0U) return MAIA_TAB5_I2S_BUSY;
    unsigned acquire_number = s_acquire_count++;
    *index = acquire_number < s_acquire_script_count ?
        s_acquire_script[acquire_number] :
        acquire_number % MAIA_TAB5_I2S_TX_BUFFER_COUNT;
    *samples = s_samples[*index];
    return MAIA_TAB5_I2S_OK;
}

maia_tab5_i2s_result_t maia_tab5_i2s_tx_release(unsigned index) {
    assert(index < MAIA_TAB5_I2S_TX_BUFFER_COUNT);
    ++s_release_count;
    return MAIA_TAB5_I2S_OK;
}

maia_tab5_i2s_result_t maia_tab5_i2s_tx_submit(unsigned index, uint32_t frames) {
    assert(index < MAIA_TAB5_I2S_TX_BUFFER_COUNT);
    assert(frames > 0U && frames <= MAIA_TAB5_I2S_TX_BUFFER_FRAMES);
    if (s_submit_count == 0U) {
        memcpy(s_first_buffer_samples, s_samples[index], sizeof(s_first_buffer_samples));
    }
    s_submitted_total_frames += frames;
    for (uint32_t frame = 0U; frame < frames; ++frame) {
        int16_t left = s_samples[index][frame * 2U];
        int16_t right = s_samples[index][frame * 2U + 1U];
        if (left != 0) ++s_submitted_nonzero_samples;
        if (right != 0) ++s_submitted_nonzero_samples;
        if (left != right) s_submitted_channels_equal = 0U;
    }
    assert(s_submit_count < TEST_SUBMIT_CAPACITY);
    s_submitted_frames[s_submit_count] = frames;
    ++s_submit_count;
    return MAIA_TAB5_I2S_OK;
}

maia_tab5_i2s_result_t maia_tab5_i2s_tx_stop(void) {
    ++s_stop_count;
    return s_i2s_stop_result;
}

maia_tab5_i2s_result_t maia_tab5_i2s_rx_start(void) {
    ++s_rx_start_count;
    assert(s_adc_registers[0x11] == 0x60U && s_adc_registers[0x12] == 0x02U);
    assert(s_adc_registers[0x06] == 0U);
    return s_rx_start_result;
}

maia_tab5_i2s_result_t maia_tab5_i2s_rx_stop(void) {
    ++s_rx_stop_count;
    return MAIA_TAB5_I2S_OK;
}

maia_tab5_i2s_result_t maia_tab5_i2s_rx_read(int16_t *samples,
                                              uint32_t capacity_frames) {
    assert(samples != NULL && capacity_frames == MAIA_TAB5_I2S_RX_BLOCK_FRAMES);
    return MAIA_TAB5_I2S_BUSY;
}

maia_status_t maia_task_create(const char *name, maia_task_entry_fn entry, void *arg,
                               uint8_t priority, void *stack, size_t stack_size,
                               maia_task_id_t *id) {
    assert(strcmp(name, "tab5_audio") == 0 && entry != NULL && arg == &s_bus);
    assert(id != NULL);
    s_task_entry = entry;
    s_task_priority = priority;
    s_task_stack = stack;
    s_task_stack_size = stack_size;
    ++s_task_count;
    *id = 7;
    return MAIA_OK;
}

void maia_task_yield(void) {}
void maia_task_delay_ticks(uint32_t ticks) {
    assert(ticks == 1U);
    ++s_delay_count;
}
uint64_t maia_time_us(void) {
    s_fake_time_us += 1000U;
    return s_fake_time_us;
}
maia_task_id_t maia_task_current_id(void) {
    return 7;
}
maia_status_t maia_task_get_info(uint32_t index, maia_task_info_t *out_info) {
    if (index == 7U && out_info != NULL) {
        memset(out_info, 0, sizeof(*out_info));
        out_info->id = 7;
        out_info->affinity = 2U;
        return MAIA_OK;
    }
    return MAIA_ERR_INVALID;
}
maia_status_t maia_task_set_affinity(maia_task_id_t id, uint8_t core_mask) {
    assert(id >= 0 && core_mask != 0U);
    return MAIA_OK;
}
void maia_task_exit_current(void) {
    abort();
}
void maia_console_puts(const char *text) {
    assert(text != NULL);
    ++s_console_count;
}

void *maia_mem_alloc_aligned(size_t size, size_t alignment) {
    assert(alignment == 16U);
    ++s_mem_alloc_count;
    if (s_mem_alloc_fail != 0U) return NULL;
    if (size == sizeof(s_record_spill_buffer)) return s_record_spill_buffer;
    assert(s_dynamic_audio_workspace == NULL);
    s_dynamic_audio_workspace = malloc(size);
    return s_dynamic_audio_workspace;
}

maia_status_t maia_mem_free(void *ptr) {
    ++s_mem_free_count;
    if (ptr == s_record_spill_buffer) return MAIA_OK;
    assert(ptr != NULL && ptr == s_dynamic_audio_workspace);
    free(s_dynamic_audio_workspace);
    s_dynamic_audio_workspace = NULL;
    return MAIA_OK;
}

maia_vfs_result_t maia_vfs_open(const char *path, uint32_t flags,
                                maia_vfs_fd_t *out_fd) {
    assert(path != NULL && out_fd != NULL);
    ++s_vfs_open_count;
    if (flags != MAIA_VFS_OPEN_READ) return MAIA_VFS_FAILURE;
    *out_fd = 1U;
    s_vfs_read_position = 0U;
    return MAIA_VFS_OK;
}
maia_vfs_result_t maia_vfs_read(maia_vfs_fd_t fd, void *buffer,
                                uint32_t count, uint32_t *out_read) {
    assert(fd == 1U && buffer != NULL && out_read != NULL);
    *out_read = 0U;
    if (s_vfs_busy_reads != 0U) {
        --s_vfs_busy_reads;
        return MAIA_VFS_BUSY;
    }
    uint32_t available = s_vfs_read_size - s_vfs_read_position;
    uint32_t accepted = count < available ? count : available;
    if (accepted > s_vfs_max_read) accepted = s_vfs_max_read;
    memcpy(buffer, s_vfs_read_data + s_vfs_read_position, accepted);
    s_vfs_read_position += accepted;
    *out_read = accepted;
    return MAIA_VFS_OK;
}
maia_vfs_result_t maia_vfs_file_info(maia_vfs_fd_t fd,
                                     maia_vfs_info_t *out_info,
                                     uint32_t *out_position) {
    assert(fd == 1U && out_info != NULL && out_position != NULL);
    out_info->size = s_vfs_read_size;
    out_info->is_directory = 0U;
    *out_position = s_vfs_read_position;
    return MAIA_VFS_OK;
}
maia_vfs_result_t maia_vfs_write(maia_vfs_fd_t fd, const void *buffer,
                                 uint32_t count, uint32_t *out_written) {
    assert(fd == 1U && buffer != NULL && out_written != NULL);
    *out_written = 0U;
    if (s_vfs_busy_writes != 0U) {
        --s_vfs_busy_writes;
        return MAIA_VFS_BUSY;
    }
    if (s_vfs_zero_write != 0U) return MAIA_VFS_OK;
    uint32_t accepted = count < s_vfs_max_chunk ? count : s_vfs_max_chunk;
    assert(s_vfs_written_count + accepted <= sizeof(s_vfs_written));
    memcpy(s_vfs_written + s_vfs_written_count, buffer, accepted);
    s_vfs_written_count += accepted;
    *out_written = accepted;
    return MAIA_VFS_OK;
}
maia_vfs_result_t maia_vfs_seek(maia_vfs_fd_t fd, uint32_t offset) {
    assert(fd == 1U);
    if (offset > s_vfs_read_size) return MAIA_VFS_IO_ERROR;
    s_vfs_read_position = offset;
    return MAIA_VFS_OK;
}
maia_vfs_result_t maia_vfs_sync(maia_vfs_fd_t fd) {
    (void)fd;
    return MAIA_VFS_FAILURE;
}
maia_vfs_result_t maia_vfs_close(maia_vfs_fd_t fd) {
    assert(fd == 1U);
    ++s_vfs_close_count;
    return MAIA_VFS_OK;
}

static void reset_fakes(void) {
    assert(s_dynamic_audio_workspace == NULL);
    maia_tab5_audio_test_reset();
    memset(&s_bus, 0, sizeof(s_bus));
    memset(&s_other_bus, 0, sizeof(s_other_bus));
    memset(s_codec_registers, 0, sizeof(s_codec_registers));
    memset(s_adc_registers, 0, sizeof(s_adc_registers));
    memset(s_write_address, 0, sizeof(s_write_address));
    memset(s_write_register, 0, sizeof(s_write_register));
    memset(s_write_value, 0, sizeof(s_write_value));
    memset(s_samples, 0, sizeof(s_samples));
    memset(s_first_buffer_samples, 0, sizeof(s_first_buffer_samples));
    s_expander_output = 0x66U;
    s_write_count = s_busy_writes = s_i2s_init_count = 0U;
    s_acquire_count = s_release_count = s_submit_count = s_stop_count =
        s_delay_count = 0U;
    s_acquire_script_count = 0U;
    s_rx_start_count = s_rx_stop_count = 0U;
    s_console_count = s_task_count = s_task_priority = 0U;
    s_task_stack = NULL;
    s_task_stack_size = 0U;
    s_task_entry = NULL;
    s_fail_codec_write = MAIA_I2C_OK;
    s_fail_codec_address = ES8388_ADDRESS_7BIT;
    s_fail_codec_reg = 0U;
    s_i2s_init_result = MAIA_TAB5_I2S_OK;
    s_i2s_stop_result = MAIA_TAB5_I2S_OK;
    s_rx_start_result = MAIA_TAB5_I2S_OK;
    s_always_busy_acquire = 0U;
    s_mem_alloc_fail = s_mem_alloc_count = s_mem_free_count = 0U;
    s_submitted_total_frames = s_submitted_nonzero_samples = 0U;
    s_submitted_channels_equal = 1U;
    memset(s_vfs_written, 0, sizeof(s_vfs_written));
    s_vfs_written_count = 0U;
    s_vfs_max_chunk = 3U;
    memset(s_vfs_read_data, 0, sizeof(s_vfs_read_data));
    s_vfs_read_size = s_vfs_read_position = 0U;
    s_vfs_max_read = UINT32_MAX;
    s_vfs_busy_reads = s_vfs_open_count = s_vfs_close_count = 0U;
    memset(s_submitted_frames, 0, sizeof(s_submitted_frames));
    s_vfs_busy_writes = 0U;
    s_vfs_zero_write = 0U;
    s_fake_time_us = 0U;
}

static void test_codec_amp_initialization(void) {
    reset_fakes();
    maia_i2c_result_t bus_error = MAIA_I2C_INVALID;
    maia_tab5_i2s_result_t i2s_error = MAIA_TAB5_I2S_INVALID;
    s_busy_writes = 5U;
    assert(maia_tab5_audio_init(&s_bus, &bus_error, &i2s_error) == MAIA_TAB5_AUDIO_OK);
    assert(bus_error == MAIA_I2C_OK && i2s_error == MAIA_TAB5_I2S_OK);
    assert(s_delay_count == 5U);
    assert(s_expander_output == 0x66U);
    assert(s_i2s_init_count == 1U);
    assert(s_codec_registers[0x19U] == 0x00U);
    assert(s_codec_registers[0x17U] == 0x18U);
    assert(s_codec_registers[0x18U] == 0x02U);
    assert(s_codec_registers[0x1AU] == 0x24U);
    assert(s_codec_registers[0x1BU] == 0x24U);
    assert(s_write_count == 23U);
    assert(s_write_address[0] == PI4IOE1_ADDRESS &&
           s_write_register[0] == PI4IOE_OUTPUT_REG &&
           (s_write_value[0] & SPEAKER_ENABLE) == 0U);
    assert(s_write_address[s_write_count - 1U] == ES8388_ADDRESS_7BIT &&
           s_write_register[s_write_count - 1U] == 0x19U &&
           s_write_value[s_write_count - 1U] == 0x00U);
    for (unsigned i = 0U; i < s_write_count; ++i) {
        assert(s_write_address[i] == PI4IOE1_ADDRESS ||
               s_write_address[i] == ES8388_ADDRESS_7BIT);
    }
    assert(maia_tab5_audio_init(&s_bus, &bus_error, &i2s_error) == MAIA_TAB5_AUDIO_OK);
    assert(maia_tab5_audio_init(&s_other_bus, &bus_error, &i2s_error) ==
           MAIA_TAB5_AUDIO_INVALID);
    assert(s_i2s_init_count == 1U && s_write_count == 23U);
}

static void test_initialization_errors_leave_amp_off(void) {
    maia_i2c_result_t bus_error;
    maia_tab5_i2s_result_t i2s_error;
    s_fail_codec_reg = 0x17U;
    s_fail_codec_write = MAIA_I2C_NACK;
    assert(maia_tab5_audio_init(&s_bus, &bus_error, &i2s_error) ==
           MAIA_TAB5_AUDIO_I2C_ERROR);
    assert(bus_error == MAIA_I2C_NACK && i2s_error == MAIA_TAB5_I2S_OK);
    assert((s_expander_output & SPEAKER_ENABLE) == 0U);
    assert(s_i2s_init_count == 0U);

    reset_fakes();
    s_i2s_init_result = MAIA_TAB5_I2S_DMA_MEMORY_ERROR;
    assert(maia_tab5_audio_init(&s_bus, &bus_error, &i2s_error) ==
           MAIA_TAB5_AUDIO_I2S_ERROR);
    assert(bus_error == MAIA_I2C_OK);
    assert(i2s_error == MAIA_TAB5_I2S_DMA_MEMORY_ERROR);
    assert((s_expander_output & SPEAKER_ENABLE) == 0U);
}

static void test_bounded_probe_tone(void) {
    maia_i2c_result_t bus_error;
    maia_tab5_i2s_result_t i2s_error;
    reset_fakes();
    assert(maia_tab5_audio_init(&s_bus, &bus_error, &i2s_error) == MAIA_TAB5_AUDIO_OK);
    assert(maia_tab5_audio_probe_tone(&i2s_error) == MAIA_TAB5_AUDIO_OK);
    assert(i2s_error == MAIA_TAB5_I2S_OK);
    assert(s_submit_count == 30U && s_stop_count == 1U);
    assert(s_first_buffer_samples[0] == 0);
    assert(s_first_buffer_samples[12U * 2U] > 0);
    assert(s_first_buffer_samples[24U * 2U] == 0);
    assert(s_first_buffer_samples[36U * 2U] < 0);
    for (unsigned frame = 0U; frame < MAIA_TAB5_I2S_TX_BUFFER_FRAMES; ++frame) {
        assert(s_first_buffer_samples[frame * 2U] ==
               s_first_buffer_samples[frame * 2U + 1U]);
    }

    reset_fakes();
    assert(maia_tab5_audio_init(&s_bus, &bus_error, &i2s_error) == MAIA_TAB5_AUDIO_OK);
    s_always_busy_acquire = 1U;
    assert(maia_tab5_audio_probe_tone(&i2s_error) == MAIA_TAB5_AUDIO_TIMEOUT);
    assert(i2s_error == MAIA_TAB5_I2S_TIMEOUT);
    assert(s_delay_count == 1000U && s_submit_count == 0U && s_stop_count == 1U);
}

#if defined(MAIA_PRODUCT_FATFS)
static void test_native_beep(void) {
    maia_i2c_result_t bus_error;
    maia_tab5_i2s_result_t i2s_error;
    reset_fakes();
    assert(maia_tab5_audio_beep(880U, 80U, &i2s_error) ==
           MAIA_TAB5_AUDIO_NOT_INITIALIZED);
    assert(maia_tab5_audio_init(&s_bus, &bus_error, &i2s_error) ==
           MAIA_TAB5_AUDIO_OK);
    assert(maia_tab5_audio_beep(880U, 80U, &i2s_error) ==
           MAIA_TAB5_AUDIO_OK);
    assert(i2s_error == MAIA_TAB5_I2S_OK);
    assert(s_submit_count == 9U && s_stop_count == 1U);
    assert(s_release_count == 1U);
    assert(s_first_buffer_samples[0] == 0);
    assert(s_first_buffer_samples[12U * 2U] != 0);
    for (unsigned frame = 0U; frame < MAIA_TAB5_I2S_TX_BUFFER_FRAMES; ++frame) {
        assert(s_first_buffer_samples[frame * 2U] ==
               s_first_buffer_samples[frame * 2U + 1U]);
    }

    reset_fakes();
    assert(maia_tab5_audio_init(&s_bus, &bus_error, &i2s_error) ==
           MAIA_TAB5_AUDIO_OK);
    static const unsigned drain_with_free_buffer[] = {
        0U, 1U, 0U
    };
    memcpy(s_acquire_script, drain_with_free_buffer,
           sizeof(drain_with_free_buffer));
    s_acquire_script_count =
        sizeof(drain_with_free_buffer) / sizeof(drain_with_free_buffer[0]);
    assert(maia_tab5_audio_beep(880U, 10U, &i2s_error) ==
           MAIA_TAB5_AUDIO_OK);
    assert(s_submit_count == 2U);
    assert(s_release_count == 1U);
    assert(s_delay_count == 0U);

    reset_fakes();
    assert(maia_tab5_audio_init(&s_bus, &bus_error, &i2s_error) ==
           MAIA_TAB5_AUDIO_OK);
    assert(maia_tab5_audio_beep(13000U, 80U, &i2s_error) ==
           MAIA_TAB5_AUDIO_INVALID);
    assert(s_submit_count == 0U && s_stop_count == 0U);

    reset_fakes();
    assert(maia_tab5_audio_init(&s_bus, &bus_error, &i2s_error) ==
           MAIA_TAB5_AUDIO_OK);
    s_always_busy_acquire = 1U;
    assert(maia_tab5_audio_beep(880U, 80U, &i2s_error) ==
           MAIA_TAB5_AUDIO_TIMEOUT);
    assert(i2s_error == MAIA_TAB5_I2S_TIMEOUT);
    assert(s_delay_count == 0U && s_stop_count == 1U);
}
#endif

static void test_async_start(void) {
    reset_fakes();
    assert(maia_tab5_audio_start(&s_bus) == MAIA_OK);
    assert(s_task_count == 1U && s_task_entry != NULL);
    assert(s_task_priority == MAIA_PRIO_NORMAL);
    assert(s_task_stack != NULL && s_task_stack_size == 4096U);
    s_task_entry(&s_bus);
#if defined(MAIA_PRODUCT_FATFS)
    assert(s_console_count == 2U);
    assert(s_submit_count == 31U && s_stop_count == 3U);
#else
    assert(s_console_count == 1U);
#endif
    assert(s_rx_start_count == 0U);
    assert(maia_tab5_audio_start(NULL) == MAIA_ERR_INVALID);
}

static void test_capture_lifecycle(void) {
    maia_i2c_result_t bus_error;
    maia_tab5_i2s_result_t i2s_error;
    reset_fakes();
    assert(maia_tab5_audio_capture_start(&bus_error, &i2s_error) ==
           MAIA_TAB5_AUDIO_NOT_INITIALIZED);
    assert(maia_tab5_audio_init(&s_bus, NULL, NULL) == MAIA_TAB5_AUDIO_OK);
    assert(maia_tab5_audio_capture_start(&bus_error, &i2s_error) == MAIA_TAB5_AUDIO_OK);
    assert(maia_tab5_audio_capture_start(&bus_error, &i2s_error) == MAIA_TAB5_AUDIO_I2S_ERROR);
    assert(i2s_error == MAIA_TAB5_I2S_BUSY && s_rx_start_count == 1U);
    assert(maia_tab5_audio_capture_stop(&bus_error, &i2s_error) == MAIA_TAB5_AUDIO_OK);
    assert(maia_tab5_audio_capture_stop(&bus_error, &i2s_error) == MAIA_TAB5_AUDIO_OK);
    assert(s_rx_stop_count == 1U && s_adc_registers[0x06] == 0x07U);
    assert(s_expander_output & SPEAKER_ENABLE);

    s_rx_start_result = MAIA_TAB5_I2S_BUSY;
    assert(maia_tab5_audio_capture_start(&bus_error, &i2s_error) == MAIA_TAB5_AUDIO_I2S_ERROR);
    assert(i2s_error == MAIA_TAB5_I2S_BUSY && s_rx_stop_count == 1U);
    assert(s_adc_registers[0x06] == 0x07U);

    s_fail_codec_address = ES7210_ADDRESS_7BIT;
    s_fail_codec_reg = 0x12U;
    s_fail_codec_write = MAIA_I2C_NACK;
    assert(maia_tab5_audio_capture_start(&bus_error, &i2s_error) == MAIA_TAB5_AUDIO_I2C_ERROR);
    assert(bus_error == MAIA_I2C_NACK && s_rx_start_count == 2U);
    assert(s_adc_registers[0x06] == 0x07U);
}

static uint16_t load_le16(const uint8_t *data) {
    return (uint16_t)data[0] | (uint16_t)((uint16_t)data[1] << 8U);
}

static uint32_t load_le32(const uint8_t *data) {
    return (uint32_t)data[0] | ((uint32_t)data[1] << 8U) |
           ((uint32_t)data[2] << 16U) | ((uint32_t)data[3] << 24U);
}

static void store_le16(uint8_t *data, uint16_t value) {
    data[0] = (uint8_t)value;
    data[1] = (uint8_t)(value >> 8U);
}

static void store_le32(uint8_t *data, uint32_t value) {
    data[0] = (uint8_t)value;
    data[1] = (uint8_t)(value >> 8U);
    data[2] = (uint8_t)(value >> 16U);
    data[3] = (uint8_t)(value >> 24U);
}

static void build_test_wav(uint16_t channels, uint32_t sample_rate,
                           const int16_t *samples, uint32_t frames) {
    uint32_t data_bytes = frames * channels * sizeof(int16_t);
    uint8_t *wav = s_vfs_read_data;
    memset(wav, 0, sizeof(s_vfs_read_data));
    memcpy(wav, "RIFF", 4U);
    store_le32(wav + 4U, 36U + data_bytes);
    memcpy(wav + 8U, "WAVEfmt ", 8U);
    store_le32(wav + 16U, 16U);
    store_le16(wav + 20U, 1U);
    store_le16(wav + 22U, channels);
    store_le32(wav + 24U, sample_rate);
    store_le32(wav + 28U, sample_rate * channels * sizeof(int16_t));
    store_le16(wav + 32U, channels * sizeof(int16_t));
    store_le16(wav + 34U, 16U);
    memcpy(wav + 36U, "data", 4U);
    store_le32(wav + 40U, data_bytes);
    for (uint32_t i = 0U; i < frames * channels; ++i) {
        store_le16(wav + 44U + i * sizeof(int16_t), (uint16_t)samples[i]);
    }
    s_vfs_read_size = 44U + data_bytes;
}

static void build_test_mp3(const char *fixture_path) {
    FILE *fixture = fopen(fixture_path, "rb");
    assert(fixture != NULL);
    s_vfs_read_size = (uint32_t)fread(
        s_vfs_read_data, 1U, sizeof(s_vfs_read_data), fixture);
    assert(feof(fixture) != 0 && ferror(fixture) == 0);
    assert(fclose(fixture) == 0);
    assert(s_vfs_read_size != 0U);
}

static void test_native_wav_playback_stereo(void) {
    const int16_t pcm[] = {1234, -2345, -32768, 32767};
    maia_i2c_result_t bus_error;
    maia_tab5_i2s_result_t i2s_error;
    reset_fakes();
    assert(maia_tab5_audio_init(&s_bus, &bus_error, &i2s_error) ==
           MAIA_TAB5_AUDIO_OK);
    build_test_wav(2U, 48000U, pcm, 2U);
    s_vfs_max_read = 7U;
    s_vfs_busy_reads = 1U;

    assert(maia_tab5_audio_play_wav("/sd/test.wav") == MAIA_TAB5_AUDIO_PLAY_OK);
    assert(s_vfs_open_count == 1U && s_vfs_close_count == 1U);
    assert(s_delay_count == 1U);
    assert(s_submit_count == 2U && s_submitted_frames[0] == 2U);
    assert(s_submitted_frames[1] == MAIA_TAB5_I2S_TX_BUFFER_FRAMES);
    assert(s_first_buffer_samples[0] == 1234);
    assert(s_first_buffer_samples[1] == -2345);
    assert(s_first_buffer_samples[2] == -32768);
    assert(s_first_buffer_samples[3] == 32767);
    assert(s_stop_count == 1U);
}

static void test_native_wav_playback_mono_and_invalid_format(void) {
    const int16_t mono[] = {-100, 200};
    const int16_t stereo[] = {1, 2, 3, 4};
    maia_i2c_result_t bus_error;
    maia_tab5_i2s_result_t i2s_error;
    reset_fakes();
    assert(maia_tab5_audio_init(&s_bus, &bus_error, &i2s_error) ==
           MAIA_TAB5_AUDIO_OK);
    build_test_wav(1U, 48000U, mono, 2U);
    assert(maia_tab5_audio_play_wav("/sd/mono.wav") == MAIA_TAB5_AUDIO_PLAY_OK);
    assert(s_first_buffer_samples[0] == -100 &&
           s_first_buffer_samples[1] == -100);
    assert(s_first_buffer_samples[2] == 200 &&
           s_first_buffer_samples[3] == 200);
    assert(s_stop_count == 1U && s_vfs_close_count == 1U);

    reset_fakes();
    assert(maia_tab5_audio_init(&s_bus, &bus_error, &i2s_error) ==
           MAIA_TAB5_AUDIO_OK);
    build_test_wav(2U, 44100U, stereo, 2U);
    assert(maia_tab5_audio_play_wav("/sd/bad-rate.wav") ==
           MAIA_TAB5_AUDIO_PLAY_FORMAT_ERROR);
    assert(s_vfs_close_count == 1U && s_submit_count == 0U &&
           s_stop_count == 0U);
}

static void test_native_mp3_playback_id3_partial_reads_and_resampling(void) {
    maia_i2c_result_t bus_error;
    maia_tab5_i2s_result_t i2s_error;
    reset_fakes();
    assert(maia_tab5_audio_init(&s_bus, &bus_error, &i2s_error) ==
           MAIA_TAB5_AUDIO_OK);
    build_test_mp3(MAIA_TAB5_AUDIO_MP3_STEREO_FIXTURE);
    s_vfs_max_read = 7U;
    s_vfs_busy_reads = 1U;

    assert(maia_tab5_audio_play_mp3("/sd/test.mp3") ==
           MAIA_TAB5_AUDIO_PLAY_OK);
    assert(s_vfs_open_count == 1U && s_vfs_close_count == 1U);
    assert(s_submit_count > 0U && s_submitted_total_frames > 4800U);
    assert(s_submitted_nonzero_samples > 0U && s_stop_count == 1U);
    assert(s_submitted_channels_equal == 0U);
    assert(s_mem_alloc_count == 1U && s_mem_free_count == 1U);
}

static void test_native_mp3_playback_mono_and_invalid_file(void) {
    maia_i2c_result_t bus_error;
    maia_tab5_i2s_result_t i2s_error;
    reset_fakes();
    assert(maia_tab5_audio_init(&s_bus, &bus_error, &i2s_error) ==
           MAIA_TAB5_AUDIO_OK);
    build_test_mp3(MAIA_TAB5_AUDIO_MP3_MONO_FIXTURE);

    assert(maia_tab5_audio_play_mp3("/sd/mono.mp3") ==
           MAIA_TAB5_AUDIO_PLAY_OK);
    assert(s_submitted_total_frames > 0U && s_submitted_channels_equal != 0U);
    assert(s_vfs_close_count == 1U && s_stop_count == 1U);

    reset_fakes();
    assert(maia_tab5_audio_init(&s_bus, &bus_error, &i2s_error) ==
           MAIA_TAB5_AUDIO_OK);
    memset(s_vfs_read_data, 0x55, 32U);
    s_vfs_read_size = 32U;
    assert(maia_tab5_audio_play_mp3("/sd/invalid.mp3") ==
           MAIA_TAB5_AUDIO_PLAY_FORMAT_ERROR);
    assert(s_vfs_close_count == 1U && s_submit_count == 0U &&
           s_stop_count == 0U);
    assert(s_mem_alloc_count == 1U && s_mem_free_count == 1U);

    reset_fakes();
    assert(maia_tab5_audio_init(&s_bus, &bus_error, &i2s_error) ==
           MAIA_TAB5_AUDIO_OK);
    build_test_mp3(MAIA_TAB5_AUDIO_MP3_MONO_FIXTURE);
    s_mem_alloc_fail = 1U;
    assert(maia_tab5_audio_play_mp3("/sd/no-workspace.mp3") ==
           MAIA_TAB5_AUDIO_PLAY_MEMORY_ERROR);
    assert(s_vfs_close_count == 1U && s_submit_count == 0U &&
           s_mem_alloc_count == 1U && s_mem_free_count == 0U);
}

static void test_wav_encoding_and_bounded_ring(void) {
    uint8_t header[44];
    int16_t input[MAIA_TAB5_I2S_RX_BLOCK_FRAMES * MAIA_TAB5_I2S_RX_CHANNELS];
    uint8_t mixed[TEST_RECORD_BLOCK_BYTES];
    static uint8_t drained[TEST_RECORD_RING_BLOCKS * TEST_RECORD_BLOCK_BYTES];
    maia_tab5_audio_test_build_wav_header(header, 192000U);
    assert(memcmp(header, "RIFF", 4U) == 0);
    assert(load_le32(header + 4U) == 192036U);
    assert(memcmp(header + 8U, "WAVEfmt ", 8U) == 0);
    assert(load_le32(header + 16U) == 16U);
    assert(load_le16(header + 20U) == 1U);
    assert(load_le16(header + 22U) == 2U);
    assert(load_le32(header + 24U) == 48000U);
    assert(load_le32(header + 28U) == 192000U);
    assert(load_le16(header + 32U) == 4U && load_le16(header + 34U) == 16U);
    assert(memcmp(header + 36U, "data", 4U) == 0);
    assert(load_le32(header + 40U) == 192000U);

    for (uint32_t frame = 0U; frame < MAIA_TAB5_I2S_RX_BLOCK_FRAMES; ++frame) {
        input[frame * 4U] = (int16_t)(100 + frame);
        input[frame * 4U + 1U] = -1;
        input[frame * 4U + 2U] = (int16_t)(-200 - (int32_t)frame);
        input[frame * 4U + 3U] = 1;
    }
    maia_tab5_audio_test_downmix_block(input, mixed);
    assert(load_le16(mixed) == 100U);
    assert(load_le16(mixed + 2U) == (uint16_t)(int16_t)-200);
    assert(load_le16(mixed + 4U) == 101U);
    assert(load_le16(mixed + 6U) == (uint16_t)(int16_t)-201);

    reset_fakes();
    assert(maia_tab5_audio_test_reserve_record_spill());
    for (uint32_t block = 0U; block < TEST_RECORD_RING_BLOCKS; ++block) {
        for (uint32_t frame = 0U; frame < MAIA_TAB5_I2S_RX_BLOCK_FRAMES; ++frame) {
            input[frame * 4U] = (int16_t)block;
            input[frame * 4U + 2U] = (int16_t)(-((int32_t)block));
        }
        assert(maia_tab5_audio_test_push_record_block(input));
    }
    assert(!maia_tab5_audio_test_push_record_block(input));
    assert(maia_tab5_audio_test_pop_record_blocks(drained, 8U) == 8U);
    assert(load_le16(drained) == 0U);
    assert(load_le16(drained + TEST_RECORD_BLOCK_BYTES) == 1U);
    assert(maia_tab5_audio_test_push_record_block(input));
    assert(maia_tab5_audio_test_pop_record_blocks(
               drained, TEST_RECORD_RING_BLOCKS) ==
           TEST_RECORD_RING_BLOCKS - 7U);
    assert(load_le16(drained) == 8U);
    assert(load_le16(drained +
                     (TEST_RECORD_RING_BLOCKS - 8U) * TEST_RECORD_BLOCK_BYTES) ==
           (TEST_RECORD_RING_BLOCKS - 1U));
    assert(maia_tab5_audio_test_release_record_spill());
}

static void test_record_spill_allocation_failure(void) {
    reset_fakes();
    s_mem_alloc_fail = 1U;
    assert(!maia_tab5_audio_test_reserve_record_spill());
    assert(s_mem_alloc_count == 1U && s_mem_free_count == 0U);
    s_mem_alloc_fail = 0U;
    assert(maia_tab5_audio_test_reserve_record_spill());
    assert(s_mem_alloc_count == 2U);
    assert(maia_tab5_audio_test_release_record_spill());
    assert(s_mem_free_count == 1U);
    assert(maia_tab5_audio_test_release_record_spill());
    assert(s_mem_free_count == 1U);
}

static void test_vfs_partial_writes_and_zero_progress(void) {
    const uint8_t expected[] = "native-wav";
    uint32_t written = 0U;
    reset_fakes();
    s_vfs_busy_writes = 1U;
    assert(maia_tab5_audio_test_write_all(1U, expected, sizeof(expected),
                                          &written) == MAIA_VFS_OK);
    assert(written == sizeof(expected));
    assert(s_vfs_written_count == sizeof(expected));
    assert(memcmp(s_vfs_written, expected, sizeof(expected)) == 0);
    assert(s_delay_count == 1U);

    s_vfs_zero_write = 1U;
    written = 123U;
    assert(maia_tab5_audio_test_write_all(1U, expected, sizeof(expected),
                                          &written) == MAIA_VFS_IO_ERROR);
    assert(written == 0U);
}

int main(void) {
    assert(maia_tab5_audio_probe_tone(NULL) == MAIA_TAB5_AUDIO_NOT_INITIALIZED);
    assert(maia_tab5_audio_init(NULL, NULL, NULL) == MAIA_TAB5_AUDIO_INVALID);
    reset_fakes();
    test_initialization_errors_leave_amp_off();
    test_codec_amp_initialization();
    test_bounded_probe_tone();
#if defined(MAIA_PRODUCT_FATFS)
    test_native_beep();
#endif
    test_async_start();
    test_capture_lifecycle();
    test_native_wav_playback_stereo();
    test_native_wav_playback_mono_and_invalid_format();
    test_native_mp3_playback_id3_partial_reads_and_resampling();
    test_native_mp3_playback_mono_and_invalid_file();
    test_wav_encoding_and_bounded_ring();
    test_record_spill_allocation_failure();
    test_vfs_partial_writes_and_zero_progress();
    return 0;
}
