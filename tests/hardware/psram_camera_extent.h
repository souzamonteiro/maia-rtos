/* RAM-only diagnostic included by native_psram_dma.h after the original
 * 450-block test. Use its idle checks, deterministic window and ROM cache
 * operations. No application memory may be live in this profile. */
#ifndef MAIA_PSRAM_CAMERA_EXTENT_H
#define MAIA_PSRAM_CAMERA_EXTENT_H

#define CH2_BASE (DMA_CH0 + 0x100U)
#define CH2_SRC (PSRAM_DMA_FRAME_DEST + 0x200000U)
#define CH2_WORDS (PSRAM_DMA_FRAME_BYTES / 4U)
#define CH2_SRC_INDEX ((CH2_SRC - MAIA_PSRAM_WINDOW_VADDR) / 4U)
_Static_assert(PSRAM_DMA_FRAME_END + 128U <= CH2_SRC - 128U, "overlapping ranges");
_Static_assert(CH2_SRC + PSRAM_DMA_FRAME_BYTES + 128U <=
               MAIA_PSRAM_WINDOW_VADDR + MAIA_PSRAM_WINDOW_BYTES, "source outside window");
_Static_assert(PSRAM_DMA_FRAME_DEST == MAIA_PSRAM_WINDOW_VADDR + 128U, "guard layout");

static int ch2_sync(uint32_t function) {
    __asm__ volatile("fence iorw, iorw" ::: "memory");
    int ok = !psram_dma_cache_range(function, PSRAM_DMA_FRAME_RESTORE_START,
                                     PSRAM_DMA_FRAME_RESTORE_BYTES) &&
             !psram_dma_cache_range(function, CH2_SRC - 128U, PSRAM_DMA_FRAME_RESTORE_BYTES);
    __asm__ volatile("fence iorw, iorw" ::: "memory");
    return ok;
}

static int ch2_idle(const mipi_snapshot_t *before) {
    return psram_dma_roots(before) && !psram_read(DMA_CFG) && !psram_read(DMA_CHEN) &&
           !psram_read(DMA_ABORT) && !(psram_read(DMA_RESET) & 1U) &&
           !psram_read(DMA_COMMON_STATUS) && !psram_read(MAIA_ESP32P4_GDMA_BASE + 0x30U) &&
           !psram_read(CH2_BASE + 0x88U) && !psram_read(CH2_BASE + 0x8CU) &&
           !(psram_read(CH2_BASE + 0x34U) & 0x7FFFU);
}

static int ch2_block(const mipi_snapshot_t *before, uint32_t items) {
    volatile uint32_t *dst = (volatile uint32_t *)(uintptr_t)PSRAM_DMA_FRAME_DEST;
    volatile uint32_t *src = (volatile uint32_t *)(uintptr_t)CH2_SRC;
    if (!items || items > CH2_WORDS / 2U || !ch2_idle(before)) return 0;
    /* Every destination byte initially differs from its expected source. */
    for (unsigned i = 0; i < CH2_WORDS; ++i) dst[i] = ~window_value(CH2_SRC_INDEX + i);
    if (!ch2_sync(PSRAM_DMA_CACHE_WRITEBACK_INVALIDATE)) return 0;
    if (!dma_fixture_configure_channel(CH2_BASE, CH2_SRC, PSRAM_DMA_FRAME_DEST,
                                       items * 8U, psram_dma_read, psram_write)) return 0;
    psram_write(CH2_BASE + 0x18U, 0x1B05U);
    psram_write(CH2_BASE + 0x10U, items - 1U);
    if (psram_read(CH2_BASE + 0x18U) != 0x1B05U ||
        psram_read(CH2_BASE + 0x10U) != items - 1U || !ch2_idle(before)) return 0;
    psram_write(DMA_CFG, 1U);
    if (psram_read(DMA_CFG) != 1U) return 0;
    psram_write(DMA_CHEN, 0x101U << DMA_FIXTURE_CAMERA_CHANNEL);
    unsigned polls;
    for (polls = 0; polls < 1000000U; ++polls) {
        if (!psram_dma_roots(before)) return 0;
        uint32_t status = psram_read(CH2_BASE + 0x88U);
        if (status & ~DMA_FIXTURE_DONE) return 0;
        if (status == DMA_FIXTURE_DONE && !psram_read(DMA_CHEN)) break;
    }
    if (polls == 1000000U || psram_read(DMA_ABORT) || psram_read(DMA_COMMON_STATUS) ||
        psram_read(CH2_BASE + 0x8CU) || (psram_read(CH2_BASE + 0x34U) & 0x7FFFU)) return 0;
    uint32_t raw = psram_read(CH2_BASE + 0x30U);
    psram_write(CH2_BASE + 0x98U, DMA_FIXTURE_DONE);
    psram_write(DMA_CFG, 0U);
    if (!ch2_idle(before) || psram_read(CH2_BASE + 0x30U) != raw ||
        !ch2_sync(PSRAM_DMA_CACHE_INVALIDATE)) return 0;

    unsigned matched = 0, tail = 1, kept = 1, guards = 1;
    for (unsigned i = 0; i < CH2_WORDS; ++i) {
        uint32_t word = window_value(CH2_SRC_INDEX + i);
        if (src[i] != word) kept = 0;
        if (i < 2U * items) {
            if (dst[i] == word) matched += 4U;
        } else if (dst[i] != ~word) tail = 0;
    }
    volatile uint32_t *window = (volatile uint32_t *)(uintptr_t)MAIA_PSRAM_WINDOW_VADDR;
    for (unsigned i = 0; i < 32; ++i) {
        unsigned offsets[] = {i, 32U + CH2_WORDS + i,
                              CH2_SRC_INDEX - 32U + i, CH2_SRC_INDEX + CH2_WORDS + i};
        for (unsigned j = 0; j < 4; ++j)
            if (window[offsets[j]] != window_value(offsets[j])) guards = 0;
    }
    field("PSRAM_DMA_CH2 items=", items);
    field(" raw=", raw);
    field(" matched=", matched);
    field(" tail=", tail);
    field(" guards=", guards);
    field(" source=", kept);
    maia_console_puts("\n");
    return matched == items * 8U && raw == items - 1U && tail && guards && kept;
}

static int ch2_extent(const mipi_snapshot_t *before) {
    uint32_t saved[12];
    if (maia_psram_clock_mhz() != 200U || !ch2_idle(before) ||
        psram_read(CH2_BASE + 0x30U)) return 0;
    for (unsigned j = 0; j < 12; ++j) saved[j] = psram_read(CH2_BASE + psram_dma_offsets[j]);
    if (!dma_fixture_ch2_configuration_matches_reset(saved)) return 0;
    /* Negative control, exact frame, then restore the read-only counter. */
    if (!ch2_block(before, CH2_WORDS / 2U - 1U) ||
        !ch2_block(before, CH2_WORDS / 2U) || !ch2_block(before, 1U)) return 0;
    for (unsigned j = 0; j < 12; ++j) {
        uintptr_t address = CH2_BASE + psram_dma_offsets[j];
        psram_write(address, saved[j]);
        if (psram_read(address) != saved[j]) return 0;
    }
    volatile uint32_t *dst = (volatile uint32_t *)(uintptr_t)PSRAM_DMA_FRAME_DEST;
    for (unsigned i = 0; i < CH2_WORDS; ++i) dst[i] = window_value(i + 32U);
    if (!ch2_sync(PSRAM_DMA_CACHE_WRITEBACK_INVALIDATE)) return 0;
    for (unsigned i = 0; i < CH2_WORDS; ++i)
        if (dst[i] != window_value(i + 32U)) return 0;
    return ch2_idle(before);
}
#endif
