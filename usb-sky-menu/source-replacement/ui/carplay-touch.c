/* Window -> bounded local queue -> persistent worker -> named input mapping.
 * All mapping lifecycle and IPC work stays on the worker. UI locks never wait. */
#include "../runtime/carplay/projection-input.c"
#include "../runtime/carplay/ce-projection-client.c"
#include "../runtime/carplay/ce-projection-bound.c"
typedef struct {U32 message,wparam,lparam,at;} GM_CARPLAY_CONTACT;
typedef struct {
 H lock;CP_CE_PROJECTION_CLIENT client;CP_CE_PROJECTION_MATCH match;
 GM_CARPLAY_CONTACT queue[16];U32 head,count,token;
 volatile U32 stop,ready,cancel_serial;U32 cancelled;volatile U32 forwarded,ui_heartbeat;
} GM_CARPLAY_TOUCH;
static GM_CARPLAY_TOUCH gm_carplay_touch;
static H gm_carplay_touch_thread;static U32 gm_carplay_touch_locked,gm_carplay_touch_contact,gm_carplay_touch_token,gm_carplay_touch_at;
static int gm_carplay_touch_unlock(void){if(!gm_carplay_touch_locked)return 1;if(!ReleaseMutex(gm_carplay_touch.lock))return 0;gm_carplay_touch_locked=0;return 1;}
static void gm_carplay_touch_cancel(H h){int captured=gm_carplay_touch_contact;
 if(gm_carplay_touch_thread){if(gm_carplay_touch.cancel_serial==0xffffffffu)gm_carplay_touch.stop=1;else gm_carplay_touch.cancel_serial++;}
 gm_carplay_touch_contact=0;if(captured&&h&&GetCapture()==h)ReleaseCapture();
}
static void gm_carplay_touch_stop(void){gm_carplay_touch.stop=1;gm_carplay_touch_cancel(app);}
static int gm_carplay_touch_worker_lock(void){U32 r;for(;;){r=WaitForSingleObject(gm_carplay_touch.lock,20);if(!r)return 1;if(r==0x80){gm_carplay_touch.stop=1;return 1;}Sleep(2);}}
static void gm_carplay_touch_worker_unlock(void){while(!ReleaseMutex(gm_carplay_touch.lock))Sleep(20);}
static U32 gm_carplay_touch_run(void*unused){U32 r,serial;GM_CARPLAY_CONTACT event;int have,cancel;(void)unused;
 while(!gm_carplay_touch.stop){
  if(GetTickCount()-gm_carplay_touch.ui_heartbeat>=500)break;
  if(!gm_carplay_touch.client.active){r=cp_ce_projection_open_bound(&gm_carplay_touch.client,gm_carplay_touch.token,&gm_carplay_touch.match,GetTickCount());if(r){if(gm_carplay_touch.client.closing)cp_ce_projection_close(&gm_carplay_touch.client,GetTickCount());Sleep(100);continue;}gm_carplay_touch.ready=1;}
  have=cancel=0;gm_carplay_touch_worker_lock();serial=gm_carplay_touch.cancel_serial;
  if(serial!=gm_carplay_touch.cancelled){gm_carplay_touch.head=gm_carplay_touch.count=0;gm_carplay_video_zero(gm_carplay_touch.queue,sizeof gm_carplay_touch.queue);gm_carplay_touch.cancelled=serial;cancel=1;}
  else if(gm_carplay_touch.count){event=gm_carplay_touch.queue[gm_carplay_touch.head];gm_carplay_video_zero(&gm_carplay_touch.queue[gm_carplay_touch.head],sizeof event);gm_carplay_touch.head=(gm_carplay_touch.head+1)%16;gm_carplay_touch.count--;have=1;}
  gm_carplay_touch_worker_unlock();
  if(gm_carplay_touch.stop)break;
  if(serial!=gm_carplay_touch.cancel_serial)continue;
  if(!have&&!cancel)r=0;else if(cancel){r=cp_ce_projection_bound_message(&gm_carplay_touch.client,&gm_carplay_touch.match,0x1f,0,0,GetTickCount());}
  else if(GetTickCount()-event.at>=250){r=cp_ce_projection_bound_message(&gm_carplay_touch.client,&gm_carplay_touch.match,0x1f,0,0,GetTickCount());}
  else{r=cp_ce_projection_bound_message(&gm_carplay_touch.client,&gm_carplay_touch.match,event.message,event.wparam,event.lparam,GetTickCount());if(!r)gm_carplay_touch.forwarded++;}
  if(r!=CP_PI_OK&&r!=CP_PI_WAIT)break;
  r=cp_ce_projection_bound_refresh(&gm_carplay_touch.client,&gm_carplay_touch.match,GetTickCount());if(r!=CP_PI_OK&&r!=CP_PI_WAIT)break;Sleep(10);
 }
 gm_carplay_touch.ready=0;while(cp_ce_projection_close(&gm_carplay_touch.client,GetTickCount()))Sleep(20);
 gm_carplay_touch_worker_lock();gm_carplay_video_zero(gm_carplay_touch.queue,sizeof gm_carplay_touch.queue);gm_carplay_touch.head=gm_carplay_touch.count=0;gm_carplay_touch_worker_unlock();return 0;
}
static int gm_carplay_touch_wanted(void){return gm_carplay_video_wanted()&&gm_carplay_video_presented&&gm_carplay_video_present.session==gm_carplay_view.session&&gm_carplay_video_present.epoch==gm_carplay_view.usb_epoch&&GetTickCount()-gm_carplay_video_validated<1500&&IsWindowVisible(app)&&GetForegroundWindow()==app;}
static int gm_carplay_touch_same(void){CP_CE_PROJECTION_MATCH*g=&gm_carplay_touch.match;CP_VIDEO_FRAME_META*m=&gm_carplay_video_present;
 return g->session==m->session&&g->epoch==m->epoch&&g->revision==m->revision&&g->width==m->width&&g->height==m->height&&g->left==m->left&&g->top==m->top&&g->view_width==m->view_width&&g->view_height==m->view_height;
}
static void gm_carplay_touch_poll(void){U32 code=259,token;int wanted=gm_carplay_touch_wanted();
 if(!gm_carplay_touch_unlock())return;
 if(wanted&&gm_carplay_touch_thread&&!gm_carplay_touch.stop)gm_carplay_touch.ui_heartbeat=GetTickCount();
 if(!wanted||(gm_carplay_touch_thread&&!gm_carplay_touch_same()))gm_carplay_touch_stop();
 if(gm_carplay_touch_thread&&GetExitCodeThread(gm_carplay_touch_thread,&code)&&code!=259&&WaitForSingleObject(gm_carplay_touch_thread,0)==0){if(!CloseHandle(gm_carplay_touch_thread))return;gm_carplay_touch_cancel(app);gm_carplay_touch_thread=0;gm_carplay_touch_at=GetTickCount();gm_carplay_touch_contact=0;}
 if(!gm_carplay_touch_thread&&gm_carplay_touch.lock){if(!CloseHandle(gm_carplay_touch.lock))return;gm_carplay_touch.lock=0;}
 if(!wanted||gm_carplay_touch_thread||gm_carplay_touch.lock||GetTickCount()-gm_carplay_touch_at<250)return;
 token=GetTickCount();if(token<=gm_carplay_touch_token){if(gm_carplay_touch_token==0xffffffffu)return;token=gm_carplay_touch_token+1;}gm_carplay_touch_token=token;
 gm_carplay_touch.match=(CP_CE_PROJECTION_MATCH){gm_carplay_video_present.session,gm_carplay_video_present.epoch,gm_carplay_video_present.revision,gm_carplay_video_present.width,gm_carplay_video_present.height,gm_carplay_video_present.left,gm_carplay_video_present.top,gm_carplay_video_present.view_width,gm_carplay_video_present.view_height};
 gm_carplay_touch.token=token;gm_carplay_touch.ui_heartbeat=GetTickCount();gm_carplay_touch.stop=gm_carplay_touch.ready=gm_carplay_touch.cancel_serial=gm_carplay_touch.cancelled=0;gm_carplay_touch.lock=CreateMutexW(0,0,0);if(!gm_carplay_touch.lock)return;gm_carplay_touch_thread=CreateThread(0,0,gm_carplay_touch_run,0,0,0);
}
static int gm_carplay_touch_drained(void){return !gm_carplay_touch_thread&&!gm_carplay_touch.lock&&!gm_carplay_touch_locked;}
static int gm_carplay_touch_queue(U32 m,U32 w,U32 l){U32 r,at;int ok=0;if(!gm_carplay_touch_thread||!gm_carplay_touch.ready||gm_carplay_touch.stop||!gm_carplay_touch_wanted()||!gm_carplay_touch_same()||!gm_carplay_touch_unlock())return 0;
 r=WaitForSingleObject(gm_carplay_touch.lock,0);if(r!=0&&r!=0x80){gm_carplay_touch_cancel(app);return 0;}gm_carplay_touch_locked=1;
 if(r==0x80){gm_carplay_touch.stop=1;goto done;}if(m==0x201&&gm_carplay_touch.cancel_serial!=gm_carplay_touch.cancelled)goto done;
 if(m==0x200&&gm_carplay_touch.count){at=(gm_carplay_touch.head+gm_carplay_touch.count-1)%16;if(gm_carplay_touch.queue[at].message==0x200){gm_carplay_touch.queue[at]=(GM_CARPLAY_CONTACT){m,w,l,GetTickCount()};ok=1;goto done;}}
 if(gm_carplay_touch.count==16){gm_carplay_touch_cancel(0);goto done;}
 at=(gm_carplay_touch.head+gm_carplay_touch.count)%16;gm_carplay_touch.queue[at]=(GM_CARPLAY_CONTACT){m,w,l,GetTickCount()};gm_carplay_touch.count++;ok=1;
done:if(!gm_carplay_touch_unlock())ok=0;if(!ok)gm_carplay_touch_cancel(app);return ok;
}
static int gm_carplay_touch_event(H h,U32 m,U32 w,U32 l){int x=(short)(l&65535),y=(short)(l>>16);CP_VIDEO_FRAME_META*v=&gm_carplay_video_present;
 if(m==0x201&&gm_carplay_video_presented&&x>=v->left&&y>=v->top&&x<v->left+(int)v->view_width&&y<v->top+(int)v->view_height){
  if(gm_carplay_touch_contact){gm_carplay_touch_cancel(h);return 1;}if(gm_carplay_touch_queue(m,w,l)){gm_carplay_touch_contact=1;SetCapture(h);if(GetCapture()!=h)gm_carplay_touch_cancel(h);}return 1;
 }
 if((m==0x200||m==0x202)&&gm_carplay_touch_contact){if(!gm_carplay_touch_wanted()||GetCapture()!=h||(m==0x200&&!(w&1))){gm_carplay_touch_cancel(h);return 1;}if(!gm_carplay_touch_queue(m,w,l))gm_carplay_touch_cancel(h);if(m==0x202){gm_carplay_touch_contact=0;if(GetCapture()==h)ReleaseCapture();}return 1;}
 if(m==8||m==0x1f||m==0x215||(m==6&&!(w&65535))||(m==0x18&&!w)||m==0x100||m==0x10){if(gm_carplay_touch_contact)gm_carplay_touch_cancel(h);}
 return 0;
}
