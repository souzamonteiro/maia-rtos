/* Native sequencing from pinned ESP-IDF f5c3654 interrupt matrix/CLIC facts.
 * Original MaiaRTOS MIT. No SDK headers/runtime, no generalized IRQ allocator. */
#include "dw_dma_irq.h"
#include "psram_internal.h"
#include <maia/arch/irq.h>
#include <maia/soc/esp32p4_sdio_irq.h>
enum { FREE,OWNED,FAULTED };
static unsigned state,claim_stage,selected_line;
uint32_t maia_dw_irq_stage(void){return claim_stage;}
static uint32_t saved_map,saved_ctrl,owned_map,owned_ctrl;
uint32_t maia_dw_irq_line(void){return selected_line;}
uint32_t maia_dw_irq_saved_ctrl(void){return saved_ctrl;}
/* Index 0 is the claimant (LCD stream, SDK CH1); 1..3 are attached owners. */
static maia_dw_irq_callback_t callback[MAIA_DW_IRQ_CHANNELS];
static void *callback_arg[MAIA_DW_IRQ_CHANNELS];
static uint32_t unowned_masked,common_masked;
uint32_t maia_dw_irq_unowned_masked(void){return unowned_masked;}
uint32_t maia_dw_irq_common_masked(void){return common_masked;}
#define GDMA_INTSTATUS (MAIA_ESP32P4_GDMA_BASE+0x30U)
#define GDMA_CHEN0 (MAIA_ESP32P4_GDMA_BASE+0x18U)
#define GDMA_CHEN1 (MAIA_ESP32P4_GDMA_BASE+0x1CU)
#define GDMA_COMMON_SIGNAL (MAIA_ESP32P4_GDMA_BASE+0x48U)
#define GDMA_SIGNAL(n) (MAIA_ESP32P4_GDMA_BASE+0x190U+(uintptr_t)(n)*0x100U)
#define GDMA_SIGNAL_WRITABLE_MASK UINT32_C(0xF83F7FFB)
#define ROUTE MAIA_ESP32P4_INTR_CORE0_MAP_REG(MAIA_DW_IRQ_SOURCE)
#define CONTROL MAIA_ESP32P4_CLIC_INT_CTRL_REG(selected_line)
#ifdef MAIA_PSRAM_TEST
void maia_dw_irq_test_reset(void);
void maia_dw_irq_test_reset(void){
    state=FREE;claim_stage=selected_line=0;unowned_masked=common_masked=0;
    for(unsigned i=0;i<MAIA_DW_IRQ_CHANNELS;++i){callback[i]=0;callback_arg[i]=0;}
}
#endif
static int idle(void){
    if(!(psram_read(MAIA_ESP32P4_HP_SYS_CLKRST_BASE+0x14U)&0x2000U)||!(psram_read(MAIA_ESP32P4_HP_MIPI_SYS_CLK_REG)&0x20U))return 0;
    return !psram_read(MAIA_ESP32P4_GDMA_BASE+0x10U)&&!psram_read(MAIA_ESP32P4_GDMA_BASE+0x18U)&&!psram_read(MAIA_ESP32P4_GDMA_BASE+0x1CU);
}
static int routes_free(unsigned line){
    for(unsigned i=0;i<128U;++i)if(i!=MAIA_DW_IRQ_SOURCE&&(psram_read(MAIA_ESP32P4_INTR_CORE0_MAP_REG(i))&63U)==line)return 0;
    return 1;
}
int maia_dw_irq_claim(maia_dw_irq_callback_t fn,void *arg){
    claim_stage=1;
    if(!fn||!psram_context()||state!=FREE)return 0;
    claim_stage=2;if(!idle())return 0;
    saved_map=psram_read(ROUTE);unsigned found=0;claim_stage=3;
    for(unsigned line=MAIA_DW_IRQ_FIRST;line<MAIA_DW_IRQ_LIMIT;++line){
        uint32_t ctrl=psram_read(MAIA_ESP32P4_CLIC_INT_CTRL_REG(line));
        if(!(ctrl&0x101U)&&routes_free(line)){selected_line=line;saved_ctrl=ctrl;found=1;break;}
    }
    if(!found)return 0;
    state=FAULTED;callback[0]=fn;callback_arg[0]=arg;
    owned_map=(saved_map&~63U)|selected_line;
    owned_ctrl=(saved_ctrl&~0xFFC70100U)|0x3FC00100U;
    claim_stage=4;psram_write(ROUTE,owned_map);
    if(psram_read(ROUTE)!=owned_map||psram_read(CONTROL)!=saved_ctrl||!idle()||!routes_free(selected_line))return 0;
    claim_stage=5;psram_write(CONTROL,owned_ctrl);
    if(psram_read(ROUTE)!=owned_map||(psram_read(CONTROL)&~1U)!=(owned_ctrl&~1U)||!idle())return 0;
    claim_stage=6;state=OWNED;return 1;
}
int maia_dw_irq_release(void){
    for(unsigned i=1;i<MAIA_DW_IRQ_CHANNELS;++i)if(callback[i])return 0;
    if(!psram_context()||state!=OWNED||!idle()||psram_read(ROUTE)!=owned_map||(psram_read(CONTROL)&~1U)!=(owned_ctrl&~1U))return 0;
    state=FAULTED;
    psram_write(CONTROL,owned_ctrl&~0x100U);
    if(psram_read(CONTROL)&0x100U)return 0;
    psram_write(ROUTE,saved_map);if(psram_read(ROUTE)!=saved_map||!idle())return 0;
    psram_write(CONTROL,saved_ctrl);
    if((psram_read(CONTROL)&~1U)!=(saved_ctrl&~1U))return 0;
    callback[0]=0;state=FREE;return 1;
}
int maia_dw_irq_attach(unsigned channel,maia_dw_irq_callback_t fn,void *arg){
    if(channel==0U||channel>=MAIA_DW_IRQ_CHANNELS||!fn||!psram_context())return 0;
    uintptr_t saved=maia_arch_irq_save();int ok=state==OWNED&&!callback[channel];
    if(ok){callback_arg[channel]=arg;callback[channel]=fn;}
    maia_arch_irq_restore(saved);return ok;
}
int maia_dw_irq_detach(unsigned channel){
    if(channel==0U||channel>=MAIA_DW_IRQ_CHANNELS||!psram_context())return 0;
    uintptr_t saved=maia_arch_irq_save();
    int ok=0;
    if(state==OWNED&&callback[channel]){
        uint32_t channel_bit=1U<<channel;
        uint32_t channel_state_mask=channel_bit|(channel_bit<<16U);
        uint32_t signal=psram_read(GDMA_SIGNAL(channel));
        /* RO/reserved bits are not part of the channel's interrupt signal state. */
        ok=!(psram_read(GDMA_CHEN0)&channel_state_mask)&&
            !(psram_read(GDMA_CHEN1)&channel_bit)&&
            !(psram_read(GDMA_INTSTATUS)&channel_bit)&&
            !(signal&GDMA_SIGNAL_WRITABLE_MASK);
    }
    if(ok){callback[channel]=0;callback_arg[channel]=0;}
    maia_arch_irq_restore(saved);return ok;
}
int maia_soc_external_irq_dispatch(uint32_t id){
    if(maia_esp32p4_sdio_irq_dispatch(id))return 1;
    if(id!=selected_line||state!=OWNED||!callback[0]||!psram_context())return 0;
    /* Shared source: demultiplex by DMAC_INTSTATUS0 (CHn bits, common bit16)
     * as the pinned SDK does. A channel without an owner has its signal masked
     * so a level source cannot storm the line. */
    uint32_t pending=psram_read(GDMA_INTSTATUS);
    for(unsigned i=0;i<MAIA_DW_IRQ_CHANNELS;++i){
        if(!(pending&(1U<<i)))continue;
        if(callback[i])callback[i](callback_arg[i]);
        else{psram_write(GDMA_SIGNAL(i),0U);++unowned_masked;}
    }
    if(pending&0x10000U){psram_write(GDMA_COMMON_SIGNAL,0U);++common_masked;}
    return 1;
}
