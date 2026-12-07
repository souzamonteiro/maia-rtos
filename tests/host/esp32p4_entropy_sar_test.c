#include <maia/soc/esp32p4_entropy.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                    \
        }                                                               \
    } while (0)

#define ANA_CTRL0 0x50124000U
#define ANA_CONF1 0x5012401CU
#define ANA_CONF2 0x50124020U
#define PMU_RF_PWC 0x5011515CU
#define LP_CLK 0x50120000U
#define ADC_CTRL2 0x500DE004U
#define ADC_PATT 0x500DE018U
#define ADC_RAW 0x500DE054U
#define WDEV 0x501101A4U

static const uintptr_t k_tracked[] = {
    0x500E601CU, 0x500E60A0U, LP_CLK, PMU_RF_PWC, 0x50127010U,
    ANA_CONF1, ANA_CONF2, 0x500DE000U, ADC_CTRL2, ADC_PATT,
};
#define TRACKED (sizeof k_tracked / sizeof k_tracked[0])

static struct {
    uintptr_t address[64];
    uint32_t value[64];
    unsigned count;
    uint8_t sar[16];
    uint32_t ctrl0;
    uint32_t cycles;
    uint32_t lcg;
    unsigned writes;
    int busy, never_done, sar_ignores_writes, patt_sticks, patt_written;
    int depth;
} g;

static uint32_t *slot(uintptr_t address) {
    for (unsigned i = 0; i < g.count; ++i)
        if (g.address[i] == address) return &g.value[i];
    CHECK(g.count < 64U);
    g.address[g.count] = address;
    g.value[g.count] = 0U;
    return &g.value[g.count++];
}

static uint32_t peek(uintptr_t address) { return *slot(address); }

static void reset(void) {
    memset(&g, 0, sizeof g);
    /* Non-trivial initial values so restoration is observable. */
    *slot(0x500E601CU) = 0x00000001U;
    *slot(0x500E60A0U) = 0x00000000U;
    *slot(0x500E60A4U) = 0x00000003U; /* SAR1 divider. */
    *slot(LP_CLK) = 0x08010000U;
    *slot(PMU_RF_PWC) = 0x01000000U;
    *slot(0x50127010U) = 0x00000000U;
    *slot(ANA_CONF1) = 0xAB000000U;
    *slot(ANA_CONF2) = 0xCD000200U;
    *slot(0x500DE000U) = 0x4003C000U;
    *slot(ADC_CTRL2) = 0x0000A1FEU;
    *slot(ADC_PATT) = 0x00FFFFFFU;
    g.sar[0] = 0x00U;
    g.sar[1] = 0x00U;
    g.sar[9] = 0x02U;
    g.lcg = 12345U;
}

static int route_ok(void) {
    return (peek(ANA_CONF2) & 0xFFFFFFU) == 0x80U && (peek(ANA_CONF1) & 0xFFFFFFU) == 0U &&
           (peek(PMU_RF_PWC) & (1U << 27U)) != 0U && (peek(LP_CLK) & (1U << 27U)) != 0U;
}

uintptr_t maia_arch_irq_save(void) { return (uintptr_t)++g.depth; }
void maia_arch_irq_restore(uintptr_t token) {
    CHECK(token == (uintptr_t)g.depth);
    --g.depth;
}
uint32_t maia_arch_core_id(void) { return 0U; }

uint32_t maia_entropy_test_cycles(void) { return g.cycles += 64U; }

uint32_t maia_entropy_test_read(uintptr_t address) {
    if (address == ANA_CTRL0) return g.ctrl0 | (g.busy ? (1U << 25U) : 0U);
    if (address == WDEV) return g.lcg = g.lcg * 1103515245U + 12345U;
    if (address == ADC_RAW)
        return (!g.never_done && (peek(ADC_CTRL2) & (1U << 24U)) != 0U) ? (1U << 31U) : 0U;
    if (address == ANA_CONF1 || address == ANA_CONF2) return peek(address) | 0x5A000000U;
    return peek(address);
}

void maia_entropy_test_write(uintptr_t address, uint32_t value) {
    ++g.writes;
    if (address == ANA_CTRL0) {
        const uint32_t reg = (value >> 8U) & 0xFFU;
        g.ctrl0 = value & 0xFFFFU;
        if ((value & 0xFFU) != 0x69U || reg >= sizeof g.sar || !route_ok()) return;
        if ((value & (1U << 24U)) != 0U) {
            if (!g.sar_ignores_writes) g.sar[reg] = (uint8_t)(value >> 16U);
        } else {
            g.ctrl0 |= (uint32_t)g.sar[reg] << 16U;
        }
        return;
    }
    if (address == ADC_PATT && g.patt_sticks && g.patt_written++) return;
    if (address == ANA_CONF1 || address == ANA_CONF2) value &= 0xFFFFFFU;
    *slot(address) = value;
}

static void snapshot(uint32_t *out) {
    for (unsigned i = 0; i < TRACKED; ++i) out[i] = peek(k_tracked[i]) & (i == 5 || i == 6 ? 0xFFFFFFU : ~0U);
}

static int all_zero(const uint8_t *p, size_t n) {
    for (size_t i = 0; i < n; ++i)
        if (p[i]) return 0;
    return 1;
}

static void check_restored(const uint32_t *before) {
    uint32_t after[TRACKED];
    snapshot(after);
    CHECK(memcmp(before, after, sizeof after) == 0);
    CHECK(g.sar[0] == 0x00U && g.sar[1] == 0x00U && g.sar[9] == 0x02U);
    CHECK(g.depth == 0);
}

static void test_success(void) {
    reset();
    uint32_t before[TRACKED];
    snapshot(before);
    uint8_t out[MAIA_ESP32P4_SAR_ENTROPY_MAX];
    maia_esp32p4_entropy_report_t r;
    CHECK(maia_esp32p4_sar_entropy_fill(out, sizeof out, &r) == MAIA_ESP32P4_ENTROPY_OK);
    CHECK(!all_zero(out, sizeof out));
    CHECK(r.restored == 1U && r.stage == 5U);
    CHECK(r.sar_clk_div == 3U && r.timer_target == 75U);
    CHECK(r.sar_before[2] == 0x02U);
    CHECK(r.sar_active[0] == 0x76U && r.sar_active[1] == 0x08U && r.sar_active[2] == 0x10U);
    CHECK(r.collect_cycles >= sizeof out * 360U * 16U);
    check_restored(before);
}

static void test_invalid(void) {
    reset();
    uint8_t out[MAIA_ESP32P4_SAR_ENTROPY_MAX + 1U];
    CHECK(maia_esp32p4_sar_entropy_fill(NULL, 1, NULL) == MAIA_ESP32P4_ENTROPY_INVALID);
    CHECK(maia_esp32p4_sar_entropy_fill(out, 0, NULL) == MAIA_ESP32P4_ENTROPY_INVALID);
    CHECK(maia_esp32p4_sar_entropy_fill(out, sizeof out, NULL) == MAIA_ESP32P4_ENTROPY_INVALID);
    CHECK(g.writes == 0U && g.depth == 0);
}

static void test_busy(void) {
    reset();
    g.busy = 1;
    uint8_t out[8];
    memset(out, 0xEE, sizeof out);
    CHECK(maia_esp32p4_sar_entropy_fill(out, sizeof out, NULL) == MAIA_ESP32P4_ENTROPY_BUSY);
    CHECK(g.writes == 0U && all_zero(out, sizeof out) && g.depth == 0);
}

static void test_route_unavailable(void) {
    reset();
    g.sar_ignores_writes = 1;
    uint32_t before[TRACKED];
    snapshot(before);
    uint8_t out[16];
    maia_esp32p4_entropy_report_t r;
    CHECK(maia_esp32p4_sar_entropy_fill(out, sizeof out, &r) == MAIA_ESP32P4_ENTROPY_UNAVAILABLE);
    CHECK(all_zero(out, sizeof out) && r.restored == 1U && r.stage == 2U);
    check_restored(before);
}

static void test_conversion_timeout(void) {
    reset();
    g.never_done = 1;
    uint32_t before[TRACKED];
    snapshot(before);
    uint8_t out[16];
    maia_esp32p4_entropy_report_t r;
    CHECK(maia_esp32p4_sar_entropy_fill(out, sizeof out, &r) == MAIA_ESP32P4_ENTROPY_TIMEOUT);
    CHECK(all_zero(out, sizeof out) && r.restored == 1U && r.stage == 3U);
    check_restored(before);
}

/* Runs last: a restore failure is sticky for the process lifetime. */
static void test_restore_failure_is_sticky(void) {
    reset();
    g.patt_sticks = 1;
    uint8_t out[16];
    maia_esp32p4_entropy_report_t r;
    CHECK(maia_esp32p4_sar_entropy_fill(out, sizeof out, &r) == MAIA_ESP32P4_ENTROPY_RESTORE);
    CHECK(all_zero(out, sizeof out) && r.restored == 0U && g.depth == 0);
    reset();
    CHECK(maia_esp32p4_sar_entropy_fill(out, sizeof out, NULL) == MAIA_ESP32P4_ENTROPY_FAULTED);
    CHECK(g.writes == 0U && g.depth == 0);
}

int main(void) {
    test_success();
    test_invalid();
    test_busy();
    test_route_unavailable();
    test_conversion_timeout();
    test_restore_failure_is_sticky();
    puts("esp32p4_entropy_sar_test: PASS");
    return 0;
}
