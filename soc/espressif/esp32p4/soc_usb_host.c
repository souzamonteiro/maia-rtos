/* ESP32-P4 DWC2 USB host, product driver for the Tab5 USB-A root port.
 *
 * Register sequence validated by tests/hardware/native_usb_host_port_probe.c
 * (port bring-up, EP0 enumeration, MSC bulk on a SanDisk drive). This driver
 * keeps that sequence and adds bounded waits, partial-progress NAK retries,
 * distinct STALL/disconnect reporting and bounce buffering. */
#include <maia/soc/esp32p4_usb_host.h>

#include <maia/kernel.h>
#include <maia/soc/esp32p4_cache.h>
#include <maia/soc/esp32p4_regs.h>
#include <maia/soc/esp32p4_sram.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define HP_CLK (MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0x18U)
#define LP_USB (MAIA_ESP32P4_LP_CLKRST_BASE + 0x48U)
#define HP_USB (MAIA_ESP32P4_HP_SYS_BASE + 0x15cU)
#define USB_SYS_CLK (1U << 16)
#define USB_PHY_CLK (1U << 30)
#define USB_CORE_RESET (1U << 2)
#define USB_PHY_RESET (1U << 1)
#define USB_SUSPENDM (1U << 21)
#define UTMI_LS_CONFIG 0x5009c018U
#define UTMI_LS_PARALLEL_KEEPALIVE ((1U << 3) | 1U)

#define DWC_REG(offset) MAIA_MMIO32(0x50000000U + (offset))
#define DWC_AHB_CONFIG DWC_REG(0x008U)
#define DWC_USB_CONFIG DWC_REG(0x00cU)
#define DWC_RESET DWC_REG(0x010U)
#define DWC_INT_STATUS DWC_REG(0x014U)
#define DWC_INT_MASK DWC_REG(0x018U)
#define DWC_RX_FIFO DWC_REG(0x024U)
#define DWC_NPTX_FIFO DWC_REG(0x028U)
#define DWC_CORE_ID DWC_REG(0x040U)
#define DWC_HW_CONFIG3 DWC_REG(0x04cU)
#define DWC_HW_CONFIG4 DWC_REG(0x050U)
#define DWC_PTX_FIFO DWC_REG(0x100U)
#define DWC_HOST_CONFIG DWC_REG(0x400U)
#define DWC_HOST_CHANNEL_INT_MASK DWC_REG(0x418U)
#define DWC_HOST_PORT DWC_REG(0x440U)
#define DWC_CH0_CHAR DWC_REG(0x500U)
#define DWC_CH0_SPLIT DWC_REG(0x504U)
#define DWC_CH0_INT DWC_REG(0x508U)
#define DWC_CH0_INT_MASK DWC_REG(0x50cU)
#define DWC_CH0_SIZE DWC_REG(0x510U)
#define DWC_CH0_DMA DWC_REG(0x514U)

#define DWC_CORE_ID_VALUE 0x4f54400aU
#define DWC_AHB_DMA (1U << 5)
#define DWC_AHB_IRQ_DMA (DWC_AHB_DMA | 1U)
#define DWC_FORCE_DEVICE (1U << 30)
#define DWC_FORCE_HOST (1U << 29)
#define DWC_PHY_SELECT_MASK ((1U << 6) | (1U << 4))
#define DWC_PHY_WIDTH_16 (1U << 3)
#define DWC_HNP_SRP ((1U << 9) | (1U << 8))
#define DWC_TIMEOUT_CAL_MASK 7U
#define DWC_HOST_MODE 1U
#define DWC_FIFO_FLUSH ((0x10U << 6) | (1U << 5) | (1U << 4))
#define DWC_FIFO_FLUSHING ((1U << 5) | (1U << 4))
#define DWC_DESC_DMA (1U << 23)
#define DWC_PERIODIC_SCHED (1U << 26)

#define PORT_CONNECTED 1U
#define PORT_CONNECT_DETECTED (1U << 1)
#define PORT_ENABLED (1U << 2)
#define PORT_ENABLE_CHANGED (1U << 3)
#define PORT_OVERCURRENT (1U << 4)
#define PORT_OVERCURRENT_CHANGED (1U << 5)
#define PORT_RESET (1U << 8)
#define PORT_POWER (1U << 12)
#define PORT_SPEED_SHIFT 17U
#define PORT_SPEED_MASK 3U
#define PORT_READY (PORT_CONNECTED | PORT_POWER)
#define PORT_LIVE_MASK (PORT_READY | PORT_ENABLED | PORT_OVERCURRENT)
#define PORT_LIVE (PORT_READY | PORT_ENABLED)
/* HPRT mixes control, status and W1C bits; writing ENABLED would disable. */
#define PORT_CLEAR_CHANGES (PORT_CONNECT_DETECTED | PORT_ENABLE_CHANGED | \
                            PORT_OVERCURRENT_CHANGED)

#define CH_ENABLE (1U << 31)
#define CH_DISABLE (1U << 30)
#define CH_DEVICE_SHIFT 22U
#define CH_TYPE_SHIFT 18U
#define CH_IN (1U << 15)
#define CH_EP_SHIFT 11U
#define CH_TYPE_CONTROL 0U
#define CH_TYPE_BULK 2U
#define CH_XFER_COMPLETE (1U << 0)
#define CH_HALTED (1U << 1)
#define CH_AHB_ERROR (1U << 2)
#define CH_STALL (1U << 3)
#define CH_NAK (1U << 4)
#define CH_NYET (1U << 6)
#define CH_XACT_ERROR (1U << 7)
#define CH_BABBLE (1U << 8)
#define CH_FRAME_OVERRUN (1U << 9)
#define CH_TOGGLE_ERROR (1U << 10)
#define CH_BNA (1U << 11)
#define CH_XCS_ERROR (1U << 12)
#define CH_HARD_ERRORS (CH_AHB_ERROR | CH_XACT_ERROR | CH_FRAME_OVERRUN | \
                        CH_TOGGLE_ERROR | CH_BNA | CH_XCS_ERROR)
#define CH_ALL_INTERRUPTS 0x3fffU
#define HCTSIZ_DO_PING (1U << 31)
#define HCTSIZ_DATA1 (2U << 29)
#define HCTSIZ_SCHED_ALL 0xffU

#define QTD_ACTIVE (1U << 31)
#define QTD_STATUS (3U << 28)
#define QTD_HALT ((1U << 26) | (1U << 25))
#define QTD_SETUP (1U << 24)
#define QTD_REMAIN 0x1ffffU

#define DMA_UNCACHED_ALIAS_OFFSET 0x40000000U
#define DMA_SRAM_START 0x4ff00000U
#define DMA_SRAM_END 0x4ffc0000U
#define EP0_BYTES 512U
#define BOUNCE_BYTES 4096U
#define BUSY_SPIN_US 300U
#define HALT_TIMEOUT_US 20000U

typedef struct {
    uint32_t status;
    uint32_t buffer;
} usb_qtd_t;

/* Accessed by the CPU only through the uncached alias after one cache
 * writeback/invalidate; size and alignment keep other data off its lines. */
static struct usb_dma {
    _Alignas(512) usb_qtd_t qtd[2];
    _Alignas(64) uint8_t setup[64];
    _Alignas(128) uint8_t ep0[EP0_BYTES];
    _Alignas(128) uint8_t bulk[BOUNCE_BYTES];
} g_dma MAIA_SRAM_HIGH_BSS __attribute__((aligned(512)));

static int g_started;
static int g_dma_ready;
static maia_esp32p4_usb_host_stats_t g_stats;

static inline void fence_io(void) {
    __asm__ volatile("fence iorw, iorw" ::: "memory");
}

static void update(uintptr_t reg, uint32_t mask, uint32_t value) {
    MAIA_MMIO32(reg) = (MAIA_MMIO32(reg) & ~mask) | value;
    fence_io();
}

static volatile uint8_t *uncached(const void *cached) {
    return (volatile uint8_t *)((uintptr_t)cached + DMA_UNCACHED_ALIAS_OFFSET);
}

static uint32_t dma_address(const void *cached) {
    return (uint32_t)(uintptr_t)cached;
}

static void copy_to_dma(volatile uint8_t *dst, const uint8_t *src, uint32_t n) {
    uint32_t i = 0U;
    if ((((uintptr_t)dst | (uintptr_t)src) & 3U) == 0U) {
        for (; i + 4U <= n; i += 4U) {
            uint32_t word;
            memcpy(&word, src + i, 4U);
            *(volatile uint32_t *)(dst + i) = word;
        }
    }
    for (; i < n; ++i) dst[i] = src[i];
}

static void copy_from_dma(uint8_t *dst, const volatile uint8_t *src, uint32_t n) {
    uint32_t i = 0U;
    if ((((uintptr_t)dst | (uintptr_t)src) & 3U) == 0U) {
        for (; i + 4U <= n; i += 4U) {
            const uint32_t word = *(const volatile uint32_t *)(src + i);
            memcpy(dst + i, &word, 4U);
        }
    }
    for (; i < n; ++i) dst[i] = src[i];
}

static void sleep_ms(uint32_t ms) {
    maia_task_delay_ticks(ms == 0U ? 1U : ms);
}

static uint64_t deadline_after_ms(uint32_t timeout_ms) {
    return maia_time_us() + (uint64_t)timeout_ms * 1000U;
}

static int port_live(uint32_t port) {
    return (port & PORT_LIVE_MASK) == PORT_LIVE;
}

static void reset_controller(void) {
    update(LP_USB, USB_CORE_RESET | USB_PHY_RESET, USB_CORE_RESET | USB_PHY_RESET);
    update(LP_USB, USB_CORE_RESET | USB_PHY_RESET, USB_CORE_RESET);
    update(LP_USB, USB_CORE_RESET, 0U);
}

static int prepare_dma(void) {
    const uintptr_t base = (uintptr_t)&g_dma;
    if (g_dma_ready) return 1;
    if (base < DMA_SRAM_START || base + sizeof(g_dma) > DMA_SRAM_END) return 0;
    if (maia_esp32p4_cache_writeback_invalidate((uint32_t)base,
                                                (uint32_t)sizeof(g_dma)) != 0)
        return 0;
    g_dma_ready = 1;
    return 1;
}

maia_usb_result_t maia_esp32p4_usb_host_start(void) {
    if (g_started) return MAIA_USB_OK;
    if (!prepare_dma()) return MAIA_USB_UNSUPPORTED;

    update(HP_CLK, USB_SYS_CLK, USB_SYS_CLK);
    update(LP_USB, USB_PHY_CLK, USB_PHY_CLK);
    reset_controller();
    update(HP_USB, USB_SUSPENDM, USB_SUSPENDM);
    update(UTMI_LS_CONFIG, UTMI_LS_PARALLEL_KEEPALIVE, UTMI_LS_PARALLEL_KEEPALIVE);
    if (DWC_CORE_ID != DWC_CORE_ID_VALUE) {
        maia_esp32p4_usb_host_stop();
        return MAIA_USB_UNSUPPORTED;
    }

    DWC_INT_MASK = 0U;
    DWC_AHB_CONFIG &= ~DWC_AHB_IRQ_DMA;
    DWC_USB_CONFIG = (DWC_USB_CONFIG & ~(DWC_FORCE_DEVICE | DWC_PHY_SELECT_MASK |
                                        DWC_HNP_SRP | DWC_TIMEOUT_CAL_MASK)) |
                     DWC_FORCE_HOST | DWC_PHY_WIDTH_16 | 5U;
    sleep_ms(100U);
    if (!(DWC_INT_STATUS & DWC_HOST_MODE) || !(DWC_HW_CONFIG4 & (1U << 31))) {
        maia_esp32p4_usb_host_stop();
        return MAIA_USB_UNSUPPORTED;
    }
    DWC_HOST_PORT = PORT_POWER;
    g_started = 1;
    return MAIA_USB_OK;
}

void maia_esp32p4_usb_host_stop(void) {
    /* Registers are only reachable with the bus clock on and core out of reset. */
    const int core_live = (MAIA_MMIO32(HP_CLK) & USB_SYS_CLK) != 0U &&
                          (MAIA_MMIO32(LP_USB) & USB_CORE_RESET) == 0U;
    if (core_live && DWC_CORE_ID == DWC_CORE_ID_VALUE &&
        (DWC_INT_STATUS & DWC_HOST_MODE))
        DWC_HOST_PORT = 0U;
    update(LP_USB, USB_CORE_RESET | USB_PHY_RESET, USB_CORE_RESET | USB_PHY_RESET);
    update(HP_USB, USB_SUSPENDM, 0U);
    update(LP_USB, USB_PHY_CLK, 0U);
    update(HP_CLK, USB_SYS_CLK, 0U);
    g_started = 0;
}

int maia_esp32p4_usb_host_started(void) {
    return g_started;
}

int maia_esp32p4_usb_host_connected(void) {
    return g_started && (DWC_HOST_PORT & PORT_CONNECTED) != 0U;
}

int maia_esp32p4_usb_host_port_ready(void) {
    return g_started && port_live(DWC_HOST_PORT);
}

static int configure_fifos(void) {
    const unsigned fifo_depth = DWC_HW_CONFIG3 >> 16;
    const unsigned nptx_lines = 1024U / 4U;
    const unsigned ptx_lines = 1024U / 8U;
    if (fifo_depth < nptx_lines + ptx_lines + 130U) return 0;
    const unsigned rx_lines = fifo_depth - nptx_lines - ptx_lines;
    DWC_RX_FIFO = rx_lines;
    DWC_NPTX_FIFO = (nptx_lines << 16) | rx_lines;
    DWC_PTX_FIFO = (ptx_lines << 16) | (rx_lines + nptx_lines);
    DWC_RESET = DWC_FIFO_FLUSH;
    for (unsigned i = 0U; DWC_RESET & DWC_FIFO_FLUSHING; ++i) {
        if (i == 100000U) return 0;
    }
    return 1;
}

maia_usb_result_t maia_esp32p4_usb_host_reset_port(uint32_t debounce_ms,
                                                   uint32_t timeout_ms,
                                                   maia_usb_speed_t *speed) {
    if (!g_started || speed == NULL) return MAIA_USB_INVALID;
    ++g_stats.port_resets;
    DWC_HOST_PORT = PORT_POWER | PORT_CLEAR_CHANGES;

    uint32_t stable = 0U;
    for (uint32_t waited = 0U; stable < debounce_ms; ++waited) {
        if (waited >= timeout_ms) return MAIA_USB_DISCONNECTED;
        sleep_ms(1U);
        const uint32_t port = DWC_HOST_PORT;
        g_stats.last_hprt = port;
        if (port & PORT_OVERCURRENT) return MAIA_USB_IO_ERROR;
        stable = (port & PORT_READY) == PORT_READY ? stable + 1U : 0U;
    }

    DWC_HOST_PORT = PORT_POWER | PORT_RESET;
    sleep_ms(55U);
    DWC_HOST_PORT = PORT_POWER;
    sleep_ms(20U);
    const uint32_t port = DWC_HOST_PORT;
    g_stats.last_hprt = port;
    if ((port & PORT_READY) != PORT_READY) return MAIA_USB_DISCONNECTED;
    if ((port & (PORT_LIVE_MASK | PORT_RESET)) != PORT_LIVE) return MAIA_USB_IO_ERROR;
    const uint32_t raw_speed = (port >> PORT_SPEED_SHIFT) & PORT_SPEED_MASK;
    if (raw_speed > MAIA_USB_SPEED_FULL) return MAIA_USB_UNSUPPORTED;
    *speed = (maia_usb_speed_t)raw_speed;

    if (!configure_fifos()) return MAIA_USB_IO_ERROR;
    DWC_HOST_CONFIG = (DWC_HOST_CONFIG & ~DWC_PERIODIC_SCHED) | DWC_DESC_DMA;
    DWC_AHB_CONFIG = DWC_AHB_DMA;
    DWC_CH0_INT_MASK = CH_ALL_INTERRUPTS;
    DWC_HOST_CHANNEL_INT_MASK |= 1U;
    DWC_INT_STATUS = 0xffffffffU;
    DWC_INT_MASK |= (1U << 25) | (1U << 24);
    return MAIA_USB_OK;
}

static int halt_channel(uint32_t ctl) {
    if (!(DWC_CH0_CHAR & CH_ENABLE)) return 1;
    DWC_CH0_CHAR = ctl | CH_DISABLE | CH_ENABLE;
    const uint64_t start = maia_time_us();
    while (!(DWC_CH0_INT & CH_HALTED)) {
        if (maia_time_us() - start >= HALT_TIMEOUT_US) return 0;
    }
    DWC_CH0_INT = CH_ALL_INTERRUPTS;
    return !(DWC_CH0_CHAR & CH_ENABLE);
}

static uint32_t completed_packets(uint32_t bytes, uint32_t mps) {
    return bytes == 0U ? 1U : (bytes + mps - 1U) / mps;
}

/* One channel transfer of length bytes at dma_buffer. Restarts after a NAK
 * or NYET halt from the reported progress until the deadline. */
static maia_usb_result_t run_transfer(uint32_t ctl, uint32_t mps, int setup,
                                      uint32_t dma_buffer, uint32_t length,
                                      uint8_t *toggle, uint32_t *done,
                                      uint64_t deadline) {
    volatile usb_qtd_t *qtd = (volatile usb_qtd_t *)uncached(g_dma.qtd);
    const int in = (ctl & CH_IN) != 0U;
    int ping = 0;
    *done = 0U;
    ++g_stats.transfers;

    for (;;) {
        const uint32_t remaining = length - *done;
        qtd[0].buffer = remaining != 0U ? dma_buffer + *done : 0U;
        qtd[0].status = QTD_ACTIVE | QTD_HALT | (setup ? QTD_SETUP : 0U) | remaining;
        qtd[1].buffer = 0U;
        qtd[1].status = 0U;
        fence_io();
        DWC_CH0_INT = CH_ALL_INTERRUPTS;
        DWC_CH0_SPLIT = 0U;
        DWC_CH0_SIZE = (ping ? HCTSIZ_DO_PING : 0U) |
                       (!setup && (*toggle & 1U) ? HCTSIZ_DATA1 : 0U) |
                       HCTSIZ_SCHED_ALL;
        DWC_CH0_DMA = dma_address(&g_dma.qtd[0]);
        DWC_CH0_CHAR = ctl | CH_ENABLE;

        const uint64_t spin_until = maia_time_us() + BUSY_SPIN_US;
        uint32_t intr = 0U, port = 0U;
        int disable_requested = 0;
        for (;;) {
            port = DWC_HOST_PORT;
            intr = DWC_CH0_INT;
            if (!port_live(port) || (intr & (CH_HALTED | CH_STALL | CH_HARD_ERRORS)))
                break;
            if ((intr & CH_XFER_COMPLETE) && !disable_requested) {
                DWC_CH0_CHAR = ctl | CH_DISABLE | CH_ENABLE;
                disable_requested = 1;
            }
            const uint64_t now = maia_time_us();
            if (now >= deadline) break;
            if (now >= spin_until) sleep_ms(1U);
        }
        fence_io();
        const uint32_t status = qtd[0].status;
        g_stats.last_hcint = intr;
        g_stats.last_qtd = status;
        g_stats.last_hprt = port;

        if (!port_live(port)) {
            (void)halt_channel(ctl);
            ++g_stats.disconnects;
            return MAIA_USB_DISCONNECTED;
        }
        if (intr & CH_STALL) {
            (void)halt_channel(ctl);
            ++g_stats.stalls;
            return MAIA_USB_STALL;
        }
        if (intr & CH_HARD_ERRORS) {
            (void)halt_channel(ctl);
            ++g_stats.errors;
            return MAIA_USB_IO_ERROR;
        }
        if (!(intr & CH_HALTED)) {
            ++g_stats.timeouts;
            (void)halt_channel(ctl);
            return MAIA_USB_TIMEOUT;
        }
        if (intr & CH_BABBLE) {
            ++g_stats.errors;
            return MAIA_USB_PROTOCOL;
        }
        if (!(status & QTD_ACTIVE)) {
            const uint32_t remain = status & QTD_REMAIN;
            if ((status & QTD_STATUS) || remain > remaining) {
                ++g_stats.errors;
                return MAIA_USB_IO_ERROR;
            }
            const uint32_t moved = remaining - remain;
            *done += moved;
            if (!setup) *toggle ^= (uint8_t)(completed_packets(moved, mps) & 1U);
            if (!in && moved != remaining) {
                ++g_stats.errors;
                return MAIA_USB_IO_ERROR;
            }
            return MAIA_USB_OK;
        }
        /* Halted with the descriptor still active: the device NAKed/NYETed
         * before any packet was retired; restart the same descriptor. */
        if ((intr & (CH_NAK | CH_NYET)) && maia_time_us() < deadline) {
            ++g_stats.naks_retried;
            ping = !in && !setup;
            sleep_ms(1U);
            continue;
        }
        ++g_stats.timeouts;
        return MAIA_USB_TIMEOUT;
    }
}

static uint32_t channel_ctl(uint8_t address, uint8_t endpoint, uint32_t type,
                            uint32_t mps, int in) {
    return ((uint32_t)(address & 0x7fU) << CH_DEVICE_SHIFT) |
           (type << CH_TYPE_SHIFT) |
           ((uint32_t)(endpoint & 0x0fU) << CH_EP_SHIFT) |
           (in ? CH_IN : 0U) | (mps & 0x7ffU);
}

maia_usb_result_t maia_esp32p4_usb_host_control(uint8_t address,
                                                uint16_t ep0_mps,
                                                const uint8_t setup[8],
                                                void *data, uint32_t *actual,
                                                uint32_t timeout_ms) {
    if (actual != NULL) *actual = 0U;
    if (!g_started || setup == NULL || actual == NULL || address > 127U ||
        (ep0_mps != 8U && ep0_mps != 16U && ep0_mps != 32U && ep0_mps != 64U))
        return MAIA_USB_INVALID;
    const uint32_t length = (uint32_t)setup[6] | ((uint32_t)setup[7] << 8);
    const int data_in = (setup[0] & 0x80U) != 0U;
    if (length > EP0_BYTES || (length != 0U && data == NULL))
        return MAIA_USB_INVALID;
    if (!port_live(DWC_HOST_PORT)) return MAIA_USB_DISCONNECTED;

    const uint64_t deadline = deadline_after_ms(timeout_ms);
    uint8_t toggle = 0U;
    uint32_t moved = 0U;
    copy_to_dma(uncached(g_dma.setup), setup, 8U);
    maia_usb_result_t r = run_transfer(
        channel_ctl(address, 0U, CH_TYPE_CONTROL, ep0_mps, 0),
        ep0_mps, 1, dma_address(g_dma.setup), 8U, &toggle, &moved, deadline);
    if (r != MAIA_USB_OK) return r;
    if (moved != 8U) return MAIA_USB_IO_ERROR;

    if (length != 0U) {
        uint32_t transfer = length;
        if (data_in) {
            transfer = (length + ep0_mps - 1U) / ep0_mps * ep0_mps;
        } else {
            copy_to_dma(uncached(g_dma.ep0), (const uint8_t *)data, length);
        }
        toggle = 1U;
        r = run_transfer(channel_ctl(address, 0U, CH_TYPE_CONTROL, ep0_mps, data_in),
                         ep0_mps, 0, dma_address(g_dma.ep0), transfer, &toggle,
                         &moved, deadline);
        if (r != MAIA_USB_OK) return r;
        if (moved > length) return MAIA_USB_PROTOCOL;
        if (data_in) copy_from_dma((uint8_t *)data, uncached(g_dma.ep0), moved);
        *actual = moved;
    }

    toggle = 1U;
    r = run_transfer(channel_ctl(address, 0U, CH_TYPE_CONTROL, ep0_mps,
                                 length == 0U || !data_in),
                     ep0_mps, 0, 0U, 0U, &toggle, &moved, deadline);
    return r;
}

maia_usb_result_t maia_esp32p4_usb_host_bulk(uint8_t address,
                                             uint8_t endpoint, uint16_t mps,
                                             uint8_t *toggle, void *data,
                                             uint32_t length, uint32_t *actual,
                                             uint32_t timeout_ms) {
    if (actual != NULL) *actual = 0U;
    if (!g_started || toggle == NULL || actual == NULL || address > 127U ||
        (endpoint & 0x0fU) == 0U || (length != 0U && data == NULL) ||
        (mps != 8U && mps != 16U && mps != 32U && mps != 64U && mps != 512U))
        return MAIA_USB_INVALID;
    if (!port_live(DWC_HOST_PORT)) return MAIA_USB_DISCONNECTED;

    const int in = (endpoint & 0x80U) != 0U;
    const uint32_t ctl = channel_ctl(address, endpoint, CH_TYPE_BULK, mps, in);
    const uint64_t deadline = deadline_after_ms(timeout_ms);
    uint8_t *bytes = (uint8_t *)data;
    volatile uint8_t *bounce = uncached(g_dma.bulk);

    if (length == 0U) {
        uint32_t moved = 0U;
        return run_transfer(ctl, mps, 0, 0U, 0U, toggle, &moved, deadline);
    }
    while (*actual < length) {
        const uint32_t chunk = length - *actual < BOUNCE_BYTES ?
                               length - *actual : BOUNCE_BYTES;
        uint32_t transfer = chunk;
        uint32_t moved = 0U;
        if (in) {
            transfer = (chunk + mps - 1U) / mps * mps;
        } else {
            copy_to_dma(bounce, bytes + *actual, chunk);
        }
        maia_usb_result_t r = run_transfer(ctl, mps, 0, dma_address(g_dma.bulk),
                                           transfer, toggle, &moved, deadline);
        if (r != MAIA_USB_OK) return r;
        if (moved > chunk) {
            ++g_stats.errors;
            return MAIA_USB_PROTOCOL;
        }
        if (in) copy_from_dma(bytes + *actual, bounce, moved);
        *actual += moved;
        if (in && moved < transfer) break;
    }
    return MAIA_USB_OK;
}

void maia_esp32p4_usb_host_get_stats(maia_esp32p4_usb_host_stats_t *out) {
    if (out != NULL) *out = g_stats;
}
