/* RAM-loaded, core0-only SC2356 standby qualification; no CSI/ISP/streaming. */
#include <maia/arch/irq.h>
#include <maia/boards/tab5_camera.h>
#include <maia/console.h>
#include <maia/kernel.h>
#include <maia/services/i2c_bus.h>
#include <maia/soc/esp32p4_boot_i2c.h>

void maia_soc_systimer_init(uint32_t tick_hz);
void maia_display_putc(char c) { (void)c; }
void maia_display_refresh_dma_if_needed(void) {}

static maia_esp32p4_boot_i2c_t g_boot_i2c;
static maia_i2c_bus_t g_i2c_bus;
static uint8_t g_task_stack[4096] __attribute__((aligned(16)));

static void print_u32(uint32_t value) {
    char digits[10];
    unsigned count = 0U;
    do {
        digits[count++] = (char)('0' + value % 10U);
        value /= 10U;
    } while (value != 0U);
    while (count != 0U) maia_console_putc(digits[--count]);
}

static void print_hex16(uint16_t value) {
    static const char digits[] = "0123456789ABCDEF";
    maia_console_puts("0x");
    for (int shift = 12; shift >= 0; shift -= 4) {
        maia_console_putc(digits[(value >> (unsigned)shift) & 0x0FU]);
    }
}

static void delay_ms(uint32_t milliseconds) {
    maia_task_delay_ticks(milliseconds);
}

static void camera_standby_task(void *arg) {
    (void)arg;
    maia_tab5_camera_standby_report_t report;
    maia_tab5_camera_standby_result_t result =
        maia_tab5_camera_standby_test(delay_ms, &report);
    maia_console_puts("CAMERA_STANDBY result=");
    print_u32((uint32_t)(-(int32_t)result));
    maia_console_puts(" stage=");
    print_u32((uint32_t)report.stage);
    maia_console_puts(" id=");
    print_hex16(report.chip_id);
    maia_console_puts(" writes=");
    print_u32(report.writes_completed);
    maia_console_puts(" bus_error=");
    print_u32((uint32_t)(-(int32_t)report.bus_error));
    if (report.mismatch_register != 0U) {
        maia_console_puts(" reg=");
        print_hex16(report.mismatch_register);
        maia_console_puts(" expected=");
        print_u32(report.expected);
        maia_console_puts(" observed=");
        print_u32(report.observed);
    }
    maia_console_puts("\n");
    maia_console_puts(result == MAIA_TAB5_CAMERA_STANDBY_OK
                          ? "MAIA_CAMERA_STANDBY_PASS\n"
                          : "MAIA_CAMERA_STANDBY_FAIL\n");
    maia_console_flush();
}

static void setup_fail(const char *reason, int32_t code) {
    maia_console_puts("MAIA_CAMERA_STANDBY_SETUP_FAIL reason=");
    maia_console_puts(reason);
    maia_console_puts(" code=");
    print_u32((uint32_t)(-code));
    maia_console_puts("\n");
    maia_console_flush();
    for (;;) __asm__ volatile("wfi");
}

void maia_boot_main(void) {
    maia_console_puts(
        "MAIA_CAMERA_STANDBY_PROBE core=0 RAM GPIO31= SDA GPIO32=SCL "
        "no_GPIO36 no_expander_write no_CSI_ISP\n");
    maia_status_t status = maia_sched_init();
    if (status != MAIA_OK) setup_fail("scheduler-init", (int32_t)status);

    uintptr_t irq_state = maia_arch_irq_save();
    maia_i2c_result_t result =
        maia_esp32p4_boot_i2c_prepare(&g_boot_i2c, 31U, 32U);
    if (result == MAIA_I2C_OK) {
        maia_status_t status =
            maia_i2c_bus_init(&g_i2c_bus, &g_boot_i2c.lines);
        if (status != MAIA_OK) {
            result = status == MAIA_ERR_BUSY || status == MAIA_ERR_PERM
                         ? MAIA_I2C_BUSY
                         : MAIA_I2C_INVALID;
        }
    }
    maia_arch_irq_restore(irq_state);
    if (result != MAIA_I2C_OK) {
        setup_fail("i2c-prepare", (int32_t)result);
    }
    maia_tab5_camera_bind(&g_i2c_bus);

    status = maia_task_create("camera-standby", camera_standby_task, NULL,
                              MAIA_PRIO_NORMAL, g_task_stack,
                              sizeof(g_task_stack), NULL);
    if (status != MAIA_OK) setup_fail("task-create", (int32_t)status);
    maia_soc_systimer_init(1000U);
    maia_console_flush();
    maia_sched_start();
    setup_fail("scheduler-returned", MAIA_ERR_BUSY);
}
