#include <maia/console.h>
#include <maia/soc/esp32p4_regs.h>
#include "native_mipi_snapshot.h"
#include "vdma_transfer_fixture.h"

#define DMA_CAMERA_CHANNEL_BASE \
    (MAIA_ESP32P4_GDMA_BASE + 0x200U)
#define DMA_CAMERA_CFG \
    (MAIA_ESP32P4_GDMA_BASE + 0x10U)
#define DMA_CAMERA_CHEN0 \
    (MAIA_ESP32P4_GDMA_BASE + 0x18U)
#define DMA_CAMERA_GLOBAL_INTSTATUS0 \
    (MAIA_ESP32P4_GDMA_BASE + 0x30U)
#define DMA_CAMERA_COMMON_STATUS \
    (MAIA_ESP32P4_GDMA_BASE + 0x50U)
#define DMA_CAMERA_ABORT \
    (MAIA_ESP32P4_GDMA_BASE + 0x1CU)
#define DMA_CAMERA_RESET \
    (MAIA_ESP32P4_GDMA_BASE + 0x58U)
#define DMA_CAMERA_CHANNEL_STATUS0 \
    (DMA_CAMERA_CHANNEL_BASE + 0x88U)
#define DMA_CAMERA_CHANNEL_STATUS1 \
    (DMA_CAMERA_CHANNEL_BASE + 0x8CU)
#define DMA_CAMERA_SIGNAL \
    (DMA_CAMERA_CHANNEL_BASE + 0x90U)
#define DMA_CAMERA_CLEAR \
    (DMA_CAMERA_CHANNEL_BASE + 0x98U)
#define DMA_CAMERA_FIFO \
    (DMA_CAMERA_CHANNEL_BASE + 0x34U)
#define DMA_CAMERA_CHEN_ENABLE \
    (0x101U << DMA_FIXTURE_CAMERA_CHANNEL)
#define DMA_CAMERA_CHEN_DISABLE \
    (0x100U << DMA_FIXTURE_CAMERA_CHANNEL)
#define DMA_CAMERA_SIGNAL_RW DMA_FIXTURE_SIGNAL_RW
#define DMA_CAMERA_ALL_CHEN_MASK 0x000F000FU
#define DMA_CAMERA_CHANNEL_POLL_LIMIT 4096U
#define DMA_CAMERA_ACTIVE_POLL_LIMIT 100000U
#define DMA_CAMERA_CONFIG_WORDS DMA_FIXTURE_CH2_CONFIG_WORDS

static const uint32_t config_offsets[DMA_CAMERA_CONFIG_WORDS] = {
    0x00U, 0x04U, 0x08U, 0x0CU, 0x10U, 0x18U,
    0x1CU, 0x20U, 0x24U, 0x28U, 0x2CU
};

static unsigned char reserved[DMA_FIXTURE_TOTAL]
    __attribute__((section(".maia_dma_probe"), aligned(128), used));
extern unsigned char __maia_dma_start[], __maia_dma_end[];
extern unsigned char __bss_end[], __stack_bottom[];
extern int maia_probe_cache_writeback_invalidate(uint32_t, uint32_t, uint32_t);
extern uint32_t maia_probe_cache_line_size(void);

void maia_display_putc(char c) { (void)c; }
void maia_display_refresh_dma_if_needed(void) { }

static uint32_t read32(uintptr_t address) {
    return MAIA_MMIO32(address);
}

static void write32(uintptr_t address, uint32_t value) {
    MAIA_MMIO32(address) = value;
    __asm__ volatile("fence iorw, iorw" ::: "memory");
}

static void fence_io(void) {
    __asm__ volatile("fence iorw, iorw" ::: "memory");
}

static void field(const char *key, uint32_t value) {
    static const char digits[] = "0123456789abcdef";
    char text[9];
    for (unsigned i = 0U; i < 8U; ++i) {
        text[i] = digits[(value >> (28U - i * 4U)) & 15U];
    }
    text[8] = '\0';
    maia_console_puts(key);
    maia_console_puts(text);
}

static void halt(const char *reason) {
    maia_console_puts("MAIA_NATIVE_VDMA_CAMERA_CHANNEL_STOP_FAIL ");
    maia_console_puts(reason);
    maia_console_puts("\n");
    for (;;) __asm__ volatile("wfi");
}

static int channel_active(uint32_t chen0, uint32_t abort) {
    return (chen0 & DMA_FIXTURE_CAMERA_CHEN_STATE_MASK) != 0U ||
           (abort & DMA_FIXTURE_CAMERA_CHANNEL_BIT) != 0U;
}

static void fill(volatile unsigned char *memory, unsigned seed) {
    for (unsigned i = 0U; i < DMA_FIXTURE_TOTAL; ++i) {
        memory[i] = 0xA5U;
    }
    for (unsigned i = 0U; i < DMA_FIXTURE_BYTES; ++i) {
        memory[DMA_FIXTURE_GUARD + i] =
            (unsigned char)dma_fixture_pattern(i, seed);
        memory[DMA_FIXTURE_SPAN + DMA_FIXTURE_GUARD + i] = 0U;
    }
    fence_io();
}

static int guards_intact(volatile unsigned char *memory, unsigned seed) {
    for (unsigned i = 0U; i < DMA_FIXTURE_BYTES; ++i) {
        if (memory[DMA_FIXTURE_GUARD + i] !=
            dma_fixture_pattern(i, seed)) {
            return 0;
        }
    }
    for (unsigned block = 0U; block < 2U; ++block) {
        for (unsigned i = 0U; i < DMA_FIXTURE_GUARD; ++i) {
            if (memory[block * DMA_FIXTURE_SPAN + i] != 0xA5U ||
                memory[block * DMA_FIXTURE_SPAN + DMA_FIXTURE_GUARD +
                       DMA_FIXTURE_BYTES + i] != 0xA5U) {
                return 0;
            }
        }
    }
    return 1;
}

static int same_snapshot(const mipi_snapshot_t *before,
                         const mipi_snapshot_t *after) {
    if (before->cpu != after->cpu || before->sys != after->sys ||
        before->phy != after->phy || before->valid != after->valid ||
        before->csi_bridge != after->csi_bridge) {
        return 0;
    }
    for (unsigned i = 0U; i < 7U; ++i) {
        if (before->dsi[i] != after->dsi[i]) return 0;
    }
    for (unsigned i = 0U; i < 4U; ++i) {
        if (before->csi[i] != after->csi[i]) return 0;
    }
    for (unsigned i = 0U; i < 3U; ++i) {
        if (before->dma[i] != after->dma[i]) return 0;
    }
    for (unsigned channel = 0U; channel < 4U; ++channel) {
        for (unsigned i = 0U; i < 7U; ++i) {
            if (before->channel[channel][i] !=
                after->channel[channel][i]) {
                return 0;
            }
        }
    }
    return 1;
}

static int restore_channel_config(
    const uint32_t saved_config[DMA_CAMERA_CONFIG_WORDS],
    uint32_t saved_signal) {
    for (unsigned i = 0U; i < DMA_CAMERA_CONFIG_WORDS; ++i) {
        uintptr_t address = DMA_CAMERA_CHANNEL_BASE + config_offsets[i];
        write32(address, saved_config[i]);
        if (read32(address) != saved_config[i]) return 0;
    }
    uint32_t current_signal = read32(DMA_CAMERA_SIGNAL);
    uint32_t desired_signal =
        (current_signal & ~DMA_CAMERA_SIGNAL_RW) |
        (saved_signal & DMA_CAMERA_SIGNAL_RW);
    write32(DMA_CAMERA_SIGNAL, desired_signal);
    return (read32(DMA_CAMERA_SIGNAL) & DMA_CAMERA_SIGNAL_RW) ==
           (saved_signal & DMA_CAMERA_SIGNAL_RW);
}

/* After the active stop, prove natural completion on the same channel.
 * Use the 64-bit M2M control word already qualified by native_vdma_count_probe.
 * Keep global CFG enabled between blocks. Never rearm on an ambiguous stop. */
static void qualify_rearm(uint32_t begin, volatile unsigned char *memory,
                          const uint32_t *saved_config, uint32_t saved_signal,
                          const mipi_snapshot_t *before) {
    static const unsigned sizes[] = {1, 8, 255, 256, 257, 4095, 4096, 9};
    const uintptr_t base = DMA_CAMERA_CHANNEL_BASE;
    const uint32_t source = begin + DMA_FIXTURE_GUARD;
    const uint32_t target = source + DMA_FIXTURE_SPAN;
    volatile unsigned char *dst = memory + DMA_FIXTURE_SPAN + DMA_FIXTURE_GUARD;
    if (!dma_fixture_configure_channel(base, source, target,
                                       DMA_FIXTURE_BYTES, read32, write32))
        halt("rearm-config");
    write32(base + 0x18U, 0x1B05U);
    if (read32(base + 0x18U) != 0x1B05U) halt("rearm-width");
    write32(DMA_CAMERA_CFG, 1U);
    /* STATUS0 is read-only and retains the previous completed count.
     * End with a one-item copy to recover the original zero observation. */
    for (unsigned sample = 0; sample < 33; ++sample) {
        unsigned items = sizes[sample % (sizeof sizes / sizeof *sizes)];
        unsigned bytes = items * 8U;
        if (bytes > DMA_FIXTURE_BYTES || read32(DMA_CAMERA_CFG) != 1U ||
            read32(DMA_CAMERA_CHEN0) || read32(DMA_CAMERA_ABORT) ||
            read32(DMA_CAMERA_CHANNEL_STATUS0) || read32(DMA_CAMERA_CHANNEL_STATUS1) ||
            read32(DMA_CAMERA_COMMON_STATUS) || read32(DMA_CAMERA_GLOBAL_INTSTATUS0) ||
            (read32(DMA_CAMERA_FIFO) & 0x7FFFU)) halt("rearm-busy");
        fill(memory, sample);
        write32(base, source);
        write32(base + 8U, target);
        write32(base + 0x10U, items - 1U);
        if (read32(base) != source || read32(base + 8U) != target ||
            read32(base + 0x10U) != items - 1U) halt("rearm-readback");
        write32(DMA_CAMERA_CHEN0, DMA_CAMERA_CHEN_ENABLE);
        uint32_t status = 0;
        unsigned polls = 0;
        for (; polls < DMA_CAMERA_ACTIVE_POLL_LIMIT; ++polls) {
            status = read32(DMA_CAMERA_CHANNEL_STATUS0);
            if (status & (DMA_FIXTURE_ERRORS | DMA_FIXTURE_DISABLED)) break;
            if ((status & DMA_FIXTURE_DONE) && !read32(DMA_CAMERA_CHEN0)) break;
        }
        if (polls == DMA_CAMERA_ACTIVE_POLL_LIMIT ||
            status != DMA_FIXTURE_DONE ||
            read32(DMA_CAMERA_CHEN0) || read32(DMA_CAMERA_ABORT) ||
            read32(DMA_CAMERA_CHANNEL_STATUS1) || read32(DMA_CAMERA_COMMON_STATUS) ||
            (read32(DMA_CAMERA_FIFO) & 0x7FFFU)) {
            field("DMA_CAMERA_FAULT status=", status);
            maia_console_puts("\n");
            halt("rearm-incomplete");
        }
        fence_io();
        uint32_t raw = read32(base + 0x30U);
        unsigned matched = 0, tail = 1;
        for (unsigned i = 0; i < bytes; ++i)
            if (dst[i] == dma_fixture_pattern(i, sample)) ++matched;
        for (unsigned i = bytes; i < DMA_FIXTURE_BYTES; ++i)
            if (dst[i]) tail = 0;
        int guards = guards_intact(memory, sample);
        field("DMA_CAMERA_COUNT index=", sample);
        field(" items=", items);
        field(" raw=", raw);
        field(" status=", status);
        field(" matched=", matched);
        field(" tail=", tail);
        field(" guards=", (unsigned)guards);
        maia_console_puts("\n");
        if (matched != bytes || !tail || !guards || raw != items - 1U)
            halt("rearm-data");
        write32(DMA_CAMERA_CLEAR, status);
        if (read32(DMA_CAMERA_CHANNEL_STATUS0) || read32(base + 0x30U) != raw)
            halt("rearm-count-retention");
    }
    write32(DMA_CAMERA_CFG, 0U);
    mipi_snapshot_t after;
    if (read32(DMA_CAMERA_CFG) || read32(DMA_CAMERA_CHEN0) || read32(DMA_CAMERA_ABORT) ||
        read32(DMA_CAMERA_CHANNEL_STATUS0) || read32(DMA_CAMERA_CHANNEL_STATUS1) ||
        read32(DMA_CAMERA_COMMON_STATUS) || read32(DMA_CAMERA_GLOBAL_INTSTATUS0) ||
        (read32(DMA_CAMERA_FIFO) & 0x7FFFU)) halt("rearm-idle");
    if (!restore_channel_config(saved_config, saved_signal)) halt("rearm-config-restore");
    if (!mipi_snapshot(&after, read32)) halt("rearm-snapshot");
    if (!same_snapshot(before, &after)) {
        for (unsigned c = 0; c < 4; ++c)
            for (unsigned i = 0; i < 7; ++i)
                if (before->channel[c][i] != after.channel[c][i]) {
                    field("DMA_CAMERA_DIFF channel=", c);
                    field(" field=", i);
                    field(" before=", before->channel[c][i]);
                    field(" after=", after.channel[c][i]);
                    maia_console_puts("\n");
                }
        halt("rearm-restore");
    }
    maia_console_puts("DMA_CAMERA_REARM blocks=00000021 restored=00000001\n");
}

void maia_boot_main(void) {
    maia_console_puts("MAIA_VDMA_CAMERA_CHANNEL_STOP_BOOT\n");
    maia_console_puts(
        "MAIA_VDMA_CAMERA_CHANNEL_STOP_PROBE schema=2 owned-sram channel=1\n");
    uint32_t hart = 0U;
    uint32_t mstatus = 0U;
    __asm__ volatile("csrr %0, mhartid" : "=r"(hart));
    __asm__ volatile("csrr %0, mstatus" : "=r"(mstatus));
    if (hart != 0U || (mstatus & 8U) != 0U) halt("context");

    uint32_t begin = (uint32_t)(uintptr_t)__maia_dma_start;
    uint32_t end = (uint32_t)(uintptr_t)__maia_dma_end;
    if (!dma_fixture_layout(begin, end, (uint32_t)(uintptr_t)__bss_end,
                            (uint32_t)(uintptr_t)__stack_bottom) ||
        (uint32_t)(uintptr_t)reserved != begin) {
        halt("layout");
    }

    mipi_snapshot_t before;
    mipi_snapshot_t after;
    if (!mipi_snapshot(&before, read32) ||
        (before.valid & MIPI_DMA) == 0U ||
        before.dma[0] != 0U || before.dma[1] != 0U ||
        before.dma[2] != 0U || before.channel[DMA_FIXTURE_CAMERA_CHANNEL][2] != 0U ||
        (read32(DMA_CAMERA_CHEN0) & DMA_CAMERA_ALL_CHEN_MASK) != 0U ||
        (read32(DMA_CAMERA_ABORT) & 0xFU) != 0U ||
        (read32(DMA_CAMERA_RESET) & 1U) != 0U ||
        (read32(DMA_CAMERA_GLOBAL_INTSTATUS0) & 0xFU) != 0U ||
        read32(DMA_CAMERA_COMMON_STATUS) != 0U ||
        read32(DMA_CAMERA_CHANNEL_STATUS0) != 0U ||
        read32(DMA_CAMERA_CHANNEL_STATUS1) != 0U ||
        (read32(DMA_CAMERA_FIFO) & 0x7FFFU) != 0U) {
        halt("initial-state");
    }

    uint32_t saved_config[DMA_CAMERA_CONFIG_WORDS];
    for (unsigned i = 0U; i < DMA_CAMERA_CONFIG_WORDS; ++i) {
        saved_config[i] =
            read32(DMA_CAMERA_CHANNEL_BASE + config_offsets[i]);
    }
    uint32_t saved_signal = read32(DMA_CAMERA_SIGNAL);
    int config_reset =
        dma_fixture_ch2_configuration_matches_reset(saved_config);
    if (!config_reset) {
        for (unsigned i = 0U; i < DMA_CAMERA_CONFIG_WORDS; ++i) {
            field("DMA_CAMERA_RESET index=", i);
            field(" word=", saved_config[i]);
            maia_console_puts("\n");
        }
        field("DMA_CAMERA_SIGNAL word=", saved_signal);
        maia_console_puts("\n");
        halt("channel-not-reset");
    }

    uint32_t cache_line = maia_probe_cache_line_size();
    if (!(cache_line == 16U || cache_line == 32U || cache_line == 64U ||
          cache_line == 128U) ||
        maia_probe_cache_writeback_invalidate(0x10U, begin,
                                              DMA_FIXTURE_TOTAL) != 0) {
        halt("cache-prepare");
    }
    fence_io();

    volatile unsigned char *memory =
        (volatile unsigned char *)(uintptr_t)(begin + DMA_FIXTURE_ALIAS);
    volatile unsigned char *destination =
        memory + DMA_FIXTURE_SPAN + DMA_FIXTURE_GUARD;
    field("DMA_CAMERA_MEMORY start=", begin);
    field(" end=", end);
    field(" alias=", begin + DMA_FIXTURE_ALIAS);
    field(" bytes=", DMA_FIXTURE_BYTES);
    field(" cache_line=", cache_line);
    maia_console_puts(" prepared=00000001\n");
    fill(memory, 73U);

    if (!dma_fixture_configure_channel(
            DMA_CAMERA_CHANNEL_BASE, begin + DMA_FIXTURE_GUARD,
            begin + DMA_FIXTURE_SPAN + DMA_FIXTURE_GUARD,
            DMA_FIXTURE_BYTES, read32, write32)) {
        write32(DMA_CAMERA_CFG, 0U);
        if (read32(DMA_CAMERA_CFG) != 0U ||
            !restore_channel_config(saved_config, saved_signal)) {
            halt("channel-config-cleanup");
        }
        halt("channel-config");
    }
    write32(DMA_CAMERA_CFG, 1U);
    if (read32(DMA_CAMERA_CFG) != 1U) {
        write32(DMA_CAMERA_CFG, 0U);
        if (read32(DMA_CAMERA_CFG) != 0U ||
            !restore_channel_config(saved_config, saved_signal)) {
            halt("global-enable-cleanup");
        }
        halt("global-enable");
    }
    fence_io();
    write32(DMA_CAMERA_CHEN0, DMA_CAMERA_CHEN_ENABLE);

    uint32_t active_chen0 = 0U;
    uint32_t active_abort = 0U;
    uint32_t status_before = 0U;
    int active = 0;
    for (unsigned i = 0U; i < DMA_CAMERA_ACTIVE_POLL_LIMIT; ++i) {
        active_chen0 = read32(DMA_CAMERA_CHEN0);
        active_abort = read32(DMA_CAMERA_ABORT);
        status_before = read32(DMA_CAMERA_CHANNEL_STATUS0);
        if ((active_chen0 & DMA_FIXTURE_CAMERA_CHANNEL_BIT) != 0U &&
            (active_abort & DMA_FIXTURE_CAMERA_CHANNEL_BIT) == 0U &&
            destination[1023U] == dma_fixture_pattern(1023U, 73U) &&
            (status_before & (DMA_FIXTURE_DONE | DMA_FIXTURE_DISABLED |
                              DMA_FIXTURE_ERRORS)) == 0U) {
            active = 1;
            break;
        }
    }

    write32(DMA_CAMERA_CHEN0, DMA_CAMERA_CHEN_DISABLE);
    uint32_t stop_status = 0U;
    uint32_t stop_chen0 = 0U;
    uint32_t stop_abort = 0U;
    unsigned stop_polls = 0U;
    int stopped = 0;
    for (unsigned i = 0U; i < DMA_CAMERA_CHANNEL_POLL_LIMIT; ++i) {
        stop_polls = i + 1U;
        stop_status = read32(DMA_CAMERA_CHANNEL_STATUS0);
        stop_chen0 = read32(DMA_CAMERA_CHEN0);
        stop_abort = read32(DMA_CAMERA_ABORT);
        if (dma_fixture_active_stop_acknowledged(
                stop_status, channel_active(stop_chen0, stop_abort))) {
            stopped = 1;
            break;
        }
    }
    if (!stopped) {
        field("DMA_CAMERA_STOP active=", (uint32_t)active);
        field(" requested=", DMA_FIXTURE_CAMERA_CHANNEL_BIT);
        field(" polls=", stop_polls);
        field(" status=", stop_status);
        field(" chen0_before=", active_chen0);
        field(" abort_before=", active_abort);
        field(" status_before=", status_before);
        field(" chen0_after=", stop_chen0);
        field(" abort_after=", stop_abort);
        maia_console_puts("\n");
        halt("channel-stop-unverified");
    }

    unsigned copied = 0U;
    unsigned bad = 0U;
    int tail = 0;
    for (unsigned i = 0U; i < DMA_FIXTURE_BYTES; ++i) {
        unsigned value = destination[i];
        if (value == 0U) {
            tail = 1;
        } else if (value != dma_fixture_pattern(i, 73U) || tail) {
            ++bad;
        } else {
            ++copied;
        }
    }
    int guards = guards_intact(memory, 73U);
    int stable = 1;
    for (unsigned pass = 0U; pass < 8U; ++pass) {
        for (unsigned i = 0U; i < DMA_FIXTURE_BYTES; ++i) {
            unsigned expected =
                i < copied ? dma_fixture_pattern(i, 73U) : 0U;
            if (destination[i] != expected) stable = 0;
        }
    }

    write32(DMA_CAMERA_CLEAR, stop_status & DMA_FIXTURE_DISABLED);
    int status_clear = read32(DMA_CAMERA_CHANNEL_STATUS0) == 0U &&
                       read32(DMA_CAMERA_CHANNEL_STATUS1) == 0U;
    int config_restored =
        restore_channel_config(saved_config, saved_signal);
    write32(DMA_CAMERA_CFG, 0U);
    unsigned cfg_polls = 0U;
    uint32_t cfg = 1U;
    for (unsigned i = 0U; i < DMA_CAMERA_CHANNEL_POLL_LIMIT; ++i) {
        cfg_polls = i + 1U;
        cfg = read32(DMA_CAMERA_CFG);
        if (cfg == 0U) break;
    }
    if (cfg != 0U) {
        field("DMA_CAMERA_CLEANUP cfg=", cfg);
        field(" polls=", cfg_polls);
        maia_console_puts("\n");
        halt("global-restore");
    }

    int snapshot_ok = mipi_snapshot(&after, read32);
    int preserved = snapshot_ok && same_snapshot(&before, &after);
    uint32_t final_chen0 = read32(DMA_CAMERA_CHEN0);
    uint32_t final_abort = read32(DMA_CAMERA_ABORT);
    uint32_t final_fifo = read32(DMA_CAMERA_FIFO) & 0x7FFFU;
    uint32_t final_status0 = read32(DMA_CAMERA_CHANNEL_STATUS0);
    uint32_t final_status1 = read32(DMA_CAMERA_CHANNEL_STATUS1);
    uint32_t final_common = read32(DMA_CAMERA_COMMON_STATUS);
    int restored = config_restored && status_clear &&
                   (final_chen0 & DMA_CAMERA_ALL_CHEN_MASK) == 0U &&
                   final_abort == 0U && final_fifo == 0U &&
                   final_status0 == 0U && final_status1 == 0U &&
                   final_common == 0U;

    field("DMA_CAMERA_STOP active=", (uint32_t)active);
    field(" requested=", DMA_FIXTURE_CAMERA_CHANNEL_BIT);
    field(" polls=", stop_polls);
    field(" status=", stop_status);
    field(" chen0_before=", active_chen0);
    field(" abort_before=", active_abort);
    field(" status_before=", status_before);
    field(" chen0_after=", stop_chen0);
    field(" abort_after=", stop_abort);
    maia_console_puts("\n");
    field("DMA_CAMERA_VERIFY copied=", copied);
    field(" bad=", bad);
    field(" guards=", (uint32_t)guards);
    field(" stable=", (uint32_t)stable);
    field(" preserved=", (uint32_t)preserved);
    field(" restored=", (uint32_t)restored);
    field(" cfg=", cfg);
    field(" channels=", final_chen0 & DMA_CAMERA_ALL_CHEN_MASK);
    field(" abort=", final_abort);
    field(" fifo=", final_fifo);
    field(" status0=", final_status0);
    field(" status1=", final_status1);
    field(" common=", final_common);
    maia_console_puts("\n");
    if (!active || copied == 0U || copied >= DMA_FIXTURE_BYTES || bad != 0U ||
        !guards || !stable || !preserved || !restored ||
        stop_status != DMA_FIXTURE_DISABLED) {
        halt("verification");
    }
    qualify_rearm(begin, memory, saved_config, saved_signal, &before);
    maia_console_puts("MAIA_NATIVE_VDMA_CAMERA_CHANNEL_STOP_PASS\n");
    for (;;) __asm__ volatile("wfi");
}
