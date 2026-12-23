#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdint.h>
#include <string.h>

#define MAIA_PPA_TEST 1
static uint32_t *reg_at(uintptr_t addr);
#define MAIA_MMIO32(a) (*reg_at(a))
#include "ppa_rgb565.c"

static uint32_t hp[64], dma[0xb00/4], ppa[0x104/4];
static unsigned core, locked, synced, cache_fail, launched, fault;
static uint64_t now;
uintptr_t maia_arch_irq_save(void) { assert(!locked); locked = 1; return 8; }
void maia_arch_irq_restore(uintptr_t irq) { assert(irq == 8 && locked); locked = 0; }
uint32_t maia_arch_core_id(void) { return core; }
uint64_t maia_time_us(void) { return now += 1000; }
int maia_psram_window_direct_flush(uint32_t addr, uint32_t length) {
    assert(locked && length && !(addr & 127) && !(length & 127));
    assert((addr & 65535) + length <= 65536);
    synced += length;
    return !cache_fail;
}
int maia_esp32p4_cache_writeback_invalidate(uint32_t addr, uint32_t length) {
    assert(addr + length == 0x4ff10100U);
    if (length == 128) descriptors[1][0] = fault == 3 ? 0xe05a0280 : 0x605a0280;
    return 0;
}
static uint32_t *reg_at(uintptr_t addr) {
    if (addr >= 0x500e6000 && addr < 0x500e6100) return hp + (addr-0x500e6000)/4;
    assert((hp[6] & CLOCKS) == CLOCKS);
    if (addr >= 0x50087000 && addr < 0x50087104) return ppa + (addr-0x50087000)/4;
    assert(addr >= 0x50088000 && addr < 0x50088b00);
    if (addr == 0x50088504 && !launched && (ppa[0x64/4] & BIT(27))) {
        assert(p4_ppa_owned_clocks() == CLOCKS && !locked);
        assert(dma[0x1c/4] == BIT(21) && dma[0x51c/4] == BIT(22));
        ++launched;
        if (fault == 1) {
            dma[0x504/4] = 8;
            dma[0x24/4] = BIT(24);
            dma[0x524/4] = BIT(23);
        } else if (fault != 2) {
            dma[0x504/4] = 3;
            dma[4/4] = 11;
            ppa[0x10/4] = 1;
            dma[0x528/4] = dma[0x520/4];
        }
    }
    return dma + (addr-0x50088000)/4;
}
static void reset(unsigned error) {
    memset(hp,0,sizeof hp);
    memset(dma,0,sizeof dma);
    memset(ppa,0,sizeof ppa);
    hp[6] = BIT(10);
    synced = launched = 0;
    fault = error;
}
int main(void) {
    const uint16_t *src = (void *)(uintptr_t)STAGING;
    uint16_t *dst = (void *)(uintptr_t)DSI_FB_SOURCE;
    reset(0);
    core = 1;
    assert(p4_ppa_present(src,dst) > 0);
    core = 0;
    assert(p4_ppa_present(src+1,dst) > 0 && p4_ppa_present(src,dst+1) > 0 && !synced);
    cache_fail = 1;
    assert(p4_ppa_present(src,dst) < 0 && !launched);
    cache_fail = 0;
    hp[6] |= BIT(6);
    assert(p4_ppa_present(src,dst) > 0 && hp[6] == (BIT(10)|BIT(6)) && !launched);
    for (unsigned slot = 0; slot < 2; ++slot) {
        reset(0);
        assert(!p4_ppa_present(src+slot*SLOT/2,dst));
        assert(launched == 1 && !owned && hp[6] == BIT(10) && synced == BYTES+OUT_BYTES);
        assert(descriptors[0][3] == STAGING+slot*SLOT);
        assert(descriptors[1][3] == DSI_FB_SOURCE+320*720*2);
        assert(descriptors[1][2] == 120U << 14);
        assert(descriptors[1][1] == ((720U<<14)|640U));
    }
    reset(1);
    assert(p4_ppa_present(src,dst) == -5 && !owned);
    reset(3);
    assert(p4_ppa_present(src,dst) == -8 && !owned);
    reset(2);
    assert(p4_ppa_present(src,dst) == P4_PPA_UNDRAINED && owned == CLOCKS);
    return 0;
}
