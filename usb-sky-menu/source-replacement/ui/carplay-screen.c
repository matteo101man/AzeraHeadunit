/* Page navigation requests only; all public mapping work stays on a worker. */
#include "../runtime/carplay/screen-control.c"
typedef struct {
 CP_SCREEN_CONTROL_SHARED view;
 U32 operation,session,epoch,generation,sequence,serial,result,valid,submitted,final;
} GM_CARPLAY_SCREEN_JOB;
static GM_CARPLAY_SCREEN_JOB gm_carplay_screen_job;
static H gm_carplay_screen_thread;
static U32 gm_carplay_screen_session,gm_carplay_screen_epoch,gm_carplay_screen_generation;
static U32 gm_carplay_screen_intent,gm_carplay_screen_serial,gm_carplay_screen_consumed;
static U32 gm_carplay_screen_unknown,gm_carplay_screen_at,gm_carplay_screen_result;
static U32 gm_carplay_screen_run(void*unused){GM_CARPLAY_SCREEN_JOB*j=&gm_carplay_screen_job;H mutex=0,mapping=0;CP_SCREEN_CONTROL_SHARED*m=0;U32 start=GetTickCount(),r,now;int held=0;(void)unused;
 j->result=CP_SC_STALE;mutex=CreateMutexW(0,0,CP_SCREEN_CONTROL_LOCK);if(!mutex)goto done;
 mapping=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(*m),CP_SCREEN_CONTROL_MAP);if(!mapping)goto done;m=MapViewOfFile(mapping,2,0,0,sizeof(*m));if(!m)goto done;
 while(!gm_carplay_closing&&GetTickCount()-start<1500){
  r=WaitForSingleObject(mutex,0);if(r==0||r==0x80){held=1;now=GetTickCount();
   if(r==0x80||!cp_screen_control_valid(m,now)||m->session!=j->session||m->epoch!=j->epoch||(j->generation&&m->generation!=j->generation)){j->result=CP_SC_STALE;gm_carplay_unlock(mutex,&held);break;}
   j->view=*m;j->valid=1;j->generation=m->generation;
   if(j->submitted||!j->operation){
    if(m->last_sequence==j->sequence&&m->last_result!=CP_SC_PENDING){j->result=m->last_result;j->final=1;gm_carplay_unlock(mutex,&held);break;}
    if(m->last_sequence>j->sequence){j->result=CP_SC_STALE;gm_carplay_unlock(mutex,&held);break;}
    j->result=CP_SC_PENDING;
   }else{
    if(m->last_sequence==0xffffffffu){j->result=CP_SC_LIMIT;gm_carplay_unlock(mutex,&held);break;}
    j->sequence=m->last_sequence+1;r=cp_screen_control_submit(m,j->session,j->epoch,j->generation,j->sequence,j->operation,now);
    if(!r){j->submitted=1;j->result=CP_SC_PENDING;}else if(r!=CP_SC_WAIT){j->result=r;gm_carplay_unlock(mutex,&held);break;}else j->result=CP_SC_WAIT;
   }
   gm_carplay_unlock(mutex,&held);
  }Sleep(20);
 }
done:if(held)gm_carplay_unlock(mutex,&held);
 while(m){if(UnmapViewOfFile(m))m=0;else Sleep(20);}while(mapping){if(CloseHandle(mapping))mapping=0;else Sleep(20);}while(mutex){if(CloseHandle(mutex))mutex=0;else Sleep(20);}return j->result;
}
/* UI thread owns intent and job lifecycle. A rapid leave/reopen coalesces only
 * unsent intent; an uncertain submitted command must resolve before another.
 * Never carry a navigation action across publisher/USB identities. */
static void gm_carplay_screen_request(U32 operation){
 if(gm_carplay_closing)return;
 if(operation==CP_SC_BORROW||operation==CP_SC_TAKE){
  if(!gm_carplay_ready()||gm_carplay_view.state!=CP_APP_VERIFIED||!gm_carplay_view.usb_epoch)return;
  if(!gm_carplay_video_presented||gm_carplay_video_present.session!=gm_carplay_view.session||gm_carplay_video_present.epoch!=gm_carplay_view.usb_epoch)return;
  if(gm_carplay_screen_session!=gm_carplay_view.session||gm_carplay_screen_epoch!=gm_carplay_view.usb_epoch){if(gm_carplay_screen_thread||gm_carplay_screen_unknown)return;gm_carplay_screen_generation=0;}
  gm_carplay_screen_session=gm_carplay_view.session;gm_carplay_screen_epoch=gm_carplay_view.usb_epoch;
 }else if((operation!=CP_SC_RETURN&&operation!=CP_SC_UNTAKE)||!gm_carplay_screen_session||gm_carplay_screen_session!=gm_carplay_view.session||gm_carplay_screen_epoch!=gm_carplay_view.usb_epoch)return;
 if(gm_carplay_screen_serial==0xffffffffu){gm_carplay_screen_result=CP_SC_LIMIT;return;}gm_carplay_screen_intent=operation;gm_carplay_screen_serial++;
}
static void gm_carplay_screen_poll(void){U32 code=259;GM_CARPLAY_SCREEN_JOB*j=&gm_carplay_screen_job;
 if(gm_carplay_screen_thread&&GetExitCodeThread(gm_carplay_screen_thread,&code)&&code!=259&&WaitForSingleObject(gm_carplay_screen_thread,0)==0){
  if(!CloseHandle(gm_carplay_screen_thread))return;gm_carplay_screen_thread=0;gm_carplay_screen_at=GetTickCount();gm_carplay_screen_result=j->result;
  if(j->valid)gm_carplay_screen_generation=j->generation;
  if(j->submitted&&!j->final)gm_carplay_screen_unknown=j->sequence;
  if(j->final)gm_carplay_screen_unknown=0;
  if(j->result==CP_SC_STALE){gm_carplay_screen_unknown=0;gm_carplay_screen_consumed=gm_carplay_screen_serial;gm_carplay_screen_session=gm_carplay_screen_epoch=gm_carplay_screen_generation=0;}
 }
 if(gm_carplay_closing||gm_carplay_screen_thread)return;
 if(gm_carplay_screen_session&&(gm_carplay_valid&&(gm_carplay_view.session!=gm_carplay_screen_session||gm_carplay_view.usb_epoch!=gm_carplay_screen_epoch))){gm_carplay_screen_unknown=0;gm_carplay_screen_consumed=gm_carplay_screen_serial;gm_carplay_screen_session=gm_carplay_screen_epoch=gm_carplay_screen_generation=0;gm_carplay_screen_result=CP_SC_STALE;return;}
 if(!gm_carplay_screen_unknown&&gm_carplay_screen_consumed==gm_carplay_screen_serial)return;
 if(gm_carplay_screen_unknown&&GetTickCount()-gm_carplay_screen_at<250)return;
 if(!gm_carplay_screen_unknown&&(gm_carplay_screen_intent==CP_SC_BORROW||gm_carplay_screen_intent==CP_SC_TAKE)&&!gm_carplay_touch_drained())return;
 ab_zero(j,sizeof(*j));j->session=gm_carplay_screen_session;j->epoch=gm_carplay_screen_epoch;j->generation=gm_carplay_screen_generation;
 if(gm_carplay_screen_unknown){j->sequence=gm_carplay_screen_unknown;j->submitted=1;}else{j->operation=gm_carplay_screen_intent;j->serial=gm_carplay_screen_serial;}
 gm_carplay_screen_thread=CreateThread(0,0,gm_carplay_screen_run,0,0,0);
 if(gm_carplay_screen_thread){if(j->operation)gm_carplay_screen_consumed=j->serial;}else gm_carplay_screen_result=CP_SC_WAIT;
}
static int gm_carplay_screen_drained(void){return !gm_carplay_screen_thread;}
