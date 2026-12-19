/* Private diagnostic plan only. Original MaiaRTOS MIT, pinned source ledger:
 * docs/audits/native-vdma-transfer.md. No production transfer API. */
#ifndef MAIA_VDMA_TRANSFER_FIXTURE_H
#define MAIA_VDMA_TRANSFER_FIXTURE_H
#include <stdint.h>
#include <maia/soc/esp32p4_regs.h>
#define DMA_FIXTURE_BYTES 32768U
#define DMA_FIXTURE_GUARD 128U
#define DMA_FIXTURE_SPAN (DMA_FIXTURE_BYTES+2U*DMA_FIXTURE_GUARD)
#define DMA_FIXTURE_TOTAL (2U*DMA_FIXTURE_SPAN)
#define DMA_FIXTURE_ALIAS 0x40000000U
#define DMA_CH0 (MAIA_ESP32P4_GDMA_BASE+0x100U)
#define DMA_CFG (MAIA_ESP32P4_GDMA_BASE+0x10U)
#define DMA_CHEN (MAIA_ESP32P4_GDMA_BASE+0x18U)
#define DMA_ABORT (MAIA_ESP32P4_GDMA_BASE+0x1CU)
#define DMA_RESET (MAIA_ESP32P4_GDMA_BASE+0x58U)
#define DMA_COMMON_STATUS (MAIA_ESP32P4_GDMA_BASE+0x50U)
/* M2M, 8-bit, increment both, single item/burst, master1 for both memories;
 * contiguous single block, one outstanding request each, no status writeback. */
#define DMA_FIXTURE_SIGNAL_RW 0xF83F7FFBU
#define DMA_FIXTURE_ERRORS 0x023F7FE0U
#define DMA_FIXTURE_CTL0 5U
#define DMA_FIXTURE_CFG1 0x18U
#define DMA_FIXTURE_DONE (1U << 1U)
#define DMA_FIXTURE_DISABLED (1U << 30U)
#define DMA_FIXTURE_CH2_CONFIG_WORDS 11U
#define DMA_FIXTURE_CAMERA_CHANNEL 1U
#define DMA_FIXTURE_CAMERA_CHANNEL_BIT (1U << DMA_FIXTURE_CAMERA_CHANNEL)
#define DMA_FIXTURE_CAMERA_CHEN_STATE_MASK \
    (DMA_FIXTURE_CAMERA_CHANNEL_BIT | (DMA_FIXTURE_CAMERA_CHANNEL_BIT << 16U))

static inline int dma_fixture_active_stop_acknowledged(uint32_t status,
                                                       int channel_active) {
    return !channel_active && status == DMA_FIXTURE_DISABLED;
}

static inline int dma_fixture_ch2_configuration_matches_reset(
        const uint32_t values[DMA_FIXTURE_CH2_CONFIG_WORDS]) {
    static const uint32_t reset_values[DMA_FIXTURE_CH2_CONFIG_WORDS]={
        0U,0U,0U,0U,0U,0x00001200U,0U,0U,0x0004001BU,0U,0U
    };
    if (!values) return 0;
    for (unsigned i=0U;i<DMA_FIXTURE_CH2_CONFIG_WORDS;++i)
        if (values[i]!=reset_values[i]) return 0;
    return 1;
}
static inline unsigned dma_fixture_pattern(unsigned i,unsigned seed) { return 1U+(i+seed)%251U; }
static inline int dma_fixture_layout(uint32_t start,uint32_t end,uint32_t bss_end,uint32_t stack_start) {
    return !(start&127U) && start>=MAIA_ESP32P4_L2MEM_LOW && end>start &&
        end<=0x4FF28000U && end-start == DMA_FIXTURE_TOTAL && bss_end<=start && end<=stack_start;
}
typedef uint32_t (*dma_fixture_read_fn)(uintptr_t);
typedef void (*dma_fixture_write_fn)(uintptr_t,uint32_t);
/* Controller and channel already disabled; caller checks clocks/reset/all-channel
 * ownership. Read back exact configuration before any global/channel enable. */
static inline int dma_fixture_configure_channel(uintptr_t channel_base,
        uint32_t source,uint32_t destination,uint32_t bytes,
        dma_fixture_read_fn read32,dma_fixture_write_fn write32) {
    if (!bytes || bytes-1U>UINT32_MAX-source ||
        bytes-1U>UINT32_MAX-destination ||
        (source<=destination ? destination-source<bytes : source-destination<bytes))
        return 0;
    const unsigned offsets[]={0x00,0x04,0x08,0x0C,0x10,0x18,0x1C,0x20,0x24,0x28,0x2C,0x90};
    const uint32_t values[]={source,0,destination,0,bytes-1U,
        DMA_FIXTURE_CTL0,0,0,DMA_FIXTURE_CFG1,0,0,0};
    for (unsigned i=0;i<sizeof offsets/sizeof *offsets;++i) {
        uint32_t desired=offsets[i] == 0x90U ?
            read32(channel_base+offsets[i])&~DMA_FIXTURE_SIGNAL_RW : values[i];
        write32(channel_base+offsets[i],desired);
        if (read32(channel_base+offsets[i]) != desired) return 0;
    }
    return 1;
}
static inline int dma_fixture_configure(uint32_t base,dma_fixture_read_fn read32,dma_fixture_write_fn write32) {
    return dma_fixture_configure_channel(DMA_CH0,
        base+DMA_FIXTURE_GUARD,
        base+DMA_FIXTURE_SPAN+DMA_FIXTURE_GUARD,
        DMA_FIXTURE_BYTES,read32,write32);
}
#endif
