/* iPhone USB presence comes from the iPhone driver status (ui/iphone.c). */
static int gm_iphone_present(void);static U32 gm_iphone_presence_wanted;
/* Explicit foreground mic test. UI never opens/drains the wave driver. */
#include "../runtime/pcm-in-ce.c"
#include "../runtime/microphone.c"
extern void Sleep(U32);
enum{GM_MIC_IDLE,GM_MIC_STARTING,GM_MIC_RUNNING,GM_MIC_STOPPING,GM_MIC_ERROR,GM_MIC_UNAVAILABLE};
typedef struct{U32 phase,error,cleanup,source,gain,epoch,frames;GM_MIC_METER meter;} GM_MIC_VIEW;
typedef struct{GM_PCM_IN capture;GM_MICROPHONE processor;GM_MIC_VIEW view;
 volatile U32 captured[GM_INPUT_SLOTS],stamped[GM_INPUT_SLOTS];U32 epoch,gain,sequence;H owner,voice;} GM_MIC_JOB;
static GM_MIC_JOB gm_microphone_job;
static GM_MIC_VIEW gm_microphone_published,gm_microphone_view;
static H gm_microphone_thread,gm_microphone_stop,gm_microphone_guard;
static U32 gm_microphone_source=GM_MIC_CAR,gm_microphone_gain=256,gm_microphone_epoch;
static U32 gm_microphone_requested_gain=256,gm_microphone_closing,gm_microphone_ui_error,gm_microphone_shutdown_requested;
static U32 gm_microphone_error(void){U32 e=GetLastError();return e?e:13;}
static void gm_microphone_publish(void){
 if(WaitForSingleObject(gm_microphone_guard,0)==0){gm_microphone_published=gm_microphone_job.view;ReleaseMutex(gm_microphone_guard);}
}
static void gm_microphone_callback(U32 wave,U32 message,void*context,U32 header,U32 unused){U32 k;GM_PCM_IN*s=&gm_microphone_job.capture;
 if(context==s&&wave&&wave==s->wave&&message==0x3c0&&(s->phase==GM_INPUT_STARTING||s->phase==GM_INPUT_RUNNING))
  for(k=0;k<GM_INPUT_SLOTS;k++){GM_INPUT_BUFFER*b=&s->buffers[k];if(header==(U32)&b->header&&(b->header.flags&1)&&(b->phase==GM_INPUT_SUBMITTING||b->phase==GM_INPUT_QUEUED)){gm_microphone_job.captured[k]=GetTickCount();gm_microphone_job.stamped[k]=1;break;}}
 gm_input_callback(wave,message,context,header,unused);
}
static U32 gm_microphone_wave_open(U32*h,U32 d,const GM_PCM_FORMAT*f,void*cb,void*ctx){
 if(cb!=(void*)gm_input_callback||ctx!=&gm_microphone_job.capture)return 13;
 return gm_input_ce_open(h,d,f,(void*)gm_microphone_callback,ctx);
}
static void gm_microphone_clear_meter(GM_MIC_VIEW*v){U32 i;for(i=0;i<sizeof v->meter;i++)((GM_U8*)&v->meter)[i]=0;}
static U32 gm_microphone_run(void*unused){GM_MIC_JOB*j=&gm_microphone_job;GM_INPUT_API api=gm_input_ce_api;
 U32 now,last_check=0,wait,k,n,tick,gain=j->gain,stop=0;const void*data=0;(void)unused;
 gm_input_init(&j->capture);gm_mic_init(&j->processor);api.open=gm_microphone_wave_open;
 j->view.phase=GM_MIC_STARTING;j->view.gain=gain;j->view.epoch=j->epoch;gm_microphone_publish();
 j->owner=CreateMutexW(0,0,L("GMarketReplacement-v1-microphone"));
 if(!j->owner){j->view.error=gm_microphone_error();goto done;}
 wait=WaitForSingleObject(j->owner,0);
 if(wait!=0){if(wait==0x80)ReleaseMutex(j->owner);j->view.error=170;goto close_owner;}
 SetLastError(0);j->voice=CreateMutexW(0,1,L("Voice_Handler"));
 if(!j->voice){j->view.error=gm_microphone_error();goto release_owner;}
 /* 1.9.8: in Media mode the factory HGaVoiceHandler always exists and holds this
  * name, and the factory owners always run; K.K. records alongside them the same
  * way (WAVE_MAPPER, mono 16 kHz). So only standalone mode keeps both gates. */
 if(GetLastError()==183){if(!gm_media_mode){j->view.error=170;goto close_voice;}CloseHandle(j->voice);j->voice=0;}
 if(!gm_media_mode&&!gm_factory_owners_absent()){j->view.error=170;goto release_voice;}
 if(gm_mic_activate(&j->processor,GM_MIC_CAR,j->epoch)!=GM_OK||gm_mic_gain(&j->processor,gain)!=GM_OK){j->view.error=13;goto release_voice;}
 if(WaitForSingleObject(gm_microphone_stop,0)!=258){stop=1;goto cleanup;}
 if(gm_input_open(&j->capture,&api,j->epoch,16000,GetTickCount())!=GM_OK||gm_input_start(&j->capture,j->epoch,GetTickCount())!=GM_OK){j->view.error=j->capture.error?j->capture.error:13;goto cleanup;}
 j->view.phase=GM_MIC_RUNNING;j->view.source=GM_MIC_CAR;
 for(;;){
  wait=WaitForSingleObject(gm_microphone_stop,20);if(wait!=258){if(wait)j->view.error=gm_microphone_error();else stop=1;break;}
  now=GetTickCount();
  if(now-last_check>=500){last_check=now;if(!gm_media_mode&&!gm_factory_owners_absent()){j->view.error=170;break;}}
  if(WaitForSingleObject(gm_microphone_guard,0)==0){gain=gm_microphone_requested_gain;ReleaseMutex(gm_microphone_guard);}
  gm_mic_gain(&j->processor,gain);j->view.gain=gain;
  if(gm_input_poll(&j->capture,now)!=GM_OK){j->view.error=j->capture.error?j->capture.error:13;break;}
  for(k=0;k<GM_INPUT_SLOTS&&gm_input_has(&j->capture);k++){U32 slot;
   data=0;n=0;if(gm_input_get(&j->capture,&data,&n,GetTickCount())!=GM_OK){j->view.error=j->capture.error?j->capture.error:13;break;}
   slot=j->capture.borrowed-1;tick=j->captured[slot];now=GetTickCount();
   if(!j->stamped[slot]||!n||j->sequence==0xffffffffu){j->view.error=13;gm_input_revoke(&j->capture);}
   else if(now-tick<=GM_MIC_FRESH_MS){
    if(gm_mic_process(&j->processor,GM_MIC_CAR,j->epoch,++j->sequence,(GM_U8*)data,n,tick,now)!=GM_OK)j->view.error=13;
    else j->view.frames++;
   }
   /* Stale queued PCM is discarded/returned, never stamped as fresh. */
   if(gm_input_return(&j->capture,data)!=GM_OK)j->view.error=j->capture.error?j->capture.error:13;data=0;
   if(j->view.error)break;
  }
  gm_mic_meter(&j->processor,GetTickCount(),&j->view.meter);gm_microphone_publish();if(j->view.error)break;
 }
cleanup:
 j->view.phase=GM_MIC_STOPPING;j->view.source=0;gm_mic_stop(&j->processor);gm_microphone_clear_meter(&j->view);gm_microphone_publish();gm_input_revoke(&j->capture);
 /* Never release exclusion or reuse callback memory while cleanup is unknown. */
 while(gm_input_close(&j->capture)!=GM_OK){j->view.cleanup=j->capture.error?j->capture.error:13;gm_microphone_publish();Sleep(100);}
 j->view.cleanup=0;
release_voice:
 while(j->voice&&!ReleaseMutex(j->voice)){j->view.cleanup=gm_microphone_error();gm_microphone_publish();Sleep(100);}
close_voice:
 while(j->voice&&!CloseHandle(j->voice)){j->view.cleanup=gm_microphone_error();gm_microphone_publish();Sleep(100);}j->voice=0;j->view.cleanup=0;
release_owner:
 while(!ReleaseMutex(j->owner)){j->view.cleanup=gm_microphone_error();gm_microphone_publish();Sleep(100);}
close_owner:
 while(!CloseHandle(j->owner)){j->view.cleanup=gm_microphone_error();gm_microphone_publish();Sleep(100);}j->owner=0;j->view.cleanup=0;
done:
 j->view.source=0;gm_microphone_clear_meter(&j->view);j->view.phase=j->view.error?GM_MIC_ERROR:GM_MIC_IDLE;gm_microphone_publish();return stop?0:j->view.error;
}
static void gm_microphone_poll(void){U32 wait;
 if(!gm_microphone_thread){
  if(gm_microphone_shutdown_requested){if(gm_microphone_stop&&CloseHandle(gm_microphone_stop))gm_microphone_stop=0;if(gm_microphone_guard&&CloseHandle(gm_microphone_guard))gm_microphone_guard=0;}
  return;
 }
 if(gm_microphone_closing&&!EventModify(gm_microphone_stop,3))gm_microphone_ui_error=gm_microphone_error();
 if(gm_microphone_guard&&WaitForSingleObject(gm_microphone_guard,0)==0){gm_microphone_view=gm_microphone_published;ReleaseMutex(gm_microphone_guard);}
 wait=WaitForSingleObject(gm_microphone_thread,0);
 if(wait==0){gm_microphone_view=gm_microphone_job.view;
  {W t[120],*o=controller_copy(t,L("Microphone page: capture ended, error "));o=controller_number(o,(int)gm_microphone_view.error);o=controller_copy(o,L(", capture error "));o=controller_number(o,(int)gm_microphone_job.capture.error);
   o=controller_copy(o,L(", frames "));controller_number(o,(int)gm_microphone_view.frames);logline(t);}if(CloseHandle(gm_microphone_thread)){gm_microphone_thread=0;gm_microphone_closing=0;}else gm_microphone_ui_error=gm_microphone_error();}
 else if(wait!=258)gm_microphone_ui_error=gm_microphone_error();
 if(gm_microphone_view.meter.valid&&(GetTickCount()-gm_microphone_view.meter.sampled_at>GM_MIC_FRESH_MS||gm_microphone_view.gain!=gm_microphone_gain))gm_microphone_clear_meter(&gm_microphone_view);
}
static void gm_microphone_close(void){gm_iphone_presence_wanted=0;if(gm_microphone_thread){gm_microphone_closing=1;gm_microphone_clear_meter(&gm_microphone_view);if(!EventModify(gm_microphone_stop,3))gm_microphone_ui_error=gm_microphone_error();}}
static void gm_microphone_shutdown(void){gm_microphone_shutdown_requested=1;gm_microphone_close();gm_microphone_poll();}
static int gm_microphone_drained(void){return !gm_microphone_thread&&(!gm_microphone_shutdown_requested||(!gm_microphone_stop&&!gm_microphone_guard));}
static void gm_microphone_open(void){gm_iphone_presence_wanted=1;gm_microphone_ui_error=0;gm_microphone_poll();}
static void gm_microphone_start(void){U32 i;
 if(gm_microphone_thread||gm_microphone_closing||gm_microphone_shutdown_requested)return;
 if(gm_microphone_source!=GM_MIC_CAR){gm_microphone_view.phase=GM_MIC_UNAVAILABLE;gm_microphone_ui_error=120;return;}
 if(!gm_ui_voice_drained()||gm_microphone_epoch==0xffffffffu){gm_microphone_ui_error=170;return;}
 if(!gm_microphone_guard)gm_microphone_guard=CreateMutexW(0,0,0);
 if(!gm_microphone_stop)gm_microphone_stop=CreateEventW(0,1,0,0);
 if(!gm_microphone_guard||!gm_microphone_stop||!EventModify(gm_microphone_stop,2)){gm_microphone_ui_error=gm_microphone_error();return;}
 for(i=0;i<sizeof gm_microphone_job;i++)((GM_U8*)&gm_microphone_job)[i]=0;
 gm_microphone_requested_gain=gm_microphone_gain;gm_microphone_job.epoch=++gm_microphone_epoch;gm_microphone_job.gain=gm_microphone_gain;
 gm_microphone_view.phase=GM_MIC_STARTING;gm_microphone_view.error=gm_microphone_view.cleanup=gm_microphone_ui_error=0;gm_microphone_view.source=0;gm_microphone_clear_meter(&gm_microphone_view);gm_microphone_published=gm_microphone_view;
 gm_microphone_thread=CreateThread(0,0,gm_microphone_run,0,0,0);
 if(!gm_microphone_thread){gm_microphone_view.phase=GM_MIC_ERROR;gm_microphone_ui_error=gm_microphone_error();}
}
static void gm_microphone_change(int delta){int next=(int)gm_microphone_gain+delta;if(next<64)next=64;if(next>1024)next=1024;
 if(gm_microphone_guard){if(WaitForSingleObject(gm_microphone_guard,0)!=0)return;gm_microphone_requested_gain=(U32)next;ReleaseMutex(gm_microphone_guard);}
 gm_microphone_gain=(U32)next;gm_microphone_clear_meter(&gm_microphone_view);
}
static int gm_microphone_source_available(U32 source){return source==GM_MIC_CAR||(source==GM_MIC_IPHONE&&gm_iphone_present());}
static void gm_microphone_button(H dc,int id,int x,int y,int w,int h,int enabled,int selected){gm_puffy_button(dc,x,y,w,h,enabled,selected);gm_action_icon(dc,id,x,y,w,h,enabled);}
static void gm_microphone_draw_body(H dc);
static void gm_microphone_draw(H dc){if(!gm_microphone_source_available(gm_microphone_source)&&!gm_microphone_thread)gm_microphone_source=GM_MIC_CAR;gm_microphone_draw_body(dc);}
static void gm_microphone_draw_body(H dc){W text[100],*p;GM_MIC_VIEW*v=&gm_microphone_view;int valid=v->meter.valid&&!gm_microphone_closing&&GetTickCount()-v->meter.sampled_at<=GM_MIC_FRESH_MS&&v->gain==gm_microphone_gain;
 int x,level=valid?(int)(v->meter.peak*580u/32768u):0;U32 color=valid&&v->meter.clipped?rgb(230,151,92):rgb(91,186,169);
 /* Sources are grayed out until detected: car always; iPhone only while one is
  * connected over USB; Android has no detection path yet, so it stays gray. */
 for(x=0;x<3;x++){int left=125+x*190,on=gm_microphone_source_available((U32)x+1);gm_puffy_button(dc,left,70,170,64,on,on&&gm_microphone_source==(U32)x+1);
  if(!x)gm_aero_icon(dc,GM_AERO_CAR,left+65,82+gm_aero_bounce(left,70,170,64),40);
  else gm_action_icon(dc,x==1?GM_ICON_ANDROID:GM_ICON_IPHONE,left,70,170,64,on);}
 p=controller_copy(text,L("Selected: "));controller_copy(p,gm_microphone_source==GM_MIC_CAR?L("Car microphone"):gm_microphone_source==GM_MIC_ANDROID?L("Android microphone"):L("iPhone microphone"));label(dc,text,80,141,640,30,22,rgb(29,61,99),0);
 label(dc,v->source==GM_MIC_CAR&&gm_microphone_thread&&!gm_microphone_closing?L("Active: Car microphone"):L("Active: --"),80,174,640,28,20,rgb(29,61,99),0);
 shape(dc,1,100,214,580,34,16,rgb(219,235,239),rgb(72,117,171),2);if(level>4)shape(dc,1,102,216,level-4,30,14,color,color,1);
 if(gm_microphone_closing||v->phase==GM_MIC_STOPPING)gm_status_badge(dc,GM_ICON_LOADING,L("Stopping microphone; waiting for capture and resource cleanup."),704,210,44);
 else if(gm_microphone_ui_error||v->error||v->cleanup){
  if(gm_microphone_ui_error==120)controller_copy(text,L("iPhones don't share their microphone over USB (only with CarPlay or a phone app). Use the car microphone."));
  else{p=controller_copy(text,L("Microphone unavailable. Error "));p=controller_number(p,(int)(gm_microphone_ui_error?gm_microphone_ui_error:v->error));p=controller_copy(p,L("; cleanup "));controller_number(p,(int)v->cleanup);}
  gm_status_badge(dc,GM_ICON_ERROR,text,704,210,44);
 }
 else if(valid&&v->meter.clipped)gm_status_badge(dc,GM_ICON_ERROR,L("Input is clipping. Lower the software input gain."),704,210,44);
 else if(!valid){static U32 waiting_since;U32 now=GetTickCount();if(!gm_microphone_thread)waiting_since=0;else if(!waiting_since)waiting_since=now|1u;
  /* After 4 s without audio say so instead of "waiting" forever. (The 1.9.7 claim that the mic
   * is wired to the Bluetooth module was wrong: saf7730wav.dll records the AK5701 mic on McBSP1.) */
  gm_status_badge(dc,gm_microphone_thread?(waiting_since&&now-waiting_since>4000u?GM_ICON_UNAVAILABLE:GM_ICON_LOADING):GM_ICON_UNAVAILABLE,
   !gm_microphone_thread?L("Microphone is stopped. Tap Play to start the live input meter."):
   waiting_since&&now-waiting_since>4000u&&!v->frames?L("No microphone audio yet. If K.K. is listening on the home page, he may be holding the microphone."):
   L("Waiting for fresh captured microphone audio."),704,210,44);}
 p=controller_copy(text,L("Software input gain: "));p=controller_number(p,(int)(gm_microphone_gain*100/256));controller_copy(p,L("%"));label(dc,text,100,267,580,32,23,rgb(29,61,99),0);
 gm_microphone_button(dc,GM_ICON_MINUS,120,308,160,58,gm_microphone_gain>64,0);
 gm_microphone_button(dc,gm_microphone_thread?GM_ICON_STOP:GM_ICON_PLAY,320,308,160,58,!gm_microphone_closing,0);
 gm_microphone_button(dc,GM_ICON_PLUS,520,308,160,58,gm_microphone_gain<1024,0);
 gm_microphone_button(dc,GM_ICON_PREVIOUS,235,374,330,44,1,0);
}
static void gm_microphone_tap(int x,int y){int source;
 if(y>=70&&y<134&&x>=125&&x<675){source=(x-125)/190;
  if((x-125)%190<170&&source>0&&source<3){gm_microphone_ui_error=120;gm_ui_sound(GM_SFX_ERROR);return;}   /* 1.9.9: phone mics can't stream to the head unit; explain, keep the car mic */
  if((x-125)%190<170&&source<3&&gm_microphone_source_available((U32)source+1)){gm_microphone_close();gm_microphone_source=(U32)source+1;gm_microphone_ui_error=0;if(!gm_microphone_thread)gm_microphone_view.phase=GM_MIC_IDLE;}return;}
 if(y>=308&&y<366){if(x>=120&&x<280)gm_microphone_change(-64);else if(x>=520&&x<680)gm_microphone_change(64);else if(x>=320&&x<480){if(gm_microphone_thread)gm_microphone_close();else gm_microphone_start();}return;}
 if(x>=235&&x<565&&y>=374&&y<418){gm_microphone_close();gm_page=3;}
}
