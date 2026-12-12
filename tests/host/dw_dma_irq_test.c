#include <assert.h>
#include "dw_dma_irq.h"
#include "psram_internal.h"
void maia_dw_irq_test_reset(void);
static uint32_t maps[128],controls[48];
#define control controls[17]
static unsigned context,reads,writes,drop,active,posts,attached_posts;
static uint32_t pending,chen,chen1,signals[4],common_signal=1U;
#define SIGNAL_WRITABLE_MASK UINT32_C(0xF83F7FFB)
#define SIGNAL_READONLY_MASK (~SIGNAL_WRITABLE_MASK)
uintptr_t maia_arch_irq_save(void){return 0U;}
void maia_arch_irq_restore(uintptr_t previous){(void)previous;}
int maia_psram_test_context(void){return (int)context;}
uint32_t maia_psram_test_read(uintptr_t p){
 ++reads;
 if(p==MAIA_ESP32P4_HP_SYS_CLKRST_BASE+0x14U)return 0x2000U;
 if(p==MAIA_ESP32P4_HP_MIPI_SYS_CLK_REG)return 0x20U;
 if(p>=MAIA_ESP32P4_INTERRUPT_CORE0_BASE&&p<MAIA_ESP32P4_INTERRUPT_CORE0_BASE+512U)return maps[(p-MAIA_ESP32P4_INTERRUPT_CORE0_BASE)/4U];
 if(p>=MAIA_ESP32P4_CLIC_CTRL_BASE&&p<MAIA_ESP32P4_CLIC_CTRL_BASE+48U*4U)return controls[(p-MAIA_ESP32P4_CLIC_CTRL_BASE)/4U];
 if(p==MAIA_ESP32P4_GDMA_BASE+0x10U)return active;
 if(p==MAIA_ESP32P4_GDMA_BASE+0x30U)return pending;
 if(p==MAIA_ESP32P4_GDMA_BASE+0x18U)return chen;
 for(unsigned i=0;i<4;++i)if(p==MAIA_ESP32P4_GDMA_BASE+0x190U+i*0x100U)return signals[i];
 assert(p==MAIA_ESP32P4_GDMA_BASE+0x1CU);return chen1;
}
void maia_psram_test_write(uintptr_t p,uint32_t v){++writes;if(writes==drop)return;
 if(p>=MAIA_ESP32P4_CLIC_CTRL_BASE&&p<MAIA_ESP32P4_CLIC_CTRL_BASE+48U*4U){controls[(p-MAIA_ESP32P4_CLIC_CTRL_BASE)/4U]=v;return;}
 for(unsigned i=0;i<4;++i)if(p==MAIA_ESP32P4_GDMA_BASE+0x190U+i*0x100U){signals[i]=(signals[i]&SIGNAL_READONLY_MASK)|(v&SIGNAL_WRITABLE_MASK);return;}
 if(p==MAIA_ESP32P4_GDMA_BASE+0x48U){common_signal=v;pending&=~0x10000U;return;}
 assert(p==MAIA_ESP32P4_INTR_CORE0_MAP_REG(24));maps[24]=v;
}
static void irq(void *p){assert(p==&posts);++posts;pending&=~1U;}
static void attached(void *p){assert(p==&attached_posts);++attached_posts;pending&=~2U;}
static void setup(void){maia_dw_irq_test_reset();context=1;reads=writes=drop=active=posts=attached_posts=0;pending=1U;chen=chen1=0;common_signal=1U;for(unsigned i=0;i<4;++i)signals[i]=UINT32_MAX;for(unsigned i=0;i<48;++i)controls[i]=0xC00000U;for(unsigned i=0;i<128;++i)maps[i]=0;maps[24]=31;}
int main(void){
 setup();assert(!maia_soc_external_irq_dispatch(17)&&!reads&&!writes);
 assert(!maia_dw_irq_claim(0,0)&&!reads&&!writes);
 maps[80]=17;assert(maia_dw_irq_claim(irq,&posts)&&maia_dw_irq_line()==18&&control==0xC00000U);assert(maia_dw_irq_release());
 setup();control|=0x100;assert(maia_dw_irq_claim(irq,&posts)&&maia_dw_irq_line()==18&&control==0xC00100U);assert(maia_dw_irq_release());
 setup();for(unsigned i=17;i<48;++i)controls[i]|=0x100U;assert(!maia_dw_irq_claim(irq,&posts)&&!writes);
 setup();active=1;assert(!maia_dw_irq_claim(irq,&posts)&&!writes);
 setup();assert(maia_dw_irq_claim(irq,&posts)&&maps[24]==17&&control==0x3FC00100U);
 unsigned n=reads;assert(!maia_dw_irq_claim(irq,&posts)&&reads==n);
 assert(!maia_soc_external_irq_dispatch(16)&&!posts);assert(maia_soc_external_irq_dispatch(17)&&posts==1);
 active=1;assert(!maia_dw_irq_release());active=0;
 assert(maia_dw_irq_release()&&maps[24]==31&&control==0xC00000U);
 assert(!maia_soc_external_irq_dispatch(17));
 /* Shared-source demux: zero pending is consumed without any callback. */
 setup();assert(maia_dw_irq_claim(irq,&posts));pending=0;assert(maia_soc_external_irq_dispatch(17)&&!posts);
 /* Attach is refused for channel 0, out-of-range channels and null owners. */
 assert(!maia_dw_irq_attach(0,attached,&attached_posts)&&!maia_dw_irq_attach(4,attached,&attached_posts)&&!maia_dw_irq_attach(1,0,0));
 /* Unowned channel1 is masked and counted; the LCD channel still runs. */
 pending=3U;assert(maia_soc_external_irq_dispatch(17)&&posts==1&&!(signals[1]&SIGNAL_WRITABLE_MASK)&&(signals[1]&SIGNAL_READONLY_MASK)==SIGNAL_READONLY_MASK&&(signals[0]&SIGNAL_WRITABLE_MASK)&&maia_dw_irq_unowned_masked()==1&&pending==2U);
 /* Attached channel1 is served alongside channel0; common bit is masked. */
 signals[1]=UINT32_MAX;assert(maia_dw_irq_attach(1,attached,&attached_posts)&&!maia_dw_irq_attach(1,attached,&attached_posts));
 pending=0x10003U;assert(maia_soc_external_irq_dispatch(17)&&posts==2&&attached_posts==1&&(signals[1]&SIGNAL_WRITABLE_MASK)==SIGNAL_WRITABLE_MASK&&!common_signal&&maia_dw_irq_common_masked()==1);
 pending=2U;assert(maia_soc_external_irq_dispatch(17)&&posts==2&&attached_posts==2);
 /* Release refuses while attached; detach needs channel and signal off. */
 assert(!maia_dw_irq_release());
 chen=0x2U;assert(!maia_dw_irq_detach(1));chen=0x20000U;assert(!maia_dw_irq_detach(1));chen=0;chen1=0x2U;assert(!maia_dw_irq_detach(1));chen1=0;
 pending=2U;signals[1]=SIGNAL_READONLY_MASK;assert(!maia_dw_irq_detach(1));
 assert(maia_soc_external_irq_dispatch(17)&&attached_posts==3&&!pending);
 assert(maia_dw_irq_detach(1)&&!maia_dw_irq_detach(1)&&maia_dw_irq_release());
 /* Attach without a claimed line is refused. */
 assert(!maia_dw_irq_attach(2,attached,&attached_posts));
 for(unsigned i=1;i<=5;++i){setup();drop=i;if(i<=2)assert(!maia_dw_irq_claim(irq,&posts));else{assert(maia_dw_irq_claim(irq,&posts));assert(!maia_dw_irq_release());}n=reads;assert(!maia_dw_irq_claim(irq,&posts)&&reads==n);}
}
