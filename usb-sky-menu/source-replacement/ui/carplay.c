/* Public CarPlay owner IPC only. No USB, crypto, credentials or file work on UI. */
#include "../runtime/carplay/app-control.c"
extern int GetExitCodeThread(H,U32*);
typedef struct {CP_APP_SHARED view;U32 operation,session,revision,sequence,result,valid,submitted;} GM_CARPLAY_JOB;
static GM_CARPLAY_JOB gm_carplay_job;static CP_APP_SHARED gm_carplay_view;
static H gm_carplay_thread;static volatile U32 gm_carplay_closing;
static U32 gm_carplay_sequence,gm_carplay_result,gm_carplay_at,gm_carplay_visible,gm_carplay_valid,gm_carplay_unconfirmed,gm_carplay_unconfirmed_session;
static void gm_carplay_unlock(H mutex,int*held){while(*held){if(ReleaseMutex(mutex))*held=0;else Sleep(20);}}
static U32 gm_carplay_run(void*unused){H mutex=0,mapping=0;CP_APP_SHARED*m=0;U32 start=GetTickCount(),r,now;int held=0;(void)unused;
 gm_carplay_job.result=CP_APP_NOT_READY;gm_carplay_job.valid=0;gm_carplay_job.submitted=0;
 mutex=CreateMutexW(0,0,CP_APP_LOCK);if(!mutex)goto done;
 mapping=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(*m),CP_APP_MAP);if(!mapping)goto done;
 m=MapViewOfFile(mapping,2,0,0,sizeof(*m));if(!m)goto done;
 while(!gm_carplay_closing&&(U32)(GetTickCount()-start)<1500){
  r=WaitForSingleObject(mutex,0);if(r==0||r==0x80){held=1;now=GetTickCount();
   if(r==0x80||!cp_app_snapshot_valid(m,now)){gm_carplay_job.result=CP_APP_STALE;gm_carplay_unlock(mutex,&held);break;}
   gm_carplay_job.view=*m;gm_carplay_job.valid=1;
   if(!gm_carplay_job.operation){gm_carplay_job.result=0;gm_carplay_unlock(mutex,&held);break;}
   if(!gm_carplay_job.submitted){
    if(gm_carplay_job.sequence<=m->last_sequence){if(m->last_sequence==0xffffffffu){gm_carplay_job.result=CP_APP_LIMIT;gm_carplay_unlock(mutex,&held);break;}gm_carplay_job.sequence=m->last_sequence+1;}
    r=cp_app_submit(m,gm_carplay_job.session,gm_carplay_job.revision,gm_carplay_job.sequence,gm_carplay_job.operation,now);if(r){gm_carplay_job.result=r;gm_carplay_unlock(mutex,&held);break;}gm_carplay_job.submitted=1;gm_carplay_job.result=0x80000000u;
   }else if(m->session!=gm_carplay_job.session){gm_carplay_job.result=CP_APP_STALE;gm_carplay_unlock(mutex,&held);break;}
   else if(m->last_sequence==gm_carplay_job.sequence){gm_carplay_job.result=m->last_result;gm_carplay_unlock(mutex,&held);break;}
   else if(m->last_sequence>gm_carplay_job.sequence){gm_carplay_unlock(mutex,&held);break;}
   gm_carplay_unlock(mutex,&held);
  }Sleep(20);
 }
done:
 if(held)gm_carplay_unlock(mutex,&held);
 /* Keep each resource owned on failed cleanup; UI and cooperative shutdown
  * retain the thread until all views/handles have actually retired. */
 while(m){if(UnmapViewOfFile(m))m=0;else Sleep(20);}
 while(mapping){if(CloseHandle(mapping))mapping=0;else Sleep(20);}
 while(mutex){if(CloseHandle(mutex))mutex=0;else Sleep(20);}
 return gm_carplay_job.result;
}
static int gm_carplay_ready(void){return gm_carplay_valid&&cp_app_snapshot_valid(&gm_carplay_view,GetTickCount())&&gm_carplay_view.capable;}
#include "carplay-video.c"
#include "carplay-touch.c"
#include "carplay-screen.c"
static void gm_carplay_start(U32 operation){U32 sequence=gm_carplay_sequence+1;if(gm_carplay_thread||gm_carplay_closing)return;if(!sequence){gm_carplay_result=CP_APP_LIMIT;return;}
 if(operation&&gm_carplay_unconfirmed){gm_carplay_result=0x80000000u;return;}
 if(operation&&!gm_carplay_ready()){gm_carplay_result=CP_APP_NOT_READY;return;}
 ab_zero(&gm_carplay_job,sizeof gm_carplay_job);gm_carplay_job.operation=operation;gm_carplay_job.session=gm_carplay_view.session;gm_carplay_job.revision=gm_carplay_view.revision;gm_carplay_job.sequence=sequence;gm_carplay_sequence=sequence;
 gm_carplay_thread=CreateThread(0,0,gm_carplay_run,0,0,0);if(!gm_carplay_thread){gm_carplay_result=CP_APP_NOT_READY;gm_carplay_valid=0;}
}
static void gm_carplay_poll(void){U32 result=259;
 if(gm_carplay_thread&&GetExitCodeThread(gm_carplay_thread,&result)&&result!=259&&WaitForSingleObject(gm_carplay_thread,0)==0){
  if(!CloseHandle(gm_carplay_thread))return;gm_carplay_thread=0;gm_carplay_view=gm_carplay_job.view;gm_carplay_valid=gm_carplay_job.valid;gm_carplay_result=gm_carplay_job.result;gm_carplay_at=GetTickCount();if(gm_carplay_sequence<gm_carplay_job.sequence)gm_carplay_sequence=gm_carplay_job.sequence;
  if(gm_carplay_job.operation&&gm_carplay_job.submitted&&gm_carplay_job.result==0x80000000u){gm_carplay_unconfirmed=gm_carplay_job.sequence;gm_carplay_unconfirmed_session=gm_carplay_job.session;}
  if(gm_carplay_unconfirmed){
   if(gm_carplay_valid&&gm_carplay_view.session!=gm_carplay_unconfirmed_session){gm_carplay_unconfirmed=0;gm_carplay_result=CP_APP_STALE;}
   else if(gm_carplay_valid&&gm_carplay_view.last_sequence==gm_carplay_unconfirmed){gm_carplay_unconfirmed=0;gm_carplay_result=gm_carplay_view.last_result;}
   else gm_carplay_result=0x80000000u;
  }
 }
 gm_carplay_video_poll();gm_carplay_touch_poll();gm_carplay_screen_poll();
 if(gm_carplay_visible&&!gm_carplay_closing&&!gm_carplay_thread&&(U32)(GetTickCount()-gm_carplay_at)>=1000)gm_carplay_start(0);
}
static void gm_carplay_open(void){gm_carplay_visible=1;gm_carplay_screen_request(CP_SC_RETURN);if(!gm_carplay_closing&&!gm_carplay_thread)gm_carplay_start(0);}
static void gm_carplay_leave(void){gm_carplay_screen_request(CP_SC_BORROW);gm_carplay_visible=0;gm_carplay_video_stop();gm_carplay_touch_stop();}
static void gm_carplay_close(void){gm_carplay_closing=1;gm_carplay_visible=0;gm_carplay_video_stop();gm_carplay_touch_stop();}
static int gm_carplay_drained(void){return !gm_carplay_thread&&gm_carplay_video_drained()&&gm_carplay_touch_drained()&&gm_carplay_screen_drained();}
static void gm_carplay_draw(H dc){const W*note;W line[100],*p;U32 remaining=gm_carplay_view.window_until-GetTickCount();int ready=gm_carplay_ready(),busy=gm_carplay_thread!=0,open=ready&&gm_carplay_view.window_until,can_pair=ready&&!busy&&!open&&!gm_carplay_view.busy&&gm_carplay_view.attempts<3&&!gm_carplay_unconfirmed;
 if(gm_carplay_video_draw(dc)){if(!gm_carplay_touch.ready||gm_carplay_touch.stop)gm_status_badge(dc,GM_ICON_UNAVAILABLE,L("Touch control unavailable. Waiting for a matching input receiver."),24,180,48);return;}gm_carplay_touch_stop();
 shape(dc,1,80,72,640,206,22,rgb(241,251,255),rgb(72,117,171),2);gm_aero_icon(dc,GM_AERO_PHONE,368,86,64);
 if(busy)note=L("Loading CarPlay status...");else if(!ready)note=L("CarPlay unavailable: receiver is not running or its status expired.");
 else if(gm_carplay_result==0x80000000u)note=L("Request result unknown. Refresh status before trying again.");
 else if(gm_carplay_result==CP_APP_LIMIT||(ready&&gm_carplay_view.attempts>=3))note=L("Pairing unavailable: attempt limit reached. Wait before trying again.");
 else if(gm_carplay_result)note=L("CarPlay request unavailable. Refresh status before trying again.");
 else if(open)note=L("Pairing is open. Connect the new phone.");
 else if(gm_carplay_view.state==CP_APP_ENROLLING)note=L("Pairing phone...");else if(gm_carplay_view.state==CP_APP_VERIFYING)note=L("Verifying phone...");
 else if(gm_carplay_view.state==CP_APP_VERIFIED)note=L("Phone verified. Projection unavailable until media support is ready.");else if(gm_carplay_view.state==CP_APP_ERROR)note=L("CarPlay error. Refresh status for a new connection.");else note=L("Connect a phone, or open pairing for a new phone.");
 if(ready&&!busy&&!gm_carplay_result&&gm_carplay_view.state==CP_APP_VERIFIED){
  gm_status_badge(dc,GM_ICON_ACCEPT,L("Phone verified. Encrypted control is connected."),340,156,48);
  gm_status_badge(dc,GM_ICON_UNAVAILABLE,L("Projection unavailable. Video and audio are not ready."),412,156,48);
 }else gm_status_label(dc,note,100,161,600,34,17,rgb(29,61,99),0);
 if(ready){p=controller_copy(line,L("Saved phones: "));p=controller_number(p,gm_carplay_view.trusted);if(open){p=controller_copy(p,L("     Pairing: "));p=controller_number(p,(int32_t)remaining>0?(remaining+999)/1000:0);controller_copy(p,L(" s"));}label(dc,line,110,213,580,28,18,rgb(29,61,99),0);}
 gm_puffy_button(dc,142,300,146,64,can_pair,0);if(can_pair)gm_aero_icon(dc,GM_AERO_PHONE,187,303+gm_aero_bounce(142,300,146,64),56);else gm_action_icon(dc,GM_ICON_IPHONE,142,300,146,64,0);gm_symbol(dc,GM_ICON_PLUS,244,317,24,can_pair);
 gm_puffy_button(dc,327,300,146,64,!busy,0);gm_action_icon(dc,GM_ICON_REFRESH,327,300,146,64,!busy);
 gm_puffy_button(dc,512,300,146,64,open&&!busy,0);gm_action_icon(dc,GM_ICON_CANCEL,512,300,146,64,open&&!busy);
}
static void gm_carplay_tap(int x,int y){int ready=gm_carplay_ready();if(gm_carplay_video_presented)return;if(gm_carplay_thread||y<300||y>=364)return;
 if(x>=327&&x<473)gm_carplay_start(0);else if(ready&&x>=142&&x<288&&!gm_carplay_view.window_until&&!gm_carplay_view.busy&&gm_carplay_view.attempts<3)gm_carplay_start(CP_APP_OPEN);else if(ready&&x>=512&&x<658&&gm_carplay_view.window_until)gm_carplay_start(CP_APP_CANCEL);
}
