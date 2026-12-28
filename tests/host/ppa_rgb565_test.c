#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdint.h>
#include <string.h>

#define MAIA_PPA_TEST 1
#define MAIA_CAMERA_STUDIO_PPA 1
#define MAIA_CAMERA_OVERLAP_TEST 1
#define MAIA_CAMERA_PREVIEW_EXTENT 1
#define MAIA_CAMERA_PPA_OVERLAP 1
static uint32_t *reg_at(uintptr_t addr);
#define MAIA_MMIO32(a) (*reg_at(a))
#include "ppa_rgb565.c"
#include <maia/services/jpeg_encoder.h>

static uint32_t jpg[64], hp[64], dma[0xb00/4], ppa[0x104/4];
static unsigned core, locked, synced, cache_fail, launched, fault;
static uint64_t now;
void maia_task_delay_ticks(uint32_t ticks) {
    assert(ticks == 1 && !locked && owned == CLOCKS);
    now += 1000;
}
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
    assert((hp[6] & CLOCKS) == CLOCKS || (hp[6] & JPEG_CLOCKS) == JPEG_CLOCKS);
    if (addr >= 0x50086000 && addr < 0x50086100) {
        assert(owned == JPEG_CLOCKS);
        return jpg + (addr-0x50086000)/4;
    }
    if (addr >= 0x50087000 && addr < 0x50087104) return ppa + (addr-0x50087000)/4;
    assert(addr >= 0x50088000 && addr < 0x50088b00);
    if (addr == 0x50088504 && !launched && (ppa[0x64/4] & BIT(27))) {
        assert(p4_media_owned_clocks() == CLOCKS && !locked);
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
    if (addr == 0x50088504 && dma[0x504/4] == 3) {
        dma[0x1c/4] |= BIT(23);
        dma[0x51c/4] |= BIT(24);
        dma[0x24/4] = BIT(24);
        /* First EOF sample can still have a pending RX write. */
        if (dma[0x524/4] == 0) dma[0x524/4] = 1;
        else dma[0x524/4] = BIT(23);
    }
    return dma + (addr-0x50088000)/4;
}
static void reset(unsigned error) {
    memset(jpg,0,sizeof jpg);
    memset(hp,0,sizeof hp);
    memset(dma,0,sizeof dma);
    memset(ppa,0,sizeof ppa);
    hp[6] = BIT(10);
    synced = launched = 0;
    fault = error;
}
static uint8_t compressed[JPEG_MAX];
static unsigned used;
static int emit(void *ctx, const uint8_t *data, uint32_t n) {
    (void)ctx;
    assert(n <= JPEG_MAX-used);
    memcpy(compressed+used,data,n);
    used += n;
    return 0;
}
static void check_jpeg(void) {
    static uint16_t pixels[640*360];
    static maia_jpeg_encoder_t enc;
    assert(!maia_jpeg_encode_rgb565(&enc,(uint8_t *)pixels,640,360,1280,90,emit,NULL,NULL));
    assert(jpeg_header(compressed,used));
    unsigned capacity = SCAN_CAPACITY;
    unsigned a = BIT(30) | (capacity & 16383), b = BIT(28) | (capacity >> 14);
    assert(scan_length(a | (7<<14), b | (2<<14)) == 32775);
    assert(!scan_length(a | BIT(31),b));
    assert(!scan_length(a | BIT(28),b));
    assert(!scan_length(a | (16383U<<14),b | (16383U<<14)));
    assert(!maia_jpeg_video_header(&enc));
    assert(!maia_jpeg_video_header(&enc));
    static maia_jpeg_encoder_t sw;
    static uint8_t saved[JPEG_MAX];
    memcpy(saved,compressed,used);
    unsigned saved_size=used;
    used=0;
    assert(!maia_jpeg_encode_rgb565(&sw,(uint8_t *)pixels,640,360,1280,80,emit,NULL,NULL));
    assert(!memcmp(compressed,enc.out,MAIA_VIDEO_JPEG_HEADER));
    assert(!memcmp(sw.quant,enc.quant,sizeof sw.quant));
    used=0;
    assert(!maia_jpeg_encode_rgb565(&enc,(uint8_t *)pixels,640,360,1280,90,emit,NULL,NULL));
    assert(saved_size==used && !memcmp(saved,compressed,used));
    for (unsigned n=0; n<used; ++n) assert(!jpeg_header(compressed,n));
    assert(!jpeg_header(compressed,DSI_FB_BYTES-2*SLOT+1));
    uint8_t quant[2][64];
    assert(maia_jpeg_video_tables(compressed,used,quant));
    assert(!memcmp(quant,enc.quant,sizeof quant));
    unsigned invalid[] = {25, 200, 607};
    for (unsigned i=0; i<3; ++i) {
        unsigned pos = invalid[i];
        uint8_t old = compressed[pos];
        compressed[pos] = i == 0 ? 0 : 255;
        assert(!maia_jpeg_video_tables(compressed,used,quant));
        compressed[pos] = old;
    }
    assert(p4_jpeg_play(compressed,used,pixels,quant) > 0);
    unsigned offsets[] = {0,24,89,159,162,177,178,SOS,SOS+5,used-1};
    for (unsigned i=0; i<sizeof offsets/sizeof *offsets; ++i) {
        compressed[offsets[i]] ^= 0xff;
        assert(!jpeg_header(compressed,used));
        compressed[offsets[i]] ^= 0xff;
    }
    reset(0);
    hp[6] |= BIT(9);
    assert(!clocks_on(1) && !owned);
    hp[6] &= ~BIT(9);
    assert(clocks_on(1) && owned == JPEG_CLOCKS && !clocks_on(0));
    assert(clocks_off() && !owned && hp[6] == BIT(10));
    for (unsigned fail=0; fail<2; ++fail) {
        reset(0);
        assert(clocks_on(1));
        dma[4/4] = 1; /* JPEG TX descriptor done without SRM total EOF. */
        dma[0x504/4] = 3;
        dma[0x528/4] = 0x4ff10080;
        dma[0x24/4] = BIT(24);
        dma[0x524/4] = BIT(23);
        jpg[0x38/4] = fail ? 0x40800 : 0x801;
        p4_ppa_report_t r = {0};
        assert(transfer(0x4ff10080,&r,1) == (fail ? -5 : 0));
        assert(!owned && !locked && hp[6] == BIT(10));
    }
}

static unsigned covered, end_guard;
int maia_psram_window_preview_chunk(uint32_t base, uint32_t offset, uint32_t bytes) {
    if (base == STUDIO_RGB_SOURCE) {
        assert(offset == covered && ((base + offset) & 65535U) + bytes <= 65536U);
        covered += bytes;
        return !cache_fail;
    }
    assert(base == STAGING);
    if (offset == DSI_FB_GUARD + JPEG_SCAN + SCAN_CAPACITY &&
        covered != JPEG_SCAN + SCAN_CAPACITY) {
        assert(bytes == GUARD);
        ++end_guard;
        return !cache_fail;
    }
    assert(offset == covered + DSI_FB_GUARD);
    assert(((base + offset) & 65535U) + bytes <= 65536U);
    covered += bytes;
    return !cache_fail;
}
int main(void) {
    assert(encode_sync(STUDIO_RGB_SOURCE, 0, SLOT) && covered == SLOT);
    covered = 0;
    assert(encode_sync(STAGING + DSI_FB_GUARD, 0, SLOT) && covered == SLOT);
    unsigned slot = STAGING + DSI_FB_GUARD;
    covered = JPEG_SCAN - GUARD;
    assert(scan_sync(slot, 0) && covered == JPEG_SCAN && end_guard == 1);
    covered = JPEG_SCAN - GUARD;
    assert(scan_sync(slot, 16385) && covered == JPEG_SCAN + 16512 && end_guard == 2);
    covered = JPEG_SCAN - GUARD;
    assert(scan_sync(slot, SCAN_CAPACITY) && covered == DSI_FB_BYTES);
    cache_fail = 1;
    covered = JPEG_SCAN - GUARD;
    assert(!scan_sync(slot, 123));
    cache_fail = 0;
    assert(p4_ppa_record(STAGING) < 0);
    reset(0);
    assert(!p4_ppa_record(DSI_FB_SOURCE) && launched && !owned);
    assert(descriptors[0][3] == STUDIO_RGB_SOURCE);
    assert(descriptors[1][3] == DSI_FB_SOURCE + TOP * STRIDE * 2);
    assert(p4_record_encode((void *)(uintptr_t)STAGING, DSI_FB_SOURCE, NULL, NULL, NULL) < 0);
    check_jpeg();
    unsigned sleep_us = 0;
    reset(0);
    assert(p4_ppa_preview_half(DSI_FB_SOURCE, DSI_FB_SOURCE, &sleep_us) < 0);
    assert(p4_ppa_preview_half(STAGING, DSI_FB_SOURCE, &sleep_us) < 0);
    assert(p4_ppa_preview_half(DSI_FB_SOURCE, STAGING, &sleep_us) < 0);
    core = 1;
    assert(p4_ppa_preview_half(DSI_FB_BACK_SOURCE, DSI_FB_SOURCE, &sleep_us) < 0 && !launched);
    core = 0;
    for (unsigned i = 0; i < 4; ++i) {
        reset(0);
        uint32_t front = i & 1 ? DSI_FB_SOURCE : DSI_FB_BACK_SOURCE;
        uint32_t back = i & 1 ? DSI_FB_BACK_SOURCE : DSI_FB_SOURCE;
        uint32_t input = i & 2 ? STAGING + DSI_FB_GUARD : back;
        assert(!p4_ppa_preview_half(input, front, &sleep_us) && launched && !owned);
        assert(sleep_us == (i + 1) * 2000U);
        const unsigned n = MAIA_CAMERA_PPA_ROW_STEP;
        unsigned rows = descriptors[0][0] & 0x3fff;
        unsigned pitch = (descriptors[0][1] >> 14) & 0x3fff;
        assert(rows * n == 720 && pitch == 1280 * n);
        assert((rows - 1) * pitch + 1280 <= 719 * 1280);
        assert(descriptors[0][0] == (0xe0000000U | (1280U << 14) | rows));
        assert(descriptors[0][1] == (0x30000000U | (pitch << 14) | rows));
        assert(descriptors[0][3] == input && descriptors[1][3] == front + 320*1440);
        unsigned y = n == 2 ? 0x1000 : n == 3 ? 0x801000 : 0x2000;
        assert(ppa[0x64/4] == (BIT(27) | BIT(24) | y | (8U << 8)));
    }
    reset(1);
    assert(p4_ppa_preview_half(DSI_FB_BACK_SOURCE, DSI_FB_SOURCE, &sleep_us) == -5 && !owned);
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
        assert(ppa[0x64/4] == (BIT(27) | BIT(24) | BIT(12) | 1));
        assert(dma[0x524/4] == BIT(23));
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
