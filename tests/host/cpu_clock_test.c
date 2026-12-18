#include <maia/soc/esp32p4_cpu_clock.h>

#include <stdio.h>

static int failures;

static void expect(const char *name, maia_cpu_clock_result_t got, maia_cpu_clock_result_t want) {
    if (got != want) {
        printf("FAIL %s: got %d want %d\n", name, (int)got, (int)want);
        ++failures;
    }
}

int main(void) {
    const uint32_t cpll = 1U;
    const uint32_t boot_ctrl0 = 3U << 5U;            /* CPU = CPLL / 4 */
    const uint32_t fast_ctrl0 = 0U;                  /* CPU = CPLL / 1 */
    const uint32_t boot_ctrl1 = 0U;                  /* MEM /1, SYS /1 */
    const uint32_t fast_ctrl1 = 1U;                  /* MEM /2, SYS /1 */
    const uint32_t boot_ctrl2 = 0U;                  /* APB /1 */
    const uint32_t fast_ctrl2 = 1U << 16U;           /* APB /2 */

    expect("boot 90", maia_esp32p4_cpu_clock_classify(cpll, boot_ctrl0, boot_ctrl1, boot_ctrl2),
           MAIA_CPU_CLOCK_OK);
    expect("denominator ignored",
           maia_esp32p4_cpu_clock_classify(cpll | (0x7CU << 2U), boot_ctrl0 | (5U << 21U),
                                           boot_ctrl1 | (3U << 16U), boot_ctrl2),
           MAIA_CPU_CLOCK_OK);
    expect("already 360",
           maia_esp32p4_cpu_clock_classify(cpll, fast_ctrl0, fast_ctrl1, fast_ctrl2),
           MAIA_CPU_CLOCK_ALREADY);
    expect("xtal source",
           maia_esp32p4_cpu_clock_classify(0U, boot_ctrl0, boot_ctrl1, boot_ctrl2),
           MAIA_CPU_CLOCK_UNEXPECTED);
    expect("rc_fast source",
           maia_esp32p4_cpu_clock_classify(2U, boot_ctrl0, boot_ctrl1, boot_ctrl2),
           MAIA_CPU_CLOCK_UNEXPECTED);
    expect("cpu numerator",
           maia_esp32p4_cpu_clock_classify(cpll, boot_ctrl0 | (1U << 13U), boot_ctrl1, boot_ctrl2),
           MAIA_CPU_CLOCK_UNEXPECTED);
    expect("apb numerator",
           maia_esp32p4_cpu_clock_classify(cpll, boot_ctrl0, boot_ctrl1, boot_ctrl2 | (1U << 24U)),
           MAIA_CPU_CLOCK_UNEXPECTED);
    expect("cpu 180 profile",
           maia_esp32p4_cpu_clock_classify(cpll, 1U << 5U, boot_ctrl1, fast_ctrl2),
           MAIA_CPU_CLOCK_UNEXPECTED);
    expect("sys divider",
           maia_esp32p4_cpu_clock_classify(cpll, boot_ctrl0, boot_ctrl1 | (1U << 24U), boot_ctrl2),
           MAIA_CPU_CLOCK_UNEXPECTED);
    expect("mem divider only",
           maia_esp32p4_cpu_clock_classify(cpll, boot_ctrl0, fast_ctrl1, boot_ctrl2),
           MAIA_CPU_CLOCK_UNEXPECTED);

    if (failures != 0) {
        return 1;
    }
    puts("cpu_clock_test: all checks passed");
    return 0;
}
