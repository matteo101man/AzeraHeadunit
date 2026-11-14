#include "display.h"
static void gm_display_zero(void*p,GM_U32 n){GM_U8*b=p;while(n--)*b++=0;}
static void gm_display_notify(GM_DISPLAY_PLAN*p,GM_U32 recipient){GM_DISPLAY_STEP*s=&p->steps[p->count++];
 s->kind=GM_DISPLAY_NOTIFY;s->recipient=recipient;s->packet[0]=0xe0;s->packet[1]=2;s->packet[2]=0x1b;s->packet[3]=(GM_U8)p->mode;
}
static void gm_display_wait(GM_DISPLAY_PLAN*p){GM_DISPLAY_STEP*s=&p->steps[p->count++];s->kind=GM_DISPLAY_WAIT;s->delay_ms=5;}
GM_U32 gm_display_plan(GM_DISPLAY_PLAN*out,GM_U32 current,GM_U32 target,int flag){GM_DISPLAY_PLAN p;
 if(!out||current<2||current>8||(flag!=0&&flag!=1))return GM_INVALID;
 gm_display_zero(&p,sizeof p);
 switch(target){case 0x60:p.mode=2;break;case 0x70:p.mode=3;break;case 0xc9:p.mode=4;break;
 case 0x31:p.mode=5;break;case 0x39:p.mode=6;break;case 0x42:p.mode=7;break;case 0x43:p.mode=8;break;default:return GM_UNAVAILABLE;}
 /* Original UComH 1D780. Logical phone/voice recipients will become owned
  * Homebrew modules, not factory companion processes. Preserve ordering. */
 if(current==4){
  if(target!=0xc9){gm_display_notify(&p,0xc9);gm_display_wait(&p);}
  gm_display_notify(&p,0x70);gm_display_wait(&p);gm_display_notify(&p,0x60);
  if(target==0xc9){gm_display_wait(&p);gm_display_notify(&p,0xc9);}
  gm_display_notify(&p,0xeb);
 }else if((current==3&&target==0x70&&!flag)||(current==5&&target==0x31&&!flag))gm_display_notify(&p,0x70);
 else{
  gm_display_notify(&p,0x70);gm_display_notify(&p,0x60);
  if(target==0xc9){gm_display_notify(&p,0xeb);gm_display_notify(&p,0xc9);}
  else{gm_display_notify(&p,0xc9);gm_display_notify(&p,0xeb);}
 }
 *out=p;return GM_OK;
}
void gm_display_reset(GM_DISPLAY*s){gm_display_zero(s,sizeof *s);s->observed=0xffffffffu;}
GM_U32 gm_display_observe(GM_DISPLAY*s,GM_U32 mode,int trusted_media,GM_U32 now){
 if(!s)return GM_INVALID;if(!trusted_media)return GM_REJECTED;
 /* Original 1BB44 accepts 2..8; AV's special 0x10 maps to navigation. */
 if(mode==0x10)mode=2;if(mode<2||mode>8)return GM_INVALID;
 s->observed=mode;s->valid=1;s->observed_at=now;return GM_OK;
}
GM_U32 gm_display_begin(GM_DISPLAY*s,GM_U32 target,int flag,GM_U32 now,GM_U32 deadline){GM_DISPLAY_PLAN plan;GM_U32 result;
 if(!s||!deadline||deadline>60000)return GM_INVALID;
 if(s->phase!=GM_DISPLAY_IDLE)return GM_BUSY;
 /* Factory mode is persistent logical state, not a periodic MCU sample. */
 if(!s->valid)return GM_UNAVAILABLE;
 if(s->epoch==0xffffffffu)return GM_REJECTED;
 result=gm_display_plan(&plan,s->observed,target,flag);if(result!=GM_OK)return result;
 s->plan=plan;s->epoch++;s->phase=GM_DISPLAY_PENDING;s->next=s->inflight=s->waiting=s->error=0;s->started_at=now;s->deadline_ms=deadline;return GM_ACCEPTED;
}
void gm_display_tick(GM_DISPLAY*s,GM_U32 now){
 if(!s)return;
 if(s->phase==GM_DISPLAY_PENDING&&(GM_U32)(now-s->started_at)>=s->deadline_ms){s->phase=GM_DISPLAY_UNKNOWN;s->inflight=s->waiting=0;s->error=1460;}
}
GM_U32 gm_display_next(GM_DISPLAY*s,GM_U32 now,GM_DISPLAY_STEP*out,GM_U32*ticket){GM_DISPLAY_STEP*step;
 if(!s||!out||!ticket)return GM_INVALID;*ticket=0;gm_display_tick(s,now);
 if(s->phase!=GM_DISPLAY_PENDING)return GM_UNAVAILABLE;if(s->inflight)return GM_BUSY;
 while(s->next<s->plan.count){
  step=&s->plan.steps[s->next];
  if(step->kind==GM_DISPLAY_WAIT){
   if(!s->waiting){s->waiting=1;s->wait_started=now;}
   if((GM_U32)(now-s->wait_started)<step->delay_ms)return GM_BUSY;
   s->waiting=0;s->next++;continue;
  }
  *out=*step;*ticket=s->next+1;s->inflight=*ticket;return GM_OK;
 }
 s->phase=GM_DISPLAY_SUBMITTED;return GM_UNAVAILABLE;
}
GM_U32 gm_display_sent(GM_DISPLAY*s,GM_U32 epoch,GM_U32 ticket,GM_U32 result,GM_U32 error,GM_U32 now){
 if(!s)return GM_INVALID;gm_display_tick(s,now);
 if(s->phase!=GM_DISPLAY_PENDING||epoch!=s->epoch||!ticket||ticket!=s->inflight)return GM_REJECTED;
 s->inflight=0;if(result!=GM_SUBMITTED){s->phase=GM_DISPLAY_UNKNOWN;s->error=error;return GM_UNKNOWN;}
 s->next++;if(s->next==s->plan.count)s->phase=GM_DISPLAY_SUBMITTED;return GM_OK;
}
GM_U32 gm_display_release(GM_DISPLAY*s){
 if(!s)return GM_INVALID;if(s->phase==GM_DISPLAY_PENDING)return GM_BUSY;
 s->phase=GM_DISPLAY_IDLE;s->next=s->inflight=s->waiting=s->error=0;gm_display_zero(&s->plan,sizeof s->plan);return GM_OK;
}
void gm_display_disconnect(GM_DISPLAY*s){if(!s)return;
 if(s->phase==GM_DISPLAY_PENDING)s->phase=s->next||s->inflight?GM_DISPLAY_UNKNOWN:GM_DISPLAY_CANCELLED;
 else if(s->phase==GM_DISPLAY_SUBMITTED)s->phase=GM_DISPLAY_UNKNOWN;
 if(s->phase==GM_DISPLAY_UNKNOWN&&!s->error)s->error=1167;
 /* Retain the plan and original failure evidence until explicit release.
  * No observed authority or in-flight ticket survives disconnection. */
 s->valid=0;s->observed=0xffffffffu;s->inflight=s->waiting=0;
}
