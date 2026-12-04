#include <maia/console.h>
#include <maia/soc/esp32p4_regs.h>

#define LP_PERI_CLK_EN_REG 0x50120000UL
#define LP_RNG_CLK_EN (1UL << 16U)
#define HP_ADC_APB_CLK_EN (1UL << 5U)
#define HP_ADC_CLK_REG (MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0x00A0UL)
#define HP_ADC_CLK_EN (1UL << 0U)

void maia_display_putc(char c) { (void)c; }
void maia_display_refresh_dma_if_needed(void) {}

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
    for (;;) __asm__ volatile("wfi");
}
