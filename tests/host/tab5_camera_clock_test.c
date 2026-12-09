#include <assert.h>
#include <stddef.h>
#include <stdint.h>

#include <maia/soc/esp32p4_board_io.h>
#include <maia/soc/esp32p4_regs.h>

typedef struct {
    uint32_t address;
    uint32_t value;
} test_register_t;

static test_register_t registers[] = {
    {MAIA_ESP32P4_HP_CLKRST_SOC_CLK_CTRL3_REG, 0U},
    {MAIA_ESP32P4_HP_CLKRST_HP_RST_EN1_REG, 0U},
    {MAIA_ESP32P4_HP_CLKRST_PERI_CLK_CTRL22_REG, 0U},
    {MAIA_ESP32P4_LEDC_CONF_REG, 0U},
    {MAIA_ESP32P4_LEDC_TIMER0_CONF_REG, 0U},
    {MAIA_ESP32P4_LEDC_TIMER1_CONF_REG, 0U},
    {MAIA_ESP32P4_LEDC_CH0_CONF0_REG, 0U},
    {MAIA_ESP32P4_LEDC_CH0_HPOINT_REG, 0U},
    {MAIA_ESP32P4_LEDC_CH0_DUTY_REG, 0U},
    {MAIA_ESP32P4_LEDC_CH0_CONF1_REG, 0U},
    {MAIA_ESP32P4_LEDC_CH1_CONF0_REG, 0U},
    {MAIA_ESP32P4_LEDC_CH1_DUTY_REG, 0U},
    {MAIA_ESP32P4_GPIO_PIN_REG(36U), 0U},
    {MAIA_ESP32P4_GPIO_OUT1_W1TC_REG, 0U},
    {MAIA_ESP32P4_GPIO_ENABLE1_W1TS_REG, 0U},
    {MAIA_ESP32P4_IO_MUX_GPIO_REG(36U), 0U},
    {MAIA_ESP32P4_GPIO_FUNC_OUT_SEL_REG(36U), 0U},
};

volatile uint32_t *maia_camera_clock_test_mmio(uint32_t address) {
    for (size_t i = 0; i < sizeof(registers) / sizeof(registers[0]); ++i) {
        if (registers[i].address == address) {
            return &registers[i].value;
        }
    }
    assert(!"unexpected MMIO address");
    return &registers[0].value;
}

static uint32_t reg_value(uint32_t address) {
    return *maia_camera_clock_test_mmio(address);
}

static void reset_fixture(void) {
    for (size_t i = 0; i < sizeof(registers) / sizeof(registers[0]); ++i) {
        registers[i].value = 0U;
    }
    *maia_camera_clock_test_mmio(MAIA_ESP32P4_HP_CLKRST_SOC_CLK_CTRL3_REG) = 0U;
    *maia_camera_clock_test_mmio(MAIA_ESP32P4_HP_CLKRST_PERI_CLK_CTRL22_REG) =
        0xA5000000UL | (1UL << 2U);
    *maia_camera_clock_test_mmio(MAIA_ESP32P4_LEDC_CONF_REG) =
        (1UL << 31U) | 0x20UL | 2UL;
    *maia_camera_clock_test_mmio(MAIA_ESP32P4_LEDC_TIMER0_CONF_REG) =
        10UL | (2000UL << 5U);
    *maia_camera_clock_test_mmio(MAIA_ESP32P4_LEDC_CH1_CONF0_REG) = 0x25U;
    *maia_camera_clock_test_mmio(MAIA_ESP32P4_LEDC_CH1_DUTY_REG) = 0x1234U;
}

int main(void) {
    reset_fixture();
    assert(maia_tab5_camera_mclk_start() == -1);
    assert(reg_value(MAIA_ESP32P4_HP_CLKRST_PERI_CLK_CTRL22_REG) ==
           (0xA5000000UL | (1UL << 2U)));

    *maia_camera_clock_test_mmio(MAIA_ESP32P4_HP_CLKRST_SOC_CLK_CTRL3_REG) = 1U;
    *maia_camera_clock_test_mmio(MAIA_ESP32P4_HP_CLKRST_HP_RST_EN1_REG) = 0U;
    assert(maia_tab5_camera_mclk_start() == 0);
    assert((reg_value(MAIA_ESP32P4_HP_CLKRST_PERI_CLK_CTRL22_REG) & 7U) == 6U);
    assert((reg_value(MAIA_ESP32P4_HP_CLKRST_PERI_CLK_CTRL22_REG) & 0xFFFFFFF8UL) ==
           0xA5000000UL);
    assert((reg_value(MAIA_ESP32P4_LEDC_CONF_REG) & 0x80000023UL) == 0x80000020UL);
    assert((reg_value(MAIA_ESP32P4_LEDC_TIMER0_CONF_REG) & 0x7FFFFFUL) ==
           (10UL | (4000UL << 5U)));
    assert((reg_value(MAIA_ESP32P4_LEDC_TIMER1_CONF_REG) & 0x7FFFFFUL) ==
           (1UL | (427UL << 5U)));
    assert((reg_value(MAIA_ESP32P4_LEDC_CH0_CONF0_REG) & 0xFUL) == 5U);
    assert(reg_value(MAIA_ESP32P4_LEDC_CH0_DUTY_REG) == (1UL << 4U));
    assert(reg_value(MAIA_ESP32P4_GPIO_FUNC_OUT_SEL_REG(36U)) ==
           MAIA_ESP32P4_SIG_LEDC_LS_OUT0_IDX);
    assert(reg_value(MAIA_ESP32P4_LEDC_CH1_CONF0_REG) == 0x25U);
    assert(reg_value(MAIA_ESP32P4_LEDC_CH1_DUTY_REG) == 0x1234U);
    assert(maia_tab5_camera_mclk_start() == 0);

    assert(maia_tab5_camera_mclk_stop() == 0);
    assert((reg_value(MAIA_ESP32P4_HP_CLKRST_PERI_CLK_CTRL22_REG) & 7U) == 4U);
    assert((reg_value(MAIA_ESP32P4_LEDC_CONF_REG) & 0x80000023UL) == 0x80000022UL);
    assert((reg_value(MAIA_ESP32P4_LEDC_TIMER0_CONF_REG) & 0x7FFFFFUL) ==
           (10UL | (2000UL << 5U)));
    assert(reg_value(MAIA_ESP32P4_LEDC_TIMER1_CONF_REG) == 0U);
    assert((reg_value(MAIA_ESP32P4_LEDC_CH0_CONF0_REG) & 4U) == 0U);
    assert(reg_value(MAIA_ESP32P4_GPIO_FUNC_OUT_SEL_REG(36U)) == 256U);
    assert(maia_tab5_camera_mclk_stop() == 0);

    reset_fixture();
    *maia_camera_clock_test_mmio(MAIA_ESP32P4_HP_CLKRST_SOC_CLK_CTRL3_REG) = 1U;
    *maia_camera_clock_test_mmio(MAIA_ESP32P4_HP_CLKRST_HP_RST_EN1_REG) = 1UL << 29U;
    assert(maia_tab5_camera_mclk_start() == -1);
    assert(reg_value(MAIA_ESP32P4_HP_CLKRST_PERI_CLK_CTRL22_REG) ==
           (0xA5000000UL | (1UL << 2U)));

    return 0;
}
