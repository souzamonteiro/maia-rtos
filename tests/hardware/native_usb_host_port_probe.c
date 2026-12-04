/* Isolated USB-A root-port test, with optional high-speed EP0 descriptor reads. */
#include <maia/console.h>
#include <maia/drivers/pi4ioe5v6408.h>
#include <maia/drivers/serial_rx.h>
#include <maia/kernel.h>
#include <maia/soc/esp32p4_boot_i2c.h>
#include <maia/soc/esp32p4_regs.h>
#ifdef MAIA_NATIVE_PROBE_USB_HOST_EP0
#include <maia/soc/esp32p4_cache.h>
#ifdef MAIA_NATIVE_PROBE_USB_MSC_READ
#define USB_PROBE_MARKER "MAIA_USB_MSC"
#else
#define USB_PROBE_MARKER "MAIA_USB_HOST_EP0"
#endif
#else
#define USB_PROBE_MARKER "MAIA_USB_HOST_PORT"
#endif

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
#define DWC_INT_STATUS DWC_REG(0x014U)
#define DWC_INT_MASK DWC_REG(0x018U)
#define DWC_CORE_ID DWC_REG(0x040U)
#define DWC_HOST_PORT DWC_REG(0x440U)
#define DWC_AHB_DMA (1U << 5)
#define DWC_AHB_IRQ_DMA (DWC_AHB_DMA | 1U)
#define DWC_FORCE_DEVICE (1U << 30)
#define DWC_FORCE_HOST (1U << 29)
#define DWC_PHY_SELECT_MASK ((1U << 6) | (1U << 4))
#define DWC_PHY_WIDTH_16 (1U << 3)
#define DWC_HNP_SRP ((1U << 9) | (1U << 8))
#define DWC_TIMEOUT_CAL_MASK 7U
#define DWC_HOST_MODE 1U
#define PORT_CONNECTED 1U
#define PORT_ENABLED (1U << 2)
#define PORT_OVERCURRENT (1U << 4)
#define PORT_RESET (1U << 8)
#define PORT_POWER (1U << 12)
#define PORT_SPEED_SHIFT 17U
#define PORT_SPEED_MASK 3U
#define PORT_READY (PORT_CONNECTED | PORT_POWER)

#ifdef MAIA_NATIVE_PROBE_USB_HOST_EP0
#define DWC_RESET DWC_REG(0x010U)
#define DWC_RX_FIFO DWC_REG(0x024U)
#define DWC_NPTX_FIFO DWC_REG(0x028U)
#define DWC_HW_CONFIG3 DWC_REG(0x04cU)
#define DWC_HW_CONFIG4 DWC_REG(0x050U)
#define DWC_PTX_FIFO DWC_REG(0x100U)
#define DWC_HOST_CONFIG DWC_REG(0x400U)
#define DWC_HOST_CHANNEL_INT DWC_REG(0x414U)
#define DWC_HOST_CHANNEL_INT_MASK DWC_REG(0x418U)
#define DWC_CH0_CHAR DWC_REG(0x500U)
#define DWC_CH0_INT DWC_REG(0x508U)
#define DWC_CH0_INT_MASK DWC_REG(0x50cU)
#define DWC_CH0_SIZE DWC_REG(0x510U)
#define DWC_CH0_DMA DWC_REG(0x514U)
#define DWC_CH0_SPLIT DWC_REG(0x518U)
#define DWC_FIFO_FLUSH ((0x10U << 6) | (1U << 5) | (1U << 4))
#define DWC_DESC_DMA (1U << 23)
#define DWC_PERIODIC_SCHED (1U << 26)
#define DWC_CH_ENABLE (1U << 31)
#define DWC_CH_DISABLE (1U << 30)
#define DWC_CH_IN (1U << 15)
#define DWC_CH_EP_SHIFT 11U
#define DWC_CH_TYPE_SHIFT 18U
#define DWC_CH_DEVICE_SHIFT 22U
#define DWC_CH_HALTED (1U << 1)
#define DWC_CH_XFER_COMPLETE 1U
#define DWC_CH_NAK (1U << 4)
#define DWC_CH_ERRORS ((1U << 2) | (1U << 3) | (1U << 6) | (1U << 7) | (1U << 8) | (1U << 11) | (1U << 12))
#define DWC_QTD_ACTIVE (1U << 31)
#define DWC_QTD_STATUS (3U << 28)
#define DWC_QTD_HALT ((1U << 26) | (1U << 25))
#define DWC_QTD_SETUP (1U << 24)
#define DWC_QTD_REMAIN 0x1ffffU
#define DWC_HCTSIZ_DATA1 (2U << 29)
#define DMA_UNCACHED_ALIAS_OFFSET 0x40000000U
#define EP0_MPS 64U
#define EP0_ADDRESS 1U
#define DMA_BUFFER_BYTES 512U
#define USB_MSC_CONFIG_BYTES 512U
#define USB_BOT_CBW_SIGNATURE UINT32_C(0x43425355)
#define USB_BOT_CSW_SIGNATURE UINT32_C(0x53425355)
#define USB_SCSI_INQUIRY 0x12U
#define USB_SCSI_TEST_UNIT_READY 0x00U
#define USB_SCSI_REQUEST_SENSE 0x03U
#define USB_SCSI_READ_CAPACITY_10 0x25U
#define USB_SCSI_READ_10 0x28U

enum { EP0_SETUP, EP0_DATA, EP0_STATUS, EP0_STAGES };
typedef struct {
    uint32_t status;
    uint32_t buffer;
} usb_qtd_t;

static struct {
    _Alignas(512) usb_qtd_t qtd[EP0_STAGES];
    _Alignas(64) uint8_t setup[8];
    _Alignas(64) uint8_t data[DMA_BUFFER_BYTES];
} ep0_dma;
static _Alignas(128) uint8_t msc_data[DMA_BUFFER_BYTES];
static unsigned msc_bulk_in_ep;
static unsigned msc_bulk_out_ep;
static unsigned msc_bulk_in_mps;
static unsigned msc_bulk_out_mps;
static unsigned msc_interface;
static unsigned msc_configuration;
static unsigned msc_bulk_in_toggle;
static unsigned msc_bulk_out_toggle;
static unsigned msc_tag;
static uint32_t msc_last_lba;
static uint32_t msc_block_size;
static uint32_t msc_sense_key;
static uint32_t msc_sense_asc;
static uint32_t msc_sense_ascq;
static uint32_t msc_read_crc32;
static uint32_t msc_last_hcint;
static int msc_medium_ready;
#endif

#define TAB5_IO2 0x44U
#define TAB5_USB5V (1U << 3)
enum { VBUS_DIRECTION, VBUS_OUTPUT, VBUS_HIGH_Z, VBUS_REGS };
static const uint8_t vbus_regs[VBUS_REGS] = {
    MAIA_PI4IO_DIRECTION, MAIA_PI4IO_OUTPUT, MAIA_PI4IO_HIGH_Z
};
static const char hex[] = "0123456789abcdef";

void maia_display_putc(char c) { (void)c; }
void maia_display_refresh_dma_if_needed(void) { }

static void field(const char *name, uint32_t value) {
    char text[9];
    for (unsigned i = 0; i < 8U; ++i) text[i] = hex[(value >> (28U - 4U * i)) & 15U];
    text[8] = 0;
    maia_console_puts(name);
    maia_console_puts(text);
}

static int wait_us(uint32_t duration) {
    const uint64_t start = maia_time_us();
    for (unsigned i = 0; i < 1000000U; ++i) {
        if (maia_time_us() - start >= duration) return 1;
    }
    return 0;
}

#ifdef MAIA_NATIVE_PROBE_USB_VBUS_CYCLE
static int wait_vbus_interval(void) {
    for (unsigned i = 0; i < 10U; ++i) {
        if (!wait_us(100000U)) return 0;
    }
    return 1;
}
#endif

static void update(uintptr_t reg, uint32_t mask, uint32_t value) {
    MAIA_MMIO32(reg) = (MAIA_MMIO32(reg) & ~mask) | value;
    __asm__ volatile("fence iorw, iorw" ::: "memory");
}

static maia_i2c_result_t set_vbus_bit(const maia_i2c_lines_t *bus, unsigned index,
                                      uint8_t value) {
    return maia_pi4io_update_config(bus, TAB5_IO2, vbus_regs[index], TAB5_USB5V,
                                    value & TAB5_USB5V);
}

static maia_i2c_result_t set_vbus(const maia_i2c_lines_t *bus, const uint8_t *state) {
    maia_i2c_result_t result = MAIA_I2C_OK;
    /* Stop driving the pin before restoring a configuration that leaves it floating. */
    if (!(state[VBUS_DIRECTION] & TAB5_USB5V)) {
        result = set_vbus_bit(bus, VBUS_DIRECTION, 0U);
    } else if (state[VBUS_HIGH_Z] & TAB5_USB5V) {
        result = set_vbus_bit(bus, VBUS_HIGH_Z, TAB5_USB5V);
    }
    if (result == MAIA_I2C_OK) result = set_vbus_bit(bus, VBUS_OUTPUT, state[VBUS_OUTPUT]);
    if (result == MAIA_I2C_OK) result = set_vbus_bit(bus, VBUS_DIRECTION, state[VBUS_DIRECTION]);
    if (result == MAIA_I2C_OK) result = set_vbus_bit(bus, VBUS_HIGH_Z, state[VBUS_HIGH_Z]);
    return result;
}

static void reset_controller(void) {
    update(LP_USB, USB_CORE_RESET | USB_PHY_RESET, USB_CORE_RESET | USB_PHY_RESET);
    update(LP_USB, USB_CORE_RESET | USB_PHY_RESET, USB_CORE_RESET);
    update(LP_USB, USB_CORE_RESET, 0U);
}

static const char *check_port(uint32_t *id, uint32_t *attached, uint32_t *enabled) {
    *id = DWC_CORE_ID;
    if (*id != 0x4f54400aU) return "core-id";

    DWC_INT_MASK = 0U;
    DWC_AHB_CONFIG &= ~DWC_AHB_IRQ_DMA;
    DWC_USB_CONFIG = (DWC_USB_CONFIG & ~(DWC_FORCE_DEVICE | DWC_PHY_SELECT_MASK |
                                        DWC_HNP_SRP | DWC_TIMEOUT_CAL_MASK)) |
                     DWC_FORCE_HOST | DWC_PHY_WIDTH_16 | 5U;
    if (!wait_us(100000U)) return "timer-host-mode";
    if (!(DWC_INT_STATUS & DWC_HOST_MODE)) return "host-mode";

    /* HPRT mixes control, status and W1C bits. Write only the intended controls. */
    DWC_HOST_PORT = PORT_POWER;
    unsigned stable = 0U;
    for (unsigned i = 0; i < 2000U && stable < 100U; ++i) {
        if (!wait_us(1000U)) return "timer-attach";
        *attached = DWC_HOST_PORT;
        if (*attached & PORT_OVERCURRENT) return "overcurrent";
        stable = (*attached & PORT_READY) == PORT_READY ? stable + 1U : 0U;
    }
    if (stable != 100U) return "attach-timeout";

    DWC_HOST_PORT = PORT_POWER | PORT_RESET;
    int held = wait_us(50000U);
    DWC_HOST_PORT = PORT_POWER;
    if (!held || !wait_us(20000U)) return "timer-reset";
    *enabled = DWC_HOST_PORT;
    if ((*enabled & (PORT_READY | PORT_ENABLED | PORT_OVERCURRENT | PORT_RESET)) !=
        (PORT_READY | PORT_ENABLED)) return "port-enable";
    if (((*enabled >> PORT_SPEED_SHIFT) & PORT_SPEED_MASK) == PORT_SPEED_MASK) return "speed";
    return NULL;
}

#ifdef MAIA_NATIVE_PROBE_USB_HOST_EP0
static void descriptor(const char *label, const volatile uint8_t *data, unsigned length) {
    maia_console_puts(label);
    for (unsigned i = 0; i < length; ++i) {
        uint8_t byte = data[i];
        maia_console_putc(hex[byte >> 4]);
        maia_console_putc(hex[byte & 15U]);
    }
    maia_console_puts("\n");
}

static int ep0_stage(unsigned address, unsigned stage, unsigned in, unsigned count,
                     volatile usb_qtd_t *qtd, uint32_t buffer) {
    const uint32_t ctl = (address << 22) | (in ? DWC_CH_IN : 0U) | EP0_MPS;
    qtd[stage].buffer = buffer;
    qtd[stage].status = DWC_QTD_ACTIVE | DWC_QTD_HALT |
                        (stage == EP0_SETUP ? DWC_QTD_SETUP : 0U) | count;
    __asm__ volatile("fence iorw, iorw" ::: "memory");

    DWC_CH0_INT = 0x3fffU;
    DWC_CH0_SIZE = (stage == EP0_SETUP ? 0U : (2U << 29)) | ((EP0_STAGES - 1U) << 8) | 0xffU;
    DWC_CH0_DMA = (uint32_t)(uintptr_t)&ep0_dma.qtd[stage];
    DWC_CH0_CHAR = ctl | DWC_CH_ENABLE;

    const uint64_t start = maia_time_us();
    uint32_t intr = 0U, port = 0U;
    for (unsigned spin = 0U; spin < 1000000U && maia_time_us() - start < 250000U; ++spin) {
        port = DWC_HOST_PORT;
        intr = DWC_CH0_INT;
        if ((port & (PORT_READY | PORT_ENABLED | PORT_OVERCURRENT)) != (PORT_READY | PORT_ENABLED) ||
            (intr & (DWC_CH_HALTED | DWC_CH_ERRORS))) break;
    }
    __asm__ volatile("fence iorw, iorw" ::: "memory");
    const uint32_t status = qtd[stage].status;
    const uint32_t remain = status & DWC_QTD_REMAIN;
    if ((port & (PORT_READY | PORT_ENABLED | PORT_OVERCURRENT)) == (PORT_READY | PORT_ENABLED) &&
        (intr & (DWC_CH_HALTED | DWC_CH_ERRORS)) == DWC_CH_HALTED &&
        !(DWC_CH0_CHAR & DWC_CH_ENABLE) && !(status & (DWC_QTD_ACTIVE | DWC_QTD_STATUS)) &&
        remain <= count) {
        return (int)(count - remain);
    }

    field("USB_EP0_ERROR address=", address);
    field(" stage=", stage);
    field(" hcint=", intr);
    field(" qtd=", status);
    field(" hcchar=", DWC_CH0_CHAR);
    field(" hctsiz=", DWC_CH0_SIZE);
    field(" hcdma=", DWC_CH0_DMA);
    field(" hcfg=", DWC_HOST_CONFIG);
    field(" haint=", DWC_HOST_CHANNEL_INT);
    field(" haintmsk=", DWC_HOST_CHANNEL_INT_MASK);
    field(" gahbcfg=", DWC_AHB_CONFIG);
    field(" port=", port);
    maia_console_puts("\n");
    return -1;
}

static int ep0_request_checked(unsigned address, uint8_t type, uint8_t request,
                               unsigned value, unsigned index, unsigned length) {
    volatile usb_qtd_t *qtd = (volatile usb_qtd_t *)((uintptr_t)ep0_dma.qtd + DMA_UNCACHED_ALIAS_OFFSET);
    volatile uint8_t *setup = (volatile uint8_t *)((uintptr_t)ep0_dma.setup + DMA_UNCACHED_ALIAS_OFFSET);
    setup[0] = type;
    setup[1] = request;
    setup[2] = (uint8_t)value;
    setup[3] = (uint8_t)(value >> 8);
    setup[4] = (uint8_t)index;
    setup[5] = (uint8_t)(index >> 8);
    setup[6] = (uint8_t)length;
    setup[7] = (uint8_t)(length >> 8);

    if (ep0_stage(address, EP0_SETUP, 0U, 8U, qtd, (uint32_t)(uintptr_t)ep0_dma.setup) != 8) return 0;
    if (length != 0U) {
        const unsigned rounded = (length + EP0_MPS - 1U) & ~(EP0_MPS - 1U);
        if (ep0_stage(address, EP0_DATA, 1U, rounded, qtd,
                      (uint32_t)(uintptr_t)ep0_dma.data) != (int)length) return 0;
    }
    return ep0_stage(address, EP0_STATUS, length == 0U, 0U, qtd, 0U) == 0;
}

static int ep0_request(unsigned address, uint8_t type, uint8_t request,
                       unsigned value, unsigned length) {
    return ep0_request_checked(address, type, request, value, 0U, length);
}

#ifdef MAIA_NATIVE_PROBE_USB_MSC_READ
static const char *check_msc(void);
#endif

static const char *check_ep0(uint32_t port) {
    if (((port >> PORT_SPEED_SHIFT) & PORT_SPEED_MASK) != 0U) return "ep0-high-speed-only";
    if (!(DWC_HW_CONFIG4 & (1U << 31)) ||
        (DWC_HW_CONFIG3 >> 16) < 256U) return "ep0-dwc-caps";
    if (maia_esp32p4_cache_writeback_invalidate((uint32_t)(uintptr_t)&ep0_dma, sizeof(ep0_dma)) != 0 ||
        maia_esp32p4_cache_writeback_invalidate((uint32_t)(uintptr_t)msc_data, sizeof(msc_data)) != 0) {
        return "ep0-cache";
    }

    DWC_RX_FIFO = 128U;
    DWC_NPTX_FIFO = (64U << 16) | 128U;
    DWC_PTX_FIFO = (64U << 16) | 192U;
    DWC_RESET = DWC_FIFO_FLUSH;
    for (unsigned i = 0U; DWC_RESET & ((1U << 5) | (1U << 4)); ++i) {
        if (i == 100000U) return "ep0-fifo";
    }
    DWC_HOST_CONFIG = (DWC_HOST_CONFIG & ~DWC_PERIODIC_SCHED) | DWC_DESC_DMA;
    DWC_AHB_CONFIG = DWC_AHB_DMA;
    DWC_CH0_INT_MASK = 0x3fffU;

    const volatile uint8_t *data = (const volatile uint8_t *)((uintptr_t)ep0_dma.data + DMA_UNCACHED_ALIAS_OFFSET);
    if (!ep0_request(0U, 0x80U, 6U, 0x0100U, 8U)) return "get-device-header";
    if (data[0] != 18U || data[1] != 1U || data[7] != EP0_MPS) return "device-header";
    if (!ep0_request(0U, 0U, 5U, EP0_ADDRESS, 0U) || !wait_us(2000U)) return "set-address";
    if (!ep0_request(EP0_ADDRESS, 0x80U, 6U, 0x0100U, 18U)) return "get-device";
    maia_console_puts("USB_EP0_ADDRESS 1\n");
    descriptor("USB_EP0_DEVICE ", data, 18U);
    if (!ep0_request(EP0_ADDRESS, 0x80U, 6U, 0x0200U, 9U)) return "get-config-header";
    const unsigned total = data[2] | ((unsigned)data[3] << 8);
    if (data[0] != 9U || data[1] != 2U || total < 9U || total > DMA_BUFFER_BYTES) return "config-header";
    if (!ep0_request(EP0_ADDRESS, 0x80U, 6U, 0x0200U, total)) return "get-config";
    descriptor("USB_EP0_CONFIG ", data, total);
#ifdef MAIA_NATIVE_PROBE_USB_MSC_READ
    return check_msc();
#else
    return NULL;
#endif
}

#ifdef MAIA_NATIVE_PROBE_USB_MSC_READ
static uint16_t get_le16(const volatile uint8_t *p) {
    return (uint16_t)p[0] | (uint16_t)((uint16_t)p[1] << 8);
}

static uint32_t get_le32(const volatile uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint32_t get_be32(const volatile uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static void put_le32(uint8_t *p, uint32_t value) {
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
    p[2] = (uint8_t)(value >> 16);
    p[3] = (uint8_t)(value >> 24);
}

static int parse_msc_config(const volatile uint8_t *config, unsigned total) {
    unsigned interface_count = 0U;
    int current_msc = 0;
    int found_in = 0, found_out = 0;
    for (unsigned pos = 9U; pos < total;) {
        unsigned size = config[pos];
        if (size < 2U || pos + size > total) return 0;
        if (config[pos + 1U] == 4U && size >= 9U) {
            ++interface_count;
            current_msc = config[pos + 3U] == 0U && config[pos + 5U] == 8U &&
                          config[pos + 6U] == 6U && config[pos + 7U] == 0x50U;
            if (current_msc) msc_interface = config[pos + 2U];
        } else if (config[pos + 1U] == 5U && size >= 7U && current_msc &&
                   (config[pos + 2U] & 0x80U)) {
            unsigned mps = get_le16(config + pos + 4U);
            if ((config[pos + 3U] & 3U) != 2U || !mps || mps > DMA_BUFFER_BYTES ||
                mps != 512U || found_in) return 0;
            msc_bulk_in_ep = config[pos + 2U];
            msc_bulk_in_mps = mps;
            found_in = 1;
        } else if (config[pos + 1U] == 5U && size >= 7U && current_msc) {
            unsigned mps = get_le16(config + pos + 4U);
            if ((config[pos + 3U] & 3U) != 2U || !mps || mps > DMA_BUFFER_BYTES ||
                mps != 512U || found_out) return 0;
            msc_bulk_out_ep = config[pos + 2U];
            msc_bulk_out_mps = mps;
            found_out = 1;
        }
        pos += size;
    }
    if (interface_count != config[4] || !found_in || !found_out) return 0;
    msc_configuration = config[5];
    return msc_configuration != 0U;
}

static int configure_msc_fifos(void) {
    const unsigned fifo_depth = DWC_HW_CONFIG3 >> 16;
    const unsigned nptx_lines = 1024U / 4U;
    const unsigned ptx_lines = 1024U / 8U;
    if (fifo_depth < nptx_lines + ptx_lines + 130U) {
        field("USB_MSC_FIFO depth=", fifo_depth);
        maia_console_puts("\n");
        return 0;
    }

    const unsigned rx_lines = fifo_depth - nptx_lines - ptx_lines;
    DWC_RX_FIFO = rx_lines;
    DWC_NPTX_FIFO = (nptx_lines << 16) | rx_lines;
    DWC_PTX_FIFO = (ptx_lines << 16) | (rx_lines + nptx_lines);
    DWC_RESET = DWC_FIFO_FLUSH;
    for (unsigned i = 0U; DWC_RESET & ((1U << 5) | (1U << 4)); ++i) {
        if (i == 100000U) return 0;
    }
    return 1;
}

static int bulk_transfer(unsigned endpoint, unsigned mps, unsigned in,
                         uint8_t *data, unsigned length, unsigned *toggle,
                         unsigned *actual) {
    if (length > DMA_BUFFER_BYTES || mps != 512U || endpoint > 15U) return 0;
    unsigned transfer_length = in ? ((length + mps - 1U) / mps) * mps : length;
    if (transfer_length > DMA_BUFFER_BYTES) return 0;
    volatile usb_qtd_t *qtd = (volatile usb_qtd_t *)((uintptr_t)ep0_dma.qtd + DMA_UNCACHED_ALIAS_OFFSET);
    volatile uint8_t *dma_data = (volatile uint8_t *)((uintptr_t)msc_data + DMA_UNCACHED_ALIAS_OFFSET);

    uint32_t ctl = (EP0_ADDRESS << DWC_CH_DEVICE_SHIFT) |
                   (endpoint << DWC_CH_EP_SHIFT) |
                   (2U << DWC_CH_TYPE_SHIFT) | mps | (in ? DWC_CH_IN : 0U);
    DWC_CH0_SPLIT = 0U;
    DWC_HOST_CONFIG |= DWC_DESC_DMA;

    const uint64_t deadline = maia_time_us() + 1000000U;
    uint32_t intr = 0U, port = 0U;
    for (unsigned attempt = 0U; attempt < 1000U && maia_time_us() < deadline; ++attempt) {
        for (unsigned i = 0; i < transfer_length; ++i) dma_data[i] = in ? 0U : data[i];
        qtd[0].buffer = transfer_length ? (uint32_t)(uintptr_t)msc_data : 0U;
        qtd[0].status = DWC_QTD_ACTIVE | DWC_QTD_HALT | transfer_length;
        qtd[1].buffer = 0U;
        qtd[1].status = 0U;
        __asm__ volatile("fence iorw, iorw" ::: "memory");
        DWC_CH0_INT = 0x3fffU;
        DWC_CH0_SIZE = 0xffU | (DWC_HCTSIZ_DATA1 * (*toggle & 1U));
        DWC_CH0_DMA = (uint32_t)(uintptr_t)&ep0_dma.qtd[0];
        DWC_CH0_CHAR = ctl | DWC_CH_ENABLE;
        const uint64_t attempt_start = maia_time_us();
        for (unsigned spin = 0U; spin < 1000000U && maia_time_us() < deadline &&
             maia_time_us() - attempt_start < 100000U; ++spin) {
            port = DWC_HOST_PORT;
            intr = DWC_CH0_INT;
            if ((port & (PORT_READY | PORT_ENABLED | PORT_OVERCURRENT)) != (PORT_READY | PORT_ENABLED) ||
                (intr & (DWC_CH_HALTED | DWC_CH_ERRORS))) break;
            if (intr & DWC_CH_XFER_COMPLETE) {
                DWC_CH0_CHAR = ctl | DWC_CH_DISABLE | DWC_CH_ENABLE;
            }
        }
        msc_last_hcint = intr;
        if ((port & (PORT_READY | PORT_ENABLED | PORT_OVERCURRENT)) != (PORT_READY | PORT_ENABLED)) break;
        if ((intr & DWC_CH_NAK) && (intr & DWC_CH_HALTED)) {
            if (!wait_us(1000U)) break;
            continue;
        }
        break;
    }
    __asm__ volatile("fence iorw, iorw" ::: "memory");
    const uint32_t transfer_size = qtd[0].status;
    const unsigned transfer = transfer_size & DWC_QTD_REMAIN;
    if ((port & (PORT_READY | PORT_ENABLED | PORT_OVERCURRENT)) != (PORT_READY | PORT_ENABLED) ||
        (intr & (DWC_CH_HALTED | DWC_CH_ERRORS)) != DWC_CH_HALTED ||
        (DWC_CH0_CHAR & DWC_CH_ENABLE) ||
        (transfer_size & (DWC_QTD_ACTIVE | DWC_QTD_STATUS)) || transfer > transfer_length) {
        field("USB_MSC_XFER endpoint=", endpoint);
        field(" in=", in);
        field(" hcint=", intr);
        field(" hcchar=", DWC_CH0_CHAR);
        field(" hctsiz=", DWC_CH0_SIZE);
        field(" hcdma=", DWC_CH0_DMA);
        field(" qtd_status=", transfer_size);
        field(" qtd_buffer=", qtd[0].buffer);
        field(" hcfg=", DWC_HOST_CONFIG);
        field(" haint=", DWC_HOST_CHANNEL_INT);
        field(" haintmsk=", DWC_HOST_CHANNEL_INT_MASK);
        field(" gahbcfg=", DWC_AHB_CONFIG);
        field(" port=", port);
        maia_console_puts("\n");
        return 0;
    }
    *actual = transfer_length - transfer;
    if (*actual > length) {
        field("USB_MSC_XFER_LENGTH requested=", length);
        field(" actual=", *actual);
        field(" hctsiz=", transfer_size);
        field(" hcint=", intr);
        maia_console_puts("\n");
        return 0;
    }
    unsigned completed_packets = *actual ? (*actual + mps - 1U) / mps : 1U;
    *toggle ^= completed_packets & 1U;
    if (in) {
        for (unsigned i = 0; i < *actual; ++i) data[i] = dma_data[i];
    }
    return 1;
}

static int bot_command(const uint8_t *cdb, unsigned cdb_len,
                       unsigned data_in, unsigned data_len,
                       uint8_t *data, uint8_t *csw_status) {
    if (cdb_len < 1U || cdb_len > 16U || data_len > DMA_BUFFER_BYTES) return 0;
    uint8_t cbw[31] = {0};
    uint8_t csw[13] = {0};
    unsigned actual = 0U;
    uint32_t tag = ++msc_tag;
    put_le32(cbw, USB_BOT_CBW_SIGNATURE);
    put_le32(cbw + 4U, tag);
    put_le32(cbw + 8U, data_len);
    cbw[12] = data_in ? 0x80U : 0U;
    cbw[13] = 0U;
    cbw[14] = (uint8_t)cdb_len;
    for (unsigned i = 0U; i < cdb_len; ++i) cbw[15U + i] = cdb[i];

    if (!bulk_transfer(msc_bulk_out_ep & 0x0fU, msc_bulk_out_mps, 0U,
                       cbw, sizeof(cbw), &msc_bulk_out_toggle, &actual)) return 0;
    if (actual != sizeof(cbw)) {
        field("USB_MSC_BOT_ERROR stage=", 0U);
        field(" expected=", sizeof(cbw));
        field(" actual=", actual);
        field(" hcint=", msc_last_hcint);
        field(" hctsiz=", DWC_CH0_SIZE);
        maia_console_puts("\n");
        return 0;
    }
    if (data_len) {
        if (!bulk_transfer(msc_bulk_in_ep & 0x0fU, msc_bulk_in_mps, 1U,
                           data, data_len, &msc_bulk_in_toggle, &actual)) {
            field("USB_MSC_BOT_ERROR stage=", 1U);
            field(" hcint=", msc_last_hcint);
            maia_console_puts("\n");
            return 0;
        }
        if (actual != data_len) {
            field("USB_MSC_BOT_ERROR stage=", 1U);
            field(" expected=", data_len);
            field(" actual=", actual);
            maia_console_puts("\n");
            return 0;
        }
    }
    if (!bulk_transfer(msc_bulk_in_ep & 0x0fU, msc_bulk_in_mps, 1U,
                       csw, sizeof(csw), &msc_bulk_in_toggle, &actual)) {
        field("USB_MSC_BOT_ERROR stage=", 2U);
        field(" hcint=", msc_last_hcint);
        maia_console_puts("\n");
        return 0;
    }
    if (actual != sizeof(csw) || get_le32((volatile uint8_t *)csw) != USB_BOT_CSW_SIGNATURE ||
        get_le32((volatile uint8_t *)csw + 4U) != tag ||
        get_le32((volatile uint8_t *)csw + 8U) > data_len || csw[12] > 2U) {
        field("USB_MSC_BOT_ERROR stage=", 2U);
        field(" actual=", actual);
        field(" signature=", get_le32((volatile uint8_t *)csw));
        field(" tag=", get_le32((volatile uint8_t *)csw + 4U));
        field(" residue=", get_le32((volatile uint8_t *)csw + 8U));
        field(" status=", csw[12]);
        maia_console_puts("\n");
        return 0;
    }
    *csw_status = csw[12];
    return 1;
}

static void emit_sense(void) {
    maia_console_puts("USB_MSC_SENSE ");
    for (unsigned i = 0U; i < 18U; ++i) {
        uint8_t value = msc_data[i];
        maia_console_putc(hex[value >> 4]);
        maia_console_putc(hex[value & 15U]);
    }
    maia_console_puts("\n");
}

static uint32_t crc32(const uint8_t *data, unsigned length) {
    uint32_t crc = UINT32_MAX;
    for (unsigned i = 0U; i < length; ++i) {
        crc ^= data[i];
        for (unsigned bit = 0U; bit < 8U; ++bit) {
            uint32_t mask = 0U - (crc & 1U);
            crc = (crc >> 1) ^ (UINT32_C(0xedb88320) & mask);
        }
    }
    return ~crc;
}

static const char *check_msc(void) {
    volatile uint8_t *config = (volatile uint8_t *)((uintptr_t)ep0_dma.data + DMA_UNCACHED_ALIAS_OFFSET);
    if (!parse_msc_config(config, 32U)) return "msc-endpoints";
    if (!configure_msc_fifos()) return "msc-fifo-config";
    DWC_HOST_CHANNEL_INT_MASK |= 1U;
    DWC_INT_STATUS = 0xffffffffU;
    DWC_INT_MASK |= (1U << 25) | (1U << 24);
    if (!ep0_request_checked(EP0_ADDRESS, 0x00U, 9U, msc_configuration,
                             0U, 0U)) return "set-configuration";

    maia_console_puts("USB_MSC_CONFIG configuration=");
    maia_console_putc(hex[(msc_configuration >> 4) & 15U]);
    maia_console_putc(hex[msc_configuration & 15U]);
    maia_console_puts(" interface=");
    maia_console_putc(hex[(msc_interface >> 4) & 15U]);
    maia_console_putc(hex[msc_interface & 15U]);
    maia_console_puts(" in=");
    maia_console_putc(hex[(msc_bulk_in_ep >> 4) & 15U]);
    maia_console_putc(hex[msc_bulk_in_ep & 15U]);
    maia_console_puts(" out=");
    maia_console_putc(hex[(msc_bulk_out_ep >> 4) & 15U]);
    maia_console_putc(hex[msc_bulk_out_ep & 15U]);
    maia_console_puts(" mps=");
    maia_console_putc(hex[(msc_bulk_in_mps >> 12) & 15U]);
    maia_console_putc(hex[(msc_bulk_in_mps >> 8) & 15U]);
    maia_console_putc(hex[(msc_bulk_in_mps >> 4) & 15U]);
    maia_console_putc(hex[msc_bulk_in_mps & 15U]);
    maia_console_puts("\n");

    uint8_t cdb[16] = {USB_SCSI_INQUIRY, 0U, 0U, 0U, 36U};
    uint8_t csw = 0xffU;
    maia_console_puts("USB_CDB_PROFILE bytes=0000000c\n");
    if (!bot_command(cdb, 12U, 1U, 36U, msc_data, &csw) || csw != 0U) {
        return "msc-inquiry";
    }
    maia_console_puts("USB_MSC_INQUIRY ");
    for (unsigned i = 0U; i < 36U; ++i) {
        maia_console_putc(hex[msc_data[i] >> 4]);
        maia_console_putc(hex[msc_data[i] & 15U]);
    }
    maia_console_puts("\n");

    for (unsigned i = 0U; i < sizeof(cdb); ++i) cdb[i] = 0U;
    cdb[0] = USB_SCSI_TEST_UNIT_READY;
    uint8_t in_direction_status = 0xffU;
    uint32_t in_direction_sense = UINT32_MAX;
    if (!bot_command(cdb, 12U, 1U, 0U, msc_data, &in_direction_status)) {
        return "msc-test-ready-in-direction";
    }
    if (in_direction_status != 0U) {
        for (unsigned i = 0U; i < sizeof(cdb); ++i) cdb[i] = 0U;
        cdb[0] = USB_SCSI_REQUEST_SENSE;
        cdb[4] = 18U;
        csw = 0xffU;
        if (!bot_command(cdb, 12U, 1U, 18U, msc_data, &csw) || csw != 0U ||
            msc_data[0] != 0x70U || msc_data[7] < 10U) {
            return "msc-test-ready-in-sense";
        }
        in_direction_sense = ((uint32_t)(msc_data[2] & 0x0fU) << 16) |
                             ((uint32_t)msc_data[12] << 8) | msc_data[13];
    }

    for (unsigned i = 0U; i < sizeof(cdb); ++i) cdb[i] = 0U;
    cdb[0] = USB_SCSI_TEST_UNIT_READY;
    csw = 0xffU;
    if (!bot_command(cdb, 12U, 0U, 0U, msc_data, &csw)) {
        return "msc-test-ready";
    }
    field("USB_TUR_COMPARE in_status=", in_direction_status);
    field(" in_sense=", in_direction_sense);
    field(" out_status=", csw);
    maia_console_puts("\n");
    if (csw == 0U) {
        msc_medium_ready = 1;
    } else {
        for (unsigned i = 0U; i < sizeof(cdb); ++i) cdb[i] = 0U;
        cdb[0] = USB_SCSI_REQUEST_SENSE;
        cdb[4] = 18U;
        csw = 0xffU;
        if (!bot_command(cdb, 12U, 1U, 18U, msc_data, &csw) ||
            csw != 0U || msc_data[0] != 0x70U || msc_data[7] < 10U) {
            return "msc-request-sense";
        }
        msc_sense_key = msc_data[2] & 0x0fU;
        msc_sense_asc = msc_data[12];
        msc_sense_ascq = msc_data[13];
        emit_sense();
        if (msc_sense_key != 2U || msc_sense_asc != 0x3aU) {
            return "msc-medium-not-ready";
        }
    }
    maia_console_puts(msc_medium_ready ? "USB_MSC_READY status=00\n" :
                      "USB_MSC_READY status=01\n");
    if (!msc_medium_ready) return NULL;

    for (unsigned i = 0U; i < sizeof(cdb); ++i) cdb[i] = 0U;
    cdb[0] = USB_SCSI_READ_CAPACITY_10;
    csw = 0xffU;
    if (!bot_command(cdb, 12U, 1U, 8U, msc_data, &csw) ||
        csw != 0U) return "msc-read-capacity";
    msc_last_lba = get_be32((volatile uint8_t *)msc_data);
    msc_block_size = get_be32((volatile uint8_t *)msc_data + 4U);
    if (msc_block_size != DMA_BUFFER_BYTES || msc_last_lba == UINT32_MAX) return "msc-capacity";
    field("USB_MSC_CAPACITY last_lba=", msc_last_lba);
    field(" block_size=", msc_block_size);
    maia_console_puts("\n");

    for (unsigned i = 0U; i < sizeof(cdb); ++i) cdb[i] = 0U;
    cdb[0] = USB_SCSI_READ_10;
    cdb[7] = 0U;
    cdb[8] = 1U;
    csw = 0xffU;
    if (!bot_command(cdb, 12U, 1U, DMA_BUFFER_BYTES,
                     msc_data, &csw) || csw != 0U) return "msc-read-sector";
    msc_read_crc32 = crc32(msc_data, DMA_BUFFER_BYTES);
    field("USB_MSC_READ lba=", 0U);
    field(" bytes=", DMA_BUFFER_BYTES);
    field(" crc32=", msc_read_crc32);
    maia_console_puts("\n");
    return NULL;
}
#endif
#endif

static void probe(void) {
    maia_esp32p4_boot_i2c_t bus;
    uint8_t before[VBUS_REGS];
    maia_i2c_result_t result = maia_esp32p4_boot_i2c_prepare(&bus, 31U, 32U);
    for (unsigned i = 0; i < VBUS_REGS && result == MAIA_I2C_OK; ++i) {
        result = maia_pi4io_read_config(&bus.lines, TAB5_IO2, vbus_regs[i], &before[i]);
    }
    if (result != MAIA_I2C_OK) {
        field(USB_PROBE_MARKER "_FAIL i2c=", (uint32_t)result);
        maia_console_puts("\n");
        return;
    }

    const uint8_t on[VBUS_REGS] = {TAB5_USB5V, TAB5_USB5V, 0U};
#ifdef MAIA_NATIVE_PROBE_USB_VBUS_CYCLE
    const uint8_t off[VBUS_REGS] = {TAB5_USB5V, 0U, 0U};
    maia_i2c_result_t off_result = set_vbus(&bus.lines, off);
    int off_waited = off_result == MAIA_I2C_OK && wait_vbus_interval();
    maia_i2c_result_t on_result = set_vbus(&bus.lines, on);
    int on_waited = on_result == MAIA_I2C_OK && wait_vbus_interval();
    result = off_result == MAIA_I2C_OK ? on_result : off_result;
    const int cycle_ready = result == MAIA_I2C_OK && off_waited && on_waited;
#else
    result = set_vbus(&bus.lines, on);
#endif
#ifdef MAIA_NATIVE_PROBE_USB_VBUS_CYCLE
    field("USB_VBUS_CYCLE off=", (uint32_t)off_result);
    field(" off_wait=", (uint32_t)off_waited);
    field(" on=", (uint32_t)on_result);
    field(" on_wait=", (uint32_t)on_waited);
    maia_console_puts("\n");
#endif
    uint32_t id = 0U, attached = 0U, enabled = 0U;
    const char *error = "vbus";
    if (result == MAIA_I2C_OK
#ifdef MAIA_NATIVE_PROBE_USB_VBUS_CYCLE
        && cycle_ready
#endif
    ) {
        const uint32_t hp = MAIA_MMIO32(HP_CLK);
        const uint32_t lp = MAIA_MMIO32(LP_USB);
        const uint32_t suspend = MAIA_MMIO32(HP_USB);
        update(HP_CLK, USB_SYS_CLK, USB_SYS_CLK);
        update(LP_USB, USB_PHY_CLK, USB_PHY_CLK);
        reset_controller();
        update(HP_USB, USB_SUSPENDM, USB_SUSPENDM);
        update(UTMI_LS_CONFIG, UTMI_LS_PARALLEL_KEEPALIVE, UTMI_LS_PARALLEL_KEEPALIVE);

        error = check_port(&id, &attached, &enabled);
#ifdef MAIA_NATIVE_PROBE_USB_HOST_EP0
        if (!error) error = check_ep0(enabled);
#endif

        if (id == 0x4f54400aU && (DWC_INT_STATUS & DWC_HOST_MODE)) DWC_HOST_PORT = 0U;
        reset_controller();
        update(HP_USB, USB_SUSPENDM, suspend & USB_SUSPENDM);
        const uint32_t lp_mask = USB_PHY_CLK | USB_PHY_RESET | USB_CORE_RESET;
        update(LP_USB, lp_mask, lp & lp_mask);
        update(HP_CLK, USB_SYS_CLK, hp & USB_SYS_CLK);
    } else if (result == MAIA_I2C_OK) {
        error = "vbus-settle";
    }
    maia_i2c_result_t restored = set_vbus(&bus.lines, before);
    field("USB_HOST_PORT id=", id);
    field(" attach=", attached);
    field(" enabled=", enabled);
    field(" vbus=", (uint32_t)result);
    field(" restore=", (uint32_t)restored);
    maia_console_puts("\n");
    if (!error && restored == MAIA_I2C_OK) {
        maia_console_puts(USB_PROBE_MARKER "_PASS\n");
    } else {
        maia_console_puts(USB_PROBE_MARKER "_FAIL ");
        maia_console_puts(error ? error : "vbus-restore");
        maia_console_puts("\n");
    }
}

void maia_boot_main(void) {
    for (unsigned i = 0; i < 10000000U; ++i) {
        if (maia_serial_rx_read(NULL) == 'U') {
            probe();
            for (;;) __asm__ volatile("wfi");
        }
    }
    maia_console_puts(USB_PROBE_MARKER "_FAIL host-timeout\n");
    for (;;) __asm__ volatile("wfi");
}
