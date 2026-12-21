#include <assert.h>
#include <maia/services/lcd_output.h>
#include <maia/arch/irq.h>
#include "lcd_async.h"
void maia_lcd_output_test_reset(void);
void maia_lcd_output_test_set_running(void);
maia_status_t maia_lcd_output_test_service_edit(void);
void maia_lcd_output_test_present(void);
maia_status_t maia_lcd_output_test_finish_failed(void);
static uintptr_t mask;static maia_task_id_t current;
static uint64_t ticks;static unsigned prepared,active,paused,pause_requested,pending,notify_bit,frames,waits,cancels,stops,edits,publishes,edit_fail,publish_fail,drawn,timeout_mode,early_stop,drain_once,delays,stop_fails,update_during_run,update_queued,stop_after_frames,swap_pending,first_frame_pending,presented;
static unsigned preserve_calls,preserve_fail,client_notify,box_publishes,edit_aborts,edit_abort_fail;static maia_lcd_async_box_t last_box;
static maia_lcd_wake_t wake_fn;static void *wake_arg;
static void draw(uint16_t *,uint32_t,uint32_t,void *);
uintptr_t maia_arch_irq_save(void){uintptr_t previous=mask;mask=0;return previous;}
void maia_arch_irq_restore(uintptr_t saved){mask=saved;}
maia_task_id_t maia_task_current_id(void){return current;}
maia_status_t maia_task_get_info(uint32_t id,maia_task_info_t *r){if(id!=7)return MAIA_ERR_INVALID;r->state=MAIA_TASK_READY;return MAIA_OK;}
uint64_t maia_tick_get(void){return ticks;}
maia_status_t maia_task_notify(maia_task_id_t id){assert(id==7||id==8);if(id==7)notify_bit=1;else client_notify=1;return MAIA_OK;}
maia_status_t maia_task_wait_notification(uint32_t timeout){
 if(current==8){
  assert(mask==8&&timeout==MAIA_TASK_WAIT_FOREVER);
  if(client_notify){client_notify=0;return MAIA_OK;}
  current=7;
  maia_status_t serviced=maia_lcd_output_test_service_edit();
  if(serviced==MAIA_OK)maia_lcd_output_test_present();
  else (void)maia_lcd_output_test_finish_failed();
  current=8;
  assert(client_notify);client_notify=0;return MAIA_OK;
 }
 assert(mask==8&&timeout>0&&timeout<=100);++waits;
 if(notify_bit){notify_bit=0;return MAIA_OK;}
 if(early_stop&&waits==2){assert(maia_lcd_output_request_stop()==MAIA_OK);notify_bit=0;return MAIA_OK;}
 if(update_during_run&&!update_queued&&frames==1){update_queued=1;assert(maia_lcd_output_request_update(draw,&drawn)==MAIA_OK);notify_bit=0;return MAIA_OK;}
 if(timeout_mode==1){ticks+=timeout;return MAIA_ERR_TIMEOUT;}
 ticks+=(timeout_mode==2?timeout:3);assert(active);pending=1;if(pause_requested){active=0;paused=1;pause_requested=0;}uintptr_t saved=maia_arch_irq_save();wake_fn(wake_arg);maia_arch_irq_restore(saved);notify_bit=0;return MAIA_OK;
}
void maia_task_delay_ticks(uint32_t n){assert(mask==8&&n==1);ticks+=n;++delays;}
maia_dsi_access_result_t maia_lcd_async_prepare(maia_lcd_wake_t f,void *a){assert(!mask&&!prepared);prepared=1;wake_fn=f;wake_arg=a;swap_pending=first_frame_pending=presented=0;return MAIA_DSI_ACCESS_OK;}
maia_dsi_access_result_t maia_lcd_async_start(void){assert(!mask&&prepared&&!active);active=1;paused=pause_requested=pending=0;return MAIA_DSI_ACCESS_OK;}
maia_dsi_access_result_t maia_lcd_async_request_pause(void){assert(!mask&&prepared);if(active){assert(!swap_pending&&!first_frame_pending);pause_requested=1;}return MAIA_DSI_ACCESS_OK;}
int maia_lcd_async_is_paused(void){assert(!mask);return (int)paused;}
int maia_lcd_async_pending(void){assert(!mask);return (int)pending;}
void maia_lcd_async_report(maia_lcd_async_report_t *r){assert(!mask);if(r){for(unsigned i=0;i<sizeof *r;++i)((unsigned char *)r)[i]=0;r->frames=frames;r->presented=presented;}}
maia_dsi_access_result_t maia_lcd_async_finish(void){
 assert(!mask&&pending&&(active||paused));
 if(drain_once){drain_once=0;return MAIA_DSI_ACCESS_BUSY;}
 pending=0;++frames;
 if(active&&swap_pending){swap_pending=0;first_frame_pending=1;}
 else if(active&&first_frame_pending){first_frame_pending=0;++presented;}
 if(stop_after_frames&&frames==stop_after_frames)assert(maia_lcd_output_request_stop()==MAIA_OK);
 return MAIA_DSI_ACCESS_OK;
}
maia_dsi_access_result_t maia_lcd_async_cancel(void){assert(!mask);++cancels;active=paused=pending=0;return MAIA_DSI_ACCESS_OK;}
maia_dsi_access_result_t maia_lcd_async_stop(void){assert(!mask&&!active);++stops;if(!stop_fails)prepared=paused=0;return stop_fails?MAIA_DSI_ACCESS_VERIFY:MAIA_DSI_ACCESS_OK;}
static uint16_t pixels[4];
uint16_t *maia_lcd_async_edit_begin(void){assert(!mask&&prepared&&!swap_pending&&!first_frame_pending);++edits;return edit_fail?0:pixels;}
int maia_lcd_async_edit_preserve(void){assert(mask==8&&prepared);++preserve_calls;return !preserve_fail;}
maia_dsi_access_result_t maia_lcd_async_edit_publish(void){
 assert(mask==8&&prepared);++publishes;if(publish_fail)return MAIA_DSI_ACCESS_VERIFY;
 if(active)swap_pending=1;else first_frame_pending=1;return MAIA_DSI_ACCESS_OK;
}
maia_dsi_access_result_t maia_lcd_async_edit_publish_box(const maia_lcd_async_box_t *b){
 assert(b);last_box=*b;++box_publishes;return maia_lcd_async_edit_publish();
}
maia_dsi_access_result_t maia_lcd_async_edit_abort(void){
 assert(mask==8&&prepared);++edit_aborts;
 return edit_abort_fail?MAIA_DSI_ACCESS_FAILED:MAIA_DSI_ACCESS_OK;
}
static unsigned direct_held,direct_flushes;static maia_lcd_async_box_t direct_box;
uint16_t *maia_lcd_async_direct_begin(void){assert(!mask);if(!prepared||direct_held||swap_pending||first_frame_pending)return 0;direct_held=1;return pixels;}
maia_dsi_access_result_t maia_lcd_async_direct_flush(const maia_lcd_async_box_t *b){assert(b&&direct_held);direct_box=*b;++direct_flushes;return MAIA_DSI_ACCESS_OK;}
void maia_lcd_async_direct_end(void){assert(!mask&&direct_held);direct_held=0;}
static void draw(uint16_t *p,uint32_t w,uint32_t h,void *arg){
 assert(mask==8&&p==pixels&&w==720&&h==1280&&arg==&drawn);++drawn;
 assert(maia_lcd_output_request_update(draw,arg)==MAIA_ERR_BUSY);
 p[0]=0xF800;
}
static void setup(void){maia_lcd_output_test_reset();mask=0;current=-1;ticks=0;prepared=active=paused=pause_requested=pending=notify_bit=frames=waits=cancels=stops=edits=publishes=edit_fail=publish_fail=drawn=timeout_mode=early_stop=drain_once=delays=stop_fails=update_during_run=update_queued=swap_pending=first_frame_pending=presented=preserve_calls=preserve_fail=client_notify=box_publishes=edit_aborts=edit_abort_fail=direct_held=direct_flushes=0;stop_after_frames=2;}
int main(void){
 maia_lcd_output_stats_t r;
 setup();assert(maia_lcd_output_request_stop()==MAIA_ERR_INVALID);
 assert(maia_lcd_output_init(9)==MAIA_ERR_INVALID&&!prepared);
 assert(maia_lcd_output_init(7)==MAIA_OK&&prepared);assert(maia_lcd_output_init(7)==MAIA_ERR_BUSY);
 current=7;assert(maia_lcd_output_run()==MAIA_ERR_PERM);mask=8;
 assert(maia_lcd_output_run()==MAIA_OK&&frames==3&&waits>=3&&stops==1&&!cancels);
 assert(maia_lcd_output_stats(&r)==MAIA_OK&&r.frames==3&&r.stopped&&!r.errors&&!r.timeouts);
 assert(maia_lcd_output_run()==MAIA_ERR_PERM);
 current=8;assert(maia_lcd_output_restart()==MAIA_ERR_PERM);current=7;
 assert(maia_lcd_output_request_update(draw,&drawn)==MAIA_ERR_INVALID);
 assert(maia_lcd_output_restart()==MAIA_OK);frames=0;
 assert(maia_lcd_output_request_update(0,0)==MAIA_ERR_INVALID);
 assert(maia_lcd_output_request_update(draw,&drawn)==MAIA_OK);
 assert(maia_lcd_output_request_update(draw,&drawn)==MAIA_ERR_BUSY);
 assert(maia_lcd_output_run()==MAIA_OK&&drawn==1&&edits==1&&publishes==1);
 assert(maia_lcd_output_stats(&r)==MAIA_OK&&r.updates==1&&r.presented==1&&r.frames==3);
 setup();assert(maia_lcd_output_init(7)==MAIA_OK);mask=8;current=7;update_during_run=1;stop_after_frames=4;
 assert(maia_lcd_output_run()==MAIA_OK&&drawn==1&&frames==5&&edits==1&&publishes==1);
 assert(maia_lcd_output_stats(&r)==MAIA_OK&&r.updates==1&&r.presented==1&&r.frames==5);

 setup();assert(maia_lcd_output_init(7)==MAIA_OK);maia_lcd_output_test_set_running();current=8;mask=8;
 uint16_t *leased=0;
 assert(maia_lcd_output_replace_begin(&leased)==MAIA_OK&&leased==pixels&&!preserve_calls);
 assert(maia_lcd_output_edit_publish_region(1,2,3,4)==MAIA_ERR_INVALID&&!publishes);
 assert(maia_lcd_output_edit_abort()==MAIA_OK&&edit_aborts==1&&!publishes);
 assert(maia_lcd_output_replace_begin(&leased)==MAIA_OK&&!preserve_calls);
 assert(maia_lcd_output_edit_publish()==MAIA_OK&&publishes==1&&!box_publishes);
 setup();assert(maia_lcd_output_init(7)==MAIA_OK);maia_lcd_output_test_set_running();current=8;mask=8;
 assert(maia_lcd_output_edit_begin(&leased)==MAIA_OK&&leased==pixels&&preserve_calls==1);
 assert(maia_lcd_output_request_update(draw,&drawn)==MAIA_ERR_BUSY);
 assert(maia_lcd_output_request_stop()==MAIA_ERR_BUSY);
 uint16_t *other=0;current=9;assert(maia_lcd_output_edit_begin(&other)==MAIA_ERR_BUSY&&other==0);
 current=8;
 leased[0]=0x07E0;assert(maia_lcd_output_edit_publish()==MAIA_OK);
 assert(publishes==1&&maia_lcd_output_stats(&r)==MAIA_OK&&r.updates==1&&r.presented==1);
 assert(!box_publishes);first_frame_pending=swap_pending=0;
 leased=0;assert(maia_lcd_output_edit_begin(&leased)==MAIA_OK&&leased==pixels&&preserve_calls==2);
 assert(maia_lcd_output_edit_publish_region(0,0,721,1)==MAIA_ERR_INVALID&&publishes==1);
 assert(maia_lcd_output_edit_publish_region(1,2,3,4)==MAIA_OK&&box_publishes==1&&publishes==2);
 assert(last_box.x0==1&&last_box.y0==2&&last_box.x1==3&&last_box.y1==4);
 current=7;mask=8;assert(maia_lcd_output_request_stop()==MAIA_OK);

 setup();assert(maia_lcd_output_init(7)==MAIA_OK);maia_lcd_output_test_set_running();current=8;mask=8;
 leased=0;assert(maia_lcd_output_edit_begin(&leased)==MAIA_OK&&leased==pixels);
 leased[0]=0x07E0;assert(maia_lcd_output_edit_abort()==MAIA_OK&&edit_aborts==1&&!publishes);
 leased=0;assert(maia_lcd_output_edit_begin(&leased)==MAIA_OK&&leased==pixels&&preserve_calls==2);
 assert(maia_lcd_output_edit_publish()==MAIA_OK&&publishes==1);

 setup();assert(maia_lcd_output_init(7)==MAIA_OK);maia_lcd_output_test_set_running();current=8;mask=8;
 leased=0;assert(maia_lcd_output_edit_begin(&leased)==MAIA_OK&&leased==pixels);
 edit_abort_fail=1;stop_fails=1;
 assert(maia_lcd_output_edit_abort()==MAIA_ERR_BUSY&&edit_aborts==1&&cancels==1&&stops==1);
 assert(maia_lcd_output_stats(&r)==MAIA_OK&&!r.stopped&&r.errors==2);
 assert(maia_lcd_output_edit_begin(&other)==MAIA_ERR_INVALID);
 assert(maia_lcd_output_request_update(draw,&drawn)==MAIA_ERR_INVALID);

 setup();assert(maia_lcd_output_init(7)==MAIA_OK);maia_lcd_output_test_set_running();current=8;mask=8;preserve_fail=1;
 leased=0;assert(maia_lcd_output_edit_begin(&leased)==MAIA_ERR_BUSY&&leased==0&&preserve_calls==1);

 setup();assert(maia_lcd_output_init(7)==MAIA_OK);maia_lcd_output_test_set_running();current=7;mask=8;
 leased=0;assert(maia_lcd_output_direct_begin(&leased)==MAIA_ERR_PERM&&!direct_held);
 current=8;assert(maia_lcd_output_direct_begin(&leased)==MAIA_OK&&leased==pixels&&direct_held&&!delays);
 assert(maia_lcd_output_direct_begin(&leased)==MAIA_ERR_INVALID);
 assert(maia_lcd_output_request_update(draw,&drawn)==MAIA_ERR_BUSY);
 assert(maia_lcd_output_request_stop()==MAIA_ERR_BUSY);
 current=9;other=0;assert(maia_lcd_output_direct_flush(0,0,1,1)==MAIA_ERR_INVALID&&!direct_flushes);
 assert(maia_lcd_output_direct_end()==MAIA_ERR_INVALID&&direct_held);
 current=8;assert(maia_lcd_output_direct_flush(0,0,721,1)==MAIA_ERR_INVALID);
 assert(maia_lcd_output_direct_flush(1,2,3,4)==MAIA_OK&&direct_flushes==1);
 assert(direct_box.x0==1&&direct_box.y0==2&&direct_box.x1==3&&direct_box.y1==4);
 notify_bit=0;assert(maia_lcd_output_direct_end()==MAIA_OK&&!direct_held&&notify_bit);
 assert(maia_lcd_output_direct_flush(1,2,3,4)==MAIA_ERR_INVALID);
 assert(maia_lcd_output_request_update(draw,&drawn)==MAIA_OK);
 setup();assert(maia_lcd_output_init(7)==MAIA_OK);maia_lcd_output_test_set_running();current=8;mask=8;swap_pending=1;
 leased=0;assert(maia_lcd_output_direct_begin(&leased)==MAIA_ERR_BUSY&&leased==0&&delays==200&&!direct_held);

 setup();assert(maia_lcd_output_init(7)==MAIA_OK);mask=8;current=7;
 assert(maia_lcd_output_request_update(draw,&drawn)==MAIA_OK);
 assert(maia_lcd_output_request_stop()==MAIA_OK);
 assert(maia_lcd_output_run()==MAIA_OK&&!drawn&&!frames&&!edits);
 setup();assert(maia_lcd_output_init(7)==MAIA_OK);mask=8;current=7;early_stop=drain_once=1;
 maia_status_t early_result=maia_lcd_output_run();
 assert(early_result==MAIA_OK&&frames==3&&delays==1&&stops==1);
 for(unsigned fail=0;fail<2;++fail){
  setup();assert(maia_lcd_output_init(7)==MAIA_OK);mask=8;current=7;
  edit_fail=!fail;publish_fail=fail;assert(maia_lcd_output_request_update(draw,&drawn)==MAIA_OK);
  assert(maia_lcd_output_run()==MAIA_ERR_BUSY&&!frames);
  assert(maia_lcd_output_restart()==MAIA_ERR_BUSY);
 }
 setup();assert(maia_lcd_output_init(7)==MAIA_OK);mask=8;current=7;timeout_mode=2;
 assert(maia_lcd_output_run()==MAIA_OK&&frames==3);
 assert(maia_lcd_output_stats(&r)==MAIA_OK&&!r.timeouts&&!r.errors);
 setup();assert(maia_lcd_output_init(7)==MAIA_OK);mask=8;current=7;timeout_mode=1;
 assert(maia_lcd_output_run()==MAIA_ERR_BUSY&&cancels==1&&stops==1);
 assert(maia_lcd_output_stats(&r)==MAIA_OK&&r.timeouts==1&&r.errors==1&&r.stopped);
 setup();assert(maia_lcd_output_init(7)==MAIA_OK);mask=8;current=7;timeout_mode=stop_fails=1;
 assert(maia_lcd_output_run()==MAIA_ERR_BUSY&&cancels==1);
 assert(maia_lcd_output_stats(&r)==MAIA_OK&&r.errors==2&&!r.stopped);
}
