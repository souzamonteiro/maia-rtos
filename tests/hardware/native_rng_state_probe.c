#include <maia/console.h>
#include <maia/soc/esp32p4_random.h>
#include <maia/soc/esp32p4_regs.h>

#define LP_PERI_CLK_EN_REG 0x50120000UL
#define LP_RNG_CLK_EN (1UL << 16U)
#define HP_ADC_APB_CLK_EN (1UL << 5U)
#define HP_ADC_CLK_REG (MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0x00A0UL)
#define HP_ADC_CLK_EN (1UL << 0U)

void maia_display_putc(char c) { (void)c; }
void maia_display_refresh_dma_if_needed(void) {}

#define RNG_SAMPLE_WORDS 256U
/* 8192 bits; +/-300 is about 6.6 sigma around 4096 for unbiased bits. */
#define RNG_ONES_MIN 3796U
#define RNG_ONES_MAX 4396U

static uint32_t g_samples[RNG_SAMPLE_WORDS];

static void print_u32(uint32_t value) {
    char digits[10];
    uint32_t count = 0U;
    do {
        digits[count++] = (char)('0' + value % 10U);
        value /= 10U;
    } while (value != 0U);
    while (count != 0U) maia_console_putc(digits[--count]);
}

static void print_hex(uint32_t value) {
    static const char hex[] = "0123456789abcdef";
    for (int shift = 28; shift >= 0; shift -= 4)
        maia_console_putc(hex[(value >> (uint32_t)shift) & 0xFU]);
}

static uint32_t popcount32(uint32_t value) {
    uint32_t count = 0U;
    while (value != 0U) {
        value &= value - 1U;
        ++count;
    }
    return count;
}

static uint32_t read_mcycle(void) {
    uint32_t value;
    __asm__ volatile("csrr %0, mcycle" : "=r"(value));
    return value;
}

/* Sanity only: these checks cannot establish entropy. */
static void run_rng_read(void) {
    uint32_t lp_before;
    uint32_t lp_after;
    uint32_t start;
    uint32_t cycles;
    uint32_t ones = 0U;
    uint32_t repeats = 0U;
    uint8_t fill[7] = {0};

    MAIA_MMIO32(MAIA_ESP32P4_LP_TIMER_UPDATE_REG) = MAIA_ESP32P4_LP_TIMER_MAIN_TIMER_UPDATE;
    lp_before = MAIA_MMIO32(MAIA_ESP32P4_LP_TIMER_MAIN_BUF0_LOW_REG);
    (void)maia_esp32p4_random();
    start = read_mcycle();
    for (uint32_t i = 0U; i < RNG_SAMPLE_WORDS; ++i) g_samples[i] = maia_esp32p4_random();
    cycles = read_mcycle() - start;
    MAIA_MMIO32(MAIA_ESP32P4_LP_TIMER_UPDATE_REG) = MAIA_ESP32P4_LP_TIMER_MAIN_TIMER_UPDATE;
    lp_after = MAIA_MMIO32(MAIA_ESP32P4_LP_TIMER_MAIN_BUF0_LOW_REG);
    maia_esp32p4_fill_random(fill, sizeof(fill) - 1U);

    for (uint32_t i = 0U; i < RNG_SAMPLE_WORDS; ++i) {
        ones += popcount32(g_samples[i]);
        for (uint32_t j = 0U; j < i; ++j) {
            if (g_samples[j] == g_samples[i]) {
                ++repeats;
                break;
            }
        }
    }
    const uint32_t ratio =
        (((MAIA_MMIO32(MAIA_ESP32P4_HP_CLKRST_ROOT_CLK_CTRL1_REG) >> MAIA_ESP32P4_HP_CLKRST_MEM_CLK_DIV_NUM_S) & 0xFFU) + 1U) *
        (((MAIA_MMIO32(MAIA_ESP32P4_HP_CLKRST_ROOT_CLK_CTRL1_REG) >> MAIA_ESP32P4_HP_CLKRST_SYS_CLK_DIV_NUM_S) & 0xFFU) + 1U) *
        (((MAIA_MMIO32(MAIA_ESP32P4_HP_CLKRST_ROOT_CLK_CTRL2_REG) >> MAIA_ESP32P4_HP_CLKRST_APB_CLK_DIV_NUM_S) & 0xFFU) + 1U);
    const uint32_t min_cycles = (RNG_SAMPLE_WORDS - 1U) * ratio * 360U * 14U;
    const int fill_ok = fill[sizeof(fill) - 1U] == 0U &&
        (fill[0] | fill[1] | fill[2] | fill[3] | fill[4] | fill[5]) != 0U;

    maia_console_puts("MAIA_RNG_READ words=");
    print_u32(RNG_SAMPLE_WORDS);
    maia_console_puts(" ones=");
    print_u32(ones);
    maia_console_puts(" repeats=");
    print_u32(repeats);
    maia_console_puts(" cpu_apb_ratio=");
    print_u32(ratio);
    maia_console_puts(" cycles=");
    print_u32(cycles);
    maia_console_puts(" min_cycles=");
    print_u32(min_cycles);
    maia_console_puts(" lp_delta=");
    print_u32(lp_after - lp_before);
    maia_console_puts(" fill_ok=");
    print_u32((uint32_t)fill_ok);
    maia_console_puts("\nMAIA_RNG_READ sample=");
    for (uint32_t i = 0U; i < 4U; ++i) {
        print_hex(g_samples[i]);
        maia_console_putc(i + 1U < 4U ? ' ' : '\n');
    }
    if (ones >= RNG_ONES_MIN && ones <= RNG_ONES_MAX && repeats == 0U &&
        cycles >= min_cycles && lp_after != lp_before && fill_ok) {
        maia_console_puts("MAIA_RNG_READ_PASS entropy=UNVERIFIED\n");
    } else {
        maia_console_puts("MAIA_RNG_READ_FAIL\n");
    }
}

static void print_gate(const char *label, uint32_t reg, uint32_t mask) {
    maia_console_puts(label);
    maia_console_putc((reg & mask) != 0U ? '1' : '0');
}

void maia_boot_main(void) {
    const uint32_t lp_clocks = MAIA_MMIO32(LP_PERI_CLK_EN_REG);
    const uint32_t hp_bus_clocks =
        MAIA_MMIO32(MAIA_ESP32P4_HP_CLKRST_SOC_CLK_CTRL2_REG);
    const uint32_t hp_adc_clock = MAIA_MMIO32(HP_ADC_CLK_REG);

    print_gate("MAIA_RNG_STATE lp_rng_clock=", lp_clocks, LP_RNG_CLK_EN);
    print_gate(" adc_apb_clock=", hp_bus_clocks, HP_ADC_APB_CLK_EN);
    print_gate(" adc_clock=", hp_adc_clock, HP_ADC_CLK_EN);
    maia_console_puts("\nMAIA_RNG_STATE_DONE entropy=UNVERIFIED\n");
    run_rng_read();
    for (;;) __asm__ volatile("wfi");
}
