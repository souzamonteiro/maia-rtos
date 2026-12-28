/* SPDX-FileCopyrightText: 2023-2025 Espressif Systems (Shanghai) CO LTD
 * SPDX-License-Identifier: Apache-2.0
 * Native fixed RGB565 SRM path adapted from ESP-IDF f5c3654a
 * esp_driver_ppa/src/ppa_srm.c and hal/dma2d_hal.c and ESP32-P4 LL headers.
 * No foreign runtime, channel allocator, IRQ handler or interrupt routing. */
#include "ppa_rgb565.h"
#include "media_clock_snapshot.h"
#include "psram_dma_owner.h"
#include "lcd_frame_layout.h"
#include <maia/arch/irq.h>
#include <maia/kernel.h>
#include <maia/soc/esp32p4_cache.h>

#define DMA(r) MAIA_MMIO32(0x50088000U + (r))
#define JPG(r) MAIA_MMIO32(0x50086000U + (r))
#define PPA(r) MAIA_MMIO32(0x50087000U + (r))
#define HP(r) MAIA_MMIO32(MAIA_ESP32P4_HP_SYS_CLKRST_BASE + (r))
#define BIT(n) (1U << (n))
enum { W = 640, H = 360, BYTES = W*H*2, GUARD = JPEG_GUARD, OUTPUT = 0xc0000, STRIDE = 720, X = 120, OUT_BYTES = STRIDE * W * 2,
       JPEG_CLOCKS = BIT(6) | BIT(8), CLOCKS = BIT(6) | BIT(9), CONFIG = BIT(12) | BIT(11) | (4U<<6) | BIT(2) };
/* Descriptor words use 14-bit height and width fields. The 18x18
 * descriptor port tile comes from PPA_LL_SRM_DEFAULT_BLOCK_SIZE.
 * CONFIG selects page boundaries, descriptor port, 128 byte bursts
 * and descriptor burst. TX additionally asserts EOF mode. */
/* DMA2D TX0 and RX0 each get a private cache line in internal SRAM. */
static uint32_t descriptors[2][32] __attribute__((aligned(128)));

enum { STAGING = MAIA_PSRAM_WINDOW_VADDR + 0x600000U, SLOT = W * 368 * 2,
       TOP = 320 };
_Static_assert(OUTPUT >= BYTES + 2*GUARD && OUTPUT + OUT_BYTES + 2*GUARD <= DSI_FB_BYTES,
               "PPA test surfaces must fit in camera staging");
_Static_assert((TOP + W) * STRIDE * 2 <= DSI_FB_BYTES && X + H <= STRIDE,
               "PPA output must fit the LCD");

static uint32_t owned;
uint32_t p4_media_owned_clocks(void) { return owned; }

static void fence(void) {
#ifdef MAIA_PPA_TEST
    __asm__ volatile("" ::: "memory");
#else
    __asm__ volatile("fence iorw, iorw" ::: "memory");
#endif
}

static int clocks_on(int jpeg) {
    const unsigned mask = jpeg ? JPEG_CLOCKS : CLOCKS;
    uintptr_t irq = maia_arch_irq_save();
    maia_media_clocks_t c = maia_media_clocks();
    if (c.clock || c.reset || c.force) { maia_arch_irq_restore(irq); return 0; }
    HP(0x18) |= mask;
    fence();
    int ok = (HP(0x18) & mask) == mask;
    if (ok) {
        HP(0xc0) |= BIT(31);
        HP(0xc0) &= ~BIT(31);
        if (jpeg) {
            HP(0xc0) |= BIT(30);
            HP(0xc0) &= ~BIT(30);
        } else {
            HP(0xc4) |= BIT(0);
            HP(0xc4) &= ~BIT(0);
        }
        fence();
        c = maia_media_clocks();
        ok = c.clock == (jpeg ? 3U : 6U) && !c.reset && !c.force;
    }
    if (ok) owned = mask;
    else HP(0x18) &= ~mask;
    maia_arch_irq_restore(irq);
    return ok;
}

static int clocks_off(void) {
    DMA(0xa04) &= ~BIT(2);
    fence();
    uintptr_t irq = maia_arch_irq_save();
    HP(0x18) &= ~owned;
    owned = 0;
    fence();
    maia_media_clocks_t c = maia_media_clocks();
    maia_arch_irq_restore(irq);
    return !(c.clock | c.reset | c.force);
}

static void descriptor(uint32_t *d, uint32_t addr, int rx) {
    d[0] = 0xe0000000U | (rx ? (2U << 14) | 2U : (W << 14) | H);
    d[1] = rx ? (STRIDE << 14) | W : (3U << 28) | (W << 14) | H;
    d[2] = rx ? X << 14 : 0;
    d[3] = addr;
    d[4] = 0;
}

/* The camera worker serializes both engines. Preserve the lease on a
 * failed drain so neither engine can reset or reuse a live channel. */
enum { ROTATE, DECODE_JPEG, ENCODE_JPEG, HALF };
static int transfer(uint32_t rx, p4_ppa_report_t *r, int engine) {
#ifdef MAIA_CAMERA_PPA_OVERLAP
    int jpeg = engine == DECODE_JPEG || engine == ENCODE_JPEG;
#else
    int jpeg = engine != ROTATE;
#endif
    unsigned errors = engine == ENCODE_JPEG ? 0x30002U : jpeg ? 0x1fce1fcU : 4U;
    uint64_t start = maia_time_us();
    DMA(0x01c) = BIT(21);
    DMA(0x51c) = BIT(22);
    fence();
    if (jpeg) JPG(0) |= BIT(1);
    else PPA(0x64) |= BIT(27);
    int done = 0;
    for (unsigned n = 0; n < 1000000; ++n) {
        r->rx = DMA(0x504);
        r->tx = DMA(4);
        r->sr = jpeg ? JPG(0x38) : PPA(0x10);
        r->ts = DMA(0x024);
        r->rs = DMA(0x524);
        if ((r->tx & 0x1ff4) || (r->rx & 0x3ffc) || (r->sr & errors)) break;
        /* JPEG decode uses one TX descriptor without suc_eof. RX EOF
         * completes the decode. SRM also requires its own EOF and TX total EOF. */
        int sent = engine == DECODE_JPEG ? (r->tx & 1) : ((r->sr & 1) && (r->tx & 8));
        /* EOF can precede RX writeback. Both links must park and both
         * channels must permit reset before the shared clock is gated. */
        if (sent && (r->rx & 2) && !(r->ts & 0xf00000) && !(r->rs & 0x700000) &&
            (r->ts & BIT(24)) && (r->rs & BIT(23)) &&
            (DMA(0x01c) & BIT(23)) && (DMA(0x51c) & BIT(24)) && DMA(0x528) == rx) {
            done = 1;
            break;
        }
#ifdef MAIA_CAMERA_PPA_OVERLAP
        /* Only the continuous preview holds the reader across sleeps.
         * Other media operations retain their short polling path. */
        if (engine == HALF) {
            uint64_t before = maia_time_us();
            if (before - start >= P4_PREVIEW_TIMEOUT_US) break;
            maia_task_delay_ticks(1);
            r->sleep_us += (uint32_t)(maia_time_us() - before);
            continue;
        }
#endif
        if (!(n & 255) && maia_time_us() - start >= 50000U) break;
    }
    r->dma_us = (uint32_t)(maia_time_us() - start);
    if (!done) {
        /* HAL abort order. Never reuse staging on uncertain completion. */
        DMA(0) |= BIT(25);
        DMA(0x500) |= BIT(25);
        for (unsigned n = 0; n < 100000; ++n) {
            if ((DMA(0x024) & BIT(24)) && (DMA(0x524) & BIT(23))) {
                DMA(0) |= BIT(24);
                DMA(0x500) |= BIT(24);
                clocks_off();
                return -5;
            }
        }
        return P4_PPA_UNDRAINED;
    }
    fence();
    if (!clocks_off() || maia_esp32p4_cache_writeback_invalidate(rx,128)) return -7;
    r->desc = descriptors[1][0];
    return 0;
}

#ifdef MAIA_CAMERA_PPA_OVERLAP
static int rotate_scaled(uint32_t src, uint32_t dst, p4_ppa_report_t *r, int half) {
#else
static int rotate(uint32_t src, uint32_t dst, p4_ppa_report_t *r) {
    enum { half = 0 };
#endif
#ifdef MAIA_PPA_TEST
    uint32_t tx = 0x4ff10000U, rx = tx + 128;
#else
    uint32_t tx = (uintptr_t)descriptors[0], rx = (uintptr_t)descriptors[1];
#endif
    if (tx < 0x4ff00000U || rx + 128 > 0x4ff28000U) return -1;
    descriptor(descriptors[0], src, 0);
    descriptor(descriptors[1], dst, 1);
    /* DMA2D reads every Nth source row. SRM restores the preview
     * height with a Y factor of N/2 while halving X. */
#ifdef MAIA_CAMERA_PPA_OVERLAP
    enum { step = MAIA_CAMERA_PPA_ROW_STEP };
#else
    enum { step = 2 };
#endif
    enum { rows = 2 * H / step };
    _Static_assert(step >= 2 && step <= 4 && rows * step == 2 * H &&
                   (rows - 1) * step < 719, "Exclude the uncertain CSI tail");
    uint32_t transform = BIT(24) | BIT(12) | BIT(0);
    if (half) {
        uint32_t size = (2U * W << 14) | rows;
        descriptors[0][0] = 0xe0000000U | size;
        descriptors[0][1] = (3U << 28) | (2U * W * step << 14) | rows;
        transform = BIT(24) | ((step / 2U) << 12) | ((step % 2U) << 23) | (8U << 8);
    }
    if (maia_esp32p4_cache_writeback_invalidate(tx, sizeof descriptors)) return -2;
    if (!clocks_on(0)) return -3;
    DMA(0xa04) |= BIT(2);
    DMA(0x038) = 1;
    DMA(0x53c) = 1;
    DMA(0x000) = CONFIG | BIT(1);
    DMA(0x500) = CONFIG;
    DMA(0x06c) = 18 | (18 << 14);
    DMA(0x010) = 0x1fff;
    DMA(0x510) = 0x3fff;
    PPA(0x1c) = 5;
    DMA(0x020) = tx;
    DMA(0x520) = rx;
    PPA(0x20) = 0x22;
    PPA(0x64) = transform;
    fence();
    if (DMA(0x020) != tx || DMA(0x520) != rx || DMA(8) || DMA(0x508) || PPA(0x18) ||
        (PPA(0x20) & 0xffU) != 0x22 || PPA(0x64) != transform ||
        DMA(0x06c) != (18 | (18 << 14)) || DMA(0x038) != 1 || DMA(0x53c) != 1) {
        clocks_off();
        return -4;
    }
    int rc = transfer(rx, r, half ? HALF : ROTATE);
    if (rc) return rc;
    return r->desc == (0x60000000U | (H << 14) | W) ? 0 : -8;
}

#ifdef MAIA_CAMERA_PPA_OVERLAP
static int rotate(uint32_t src, uint32_t dst, p4_ppa_report_t *r) {
    return rotate_scaled(src, dst, r, 0);
}

static int valid_capture_pair(uint32_t src, uint32_t front) {
    return !maia_arch_core_id() && (front == DSI_FB_SOURCE || front == DSI_FB_BACK_SOURCE) &&
           src != front && (src == DSI_FB_SOURCE || src == DSI_FB_BACK_SOURCE ||
                            src == STAGING + DSI_FB_GUARD);
}

int p4_ppa_preview_half(uint32_t src, uint32_t front, unsigned *sleep_us) {
    if (!sleep_us || !valid_capture_pair(src, front)) return -1;
    p4_ppa_report_t report = {0};
    int rc = rotate_scaled(src, front + TOP * STRIDE * 2, &report, 1);
    *sleep_us += report.sleep_us;
    return rc;
}
#endif

static int sync_range(uint32_t addr, uint32_t bytes) {
    while (bytes) {
        unsigned n = 65536U - (addr & 65535U);
        if (n > bytes) n = bytes;
        uintptr_t irq = maia_arch_irq_save();
        int ok = maia_psram_window_direct_flush(addr, n);
        maia_arch_irq_restore(irq);
        if (!ok) return 0;
        addr += n;
        bytes -= n;
    }
    return 1;
}

/* Decode slots are borrowed from the shell until the worker replies.
 * A synchronous one-buffer decode continues to use the software renderer. */
int p4_ppa_present(const uint16_t *pixels, uint16_t *front) {
    uintptr_t src = (uintptr_t)pixels, lcd = (uintptr_t)front;
    if (maia_arch_core_id() || (src != STAGING && src != STAGING + SLOT) ||
        (lcd != DSI_FB_SOURCE && lcd != DSI_FB_BACK_SOURCE)) return 1;
    uint32_t dst = lcd + TOP * STRIDE * 2;
    p4_ppa_report_t report = {0};
    if (!sync_range(src, BYTES) || !sync_range(dst, OUT_BYTES)) return -10;
    int rc = rotate(src, dst, &report);
    if (rc == -3) return 1;
    return rc;
}

static uint16_t pattern(unsigned i) { return (uint16_t)(i * 149U + i / W); }

int p4_ppa_test(uint16_t *staging, p4_ppa_report_t *r) {
    uint32_t base = (uintptr_t)staging;
    if (base != STAGING || maia_arch_core_id() || !r) return -9;
    uint16_t *src = staging + GUARD/2, *dst = src + OUTPUT/2;
    for (unsigned i = 0; i < (BYTES+2*GUARD)/2; ++i) staging[i] = 0x5aa5;
    for (unsigned i = 0; i < (OUT_BYTES+2*GUARD)/2; ++i) staging[OUTPUT/2+i] = 0xa55a;
    for (unsigned i = 0; i < W*H; ++i) src[i] = pattern(i);
    uint64_t start = maia_time_us();
    if (!sync_range(base,BYTES+2*GUARD) || !sync_range(base+OUTPUT,OUT_BYTES+2*GUARD)) return -10;
    r->prep = (unsigned)(maia_time_us()-start);
    int rc = rotate((uintptr_t)src,(uintptr_t)dst,r);
    if (rc) return rc;
    if (!sync_range(base+OUTPUT,OUT_BYTES+2*GUARD)) return -11;
    r->elapsed = (unsigned)(maia_time_us()-start);
    for (unsigned i = 0; i < GUARD/2; ++i)
        if (staging[i]!=0x5aa5 || src[W*H+i]!=0x5aa5 ||
            staging[OUTPUT/2+i]!=0xa55a || dst[W*STRIDE+i]!=0xa55a) return -12;
    for (unsigned y = 0; y < W; ++y)
        for (unsigned x = 0; x < STRIDE; ++x) {
            unsigned i = (x-X)*W+W-1-y;
            if (x < X || x >= X+H) {
                if (dst[y*STRIDE+x]!=0xa55a) ++r->mismatch;
            } else if (dst[y*STRIDE+x]!=pattern(i) || src[i]!=pattern(i)) ++r->mismatch;
        }
    return r->mismatch ? -13 : 0;
}

/* ESP-IDF f5c3654 jpeg_decode.c, jpeg_hal.c, jpeg_ll.h and dma2d_ll.h.
 * Fixed MaiaRTOS playback profile and generated probe. */
static void jpeg_huffman(unsigned t, const uint8_t *p) {
    unsigned code = 0, count = 0;
    /* Minimum codes are left-aligned in a 16-bit register. */
    for (unsigned i = 0; i < 16; ++i) {
        count += p[i];
        JPG(0x58 + 8*t) = count;
        JPG(0x78 + 4*t) = p[i] ? code << (15-i) : 0xffff;
        code = (code + p[i]) << 1;
    }
    for (unsigned i = 0; i < (t & 1 ? 256U : 16U); ++i)
        JPG(0x5c + 8*t) = i < count ? p[16+i] : 0;
}

/* Accept only our encoder's 640x360 JFIF layout. DMA begins at SOS. */
enum { SOS = 593 };
static int jpeg_header(const uint8_t *p, unsigned size) {
    static const uint8_t sof[] = {255,192,0,17,8,1,104,2,128,3,1,34,0,2,17,1,3,17,1,255,196,1,162};
    static const uint8_t sos[] = {255,218,0,12,3,1,0,2,17,3,17,0,63,0};
    if (!p || size <= SOS+16 || size > DSI_FB_BYTES-2*SLOT || p[0]!=255 || p[1]!=216 ||
        p[20]!=255 || p[21]!=219 || p[22] || p[23]!=132 || p[24] || p[89]!=1 ||
        p[size-2]!=255 || p[size-1]!=217) return 0;
    for (unsigned i=0; i<sizeof sof; ++i) if (p[154+i]!=sof[i]) return 0;
    for (unsigned i=0; i<sizeof sos; ++i) if (p[SOS+i]!=sos[i]) return 0;
    unsigned off = 177;
    for (unsigned t=0; t<4; ++t) {
        if (p[off++] != ((t & 1)*16 + t/2)) return 0;
        unsigned count = 0, room = 1;
        for (unsigned i=0; i<16; ++i) {
            unsigned n = p[off++];
            if (n >= room*2) return 0;
            room = room*2 - n;
            count += n;
        }
        if (count != (t & 1 ? 162U : 12U)) return 0;
        off += count;
    }
    return off == SOS;
}

static int jpeg_decode(uint32_t dst, const uint8_t *p, unsigned size, const uint8_t quant[2][64],
                             p4_ppa_report_t *r) {
    if (!jpeg_header(p,size)) return 1;
    uint32_t tx = (uintptr_t)descriptors[0], rx = (uintptr_t)descriptors[1];
    if (tx < 0x4ff00000U || rx + 128 > 0x4ff28000U) return -1;
    unsigned n = size-SOS, lo = n & 16383, hi = n >> 14;
    uint32_t *out = descriptors[0], *in = descriptors[1];
    out[0] = BIT(31) | (lo<<14) | lo;
    out[1] = BIT(28) | (hi<<14) | hi;
    out[2] = out[4] = in[4] = 0;
    out[3] = (uintptr_t)(p+SOS);
    in[0] = BIT(31) | BIT(29) | (48<<14) | 16;
    in[1] = (3U<<28) | (W<<14) | 368;
    in[2] = BIT(28);
    in[3] = dst;
    if (maia_esp32p4_cache_writeback_invalidate(tx,sizeof descriptors)) return -2;
    if (!clocks_on(1)) return -3;
    DMA(0xa04) |= BIT(2);
    JPG(0) |= BIT(24);
    JPG(0) = (JPG(0) & ~BIT(24)) | BIT(31);
    JPG(4) = 0x03020100U;
    for (unsigned t=0; t<2; ++t)
        for (unsigned i=0; i<64; ++i) JPG(0x10+4*t) = quant[t][i];
    JPG(8) = (W<<16) | 368;
    JPG(0x20) = (JPG(0x20) & 0xff000000U) | (3U<<16);
    JPG(0x24) = 0x12200;
    JPG(0x28) = 0x21101;
    JPG(0x2c) = 0x31101;
    unsigned off = 177;
    for (unsigned t=0; t<4; ++t) {
        jpeg_huffman(t,p+off+1);
        off += 17 + (t & 1 ? 162 : 12);
    }
    JPG(0x44) = 0x1ffffff;
    DMA(0x038) = 0;
    DMA(0x53c) = 0;
    DMA(0) = (CONFIG & ~BIT(11)) | (3U<<9) | BIT(1);
    DMA(0x500) = (CONFIG & ~BIT(11)) | (2U<<9) | BIT(16);
    /* RGB565, BT.601 reset coefficients, native little-endian words. */
    DMA(0x54c) = 4;
    DMA(0x550) = 0;
    DMA(0x010) = 0x1fff;
    DMA(0x510) = 0x3fff;
    DMA(0x020) = tx;
    DMA(0x520) = rx;
    fence();
    if (DMA(0x020)!=tx || DMA(0x520)!=rx || DMA(8) || DMA(0x508) || JPG(0x3c) ||
        JPG(4)!=0x03020100U || JPG(8)!=((W<<16)|368) || DMA(0x54c)!=4 || DMA(0x550)!=0 ||
        DMA(0x038) || DMA(0x53c) || !(DMA(0x500) & BIT(16))) {
        clocks_off();
        return -4;
    }
    int rc = transfer(rx,r,DECODE_JPEG);
    if (rc) return rc;
    /* Multi-block RX returns the tile dimensions in word zero. */
    return r->desc == (0x60000000U | (48U<<14) | 16U) &&
           descriptors[1][1] == ((3U<<28) | (W<<14) | 368U) ? 0 : -8;
}

int p4_jpeg_play(const uint8_t *src, unsigned size, uint16_t *pixels,
                 const uint8_t quant[2][64]) {
    uintptr_t dst = (uintptr_t)pixels;
    if (maia_arch_core_id() || !quant || (uintptr_t)src != STAGING + 2*SLOT ||
        (dst != STAGING && dst != STAGING + SLOT) || !size ||
        size > DSI_FB_BYTES - 2*SLOT) return 1;
    if (!sync_range(dst,SLOT) || !sync_range((uintptr_t)src,(size+127U)&~127U)) return -10;
    p4_ppa_report_t report = {0};
    int rc = jpeg_decode(dst,src,size,quant,&report);
    if (rc == -3) return 1;
    if (rc) return rc;
    return sync_range(dst,SLOT) ? 0 : -11;
}

int p4_jpeg_probe(uint16_t *staging, unsigned size, const uint8_t quant[2][64],
                  p4_ppa_report_t *r) {
    if (maia_arch_core_id() || (uintptr_t)staging != STAGING || !quant || !r) return -9;
    uint8_t *bytes = (uint8_t *)staging;
    uint8_t *src = bytes + JPEG_INPUT + GUARD;
    for (unsigned i=0; i<SLOT+2*GUARD; ++i) bytes[i] = 0xa5;
    for (unsigned i=0; i<GUARD; ++i) {
        bytes[JPEG_INPUT+i] = 0x5a;
        src[JPEG_MAX+i] = 0x5a;
    }
    uint64_t start = maia_time_us();
    if (size > JPEG_MAX || !sync_range(STAGING,SLOT+2*GUARD) ||
        !sync_range(STAGING+JPEG_INPUT,JPEG_MAX+2*GUARD)) return -10;
    int rc = jpeg_decode(STAGING+GUARD,src,size,quant,r);
    if (rc) return rc;
    if (!sync_range(STAGING,SLOT+2*GUARD) ||
        !sync_range(STAGING+JPEG_INPUT,JPEG_MAX+2*GUARD)) return -11;
    r->elapsed = maia_time_us()-start;
    for (unsigned i=0; i<GUARD; ++i)
        if (bytes[i]!=0xa5 || bytes[SLOT+GUARD+i]!=0xa5 ||
            bytes[JPEG_INPUT+i]!=0x5a || src[JPEG_MAX+i]!=0x5a) return -12;
    return 0;
}

/* ESP-IDF f5c3654 jpeg_encode.c and jpeg_hal.c. DMA writes only the
 * entropy scan and EOI. Reserve a cache line at each end of that range. */
enum { SCAN_CAPACITY = DSI_FB_BYTES - JPEG_SCAN - GUARD };
_Static_assert((SCAN_CAPACITY % 128) == 0 && SLOT + GUARD < JPEG_SCAN,
               "Encoder slots must be disjoint and cache aligned");

static unsigned scan_length(uint32_t w0, uint32_t w1) {
    if ((w0 >> 28) != 4 || (w0 & 16383) != (SCAN_CAPACITY & 16383) ||
        (w1 & 16383) != (SCAN_CAPACITY >> 14)) return 0;
    unsigned n = ((w0 >> 14) & 16383) | (w1 & 0xfffc000U);
    return n <= SCAN_CAPACITY ? n : 0;
}

#ifdef MAIA_CAMERA_STUDIO_PPA
uint16_t *p4_record_surface(void) {
    _Static_assert(STUDIO_RGB_BYTES == SLOT, "JPEG input size");
    return (uint16_t *)(uintptr_t)STUDIO_RGB_SOURCE;
}

int p4_ppa_record(uint32_t front) {
    if (maia_arch_core_id() || (front != DSI_FB_SOURCE && front != DSI_FB_BACK_SOURCE)) return -1;
    p4_ppa_report_t r = {0};
    return rotate(STUDIO_RGB_SOURCE, front + TOP * STRIDE * 2, &r);
}
#endif

static int encode_sync(uint32_t base, unsigned offset, unsigned bytes) {
#ifdef MAIA_CAMERA_STUDIO_PPA
    if (base == STUDIO_RGB_SOURCE)
        return maia_psram_window_preview_range(base, offset, bytes);
    if (base != STAGING)
        return maia_psram_window_preview_range(base - DSI_FB_GUARD, offset + DSI_FB_GUARD, bytes);
#endif
    return sync_range(base + offset, bytes);
}

/* The Studio lease synchronizes the entire CSI reader before packing.
 * Only the two scan guards are subsequently written by the CPU in this
 * range. After DMA, invalidate the validated scan and both guards. Keep
 * the full handoff for standalone staging and malformed completions. */
static int scan_sync(uint32_t base, unsigned bytes) {
#ifdef MAIA_CAMERA_STUDIO_PPA
    if (base != STAGING && bytes < SCAN_CAPACITY) {
        unsigned aligned = (bytes + GUARD - 1U) & ~(GUARD - 1U);
        return encode_sync(base, JPEG_SCAN - GUARD, GUARD + aligned) &&
               encode_sync(base, JPEG_SCAN + SCAN_CAPACITY, GUARD);
    }
#else
    (void)bytes;
#endif
    return encode_sync(base, JPEG_SCAN - GUARD, SCAN_CAPACITY + 2 * GUARD);
}

static int encode_slot(uint16_t *pixels, const uint8_t quant[2][64],
                       unsigned *length, p4_ppa_report_t *r) {
    uint32_t base = (uintptr_t)pixels;
    if (maia_arch_core_id() || !length || !quant || !r) return 1;
    *length = 0;
    uint32_t tx = (uintptr_t)descriptors[0], rx = (uintptr_t)descriptors[1];
    if (tx < 0x4ff00000U || rx + 128 > 0x4ff28000U) return -1;
    uint64_t start = maia_time_us();
    uint8_t *scan = (uint8_t *)pixels + JPEG_SCAN;
    for (unsigned i=0; i<GUARD; ++i) {
        ((uint8_t *)pixels)[JPEG_SCAN-GUARD+i] = 0x5a;
        scan[SCAN_CAPACITY+i] = 0xa5;
    }
    /* Complete the final MCU row without changing the visible height. */
    uint16_t *rgb = pixels;
#ifdef MAIA_CAMERA_STUDIO_PPA
    if (base != STAGING) rgb = p4_record_surface();
#endif
    for (unsigned i=W*H; i<W*368; ++i) rgb[i] = rgb[i-W];
    uint32_t *out = descriptors[0], *in = descriptors[1];
    out[0] = BIT(31) | BIT(30) | BIT(29) | (48<<14) | 16;
    out[1] = (3U<<28) | (W<<14) | 368;
    out[2] = in[2] = BIT(28);
    out[3] = (uintptr_t)rgb;
    out[4] = in[4] = 0;
    in[0] = BIT(31) | (SCAN_CAPACITY & 16383);
    in[1] = BIT(28) | (SCAN_CAPACITY >> 14);
    in[3] = base + JPEG_SCAN;
    if (!encode_sync((uintptr_t)rgb,0,SLOT) ||
        !scan_sync(base, 0) ||
        maia_esp32p4_cache_writeback_invalidate(tx,sizeof descriptors)) return -2;
    if (!clocks_on(1)) return 1;
    DMA(0xa04) |= BIT(2);
    JPG(0) |= BIT(24);
    /* Encoder, RGB565, 4:2:0, chroma table 1, FIFO, stuffing and EOI. */
    JPG(0) = (JPG(0) & ~(BIT(31)|BIT(26)|BIT(24)|0x7f34U)) |
             BIT(27) | BIT(14) | BIT(11) | BIT(8) | BIT(5) | BIT(3);
    JPG(8) = (W<<16) | 368;
    JPG(4) = 0x03020100U;
    for (unsigned t=0; t<4; ++t)
        for (unsigned i=0; i<64; ++i) JPG(0x10+4*t) = quant[t&1][i];
    JPG(0x44) = 0x1ffffff;
    DMA(0x038) = DMA(0x53c) = 0;
    DMA(0) = (CONFIG & ~BIT(11)) | (2U<<9) | BIT(16) | BIT(1);
    DMA(0x500) = (CONFIG & ~BIT(11)) | (3U<<9);
    DMA(0x010) = 0x1fff;
    DMA(0x510) = 0x3fff;
    DMA(0x020) = tx;
    DMA(0x520) = rx;
    fence();
    if (DMA(0x020)!=tx || DMA(0x520)!=rx || DMA(8) || DMA(0x508) || JPG(0x3c) ||
        JPG(8)!=((W<<16)|368) || DMA(0x038) || DMA(0x53c) || !(DMA(0)&BIT(16))) {
        clocks_off();
        return -4;
    }
    int rc = transfer(rx,r,ENCODE_JPEG);
    if (rc) return rc;
    unsigned n = scan_length(r->desc,in[1]);
    r->prep = in[1];
    if (!scan_sync(base, n ? n : SCAN_CAPACITY)) return -11;
    for (unsigned i=0; i<GUARD; ++i)
        if (((uint8_t *)pixels)[JPEG_SCAN-GUARD+i]!=0x5a || scan[SCAN_CAPACITY+i]!=0xa5) return -12;
    if (n < 3 || scan[n-2]!=255 || scan[n-1]!=217) return -22;
    *length = n;
    r->elapsed = maia_time_us()-start;
    return 0;
}

int p4_jpeg_encode(uint16_t *pixels, const uint8_t quant[2][64],
                   unsigned *length, p4_ppa_report_t *r) {
    if ((uintptr_t)pixels != STAGING) return 1;
    return encode_slot(pixels,quant,length,r);
}

#ifdef MAIA_CAMERA_STUDIO_PPA
int p4_record_encode(uint16_t *pixels, uint32_t front, const uint8_t quant[2][64],
                     unsigned *length, p4_ppa_report_t *r) {
    if (!valid_capture_pair((uintptr_t)pixels, front)) return -1;
    return encode_slot(pixels,quant,length,r);
}
#endif
