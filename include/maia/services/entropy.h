#ifndef MAIA_SERVICES_ENTROPY_H
#define MAIA_SERVICES_ENTROPY_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Raw bytes collected once at boot: 192 entropy + 64 nonce for CTR_DRBG. */
#define MAIA_ENTROPY_SEED_BYTES 256U
#define MAIA_ENTROPY_SEED_ENTROPY_BYTES 192U
#define MAIA_ENTROPY_SEED_NONCE_BYTES 64U

typedef enum maia_entropy_result {
    MAIA_ENTROPY_OK = 0,
    MAIA_ENTROPY_INVALID = -1,   /* Bad argument or source descriptor. */
    MAIA_ENTROPY_NOT_READY = -2, /* Not seeded yet. */
    MAIA_ENTROPY_PERM = -3,      /* Wrong context (see each function). */
    MAIA_ENTROPY_ALREADY = -4,   /* Seed already attempted this boot. */
    MAIA_ENTROPY_SOURCE = -5,    /* Hardware source reported failure. */
    MAIA_ENTROPY_HEALTH = -6,    /* Raw seed failed the stuck/repeat checks. */
    MAIA_ENTROPY_DRBG = -7,      /* CTR_DRBG seed/generate failed. */
    MAIA_ENTROPY_FAILED = -8     /* Sticky failure; reboot required. */
} maia_entropy_result_t;

typedef enum maia_entropy_state {
    MAIA_ENTROPY_STATE_UNSEEDED = 0,
    MAIA_ENTROPY_STATE_READY = 1,
    MAIA_ENTROPY_STATE_FAILED = 2
} maia_entropy_state_t;

/*
 * Board-provided raw entropy source. collect() fills exactly len bytes
 * (1 <= len <= max_chunk) and returns 0, or a nonzero source error and leaves
 * buf unspecified. It is called only from maia_entropy_seed().
 */
typedef struct maia_entropy_source {
    int (*collect)(void *context, uint8_t *buf, size_t len);
    void *context;
    size_t max_chunk;
} maia_entropy_source_t;

typedef struct maia_entropy_seed_report {
    uint32_t chunks;       /* collect() calls that returned 0. */
    int32_t source_error;  /* Last nonzero collect() result, else 0. */
    int32_t drbg_error;    /* Mbed TLS error code, else 0. */
} maia_entropy_seed_report_t;

/**
 * Seed the system CTR_DRBG (Mbed TLS, AES-256 with derivation function) from
 * MAIA_ENTROPY_SEED_BYTES raw bytes of @p source, then wipe the raw seed.
 *
 * Boot-only: must run before the scheduler starts (no current task), from a
 * single hart, after the board has quiesced every other user of the source's
 * hardware. Called at most once per boot; any failure latches FAILED so
 * consumers fail closed. Each collected chunk must not be all one byte value
 * and must differ from the previous chunk; this is a stuck-source check, not
 * an entropy estimate. There is no runtime reseed source: once the DRBG's
 * reseed interval (INT_MAX requests) is exhausted, generation fails closed.
 * @p report may be NULL.
 */
maia_entropy_result_t maia_entropy_seed(const maia_entropy_source_t *source,
                                        maia_entropy_seed_report_t *report);

/**
 * Fill @p buf with @p len bytes from the seeded CTR_DRBG. len 0 is a no-op.
 * On any non-OK result @p buf is zeroed. A generate failure latches FAILED.
 *
 * Task context only (blocks on a kernel mutex); never from an ISR or idle.
 * Before the scheduler starts it is also allowed from the single boot hart.
 */
maia_entropy_result_t maia_entropy_get_bytes(void *buf, size_t len);

/**
 * Mbed TLS f_rng adapter over maia_entropy_get_bytes() for TLS contexts;
 * @p context is ignored. Returns 0, or MBEDTLS_ERR_CTR_DRBG_ENTROPY_SOURCE_FAILED
 * (-0x0034). Same context rules as maia_entropy_get_bytes().
 */
int maia_entropy_mbedtls_rng(void *context, unsigned char *buf, size_t len);

/** Current state; callable from any context. */
maia_entropy_state_t maia_entropy_state(void);

#ifdef __cplusplus
}
#endif

#endif
