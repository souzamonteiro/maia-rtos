#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdint.h>
static uint32_t read_reg(uintptr_t address);
#define MAIA_MMIO32(address) read_reg(address)
#include "media_clock_snapshot.h"

static uint32_t clock_bits, rst0, rst1, force_bits;
static uint32_t read_reg(uintptr_t address) {
    switch (address - MAIA_ESP32P4_HP_SYS_CLKRST_BASE) {
    case 0x18: return clock_bits;
    case 0xc0: return rst0;
    case 0xc4: return rst1;
    case 0xcc: return force_bits;
    default: assert(0); return 0;
    }
}
int main(void) {
    static const unsigned clock_bit[] = {8, 6, 9};
    for (unsigned i = 0; i < 3; ++i) {
        clock_bits = 1U << clock_bit[i];
        rst0 = i < 2 ? 1U << (30 + i) : 0;
        rst1 = i == 2;
        force_bits = 1U << (15 + i);
        maia_media_clocks_t m = maia_media_clocks();
        assert(m.clock == (1U << i) && m.reset == m.clock && m.force == m.clock);
    }
    clock_bits = ~0x340U;
    rst0 = 0x3fffffffU;
    rst1 = ~1U;
    force_bits = ~(7U << 15);
    maia_media_clocks_t m = maia_media_clocks();
    assert(!m.clock && !m.reset && !m.force);
}
