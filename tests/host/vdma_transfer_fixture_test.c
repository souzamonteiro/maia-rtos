#include <assert.h>
#include <stdio.h>
#include "vdma_transfer_fixture.h"
static unsigned count,drop;
static uintptr_t last_address;static uint32_t last_value;
static uintptr_t channel_base;
static uint32_t source_address,destination_address,transfer_bytes;
static const unsigned offsets[]={0,4,8,12,16,24,28,32,36,40,44,144};
static void write32(uintptr_t address,uint32_t value) {
    const uint32_t values[]={source_address,0,destination_address,0,
        transfer_bytes-1U,5,0,0,24,0,0,0x07C08004U};
    assert(count<12U);assert(address == channel_base+offsets[count]);assert(value == values[count]);
    ++count;last_address=address;last_value=value;
}
static uint32_t read32(uintptr_t address) { if (address == channel_base+0x90U && count == 11U) return 0xFFFFFFFFU;assert(address == last_address);return last_value ^ (drop == count ? 1U : 0U); }
int main(void) {
    assert(DMA_FIXTURE_TOTAL == 66048U);
    assert(dma_fixture_active_stop_acknowledged(DMA_FIXTURE_DISABLED, 0));
    assert(!dma_fixture_active_stop_acknowledged(0U, 0));
    assert(!dma_fixture_active_stop_acknowledged(DMA_FIXTURE_DISABLED, 1));
    assert(!dma_fixture_active_stop_acknowledged(
        DMA_FIXTURE_DISABLED | DMA_FIXTURE_DONE, 0));
    assert(!dma_fixture_active_stop_acknowledged(
        DMA_FIXTURE_DISABLED | DMA_FIXTURE_ERRORS, 0));
    uint32_t ch2_reset_config[DMA_FIXTURE_CH2_CONFIG_WORDS]={
        0U,0U,0U,0U,0U,0x00001200U,0U,0U,0x0004001BU,0U,0U
    };
    assert(dma_fixture_ch2_configuration_matches_reset(ch2_reset_config));
    ch2_reset_config[5]^=1U;
    assert(!dma_fixture_ch2_configuration_matches_reset(ch2_reset_config));
    ch2_reset_config[5]^=1U;
    ch2_reset_config[8]^=1U;
    assert(!dma_fixture_ch2_configuration_matches_reset(ch2_reset_config));
    assert(dma_fixture_layout(0x4ff08000,0x4ff18200,0x4ff08000,0x4ff18200));
    assert(!dma_fixture_layout(0x4ff08001,0x4ff18201,0,0x4ff28000));
    assert(!dma_fixture_layout(0x4ff08000,0x4ff18200,0x4ff08001,0x4ff28000));
    assert(!dma_fixture_layout(0x4ff08000,0x4ff18200,0,0x4ff181ff));
    assert(!dma_fixture_layout(0x4ff18000,0x4ff28200,0,0xffffffff));
    assert(!dma_fixture_layout(0xffffff80,0x10180,0,0xffffffff));
    assert(!dma_fixture_layout(0x4ff08000,0x4ff18280,0,0xffffffff));
    channel_base=0x50081100U;source_address=0x4ff08080U;
    destination_address=0x4ff10180U;transfer_bytes=DMA_FIXTURE_BYTES;
    for (drop=0;drop<=12U;++drop) {
        count=0;assert(dma_fixture_configure(0x4ff08000,read32,write32) == !drop);
        assert(count == (drop ? drop : 12U));
    }
    channel_base=0x50081200U;source_address=0x4ff05100U;
    destination_address=0x4ff05200U;transfer_bytes=256U;drop=0;count=0;
    assert(dma_fixture_configure_channel(channel_base,source_address,
        destination_address,transfer_bytes,read32,write32));
    assert(count==12U);
    count=0;
    assert(!dma_fixture_configure_channel(channel_base,source_address,
        source_address+128U,transfer_bytes,read32,write32)&&count==0U);
    assert(!dma_fixture_configure_channel(channel_base,source_address,
        destination_address,0U,read32,write32)&&count==0U);
    assert(!dma_fixture_configure_channel(channel_base,UINT32_MAX-3U,
        destination_address,8U,read32,write32)&&count==0U);
    assert(!dma_fixture_configure_channel(channel_base,source_address,
        UINT32_MAX-3U,8U,read32,write32)&&count==0U);
    for (unsigned i=0;i<32768U;++i) {
        assert(dma_fixture_pattern(i,0)>0 && dma_fixture_pattern(i,0)<252U);
        assert(dma_fixture_pattern(i,73) != dma_fixture_pattern(i,0));
    }
    puts("PASS: reserved ranges, exact M2M setup, readback rejection at all12 writes and unambiguous patterns");
    return 0;
}
