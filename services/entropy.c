/*
 * Original MaiaRTOS (MIT). System CSPRNG: Mbed TLS CTR_DRBG (AES-256 with
 * derivation function) seeded once at boot from a board raw entropy source.
 */
#include <maia/services/entropy.h>
#include <maia/kernel.h>

#include <limits.h>
#include <string.h>

#include <mbedtls/ctr_drbg.h>
#include <mbedtls/platform_util.h>

#define MIN_CHUNK 16U

static const unsigned char k_personalization[] = "MaiaRTOS entropy service v1";

static mbedtls_ctr_drbg_context g_drbg;
static maia_mutex_t g_lock;
static uint32_t g_state;
static uint32_t g_seed_attempted;

/*
 * The raw seed lives on the boot stack while seeding; afterwards the pool is
 * left empty, so any DRBG reseed request fails closed.
 */
typedef struct seed_pool {
    uint8_t *bytes;
    size_t len;
    size_t offset;
} seed_pool_t;
static seed_pool_t g_pool;

static uint32_t load_state(void) {
    return __atomic_load_n(&g_state, __ATOMIC_ACQUIRE);
}

static void store_state(uint32_t state) {
    __atomic_store_n(&g_state, state, __ATOMIC_RELEASE);
}

/* Hands each raw seed byte to the DRBG exactly once; any later reseed fails. */
static int seed_feed(void *context, unsigned char *out, size_t len) {
    seed_pool_t *pool = (seed_pool_t *)context;
    if (pool->bytes == NULL || len > pool->len - pool->offset)
        return MBEDTLS_ERR_CTR_DRBG_ENTROPY_SOURCE_FAILED;
    memcpy(out, pool->bytes + pool->offset, len);
    mbedtls_platform_zeroize(pool->bytes + pool->offset, len);
    pool->offset += len;
    return 0;
}

static int chunk_healthy(const uint8_t *chunk, size_t len,
                         const uint8_t *previous, size_t previous_len) {
    size_t i = 1U;
    while (i < len && chunk[i] == chunk[0]) ++i;
    if (i == len) return 0;
    return !(previous != NULL && previous_len == len &&
             memcmp(chunk, previous, len) == 0);
}

static maia_entropy_result_t collect_seed(const maia_entropy_source_t *source,
                                          uint8_t *seed,
                                          maia_entropy_seed_report_t *report) {
    size_t offset = 0U;
    size_t previous_len = 0U;
    while (offset < MAIA_ENTROPY_SEED_BYTES) {
        size_t len = MAIA_ENTROPY_SEED_BYTES - offset;
        if (len > source->max_chunk) len = source->max_chunk;
        int error = source->collect(source->context, seed + offset, len);
        if (error != 0) {
            report->source_error = error;
            return MAIA_ENTROPY_SOURCE;
        }
        ++report->chunks;
        const uint8_t *previous = previous_len ? seed + offset - previous_len : NULL;
        if (!chunk_healthy(seed + offset, len, previous, previous_len))
            return MAIA_ENTROPY_HEALTH;
        previous_len = len;
        offset += len;
    }
    return MAIA_ENTROPY_OK;
}

maia_entropy_result_t maia_entropy_seed(const maia_entropy_source_t *source,
                                        maia_entropy_seed_report_t *report) {
    maia_entropy_seed_report_t local = {0U, 0, 0};
    if (report == NULL) report = &local;
    *report = local;
    if (maia_sched_started()) return MAIA_ENTROPY_PERM;
    if (source == NULL || source->collect == NULL || source->max_chunk < MIN_CHUNK)
        return MAIA_ENTROPY_INVALID;
    if (g_seed_attempted) return MAIA_ENTROPY_ALREADY;
    g_seed_attempted = 1U;

    uint8_t seed[MAIA_ENTROPY_SEED_BYTES];
    maia_entropy_result_t result = collect_seed(source, seed, report);
    if (result == MAIA_ENTROPY_OK) {
        mbedtls_ctr_drbg_init(&g_drbg);
        mbedtls_ctr_drbg_set_entropy_len(&g_drbg, MAIA_ENTROPY_SEED_ENTROPY_BYTES);
        g_pool.bytes = seed;
        g_pool.len = sizeof(seed);
        g_pool.offset = 0U;
        int error = mbedtls_ctr_drbg_set_nonce_len(&g_drbg, MAIA_ENTROPY_SEED_NONCE_BYTES);
        if (error == 0)
            error = mbedtls_ctr_drbg_seed(&g_drbg, seed_feed, &g_pool, k_personalization,
                                          sizeof(k_personalization) - 1U);
        if (error == 0 && g_pool.offset != g_pool.len)
            error = MBEDTLS_ERR_CTR_DRBG_ENTROPY_SOURCE_FAILED;
        g_pool.bytes = NULL;
        g_pool.len = 0U;
        g_pool.offset = 0U;
        if (error != 0) {
            report->drbg_error = error;
            mbedtls_ctr_drbg_free(&g_drbg);
            result = MAIA_ENTROPY_DRBG;
        } else {
            mbedtls_ctr_drbg_set_reseed_interval(&g_drbg, INT_MAX);
            if (maia_mutex_init(&g_lock) != MAIA_OK) {
                mbedtls_ctr_drbg_free(&g_drbg);
                result = MAIA_ENTROPY_FAILED;
            }
        }
    }
    mbedtls_platform_zeroize(seed, sizeof(seed));
    store_state(result == MAIA_ENTROPY_OK ? MAIA_ENTROPY_STATE_READY
                                          : MAIA_ENTROPY_STATE_FAILED);
    return result;
}

maia_entropy_result_t maia_entropy_get_bytes(void *buf, size_t len) {
    if (len == 0U) return MAIA_ENTROPY_OK;
    if (buf == NULL) return MAIA_ENTROPY_INVALID;
    uint32_t state = load_state();
    if (state != MAIA_ENTROPY_STATE_READY) {
        memset(buf, 0, len);
        return state == MAIA_ENTROPY_STATE_FAILED ? MAIA_ENTROPY_FAILED
                                                  : MAIA_ENTROPY_NOT_READY;
    }
    maia_task_id_t task = maia_task_current_id();
    if (task >= 0) {
        if (maia_mutex_lock(&g_lock, MAIA_TASK_WAIT_FOREVER) != MAIA_OK) {
            memset(buf, 0, len);
            return MAIA_ENTROPY_PERM;
        }
    } else if (maia_sched_started()) {
        memset(buf, 0, len);
        return MAIA_ENTROPY_PERM;
    }

    maia_entropy_result_t result = MAIA_ENTROPY_OK;
    if (load_state() != MAIA_ENTROPY_STATE_READY) {
        result = MAIA_ENTROPY_FAILED;
    } else {
        uint8_t *out = (uint8_t *)buf;
        size_t remaining = len;
        while (remaining > 0U) {
            size_t chunk = remaining < MBEDTLS_CTR_DRBG_MAX_REQUEST
                               ? remaining : MBEDTLS_CTR_DRBG_MAX_REQUEST;
            if (mbedtls_ctr_drbg_random(&g_drbg, out, chunk) != 0) {
                store_state(MAIA_ENTROPY_STATE_FAILED);
                result = MAIA_ENTROPY_FAILED;
                break;
            }
            out += chunk;
            remaining -= chunk;
        }
    }
    if (task >= 0) (void)maia_mutex_unlock(&g_lock, task);
    if (result != MAIA_ENTROPY_OK) memset(buf, 0, len);
    return result;
}

int maia_entropy_mbedtls_rng(void *context, unsigned char *buf, size_t len) {
    (void)context;
    return maia_entropy_get_bytes(buf, len) == MAIA_ENTROPY_OK
               ? 0 : MBEDTLS_ERR_CTR_DRBG_ENTROPY_SOURCE_FAILED;
}

maia_entropy_state_t maia_entropy_state(void) {
    return (maia_entropy_state_t)load_state();
}

#ifdef MAIA_ENTROPY_SERVICE_TEST
void maia_entropy_test_reset(void) {
    if (g_seed_attempted) mbedtls_ctr_drbg_free(&g_drbg);
    g_seed_attempted = 0U;
    store_state(MAIA_ENTROPY_STATE_UNSEEDED);
}

void maia_entropy_test_set_reseed_interval(int interval) {
    mbedtls_ctr_drbg_set_reseed_interval(&g_drbg, interval);
}
#endif
