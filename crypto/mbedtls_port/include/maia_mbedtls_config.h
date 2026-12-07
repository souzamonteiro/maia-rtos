/*
 * MaiaRTOS Mbed TLS 3.6 configuration (MBEDTLS_CONFIG_FILE).
 *
 * Only the modules needed by the entropy service's CTR_DRBG are enabled. No
 * platform entropy, threading, file system, time or network adapters: the
 * DRBG is seeded through an explicit callback and serialized by its owner.
 */
#ifndef MAIA_MBEDTLS_CONFIG_H
#define MAIA_MBEDTLS_CONFIG_H

#define MBEDTLS_NO_PLATFORM_ENTROPY

#define MBEDTLS_AES_C
#define MBEDTLS_AES_ROM_TABLES
#define MBEDTLS_CTR_DRBG_C

#ifdef MAIA_MBEDTLS_SELF_TEST
#define MBEDTLS_SELF_TEST
#endif

#endif
