#include <maia/arch/irq.h>
#include <maia/boards/tab5_i2s.h>
#include <maia/soc/esp32p4_regs.h>
#include <maia/soc/esp32p4_sram.h>
#include <stddef.h>
#include <stdint.h>

#define DMA_UNCACHED_ALIAS_OFFSET UINT32_C(0x40000000)
#define DMA_DESC_SIZE_MASK UINT32_C(0x00000FFF)
#define DMA_DESC_LENGTH_SHIFT 12U
#define DMA_DESC_OWNER (UINT32_C(1) << 31U)
#define DMA_STORAGE_ALIGNMENT 64U
#define DMA_BUFFER_BYTES (MAIA_TAB5_I2S_TX_BUFFER_FRAMES * 2U * sizeof(int16_t))
#define RX_BLOCK_SAMPLES (MAIA_TAB5_I2S_RX_BLOCK_FRAMES * MAIA_TAB5_I2S_RX_CHANNELS)
#define RX_DMA_BUFFER_BYTES (RX_BLOCK_SAMPLES * sizeof(int16_t))
#define RX_BUFFER_COUNT 8U
#define RX_DMA_READY (RX_DMA_BUFFER_BYTES | DMA_DESC_OWNER)
#define DMA_MEMORY_START UINT32_C(0x4FF00000)
#define DMA_MEMORY_END UINT32_C(0x4FFC0000)
#define I2S_UPDATE_SPIN_LIMIT 10000U
#define DMA_STOP_SPIN_LIMIT 100000U

#define I2S_TX_CONF_FIELDS (MAIA_ESP32P4_I2S1_TX_START | MAIA_ESP32P4_I2S1_TX_SLAVE_MODE | \
                            MAIA_ESP32P4_I2S1_TX_STOP_ENABLE | MAIA_ESP32P4_I2S1_TX_PCM_BYPASS | \
                            MAIA_ESP32P4_I2S1_TX_MSB_SHIFT | MAIA_ESP32P4_I2S1_TX_TDM_ENABLE | \
                            MAIA_ESP32P4_I2S1_TX_PDM_ENABLE | MAIA_ESP32P4_I2S1_TX_BCK_DIV_MASK)
#define I2S_TX_CONF1_FIELDS (MAIA_ESP32P4_I2S1_TX_CONF1_WS_WIDTH_MASK | \
                             MAIA_ESP32P4_I2S1_TX_CONF1_BITS_MOD_MASK | \
                             MAIA_ESP32P4_I2S1_TX_CONF1_HALF_BITS_MASK | \
                             MAIA_ESP32P4_I2S1_TX_CONF1_TDM_BITS_MASK)

typedef struct {
    volatile uint32_t control;
    uint32_t buffer;
    uint32_t next;
} dma_descriptor_t;

typedef struct {
    dma_descriptor_t descriptors[MAIA_TAB5_I2S_TX_BUFFER_COUNT];
    int16_t samples[MAIA_TAB5_I2S_TX_BUFFER_COUNT][MAIA_TAB5_I2S_TX_BUFFER_FRAMES * 2U]
        __attribute__((aligned(DMA_STORAGE_ALIGNMENT)));
} dma_storage_t;

typedef struct {
    dma_descriptor_t descriptors[RX_BUFFER_COUNT];
    int16_t samples[RX_BUFFER_COUNT][RX_BLOCK_SAMPLES]
        __attribute__((aligned(DMA_STORAGE_ALIGNMENT)));
} rx_dma_storage_t;

_Static_assert(sizeof(dma_descriptor_t) == 12U, "AHB-DMA descriptor size must be 12 bytes");
_Static_assert((DMA_BUFFER_BYTES & 3U) == 0U, "audio DMA buffers must be word-aligned");
_Static_assert((RX_DMA_BUFFER_BYTES % DMA_STORAGE_ALIGNMENT) == 0U,
               "RX blocks must be cache-line aligned");

static dma_storage_t s_dma_storage __attribute__((aligned(DMA_STORAGE_ALIGNMENT)));
static rx_dma_storage_t s_rx_storage MAIA_SRAM_HIGH_BSS __attribute__((aligned(DMA_STORAGE_ALIGNMENT)));
static uint8_t s_buffer_state[MAIA_TAB5_I2S_TX_BUFFER_COUNT];
static uint32_t s_buffer_sequence[MAIA_TAB5_I2S_TX_BUFFER_COUNT];
static uint32_t s_submit_sequence;
static unsigned s_initialized;
static unsigned s_dma_started;
static unsigned s_tx_started;
static unsigned s_stopping;
static unsigned s_rx_next;
static unsigned s_rx_state;

enum {
    BUFFER_FREE,
    BUFFER_LEASED,
    BUFFER_QUEUED
};

enum {
    RX_IDLE,
    RX_RUNNING,
    RX_STOPPING,
    RX_STOP_FAILED
};

#ifdef MAIA_TAB5_I2S_TEST
uint32_t maia_tab5_i2s_test_read(uintptr_t address);
void maia_tab5_i2s_test_write(uintptr_t address, uint32_t value);
static uint32_t read32(uintptr_t address) { return maia_tab5_i2s_test_read(address); }
static void write32(uintptr_t address, uint32_t value) { maia_tab5_i2s_test_write(address, value); }
static void dma_memory_fence(void) { __atomic_thread_fence(__ATOMIC_SEQ_CST); }
static volatile dma_storage_t *dma_storage_cpu(void) { return &s_dma_storage; }
static volatile rx_dma_storage_t *rx_storage_cpu(void) { return &s_rx_storage; }
#else
static uint32_t read32(uintptr_t address) { return MAIA_MMIO32(address); }
static void write32(uintptr_t address, uint32_t value) {
    MAIA_MMIO32(address) = value;
    __asm__ volatile("fence iorw, iorw" ::: "memory");
}
static void dma_memory_fence(void) { __asm__ volatile("fence iorw, iorw" ::: "memory"); }
static volatile dma_storage_t *dma_storage_cpu(void) {
    return (volatile dma_storage_t *)((uintptr_t)&s_dma_storage + DMA_UNCACHED_ALIAS_OFFSET);
}
static volatile rx_dma_storage_t *rx_storage_cpu(void) {
    return (volatile rx_dma_storage_t *)((uintptr_t)&s_rx_storage + DMA_UNCACHED_ALIAS_OFFSET);
}
#endif

static void update_bits(uintptr_t address, uint32_t mask, uint32_t value) {
    uint32_t old_value = read32(address);
    write32(address, (old_value & ~mask) | (value & mask));
}

static uint32_t physical_address(const void *pointer) {
    return (uint32_t)(uintptr_t)pointer;
}

static volatile dma_descriptor_t *dma_descriptor_cpu(unsigned index) {
    return &dma_storage_cpu()->descriptors[index];
}

static void reset_out_channel(void) {
    uintptr_t conf0 = MAIA_ESP32P4_AHB_DMA_OUT_CONF0_CH0_REG;
    write32(conf0, read32(conf0) | MAIA_ESP32P4_AHB_DMA_OUT_RST_CH0);
    write32(conf0, read32(conf0) & ~MAIA_ESP32P4_AHB_DMA_OUT_RST_CH0);
    update_bits(conf0, MAIA_ESP32P4_AHB_DMA_OUT_AUTO_WRBACK_CH0,
                MAIA_ESP32P4_AHB_DMA_OUT_AUTO_WRBACK_CH0);
    update_bits(MAIA_ESP32P4_AHB_DMA_OUT_CONF1_CH0_REG,
                MAIA_ESP32P4_AHB_DMA_OUT_CHECK_OWNER_CH0,
                MAIA_ESP32P4_AHB_DMA_OUT_CHECK_OWNER_CH0);
    update_bits(MAIA_ESP32P4_AHB_DMA_OUT_PERI_SEL_CH0_REG,
                MAIA_ESP32P4_AHB_DMA_PERI_OUT_SEL_CH0_MASK,
                MAIA_ESP32P4_AHB_DMA_PERI_OUT_SEL_I2S1);
    write32(MAIA_ESP32P4_AHB_DMA_OUT_INT_CLR_CH0_REG,
            MAIA_ESP32P4_AHB_DMA_OUT_DSCR_ERR_CH0_INT_RAW);
}

static void reset_i2s_tx_fifo(void) {
    uintptr_t conf_reg = MAIA_ESP32P4_I2S1_TX_CONF_REG;
    write32(conf_reg, read32(conf_reg) | MAIA_ESP32P4_I2S1_TX_RESET);
    write32(conf_reg, read32(conf_reg) & ~MAIA_ESP32P4_I2S1_TX_RESET);
    write32(conf_reg, read32(conf_reg) | MAIA_ESP32P4_I2S1_TX_FIFO_RESET);
    write32(conf_reg, read32(conf_reg) & ~MAIA_ESP32P4_I2S1_TX_FIFO_RESET);
}

/* Restart after a real underrun from the oldest buffer still owned by DMA. */
static unsigned start_oldest_queued(void) {
    unsigned oldest = MAIA_TAB5_I2S_TX_BUFFER_COUNT;
    for (unsigned i = 0U; i < MAIA_TAB5_I2S_TX_BUFFER_COUNT; ++i) {
        if (s_buffer_state[i] == BUFFER_QUEUED &&
            (dma_descriptor_cpu(i)->control & DMA_DESC_OWNER) &&
            (oldest == MAIA_TAB5_I2S_TX_BUFFER_COUNT ||
             (int32_t)(s_buffer_sequence[i] - s_buffer_sequence[oldest]) < 0)) {
            oldest = i;
        }
    }
    if (oldest == MAIA_TAB5_I2S_TX_BUFFER_COUNT) {
        return 0U;
    }
    write32(MAIA_ESP32P4_AHB_DMA_OUT_LINK_ADDR_CH0_REG,
            physical_address(&s_dma_storage.descriptors[oldest]));
    write32(MAIA_ESP32P4_AHB_DMA_OUT_LINK_CH0_REG,
            MAIA_ESP32P4_AHB_DMA_OUTLINK_START_CH0);
    return 1U;
}

static int restart_dma_if_parked(void) {
    uint32_t interrupt_raw =
        read32(MAIA_ESP32P4_AHB_DMA_OUT_INT_RAW_CH0_REG);
    if (interrupt_raw & MAIA_ESP32P4_AHB_DMA_OUT_DSCR_ERR_CH0_INT_RAW) {
        reset_out_channel();

        s_dma_started = 0U;
        s_dma_started = start_oldest_queued();
        return 1;
    }

    if (!s_dma_started) {
        return 0;
    }
    uint32_t out_link = read32(MAIA_ESP32P4_AHB_DMA_OUT_LINK_CH0_REG);
    if (!(out_link & MAIA_ESP32P4_AHB_DMA_OUTLINK_PARK_CH0)) {
        return 0;
    }
    return start_oldest_queued();
}

static void enable_bus_clock(void) {
    update_bits(MAIA_ESP32P4_HP_CLKRST_SOC_CLK_CTRL2_REG,
                MAIA_ESP32P4_HP_CLKRST_I2S1_APB_EN,
                MAIA_ESP32P4_HP_CLKRST_I2S1_APB_EN);
    update_bits(MAIA_ESP32P4_LP_CLKRST_HP_CLK_CTRL_REG,
                MAIA_ESP32P4_LP_CLKRST_I2S1_MCLK_EN,
                MAIA_ESP32P4_LP_CLKRST_I2S1_MCLK_EN);
}

static void reset_i2s_registers(void) {
    update_bits(MAIA_ESP32P4_HP_CLKRST_HP_RST_EN2_REG,
                MAIA_ESP32P4_HP_CLKRST_I2S1_APB_RESET,
                MAIA_ESP32P4_HP_CLKRST_I2S1_APB_RESET);
    update_bits(MAIA_ESP32P4_HP_CLKRST_HP_RST_EN2_REG,
                MAIA_ESP32P4_HP_CLKRST_I2S1_APB_RESET, 0U);
}

static void configure_clock(void) {
    const uintptr_t ctrl15 = MAIA_ESP32P4_HP_CLKRST_I2S1_CLK_CTRL15_REG;
    const uintptr_t ctrl16 = MAIA_ESP32P4_HP_CLKRST_I2S1_CLK_CTRL16_REG;
    const uintptr_t ctrl17 = MAIA_ESP32P4_HP_CLKRST_I2S1_CLK_CTRL17_REG;

    update_bits(ctrl15,
                MAIA_ESP32P4_HP_CLKRST_I2S1_TX_CLK_EN |
                    MAIA_ESP32P4_HP_CLKRST_I2S1_TX_CLK_SRC_MASK,
                MAIA_ESP32P4_HP_CLKRST_I2S1_TX_CLK_EN);
    update_bits(ctrl17, MAIA_ESP32P4_HP_CLKRST_I2S1_MST_CLK_SEL,
                MAIA_ESP32P4_HP_CLKRST_I2S1_MST_CLK_SEL);

    update_bits(ctrl16, MAIA_ESP32P4_HP_CLKRST_I2S1_DIV_N_MASK, 2U);
    update_bits(ctrl17, MAIA_ESP32P4_HP_CLKRST_I2S1_DIV_YN1, 0U);
    update_bits(ctrl16, MAIA_ESP32P4_HP_CLKRST_I2S1_DIV_Y_MASK,
                1UL << MAIA_ESP32P4_HP_CLKRST_I2S1_DIV_Y_SHIFT);
    update_bits(ctrl17, MAIA_ESP32P4_HP_CLKRST_I2S1_DIV_Z_MASK, 0U);
    update_bits(ctrl16, MAIA_ESP32P4_HP_CLKRST_I2S1_DIV_X_MASK, 0U);
    update_bits(ctrl17,
                MAIA_ESP32P4_HP_CLKRST_I2S1_DIV_YN1 |
                    MAIA_ESP32P4_HP_CLKRST_I2S1_DIV_Z_MASK,
                49U);
    update_bits(ctrl16,
                MAIA_ESP32P4_HP_CLKRST_I2S1_DIV_N_MASK |
                    MAIA_ESP32P4_HP_CLKRST_I2S1_DIV_X_MASK |
                    MAIA_ESP32P4_HP_CLKRST_I2S1_DIV_Y_MASK,
                3U |
                    (3UL << MAIA_ESP32P4_HP_CLKRST_I2S1_DIV_X_SHIFT) |
                    (45UL << MAIA_ESP32P4_HP_CLKRST_I2S1_DIV_Y_SHIFT));
}

static void configure_i2s_pins(void) {
    static const uint32_t pins[] = {30U, 27U, 29U, 26U};
    static const uint32_t signals[] = {
        MAIA_ESP32P4_I2S1_MCLK_PAD_OUT_IDX,
        MAIA_ESP32P4_I2S1_O_BCK_PAD_OUT_IDX,
        MAIA_ESP32P4_I2S1_O_WS_PAD_OUT_IDX,
        MAIA_ESP32P4_I2S1_O_SD_PAD_OUT_IDX
    };

    for (unsigned i = 0U; i < sizeof pins / sizeof pins[0]; ++i) {
        uint32_t pin = pins[i];
        uint32_t bit = 1UL << (pin % 32U);
        uintptr_t enable_reg = pin < 32U ?
            MAIA_ESP32P4_GPIO_ENABLE_W1TS_REG : MAIA_ESP32P4_GPIO_ENABLE1_W1TS_REG;
        write32(MAIA_ESP32P4_IO_MUX_GPIO_REG(pin),
                MAIA_ESP32P4_IO_MUX_MCU_SEL_GPIO |
                    (2UL << MAIA_ESP32P4_IO_MUX_FUN_DRV_SHIFT));
        write32(MAIA_ESP32P4_GPIO_PIN_REG(pin), 0U);
        write32(MAIA_ESP32P4_GPIO_FUNC_OUT_SEL_REG(pin),
                signals[i] | MAIA_ESP32P4_GPIO_FUNC_OEN_SEL);
        write32(enable_reg, bit);
    }
    dma_memory_fence();
}

static int latch_i2s_config(uintptr_t reg, uint32_t update) {
    update_bits(reg, update, update);
    for (unsigned i = 0U; i < I2S_UPDATE_SPIN_LIMIT; ++i) {
        if (!(read32(reg) & update)) return 1;
    }
    return 0;
}

static int update_i2s_tx(void) {
    return latch_i2s_config(MAIA_ESP32P4_I2S1_TX_CONF_REG, MAIA_ESP32P4_I2S1_TX_UPDATE);
}

static void configure_i2s_tx(void) {
    uintptr_t conf_reg = MAIA_ESP32P4_I2S1_TX_CONF_REG;
    uint32_t conf = read32(conf_reg);
    write32(conf_reg, conf | MAIA_ESP32P4_I2S1_TX_RESET);
    write32(conf_reg, read32(conf_reg) & ~MAIA_ESP32P4_I2S1_TX_RESET);
    write32(conf_reg, read32(conf_reg) | MAIA_ESP32P4_I2S1_TX_FIFO_RESET);
    write32(conf_reg, read32(conf_reg) & ~MAIA_ESP32P4_I2S1_TX_FIFO_RESET);

    uint32_t conf1 =
        15U |
        (15UL << MAIA_ESP32P4_I2S1_TX_CONF1_BITS_MOD_SHIFT) |
        (15UL << MAIA_ESP32P4_I2S1_TX_CONF1_HALF_BITS_SHIFT) |
        (15UL << MAIA_ESP32P4_I2S1_TX_CONF1_TDM_BITS_SHIFT);
    update_bits(MAIA_ESP32P4_I2S1_TX_CONF1_REG, I2S_TX_CONF1_FIELDS, conf1);
    update_bits(MAIA_ESP32P4_I2S1_TX_TDM_CTRL_REG,
                MAIA_ESP32P4_I2S1_TX_TDM_ACTIVE_MASK |
                    MAIA_ESP32P4_I2S1_TX_TDM_TOTAL_MASK |
                    MAIA_ESP32P4_I2S1_TX_TDM_SKIP_MASK_EN,
                3U | (1UL << MAIA_ESP32P4_I2S1_TX_TDM_TOTAL_SHIFT));
    update_bits(conf_reg, I2S_TX_CONF_FIELDS,
                MAIA_ESP32P4_I2S1_TX_STOP_ENABLE |
                    MAIA_ESP32P4_I2S1_TX_PCM_BYPASS |
                    MAIA_ESP32P4_I2S1_TX_MSB_SHIFT |
                    MAIA_ESP32P4_I2S1_TX_TDM_ENABLE |
                    (7UL << MAIA_ESP32P4_I2S1_TX_BCK_DIV_SHIFT));
}

static int dma_storage_is_valid(const void *storage, size_t size) {
#ifdef MAIA_TAB5_I2S_TEST
    (void)storage;
    (void)size;
    return 1;
#else
    uintptr_t start = (uintptr_t)storage;
    uintptr_t end = start + size;
    return !(start & (DMA_STORAGE_ALIGNMENT - 1U)) &&
           start >= DMA_MEMORY_START && end <= DMA_MEMORY_END;
#endif
}

static void configure_dma(void) {
    uintptr_t misc = MAIA_ESP32P4_AHB_DMA_MISC_CONF_REG;
    uint32_t misc_value = read32(misc) | MAIA_ESP32P4_AHB_DMA_MISC_CLK_EN;
    write32(misc, misc_value | MAIA_ESP32P4_AHB_DMA_MISC_AHBM_RST_INTER);
    write32(misc, misc_value & ~MAIA_ESP32P4_AHB_DMA_MISC_AHBM_RST_INTER);
    write32(MAIA_ESP32P4_AHB_DMA_INTR_MEM_START_ADDR_REG, DMA_MEMORY_START);
    write32(MAIA_ESP32P4_AHB_DMA_INTR_MEM_END_ADDR_REG, DMA_MEMORY_END);

    uintptr_t conf0 = MAIA_ESP32P4_AHB_DMA_OUT_CONF0_CH0_REG;
    write32(conf0, read32(conf0) | MAIA_ESP32P4_AHB_DMA_OUT_RST_CH0);
    write32(conf0, read32(conf0) & ~MAIA_ESP32P4_AHB_DMA_OUT_RST_CH0);
    update_bits(conf0, MAIA_ESP32P4_AHB_DMA_OUT_AUTO_WRBACK_CH0,
                MAIA_ESP32P4_AHB_DMA_OUT_AUTO_WRBACK_CH0);
    update_bits(MAIA_ESP32P4_AHB_DMA_OUT_CONF1_CH0_REG,
                MAIA_ESP32P4_AHB_DMA_OUT_CHECK_OWNER_CH0,
                MAIA_ESP32P4_AHB_DMA_OUT_CHECK_OWNER_CH0);
    update_bits(MAIA_ESP32P4_AHB_DMA_OUT_PERI_SEL_CH0_REG,
                MAIA_ESP32P4_AHB_DMA_PERI_OUT_SEL_CH0_MASK,
                MAIA_ESP32P4_AHB_DMA_PERI_OUT_SEL_I2S1);

    volatile dma_storage_t *storage = dma_storage_cpu();
    for (unsigned i = 0U; i < MAIA_TAB5_I2S_TX_BUFFER_COUNT; ++i) {
        volatile dma_descriptor_t *descriptor = &storage->descriptors[i];
        descriptor->control = DMA_BUFFER_BYTES;
        descriptor->buffer = physical_address(s_dma_storage.samples[i]);
        descriptor->next = physical_address(
            &s_dma_storage.descriptors[(i + 1U) % MAIA_TAB5_I2S_TX_BUFFER_COUNT]);
        s_buffer_state[i] = BUFFER_FREE;
    }
    dma_memory_fence();
}

maia_tab5_i2s_result_t maia_tab5_i2s_tx_init(void) {
    uintptr_t irq = maia_arch_irq_save();
    if (s_initialized) {
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_OK;
    }
    if (!dma_storage_is_valid(&s_dma_storage, sizeof s_dma_storage)) {
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_DMA_MEMORY_ERROR;
    }

    enable_bus_clock();
    reset_i2s_registers();
    configure_clock();
    configure_i2s_tx();
    if (!update_i2s_tx()) {
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_TIMEOUT;
    }
    configure_dma();
    configure_i2s_pins();
    s_dma_started = 0U;
    s_tx_started = 0U;
    s_stopping = 0U;
    s_initialized = 1U;
    maia_arch_irq_restore(irq);
    return MAIA_TAB5_I2S_OK;
}

maia_tab5_i2s_result_t maia_tab5_i2s_tx_acquire(unsigned *buffer_index, int16_t **samples) {
    if (!buffer_index || !samples) return MAIA_TAB5_I2S_INVALID;
    uintptr_t irq = maia_arch_irq_save();
    if (!s_initialized) {
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_NOT_INITIALIZED;
    }
    if (s_stopping || s_rx_state != RX_IDLE) {
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_BUSY;
    }

    unsigned completed_index = MAIA_TAB5_I2S_TX_BUFFER_COUNT;
    for (unsigned i = 0U; i < MAIA_TAB5_I2S_TX_BUFFER_COUNT; ++i) {
        volatile dma_descriptor_t *descriptor = dma_descriptor_cpu(i);
        if (s_buffer_state[i] == BUFFER_QUEUED &&
            !(descriptor->control & DMA_DESC_OWNER)) {
            s_buffer_state[i] = BUFFER_FREE;
            if (completed_index == MAIA_TAB5_I2S_TX_BUFFER_COUNT) {
                completed_index = i;
            }
        }
    }

    (void)restart_dma_if_parked();

    if (completed_index < MAIA_TAB5_I2S_TX_BUFFER_COUNT) {
        s_buffer_state[completed_index] = BUFFER_LEASED;
        *buffer_index = completed_index;
        *samples = (int16_t *)(uintptr_t)
            dma_storage_cpu()->samples[completed_index];
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_OK;
    }

    for (unsigned i = 0U; i < MAIA_TAB5_I2S_TX_BUFFER_COUNT; ++i) {
        if (s_buffer_state[i] == BUFFER_FREE) {
            s_buffer_state[i] = BUFFER_LEASED;
            *buffer_index = i;
            *samples = (int16_t *)(uintptr_t)dma_storage_cpu()->samples[i];
            maia_arch_irq_restore(irq);
            return MAIA_TAB5_I2S_OK;
        }
    }
    maia_arch_irq_restore(irq);
    return MAIA_TAB5_I2S_BUSY;
}

maia_tab5_i2s_result_t maia_tab5_i2s_tx_release(unsigned buffer_index) {
    if (buffer_index >= MAIA_TAB5_I2S_TX_BUFFER_COUNT) {
        return MAIA_TAB5_I2S_INVALID;
    }
    uintptr_t irq = maia_arch_irq_save();
    if (!s_initialized) {
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_NOT_INITIALIZED;
    }
    if (s_stopping || s_rx_state != RX_IDLE) {
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_BUSY;
    }
    if (s_buffer_state[buffer_index] != BUFFER_LEASED) {
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_INVALID;
    }
    if (dma_descriptor_cpu(buffer_index)->control & DMA_DESC_OWNER) {
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_BUSY;
    }
    s_buffer_state[buffer_index] = BUFFER_FREE;
    maia_arch_irq_restore(irq);
    return MAIA_TAB5_I2S_OK;
}

maia_tab5_i2s_result_t maia_tab5_i2s_tx_submit(unsigned buffer_index, uint32_t frames) {
    if (buffer_index >= MAIA_TAB5_I2S_TX_BUFFER_COUNT ||
        frames == 0U || frames > MAIA_TAB5_I2S_TX_BUFFER_FRAMES) {
        return MAIA_TAB5_I2S_INVALID;
    }
    uintptr_t irq = maia_arch_irq_save();
    if (!s_initialized) {
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_NOT_INITIALIZED;
    }
    if (s_stopping || s_rx_state != RX_IDLE) {
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_BUSY;
    }
    if (s_buffer_state[buffer_index] != BUFFER_LEASED) {
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_INVALID;
    }

    if (!s_tx_started && !update_i2s_tx()) {
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_TIMEOUT;
    }
    uint32_t bytes = frames * 2U * sizeof(int16_t);
    volatile dma_descriptor_t *descriptor = dma_descriptor_cpu(buffer_index);
    uint32_t control = DMA_BUFFER_BYTES |
        ((bytes & DMA_DESC_SIZE_MASK) << DMA_DESC_LENGTH_SHIFT) |
        DMA_DESC_OWNER;
    descriptor->control = control & ~DMA_DESC_OWNER;
    dma_memory_fence();
    descriptor->control = control;
    s_buffer_state[buffer_index] = BUFFER_QUEUED;
    s_buffer_sequence[buffer_index] = s_submit_sequence++;

    if (!s_dma_started) {
        /* A stopped channel may hold a partial descriptor; start cleanly. */
        if (!s_tx_started) reset_i2s_tx_fifo();
        reset_out_channel();
        write32(MAIA_ESP32P4_AHB_DMA_OUT_LINK_ADDR_CH0_REG,
                physical_address(&s_dma_storage.descriptors[buffer_index]));
        write32(MAIA_ESP32P4_AHB_DMA_OUT_LINK_CH0_REG,
                MAIA_ESP32P4_AHB_DMA_OUTLINK_START_CH0);
        s_dma_started = 1U;
    } else {
        (void)restart_dma_if_parked();
    }
    if (!s_tx_started) {
        write32(MAIA_ESP32P4_I2S1_TX_CONF_REG,
                read32(MAIA_ESP32P4_I2S1_TX_CONF_REG) |
                    MAIA_ESP32P4_I2S1_TX_START);
        s_tx_started = 1U;
    }
    maia_arch_irq_restore(irq);
    return MAIA_TAB5_I2S_OK;
}

maia_tab5_i2s_result_t maia_tab5_i2s_tx_stop(void) {
    uintptr_t irq = maia_arch_irq_save();
    if (!s_initialized) {
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_NOT_INITIALIZED;
    }
    if (s_stopping || s_rx_state != RX_IDLE) {
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_BUSY;
    }
    if (!s_dma_started) {
        for (unsigned i = 0U; i < MAIA_TAB5_I2S_TX_BUFFER_COUNT; ++i) {
            dma_descriptor_cpu(i)->control = DMA_BUFFER_BYTES;
            s_buffer_state[i] = BUFFER_FREE;
        }
        dma_memory_fence();
        s_tx_started = 0U;
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_OK;
    }
    s_stopping = 1U;
    write32(MAIA_ESP32P4_AHB_DMA_OUT_LINK_CH0_REG,
            MAIA_ESP32P4_AHB_DMA_OUTLINK_STOP_CH0);
    maia_arch_irq_restore(irq);

    unsigned stopped = 0U;
    for (unsigned i = 0U; i < DMA_STOP_SPIN_LIMIT; ++i) {
        if (read32(MAIA_ESP32P4_AHB_DMA_OUT_LINK_CH0_REG) &
            MAIA_ESP32P4_AHB_DMA_OUTLINK_PARK_CH0) {
            stopped = 1U;
            break;
        }
    }
    if (!stopped) {
        irq = maia_arch_irq_save();
        s_stopping = 0U;
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_TIMEOUT;
    }

    uint32_t conf = read32(MAIA_ESP32P4_I2S1_TX_CONF_REG);
    write32(MAIA_ESP32P4_I2S1_TX_CONF_REG,
            conf & ~MAIA_ESP32P4_I2S1_TX_START);
    if (!update_i2s_tx()) {
        irq = maia_arch_irq_save();
        s_stopping = 0U;
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_TIMEOUT;
    }

    irq = maia_arch_irq_save();
    for (unsigned i = 0U; i < MAIA_TAB5_I2S_TX_BUFFER_COUNT; ++i) {
        dma_descriptor_cpu(i)->control = DMA_BUFFER_BYTES;
        s_buffer_state[i] = BUFFER_FREE;
    }
    dma_memory_fence();
    s_dma_started = 0U;
    s_tx_started = 0U;
    s_stopping = 0U;
    maia_arch_irq_restore(irq);
    return MAIA_TAB5_I2S_OK;
}

static void configure_rx_clock(void) {
    const uintptr_t ctrl14 = MAIA_ESP32P4_HP_CLKRST_I2S1_CLK_CTRL14_REG;
    const uintptr_t ctrl15 = MAIA_ESP32P4_HP_CLKRST_I2S1_CLK_CTRL15_REG;
    const uint32_t n_mask = 0xFFUL << MAIA_ESP32P4_HP_CLKRST_I2S1_RX_DIV_N_SHIFT;
    const uint32_t xyz_mask = 0x07FFFFFFUL | MAIA_ESP32P4_HP_CLKRST_I2S1_RX_DIV_YN1;

    update_bits(ctrl14, MAIA_ESP32P4_HP_CLKRST_I2S1_RX_CLK_SRC_MASK |
                        MAIA_ESP32P4_HP_CLKRST_I2S1_RX_CLK_EN,
                        MAIA_ESP32P4_HP_CLKRST_I2S1_RX_CLK_EN);
    /* Switch through the small divider before setting 40 MHz / (3 + 49/192). */
    update_bits(ctrl14, n_mask, 2UL << MAIA_ESP32P4_HP_CLKRST_I2S1_RX_DIV_N_SHIFT);
    update_bits(ctrl15, xyz_mask, 1UL << MAIA_ESP32P4_HP_CLKRST_I2S1_RX_DIV_Y_SHIFT);
    update_bits(ctrl15, xyz_mask,
                (3UL << MAIA_ESP32P4_HP_CLKRST_I2S1_RX_DIV_X_SHIFT) |
                (45UL << MAIA_ESP32P4_HP_CLKRST_I2S1_RX_DIV_Y_SHIFT) |
                (49UL << MAIA_ESP32P4_HP_CLKRST_I2S1_RX_DIV_Z_SHIFT));
    update_bits(ctrl14, n_mask, 3UL << MAIA_ESP32P4_HP_CLKRST_I2S1_RX_DIV_N_SHIFT);
}

static void route_audio_clocks(unsigned capture) {
    const uint32_t oen = MAIA_ESP32P4_GPIO_FUNC_OEN_SEL;
    write32(MAIA_ESP32P4_GPIO_FUNC_OUT_SEL_REG(27U), oen |
            (capture ? MAIA_ESP32P4_I2S1_I_BCK_PAD_OUT_IDX : MAIA_ESP32P4_I2S1_O_BCK_PAD_OUT_IDX));
    write32(MAIA_ESP32P4_GPIO_FUNC_OUT_SEL_REG(29U), oen |
            (capture ? MAIA_ESP32P4_I2S1_I_WS_PAD_OUT_IDX : MAIA_ESP32P4_I2S1_O_WS_PAD_OUT_IDX));
    const uint32_t mclk_sel = MAIA_ESP32P4_HP_CLKRST_I2S1_MST_CLK_SEL;
    update_bits(MAIA_ESP32P4_HP_CLKRST_I2S1_CLK_CTRL17_REG, mclk_sel, capture ? 0U : mclk_sel);
}

static void configure_i2s_rx(void) {
    const uintptr_t conf = MAIA_ESP32P4_I2S1_RX_CONF_REG;
    const uint32_t format = MAIA_ESP32P4_I2S1_RX_PCM_BYPASS |
                            MAIA_ESP32P4_I2S1_RX_MSB_SHIFT |
                            MAIA_ESP32P4_I2S1_RX_TDM_ENABLE |
                            (3UL << MAIA_ESP32P4_I2S1_RX_BCK_DIV_SHIFT);
    write32(conf, MAIA_ESP32P4_I2S1_RX_RESET | MAIA_ESP32P4_I2S1_RX_FIFO_RESET);
    write32(conf, format);
    write32(MAIA_ESP32P4_I2S1_RX_CONF1_REG,
            31U | (15UL << MAIA_ESP32P4_I2S1_RX_CONF1_BITS_MOD_SHIFT) |
            (31UL << MAIA_ESP32P4_I2S1_RX_CONF1_HALF_BITS_SHIFT) |
            (15UL << MAIA_ESP32P4_I2S1_RX_CONF1_TDM_BITS_SHIFT));
    write32(MAIA_ESP32P4_I2S1_RX_TDM_CTRL_REG,
            0x0FU | (3UL << MAIA_ESP32P4_I2S1_RX_TDM_TOTAL_SHIFT));
    write32(MAIA_ESP32P4_I2S1_RX_EOF_NUM_REG, RX_DMA_BUFFER_BYTES);
}

static void configure_rx_dma(void) {
    const uintptr_t conf0 = MAIA_ESP32P4_AHB_DMA_IN_CONF0_CH0_REG;
    update_bits(conf0, MAIA_ESP32P4_AHB_DMA_IN_RST_CH0, MAIA_ESP32P4_AHB_DMA_IN_RST_CH0);
    update_bits(conf0, MAIA_ESP32P4_AHB_DMA_IN_RST_CH0 |
                      MAIA_ESP32P4_AHB_DMA_IN_DSCR_BURST_CH0,
                      MAIA_ESP32P4_AHB_DMA_IN_DSCR_BURST_CH0);
    update_bits(MAIA_ESP32P4_AHB_DMA_IN_CONF1_CH0_REG, MAIA_ESP32P4_AHB_DMA_IN_CHECK_OWNER_CH0,
                MAIA_ESP32P4_AHB_DMA_IN_CHECK_OWNER_CH0);
    write32(MAIA_ESP32P4_AHB_DMA_IN_PERI_SEL_CH0_REG, MAIA_ESP32P4_AHB_DMA_PERI_IN_SEL_I2S1);
    write32(MAIA_ESP32P4_AHB_DMA_IN_INT_ENA_CH0_REG, 0U);
    write32(MAIA_ESP32P4_AHB_DMA_IN_INT_CLR_CH0_REG, MAIA_ESP32P4_AHB_DMA_IN_FAULT_CH0);

    volatile rx_dma_storage_t *storage = rx_storage_cpu();
    for (unsigned i = 0U; i < RX_BUFFER_COUNT; ++i) {
        volatile dma_descriptor_t *descriptor = &storage->descriptors[i];
        descriptor->buffer = physical_address(s_rx_storage.samples[i]);
        descriptor->next = physical_address(&s_rx_storage.descriptors[(i + 1U) % RX_BUFFER_COUNT]);
        descriptor->control = RX_DMA_READY;
    }
    dma_memory_fence();
    write32(MAIA_ESP32P4_AHB_DMA_IN_LINK_ADDR_CH0_REG,
            physical_address(&s_rx_storage.descriptors[0]));
    write32(MAIA_ESP32P4_AHB_DMA_IN_LINK_CH0_REG, MAIA_ESP32P4_AHB_DMA_INLINK_START_CH0);
}

maia_tab5_i2s_result_t maia_tab5_i2s_rx_start(void) {
    uintptr_t irq = maia_arch_irq_save();
    if (!s_initialized) {
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_NOT_INITIALIZED;
    }
    if (s_rx_state != RX_IDLE || s_dma_started || s_stopping) {
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_BUSY;
    }
    if (!dma_storage_is_valid(&s_rx_storage, sizeof s_rx_storage)) {
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_DMA_MEMORY_ERROR;
    }
    for (unsigned i = 0U; i < MAIA_TAB5_I2S_TX_BUFFER_COUNT; ++i) {
        if (s_buffer_state[i] != BUFFER_FREE) {
            maia_arch_irq_restore(irq);
            return MAIA_TAB5_I2S_BUSY;
        }
    }

    configure_rx_clock();
    update_bits(MAIA_ESP32P4_I2S1_TX_CONF_REG, MAIA_ESP32P4_I2S1_TX_SIG_LOOPBACK, 0U);
    configure_i2s_rx();
    if (!latch_i2s_config(MAIA_ESP32P4_I2S1_RX_CONF_REG, MAIA_ESP32P4_I2S1_RX_UPDATE)) {
        update_bits(MAIA_ESP32P4_HP_CLKRST_I2S1_CLK_CTRL14_REG,
                    MAIA_ESP32P4_HP_CLKRST_I2S1_RX_CLK_EN, 0U);
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_TIMEOUT;
    }
    write32(MAIA_ESP32P4_GPIO_ENABLE_W1TC_REG, 1UL << 28U);
    write32(MAIA_ESP32P4_IO_MUX_GPIO_REG(28U),
            MAIA_ESP32P4_IO_MUX_MCU_SEL_GPIO | MAIA_ESP32P4_IO_MUX_FUN_IE);
    write32(MAIA_ESP32P4_GPIO_FUNC_IN_SEL_REG(MAIA_ESP32P4_I2S1_I_SD_PAD_IN_IDX),
            MAIA_ESP32P4_GPIO_SIG_IN_SEL | 28U);
    route_audio_clocks(1U);
    configure_rx_dma();
    update_bits(MAIA_ESP32P4_I2S1_RX_CONF_REG, MAIA_ESP32P4_I2S1_RX_START,
                MAIA_ESP32P4_I2S1_RX_START);
    s_rx_next = 0U;
    s_rx_state = RX_RUNNING;
    maia_arch_irq_restore(irq);
    return MAIA_TAB5_I2S_OK;
}

maia_tab5_i2s_result_t maia_tab5_i2s_rx_read(int16_t *samples, uint32_t capacity_frames) {
    if (!samples || capacity_frames < MAIA_TAB5_I2S_RX_BLOCK_FRAMES) return MAIA_TAB5_I2S_INVALID;
    uintptr_t irq = maia_arch_irq_save();
    if (s_rx_state != RX_RUNNING) {
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_NOT_INITIALIZED;
    }
    if (read32(MAIA_ESP32P4_AHB_DMA_IN_INT_RAW_CH0_REG) & MAIA_ESP32P4_AHB_DMA_IN_FAULT_CH0) {
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_DMA_ERROR;
    }
    volatile rx_dma_storage_t *storage = rx_storage_cpu();
    volatile dma_descriptor_t *descriptor = &storage->descriptors[s_rx_next];
    uint32_t control = descriptor->control;
    if (control & DMA_DESC_OWNER) {
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_BUSY;
    }
    if (((control >> DMA_DESC_LENGTH_SHIFT) & DMA_DESC_SIZE_MASK) != RX_DMA_BUFFER_BYTES) {
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_DMA_ERROR;
    }
    dma_memory_fence();
    const volatile int16_t *source = storage->samples[s_rx_next];
    for (unsigned i = 0U; i < RX_BLOCK_SAMPLES; ++i) samples[i] = source[i];
    dma_memory_fence();
    descriptor->control = RX_DMA_READY;
    s_rx_next = (s_rx_next + 1U) % RX_BUFFER_COUNT;
    maia_arch_irq_restore(irq);
    return MAIA_TAB5_I2S_OK;
}

maia_tab5_i2s_result_t maia_tab5_i2s_rx_stop(void) {
    uintptr_t irq = maia_arch_irq_save();
    if (s_rx_state == RX_IDLE || s_rx_state == RX_STOPPING) {
        maia_tab5_i2s_result_t result = s_rx_state == RX_IDLE ? MAIA_TAB5_I2S_OK : MAIA_TAB5_I2S_BUSY;
        maia_arch_irq_restore(irq);
        return result;
    }
    s_rx_state = RX_STOPPING;
    update_bits(MAIA_ESP32P4_I2S1_RX_CONF_REG, MAIA_ESP32P4_I2S1_RX_START, 0U);
    write32(MAIA_ESP32P4_AHB_DMA_IN_LINK_CH0_REG, MAIA_ESP32P4_AHB_DMA_INLINK_STOP_CH0);
    maia_arch_irq_restore(irq);

    for (unsigned i = 0U; i < DMA_STOP_SPIN_LIMIT; ++i) {
        if (!(read32(MAIA_ESP32P4_AHB_DMA_IN_LINK_CH0_REG) & MAIA_ESP32P4_AHB_DMA_INLINK_PARK_CH0)) {
            continue;
        }
        irq = maia_arch_irq_save();
        route_audio_clocks(0U);
        update_bits(MAIA_ESP32P4_HP_CLKRST_I2S1_CLK_CTRL14_REG,
                    MAIA_ESP32P4_HP_CLKRST_I2S1_RX_CLK_EN, 0U);
        s_rx_state = RX_IDLE;
        maia_arch_irq_restore(irq);
        return MAIA_TAB5_I2S_OK;
    }
    irq = maia_arch_irq_save();
    s_rx_state = RX_STOP_FAILED;
    maia_arch_irq_restore(irq);
    return MAIA_TAB5_I2S_TIMEOUT;
}

#ifdef MAIA_TAB5_I2S_TEST
void maia_tab5_i2s_test_reset(void) {
    s_initialized = 0U;
    s_dma_started = 0U;
    s_tx_started = 0U;
    s_stopping = 0U;
    s_rx_state = RX_IDLE;
    for (unsigned i = 0U; i < MAIA_TAB5_I2S_TX_BUFFER_COUNT; ++i) {
        s_buffer_state[i] = BUFFER_FREE;
        s_dma_storage.descriptors[i].control = 0U;
        s_dma_storage.descriptors[i].buffer = 0U;
        s_dma_storage.descriptors[i].next = 0U;
    }
}

uint32_t *maia_tab5_i2s_test_descriptor(unsigned index) {
    return index < MAIA_TAB5_I2S_TX_BUFFER_COUNT ?
        (uint32_t *)&s_dma_storage.descriptors[index] : NULL;
}
uint32_t *maia_tab5_i2s_test_rx_descriptor(unsigned index) {
    return index < RX_BUFFER_COUNT ? (uint32_t *)&s_rx_storage.descriptors[index] : NULL;
}
int16_t *maia_tab5_i2s_test_rx_samples(unsigned index) {
    return index < RX_BUFFER_COUNT ? s_rx_storage.samples[index] : NULL;
}
#endif
