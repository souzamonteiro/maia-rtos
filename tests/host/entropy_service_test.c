/* Host test for services/entropy.c with the vendored Mbed TLS CTR_DRBG. */
#include <maia/kernel.h>
#include <maia/services/entropy.h>

#include <mbedtls/aes.h>
#include <mbedtls/ctr_drbg.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void maia_entropy_test_reset(void);
void maia_entropy_test_set_reseed_interval(int interval);

static int g_started;
static maia_task_id_t g_task = -1;
static maia_status_t g_lock_result = MAIA_OK;
static unsigned g_locks;
static unsigned g_unlocks;

int maia_sched_started(void) { return g_started; }
maia_task_id_t maia_task_current_id(void) { return g_task; }
maia_status_t maia_mutex_init(maia_mutex_t *mtx) {
    memset(mtx, 0, sizeof(*mtx));
    return MAIA_OK;
}
maia_status_t maia_mutex_lock(maia_mutex_t *mtx, uint32_t timeout_ticks) {
    (void)mtx;
    if (timeout_ticks != MAIA_TASK_WAIT_FOREVER) return MAIA_ERR_INVALID;
    if (g_lock_result == MAIA_OK) ++g_locks;
    return g_lock_result;
}
maia_status_t maia_mutex_unlock(maia_mutex_t *mtx, int32_t task_id) {
    (void)mtx;
    if (task_id != g_task) return MAIA_ERR_PERM;
    ++g_unlocks;
    return MAIA_OK;
}

static int g_failures;
#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) {                                                     \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            ++g_failures;                                                  \
        }                                                                  \
    } while (0)

typedef enum { SRC_COUNTER, SRC_STUCK, SRC_REPEAT, SRC_FAIL_SECOND } source_mode_t;
typedef struct {
    source_mode_t mode;
    unsigned calls;
    uint8_t emitted[MAIA_ENTROPY_SEED_BYTES];
    size_t emitted_len;
} fake_source_t;

static int fake_collect(void *context, uint8_t *buf, size_t len) {
    fake_source_t *s = (fake_source_t *)context;
    ++s->calls;
    if (s->mode == SRC_FAIL_SECOND && s->calls == 2U) return -3;
    for (size_t i = 0; i < len; ++i) {
        switch (s->mode) {
        case SRC_STUCK: buf[i] = 0x5A; break;
        case SRC_REPEAT: buf[i] = (uint8_t)(i * 7U + 1U); break;
        default: buf[i] = (uint8_t)((s->emitted_len + i) * 131U + 17U); break;
        }
    }
    memcpy(s->emitted + s->emitted_len, buf, len);
    s->emitted_len += len;
    return 0;
}

static const uint8_t *g_ref_seed;
static size_t g_ref_offset;
static int ref_feed(void *context, unsigned char *out, size_t len) {
    (void)context;
    memcpy(out, g_ref_seed + g_ref_offset, len);
    g_ref_offset += len;
    return 0;
}

static void reference_drbg(mbedtls_ctr_drbg_context *ref, const uint8_t *seed) {
    static const unsigned char pers[] = "MaiaRTOS entropy service v1";
    g_ref_seed = seed;
    g_ref_offset = 0;
    mbedtls_ctr_drbg_init(ref);
    mbedtls_ctr_drbg_set_entropy_len(ref, MAIA_ENTROPY_SEED_ENTROPY_BYTES);
    CHECK(mbedtls_ctr_drbg_set_nonce_len(ref, MAIA_ENTROPY_SEED_NONCE_BYTES) == 0);
    CHECK(mbedtls_ctr_drbg_seed(ref, ref_feed, NULL, pers, sizeof(pers) - 1U) == 0);
    CHECK(g_ref_offset == MAIA_ENTROPY_SEED_BYTES);
}

static void reset(void) {
    maia_entropy_test_reset();
    g_started = 0;
    g_task = -1;
    g_lock_result = MAIA_OK;
    g_locks = g_unlocks = 0;
}

static int all_zero(const uint8_t *p, size_t n) {
    for (size_t i = 0; i < n; ++i)
        if (p[i] != 0U) return 0;
    return 1;
}

static void test_success_matches_reference(void) {
    reset();
    uint8_t out[16];
    memset(out, 0xAA, sizeof(out));
    CHECK(maia_entropy_get_bytes(out, sizeof(out)) == MAIA_ENTROPY_NOT_READY);
    CHECK(all_zero(out, sizeof(out)));
    CHECK(maia_entropy_mbedtls_rng(NULL, out, sizeof(out)) == -0x0034);

    fake_source_t src = {SRC_COUNTER, 0, {0}, 0};
    maia_entropy_source_t source = {fake_collect, &src, 64U};
    maia_entropy_seed_report_t report;
    g_started = 1;
    CHECK(maia_entropy_seed(&source, &report) == MAIA_ENTROPY_PERM);
    CHECK(src.calls == 0U);
    g_started = 0;
    CHECK(maia_entropy_seed(&source, &report) == MAIA_ENTROPY_OK);
    CHECK(report.chunks == 4U && report.source_error == 0 && report.drbg_error == 0);
    CHECK(src.emitted_len == MAIA_ENTROPY_SEED_BYTES);
    CHECK(maia_entropy_state() == MAIA_ENTROPY_STATE_READY);
    CHECK(maia_entropy_seed(&source, &report) == MAIA_ENTROPY_ALREADY);
    CHECK(src.calls == 4U);

    mbedtls_ctr_drbg_context ref;
    reference_drbg(&ref, src.emitted);

    /* Boot path before the scheduler: no lock. */
    uint8_t expect[2500];
    uint8_t got[2500];
    CHECK(maia_entropy_get_bytes(got, 32U) == MAIA_ENTROPY_OK);
    CHECK(mbedtls_ctr_drbg_random(&ref, expect, 32U) == 0);
    CHECK(memcmp(got, expect, 32U) == 0);
    CHECK(g_locks == 0U);

    /* Task path: >1024 bytes is split into DRBG-sized requests under the lock. */
    g_started = 1;
    g_task = 3;
    CHECK(maia_entropy_get_bytes(got, sizeof(got)) == MAIA_ENTROPY_OK);
    CHECK(mbedtls_ctr_drbg_random(&ref, expect, 1024U) == 0);
    CHECK(mbedtls_ctr_drbg_random(&ref, expect + 1024, 1024U) == 0);
    CHECK(mbedtls_ctr_drbg_random(&ref, expect + 2048, 452U) == 0);
    CHECK(memcmp(got, expect, sizeof(got)) == 0);
    CHECK(g_locks == 1U && g_unlocks == 1U);
    CHECK(maia_entropy_mbedtls_rng(NULL, got, 48U) == 0);
    CHECK(mbedtls_ctr_drbg_random(&ref, expect, 48U) == 0);
    CHECK(memcmp(got, expect, 48U) == 0);
    CHECK(maia_entropy_get_bytes(got, 0U) == MAIA_ENTROPY_OK);
    CHECK(maia_entropy_get_bytes(NULL, 4U) == MAIA_ENTROPY_INVALID);

    /* Idle/ISR-like caller on a running system, and a failed lock. */
    g_task = -1;
    memset(got, 0xAA, 16U);
    CHECK(maia_entropy_get_bytes(got, 16U) == MAIA_ENTROPY_PERM);
    CHECK(all_zero(got, 16U));
    g_task = 2;
    g_lock_result = MAIA_ERR_PERM;
    memset(got, 0xAA, 16U);
    CHECK(maia_entropy_get_bytes(got, 16U) == MAIA_ENTROPY_PERM);
    CHECK(all_zero(got, 16U));
    g_lock_result = MAIA_OK;

    /* No runtime reseed source: interval exhaustion fails closed, stickily. */
    maia_entropy_test_set_reseed_interval(2);
    unsigned ok = 0U;
    maia_entropy_result_t r = MAIA_ENTROPY_OK;
    while (ok < 10U && (r = maia_entropy_get_bytes(got, 16U)) == MAIA_ENTROPY_OK) ++ok;
    CHECK(r == MAIA_ENTROPY_FAILED);
    CHECK(all_zero(got, 16U));
    CHECK(maia_entropy_state() == MAIA_ENTROPY_STATE_FAILED);
    CHECK(maia_entropy_get_bytes(got, 16U) == MAIA_ENTROPY_FAILED);
    CHECK(maia_entropy_mbedtls_rng(NULL, got, 16U) == -0x0034);
    CHECK(g_locks == g_unlocks);
    mbedtls_ctr_drbg_free(&ref);
}

static void expect_seed_failure(source_mode_t mode, size_t max_chunk,
                                maia_entropy_result_t expected, unsigned calls) {
    reset();
    fake_source_t src = {mode, 0, {0}, 0};
    maia_entropy_source_t source = {fake_collect, &src, max_chunk};
    maia_entropy_seed_report_t report;
    CHECK(maia_entropy_seed(&source, &report) == expected);
    if (expected == MAIA_ENTROPY_SOURCE) CHECK(report.source_error == -3);
    CHECK(src.calls == calls);
    CHECK(maia_entropy_state() == MAIA_ENTROPY_STATE_FAILED);
    CHECK(maia_entropy_seed(&source, &report) == MAIA_ENTROPY_ALREADY);
    uint8_t out[8];
    memset(out, 0xAA, sizeof(out));
    CHECK(maia_entropy_get_bytes(out, sizeof(out)) == MAIA_ENTROPY_FAILED);
    CHECK(all_zero(out, sizeof(out)));
}

static void test_rejections(void) {
    reset();
    maia_entropy_source_t bad = {fake_collect, NULL, 15U};
    CHECK(maia_entropy_seed(NULL, NULL) == MAIA_ENTROPY_INVALID);
    CHECK(maia_entropy_seed(&bad, NULL) == MAIA_ENTROPY_INVALID);
    bad.collect = NULL;
    bad.max_chunk = 64U;
    CHECK(maia_entropy_seed(&bad, NULL) == MAIA_ENTROPY_INVALID);
    CHECK(maia_entropy_state() == MAIA_ENTROPY_STATE_UNSEEDED);

    expect_seed_failure(SRC_FAIL_SECOND, 64U, MAIA_ENTROPY_SOURCE, 2U);
    expect_seed_failure(SRC_STUCK, 64U, MAIA_ENTROPY_HEALTH, 1U);
    expect_seed_failure(SRC_REPEAT, 64U, MAIA_ENTROPY_HEALTH, 2U);
}

int main(void) {
    CHECK(mbedtls_aes_self_test(0) == 0);
    CHECK(mbedtls_ctr_drbg_self_test(0) == 0);
    test_success_matches_reference();
    test_rejections();
    if (g_failures != 0) {
        fprintf(stderr, "entropy_service_test: %d failure(s)\n", g_failures);
        return EXIT_FAILURE;
    }
    puts("entropy_service_test: PASS");
    return EXIT_SUCCESS;
}
