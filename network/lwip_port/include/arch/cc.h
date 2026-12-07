#ifndef MAIA_LWIP_ARCH_CC_H
#define MAIA_LWIP_ARCH_CC_H

#include <stdint.h>
#include <sys/time.h>

#define LWIP_NO_STDINT_H 0
#define LWIP_NO_STDDEF_H 0
#define LWIP_DONT_PROVIDE_BYTEORDER_FUNCTIONS 1
#define LWIP_ERRNO_STDINCLUDE 1

/* Must not return: lwIP assertion sites assume execution stops. */
__attribute__((noreturn)) void maia_lwip_platform_assert(const char *message);
#define LWIP_PLATFORM_ASSERT(message) maia_lwip_platform_assert(message)

#endif
