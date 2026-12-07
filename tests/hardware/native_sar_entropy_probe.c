#include <maia/console.h>
#include <maia/soc/esp32p4_entropy.h>
#include <maia/soc/esp32p4_regs.h>

void maia_display_putc(char c) { (void)c; }
void maia_display_refresh_dma_if_needed(void) {}

#define SAMPLE_LEN MAIA_ESP32P4_SAR_ENTROPY_MAX
/* 512 bits; +/-64 is about 5.7 sigma around 256 for unbiased bits. */
#define ONES_MIN 192U
#define ONES_MAX 320U

static const uintptr_t k_watch[] = {
    MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0x1CU, MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0xA0U,
    0x50120000U, 0x5011515CU, 0x50127010U, 0x5012401CU, 0x50124020U,
    0x500DE000U, 0x500DE004U, 0x500DE018U,
};
#define WATCH (sizeof k_watch / sizeof k_watch[0])

static void print_u32(uint32_t value) {
    char digits[10];
    uint32_t count = 0U;
    do {
        digits[count++] = (char)('0' + value % 10U);
        value /= 10U;
    } while (value != 0U);
    while (count != 0U) maia_console_putc(digits[--count]);
}

static void print_hex(uint32_t value, int nibbles) {
    static const char hex[] = "0123456789abcdef";
    for (int shift = (nibbles - 1) * 4; shift >= 0; shift -= 4)
        maia_console_putc(hex[(value >> (uint32_t)shift) & 0xFU]);
}

static void snapshot(uint32_t *out) {
    for (uint32_t i = 0U; i < WATCH; ++i) {
        out[i] = MAIA_MMIO32(k_watch[i]);
        if (i == 5U || i == 6U) out[i] &= 0x00FFFFFFU; /* RO status bits. */
    }
}

static int run(uint8_t *out, uint32_t index) {
    uint32_t before[WATCH];
    uint32_t after[WATCH];
    maia_esp32p4_entropy_report_t r;
    snapshot(before);
    const maia_esp32p4_entropy_result_t result =
        maia_esp32p4_sar_entropy_fill(out, SAMPLE_LEN, &r);
    snapshot(after);
    uint32_t ones = 0U;
    uint32_t same = 1U;
    for (uint32_t i = 0U; i < SAMPLE_LEN; ++i) {
        for (uint8_t v = out[i]; v != 0U; v &= (uint8_t)(v - 1U)) ++ones;
        if (out[i] != out[0]) same = 0U;
    }
    uint32_t unchanged = 1U;
    for (uint32_t i = 0U; i < WATCH; ++i)
        if (before[i] != after[i]) unchanged = 0U;

    maia_console_puts("MAIA_SAR_ENTROPY run=");
    print_u32(index);
    maia_console_puts(" result=");
    print_u32((uint32_t)result);
    maia_console_puts(" stage=");
    print_u32(r.stage);
    maia_console_puts(" div=");
    print_u32(r.sar_clk_div);
    maia_console_puts(" target=");
    print_u32(r.timer_target);
    maia_console_puts(" sar_before=");
    for (uint32_t i = 0U; i < 3U; ++i) print_hex(r.sar_before[i], 2);
    maia_console_puts(" sar_active=");
    for (uint32_t i = 0U; i < 3U; ++i) print_hex(r.sar_active[i], 2);
    maia_console_puts(" done_cycles=");
    print_u32(r.done_cycles);
    maia_console_puts(" collect_cycles=");
    print_u32(r.collect_cycles);
    maia_console_puts(" restored=");
    print_u32(r.restored);
    maia_console_puts(" unchanged=");
    print_u32(unchanged);
    maia_console_puts(" ones=");
    print_u32(ones);
    maia_console_puts("\nMAIA_SAR_ENTROPY sample=");
    for (uint32_t i = 0U; i < 16U; ++i) print_hex(out[i], 2);
    maia_console_putc('\n');
    return result == MAIA_ESP32P4_ENTROPY_OK && r.restored == 1U && unchanged &&
           !same && ones >= ONES_MIN && ones <= ONES_MAX;
}

static uint8_t g_first[SAMPLE_LEN];
static uint8_t g_second[SAMPLE_LEN];

void maia_boot_main(void) {
    uint32_t before[WATCH];
    snapshot(before);
    maia_console_puts("MAIA_SAR_ENTROPY_STATE");
    for (uint32_t i = 0U; i < WATCH; ++i) {
        maia_console_putc(' ');
        print_hex(before[i], 8);
    }
    maia_console_putc('\n');
    const int first = run(g_first, 1U);
    const int second = run(g_second, 2U);
    uint32_t differ = 0U;
    for (uint32_t i = 0U; i < SAMPLE_LEN; ++i)
        if (g_first[i] != g_second[i]) differ = 1U;
    if (first && second && differ) {
        maia_console_puts("MAIA_SAR_ENTROPY_PASS entropy=VENDOR_PROCEDURE_UNQUALIFIED\n");
    } else {
        maia_console_puts("MAIA_SAR_ENTROPY_FAIL\n");
    }
    for (;;) __asm__ volatile("wfi");
}
