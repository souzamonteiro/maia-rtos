#ifndef MAIA_HELIX_HOST_ASSEMBLY_COMPAT_H
#define MAIA_HELIX_HOST_ASSEMBLY_COMPAT_H

#include <stdint.h>

typedef int64_t Word64;

static inline int MULSHIFT32(int x, int y) {
    return (int)(((int64_t)x * y) >> 32);
}

static inline int FASTABS(int x) {
    int sign = x >> 31;
    return (x ^ sign) - sign;
}

static inline int CLZ(int x) {
    return x == 0 ? 32 : __builtin_clz((uint32_t)x);
}

static inline Word64 MADD64(Word64 sum, int x, int y) {
    return sum + (Word64)x * y;
}

static inline Word64 SAR64(Word64 value, int shift) {
    return value >> shift;
}

#define _ASSEMBLY_H

#endif
