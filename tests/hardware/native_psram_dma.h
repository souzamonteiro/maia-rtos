/* Boot-only PSRAM DMA qualification under exclusive window/cache/DW-GDMA
 * ownership. Source reads use only the L2MEM NC alias; destination writes use
 * mapped PSRAM, without inferring a PSRAM NC alias. */
#include "psram_dma_plan.h"
#include "vdma_transfer_fixture.h"
#include "native_mipi_snapshot.h"
extern uint64_t maia_soc_time_us(void);
static uint8_t psram_dma_memory[PSRAM_DMA_TOTAL] __attribute__((aligned(128)));
static const unsigned psram_dma_offsets[12]={0,4,8,12,16,24,28,32,36,40,44,144};
static uint32_t psram_dma_read(uintptr_t p){return psram_read(p);}
static int psram_dma_roots(const mipi_snapshot_t *s){
    return psram_read(MAIA_ESP32P4_HP_SYS_CLKRST_BASE+0x14U)==s->cpu&&
        psram_read(MAIA_ESP32P4_HP_MIPI_SYS_CLK_REG)==s->sys&&psram_read(MAIA_ESP32P4_HP_MIPI_PHY_CLK_REG)==s->phy;
}
static int psram_dma_mipi_idle(const mipi_snapshot_t *s){
    if((s->valid&(MIPI_DSI|MIPI_DMA))!=(MIPI_DSI|MIPI_DMA)||
       (s->valid&MIPI_CSI_HOST)||s->dsi[0]||(s->dsi[1]&1U)||s->dsi[2]||
       s->dsi[3]||s->dsi[5]||((s->valid&MIPI_CSI_BRG)&&s->csi_bridge)||
       s->dma[0]||s->dma[1]||s->dma[2])return 0;
    for(unsigned c=0;c<4U;++c)
        if(s->channel[c][3]&0x7FFFU)return 0;
    return 1;
}
static int psram_dma_preflight(mipi_snapshot_t *s){
    unsigned reason=0;
    if(!mipi_snapshot(s,psram_dma_read))reason|=1U;
    if(!(reason&1U)&&!psram_dma_mipi_idle(s))reason|=2U;
    uint32_t reset=psram_read(DMA_RESET),common=psram_read(DMA_COMMON_STATUS);
    if(reset&1U)reason|=4U;
    if(common)reason|=8U;
    if(reason){
        field("PSRAM_DMA_PREFLIGHT_FAIL reason=",reason);field(" valid=",s->valid);
        field(" bridge=",s->dsi[0]);field(" dpi=",s->dsi[1]);field(" fifo=",s->dsi[2]);
        field(" power=",s->dsi[3]);field(" phy_reset=",s->dsi[5]);field(" csi_bridge=",s->csi_bridge);
        field(" dma_cfg=",s->dma[0]);field(" dma_enable=",s->dma[1]);field(" dma_abort=",s->dma[2]);
        field(" reset=",reset);field(" common=",common);maia_console_puts("\n");
        return 0;
    }
    return 1;
}
static unsigned psram_dma_matched,psram_dma_passes;
#ifdef MAIA_NATIVE_PROBE_PSRAM_DMA_WRITE
#define PSRAM_DMA_CACHE_MAP 0x30U
#define PSRAM_DMA_CACHE_WRITEBACK_INVALIDATE 0x4FC003FCU
#define PSRAM_DMA_CACHE_INVALIDATE 0x4FC003E4U
static uint8_t psram_dma_write_value(uint32_t index){
    return (uint8_t)(((index*37U+(index>>8U)+0x5DU)%251U)+1U);
}
static int psram_dma_cache_range(uint32_t function,uint32_t address,uint32_t bytes){
    return ((int(*)(uint32_t,uint32_t,uint32_t))(uintptr_t)function)(PSRAM_DMA_CACHE_MAP,address,bytes);
}
#include "psram_camera_extent.h"
static int psram_dma_write_frame(uint32_t base,volatile uint8_t *internal_nc,
                                 const uint32_t saved[12],const mipi_snapshot_t *before){
    mipi_snapshot_t preflight;
    if(maia_psram_clock_mhz()!=200U||!mipi_snapshot(&preflight,psram_dma_read)||
       !psram_dma_mipi_idle(&preflight)||!psram_dma_roots(before)||
       psram_read(DMA_COMMON_STATUS))return 0;

    volatile uint8_t *guard=(volatile uint8_t *)(uintptr_t)(PSRAM_DMA_FRAME_DEST-128U);
    volatile uint8_t *frame=(volatile uint8_t *)(uintptr_t)PSRAM_DMA_FRAME_DEST;
    for(unsigned i=0;i<128U;++i)guard[i]=0xA5U;
    for(uint32_t i=0;i<PSRAM_DMA_FRAME_BYTES;++i)frame[i]=0xFFU;
    for(unsigned i=0;i<128U;++i)frame[PSRAM_DMA_FRAME_BYTES+i]=0xA5U;
    __asm__ volatile("fence iorw, iorw" ::: "memory");
    if(psram_dma_cache_range(PSRAM_DMA_CACHE_WRITEBACK_INVALIDATE,
                             PSRAM_DMA_FRAME_DEST-128U,PSRAM_DMA_FRAME_BYTES+256U))return 0;

    volatile uint8_t *source_nc=internal_nc+128U;
    uint32_t source=base+128U,done_blocks=0,last_raw=0,last_status=0,last_common=0;
    const unsigned offsets[12]={0,4,8,12,16,24,28,32,36,40,44,144};
    uint32_t plan[12];
    for(uint32_t block=0;block<PSRAM_DMA_FRAME_BLOCKS;++block){
        uint32_t byte_offset=block*PSRAM_DMA_BYTES;
        uint32_t destination=PSRAM_DMA_FRAME_DEST+byte_offset;
        for(uint32_t i=0;i<PSRAM_DMA_BYTES;++i)
            source_nc[i]=psram_dma_write_value(byte_offset+i);
        __asm__ volatile("fence iorw, iorw" ::: "memory");
        if(!psram_dma_roots(before)||psram_read(DMA_CFG)||psram_read(DMA_CHEN)||
           psram_read(DMA_ABORT)||!psram_dma_write_plan(source,destination,16U,plan))return 0;
        plan[11]=saved[11]&~DMA_FIXTURE_SIGNAL_RW;
        for(unsigned j=0;j<12U;++j){
            if(!psram_dma_roots(before))return 0;
            psram_write(DMA_CH0+offsets[j],plan[j]);
            if(!psram_dma_roots(before)||psram_read(DMA_CH0+offsets[j])!=plan[j])return 0;
        }
        psram_write(DMA_CH0+0x98U,0x4000001BU);
        if(psram_read(DMA_CH0+0x88U)||psram_read(DMA_COMMON_STATUS))return 0;
        psram_write(DMA_CFG,1U);
        if(psram_read(DMA_CFG)!=1U)return 0;
        psram_write(DMA_CHEN,0x101U);
        unsigned done=0;
        for(unsigned n=0;n<1000000U;++n){
            if(!psram_dma_roots(before))return 0;
            if(!(psram_read(DMA_CHEN)&1U)){done=1;break;}
        }
        if(!psram_dma_roots(before))return 0;
        psram_write(DMA_CHEN,0x100U);
        psram_write(DMA_CFG,0U);
        unsigned quiet=0;
        for(unsigned n=0;n<100000U;++n){
            if(!psram_dma_roots(before))return 0;
            if(!psram_read(DMA_CFG)&&!psram_read(DMA_CHEN)&&
               !(psram_read(DMA_CH0+0x34U)&0x7FFFU)){quiet=1;break;}
        }
        if(!done||!quiet)return 0;
        last_raw=psram_read(DMA_CH0+0x30U);
        last_status=psram_read(DMA_CH0+0x88U);
        last_common=psram_read(DMA_COMMON_STATUS);
        if(last_raw!=511U||(last_status&DMA_FIXTURE_ERRORS)||last_common)return 0;
        ++done_blocks;
    }

    __asm__ volatile("fence iorw, iorw" ::: "memory");
    int cache_invalidated=psram_dma_cache_range(PSRAM_DMA_CACHE_INVALIDATE,
                                                 PSRAM_DMA_FRAME_RESTORE_START,
                                                 PSRAM_DMA_FRAME_RESTORE_BYTES)==0;
    __asm__ volatile("fence iorw, iorw" ::: "memory");
    if(!cache_invalidated)return 0;
    uint32_t matched=0;
    for(uint32_t i=0;i<PSRAM_DMA_FRAME_BYTES;++i)
        if(frame[i]==psram_dma_write_value(i))++matched;
    unsigned guards=1,source_kept=1;
    for(unsigned i=0;i<128U;++i)
        if(guard[i]!=0xA5U||frame[PSRAM_DMA_FRAME_BYTES+i]!=0xA5U||
           internal_nc[i]!=0xA5U||internal_nc[128U+PSRAM_DMA_BYTES+i]!=0xA5U)
            guards=0;
    for(uint32_t i=0;i<PSRAM_DMA_BYTES;++i)
        if(source_nc[i]!=psram_dma_write_value((PSRAM_DMA_FRAME_BLOCKS-1U)*PSRAM_DMA_BYTES+i))
            source_kept=0;
    volatile uint32_t *restore=(volatile uint32_t *)(uintptr_t)PSRAM_DMA_FRAME_RESTORE_START;
    for(uint32_t i=0;i<PSRAM_DMA_FRAME_RESTORE_WORDS;++i)restore[i]=window_value(i);
    __asm__ volatile("fence iorw, iorw" ::: "memory");
    int restore_cache=psram_dma_cache_range(PSRAM_DMA_CACHE_WRITEBACK_INVALIDATE,
                                             PSRAM_DMA_FRAME_RESTORE_START,
                                             PSRAM_DMA_FRAME_RESTORE_BYTES)==0;
    __asm__ volatile("fence iorw, iorw" ::: "memory");
    if(!restore_cache)return 0;
    uint32_t restore_words=0;
    for(uint32_t i=0;i<PSRAM_DMA_FRAME_RESTORE_WORDS;++i)
        if(restore[i]==window_value(i))++restore_words;
    field("PSRAM_DMA_WRITE blocks=",done_blocks);field(" bytes=",PSRAM_DMA_FRAME_BYTES);
    field(" matched=",matched);field(" guards=",guards);field(" source_kept=",source_kept);
    field(" cache_prepared=",1U);field(" cache_invalidated=",(uint32_t)cache_invalidated);
    field(" restore_words=",restore_words);field(" restore_cache=",(uint32_t)restore_cache);
    field(" raw=",last_raw);field(" status=",last_status);field(" common=",last_common);
    field(" rate=",maia_psram_clock_mhz());maia_console_puts("\n");
    return done_blocks==PSRAM_DMA_FRAME_BLOCKS&&matched==PSRAM_DMA_FRAME_BYTES&&guards&&source_kept&&
        restore_words==PSRAM_DMA_FRAME_RESTORE_WORDS;
}
#endif
static int psram_dma(unsigned training){
    psram_dma_matched=psram_dma_passes=0;
    mipi_snapshot_t before,after;
    if(!psram_dma_preflight(&before))return -1;
    uint32_t base=(uint32_t)(uintptr_t)psram_dma_memory;
    if(base<0x4FF00000U||base>0x4FF28000U-PSRAM_DMA_TOTAL)return -1;
    if(((int(*)(uint32_t,uint32_t,uint32_t))(uintptr_t)0x4FC003FCU)(0x10U,base,PSRAM_DMA_TOTAL))return -1;
    volatile uint8_t *mem=(volatile uint8_t *)(uintptr_t)(base+0x40000000U);
    uint32_t saved[12],plan[12];
    for(unsigned j=0;j<12U;++j)saved[j]=psram_read(DMA_CH0+psram_dma_offsets[j]);
    for(unsigned i=0;i<9U;++i){
        unsigned offset=i/3U==0U?0U:i/3U==1U?65408U:0x1FF000U,burst=i%3U==0U?1U:i%3U==1U?4U:16U;
        for(unsigned j=0;j<PSRAM_DMA_TOTAL;++j)mem[j]=0xA5;
        if(!psram_dma_roots(&before)||psram_read(DMA_CFG)||psram_read(DMA_CHEN)||psram_read(DMA_ABORT)||!psram_dma_plan(MAIA_PSRAM_WINDOW_VADDR+offset,base+128U,burst,plan))return -1;
        plan[11]=saved[11]&~DMA_FIXTURE_SIGNAL_RW;
        for(unsigned j=0;j<12U;++j){
            if(!psram_dma_roots(&before))return -1;
            psram_write(DMA_CH0+psram_dma_offsets[j],plan[j]);
            if(!psram_dma_roots(&before)||psram_read(DMA_CH0+psram_dma_offsets[j])!=plan[j])return -1;
        }
        psram_write(DMA_CH0+0x98U,0x4000001BU);
        if(psram_read(DMA_CH0+0x88U)||psram_read(DMA_COMMON_STATUS))return -1;
        uint64_t start=maia_soc_time_us();
        psram_write(DMA_CFG,1);if(psram_read(DMA_CFG)!=1U)return -1;
        psram_write(DMA_CHEN,0x101U);
        unsigned done=0,polls=0;
        for(unsigned n=0;n<1000000U;++n){
            if(!psram_dma_roots(&before))return -1;
            ++polls;if(!(psram_read(DMA_CHEN)&1U)){done=1;break;}
        }
        uint32_t elapsed=(uint32_t)(maia_soc_time_us()-start);
        /* Never release ownership of destination/window on uncertain stop. */
        if(!psram_dma_roots(&before))return -1;
        psram_write(DMA_CHEN,0x100U);psram_write(DMA_CFG,0);
        unsigned quiet=0;
        for(unsigned n=0;n<100000U;++n){if(!psram_dma_roots(&before))return -1;
            if(!psram_read(DMA_CFG)&&!psram_read(DMA_CHEN)&&!(psram_read(DMA_CH0+0x34U)&0x7FFFU)){quiet=1;break;}}
        if(!quiet)return -1;
        unsigned matched=0,guards=1;
        for(unsigned j=0;j<PSRAM_DMA_BYTES;++j)if(mem[128U+j]==(uint8_t)(window_value((offset+j)/4U)>>(((offset+j)%4U)*8U)))++matched;
        for(unsigned j=0;j<128U;++j)if(mem[j]!=0xA5||mem[128U+PSRAM_DMA_BYTES+j]!=0xA5)guards=0;
        uint32_t raw=psram_read(DMA_CH0+0x30U),status=psram_read(DMA_CH0+0x88U),common=psram_read(DMA_COMMON_STATUS);
        if(!training){field("PSRAM_DMA_COPY index=",i);field(" offset=",offset);field(" bytes=",PSRAM_DMA_BYTES);field(" burst=",burst);field(" done=",done);field(" polls=",polls);field(" matched=",matched);field(" guards=",guards);field(" raw=",raw);field(" status=",status);field(" common=",common);field(" us=",elapsed);maia_console_puts("\n");}
        psram_dma_matched+=matched;if(matched==PSRAM_DMA_BYTES)++psram_dma_passes;
        if(!training&&matched!=PSRAM_DMA_BYTES){
            unsigned samples=0;
            for(unsigned j=0;j<PSRAM_DMA_BYTES&&samples<16U;++j){
                uint8_t expected=(uint8_t)(window_value((offset+j)/4U)>>(((offset+j)%4U)*8U));
                if(mem[128U+j]!=expected){field("PSRAM_DMA_BAD index=",j);field(" expected=",expected);field(" actual=",mem[128U+j]);field(" cpu=",*(volatile uint8_t *)(uintptr_t)(MAIA_PSRAM_WINDOW_VADDR+offset+j));maia_console_puts("\n");++samples;}
            }
            unsigned repeat=0;for(unsigned j=0;j<PSRAM_DMA_BYTES;++j)if(mem[128U+j]==(uint8_t)(window_value((offset+j)/4U)>>(((offset+j)%4U)*8U)))++repeat;
            field("PSRAM_DMA_REPEAT matched=",repeat);maia_console_puts("\n");
        }
        if(!done||!guards||raw!=511U||(status&DMA_FIXTURE_ERRORS)||common)return -1;
    }
#ifdef MAIA_NATIVE_PROBE_PSRAM_DMA_WRITE
    if(!training&&(!psram_dma_write_frame(base,mem,saved,&before)||!ch2_extent(&before)))return -1;
#endif
    unsigned restored=1;
    for(unsigned n=12U;n>0U;--n){unsigned j=n-1U;if(!psram_dma_roots(&before))return -1;
        psram_write(DMA_CH0+psram_dma_offsets[j],saved[j]);if(psram_read(DMA_CH0+psram_dma_offsets[j])!=saved[j])restored=0;}
    unsigned preserved=mipi_snapshot(&after,psram_dma_read)&&before.cpu==after.cpu&&before.sys==after.sys&&before.phy==after.phy&&before.valid==after.valid&&before.csi_bridge==after.csi_bridge;
    for(unsigned j=0;j<7U;++j)if(before.dsi[j]!=after.dsi[j])preserved=0;
    for(unsigned j=0;j<4U;++j)if(before.csi[j]!=after.csi[j])preserved=0;
    for(unsigned j=0;j<7U;++j)if(j!=2U&&before.channel[0][j]!=after.channel[0][j])preserved=0;
    for(unsigned c=1;c<4U;++c)for(unsigned j=0;j<7U;++j)if(before.channel[c][j]!=after.channel[c][j])preserved=0;
    if(!training){field("PSRAM_DMA_FINAL cfg=",psram_read(DMA_CFG));field(" channels=",psram_read(DMA_CHEN));field(" fifo=",psram_read(DMA_CH0+0x34U));field(" restored=",restored);field(" preserved=",preserved);maia_console_puts("\n");}
    if(!restored||!preserved||psram_read(DMA_CFG)||psram_read(DMA_CHEN)||psram_read(DMA_CH0+0x34U))return -1;
    return psram_dma_passes==9U?1:0;
}
