#include "vui-use.h"
void gm_vui_reset(GM_VUI_USE*s){GM_U8*p=(GM_U8*)s;GM_U32 n=sizeof *s;while(n--)*p++=0;}
static void gm_vui_unknown(GM_VUI_USE*s,GM_U32 error){s->phase=GM_VUI_UNKNOWN;s->error=error;if(!s->cause_error)s->cause_error=error;s->inflight=0;}
static GM_U32 gm_vui_start(GM_VUI_USE*s,GM_U32 now,GM_U32 action){
 if(s->epoch==0xffffffffu)return GM_REJECTED;
 s->epoch++;s->action=action;s->phase=action==0?GM_VUI_INFO:(action==4?GM_VUI_ACQUIRING:GM_VUI_RELEASING);
 s->ticket=s->inflight=s->attempts=s->written=s->ack=s->error=s->submitted=0;s->started_at=now;s->wait_at=0;return GM_ACCEPTED;
}
GM_U32 gm_vui_begin(GM_VUI_USE*s,GM_U32 now,GM_U32 current,GM_U32 previous){
 if(!s||current>255||previous>255)return GM_INVALID;if(s->phase!=GM_VUI_IDLE&&s->phase!=GM_VUI_RELEASED)return GM_BUSY;
 if(s->detached)return GM_UNAVAILABLE;if(s->epoch==0xffffffffu)return GM_REJECTED;
 /* Only a completed release permits a later acquisition; unknown ownership
  * must be released or recovered, never silently reused. */
 s->cause_error=0;s->current_display=current;s->previous_display=previous;s->info[0]=s->info[1]=s->info[2]=0;return gm_vui_start(s,now,0);
}
GM_U32 gm_vui_display(GM_VUI_USE*s,GM_U32 current,GM_U32 previous){
 if(!s||current>255||previous>255)return GM_INVALID;
 if(s->detached)return GM_UNAVAILABLE;
 if(s->phase!=GM_VUI_INFO&&(s->phase!=GM_VUI_ACQUIRING||s->attempts||s->inflight||s->submitted))return GM_BUSY;
 s->current_display=current;s->previous_display=previous;return GM_OK;
}
GM_U32 gm_vui_end(GM_VUI_USE*s,GM_U32 now){
 if(!s)return GM_INVALID;
 if(s->detached)return GM_UNAVAILABLE;
 if(s->phase!=GM_VUI_GRANTED&&s->phase!=GM_VUI_UNKNOWN)return GM_BUSY;
 if(!s->action)return GM_UNAVAILABLE; /* Info-only failure did not request VUI. */
 return gm_vui_start(s,now,5);
}
void gm_vui_tick(GM_VUI_USE*s,GM_U32 now){
 if(!s||(s->phase!=GM_VUI_INFO&&s->phase!=GM_VUI_ACQUIRING&&s->phase!=GM_VUI_RELEASING))return;
 /* One info request, then three VUI request/release attempts with
  * one-second response waits, matching the factory worker. Six seconds bounds transport stalls as a local policy. */
 if((GM_U32)(now-s->started_at)>=6000){gm_vui_unknown(s,1460);return;}
 if(s->written&&!s->ack&&(GM_U32)(now-s->wait_at)>=1000){
  if(s->attempts>=(s->action?3u:1u))gm_vui_unknown(s,1460);else s->written=0;
 }
}
GM_U32 gm_vui_next(GM_VUI_USE*s,GM_U32 now,GM_U8*p,GM_U32*n,GM_U32*ticket){
 if(!s||!p||!n||!ticket)return GM_INVALID;*n=*ticket=0;gm_vui_tick(s,now);
 if(s->phase!=GM_VUI_INFO&&s->phase!=GM_VUI_ACQUIRING&&s->phase!=GM_VUI_RELEASING)return GM_UNAVAILABLE;
 if(s->inflight||s->written)return GM_BUSY;
 if(s->attempts>=(s->action?3u:1u))return GM_UNAVAILABLE;
 s->attempts++;s->ticket++;s->inflight=s->ticket;
 p[0]=s->action?0xd0:0xeb;p[1]=s->action==4?4:2;p[2]=s->action?0xfd:0xfe;p[3]=s->action?(GM_U8)s->action:0x64;
 if(s->action==4){p[4]=(GM_U8)s->current_display;p[5]=(GM_U8)s->previous_display;}*n=s->action==4?6:4;*ticket=s->ticket;return GM_OK;
}
static void gm_vui_complete(GM_VUI_USE*s,GM_U32 now){
 if(!s->action){s->action=4;s->phase=GM_VUI_ACQUIRING;s->attempts=s->written=s->ack=s->submitted=0;s->started_at=now;s->wait_at=0;}
 else s->phase=s->action==4?GM_VUI_GRANTED:GM_VUI_RELEASED;
}
GM_U32 gm_vui_written(GM_VUI_USE*s,GM_U32 epoch,GM_U32 ticket,GM_U32 result,GM_U32 actual,GM_U32 error,GM_U32 now){
 if(!s)return GM_INVALID;gm_vui_tick(s,now);
 if((s->phase!=GM_VUI_INFO&&s->phase!=GM_VUI_ACQUIRING&&s->phase!=GM_VUI_RELEASING)||epoch!=s->epoch||!ticket||ticket!=s->inflight)return GM_REJECTED;
 s->inflight=0;
 if(result!=GM_SUBMITTED||actual!=(s->action==4?6u:4u)){gm_vui_unknown(s,error?error:13);return GM_UNKNOWN;}
 s->written=1;s->submitted++;s->wait_at=now;
 if(s->ack)gm_vui_complete(s,now);
 return GM_OK;
}
GM_U32 gm_vui_receive(GM_VUI_USE*s,const GM_U8*p,GM_U32 n,int trusted_mcu,GM_U32 now){
 if(!s||!p||n<3||n>GM_MAX_PACKET||!p[1]||n!=(GM_U32)p[1]+2)return GM_INVALID;
 if(!trusted_mcu)return GM_REJECTED;gm_vui_tick(s,now);
 if(!s->action){if(p[0]!=0xeb||p[2]!=0x74)return GM_UNAVAILABLE;if(n<6)return GM_INVALID;}
 else if(p[0]!=0xd0||p[2]!=(s->action==4?0x14:0x15))return GM_UNAVAILABLE;
 if((s->phase!=GM_VUI_INFO&&s->phase!=GM_VUI_ACQUIRING&&s->phase!=GM_VUI_RELEASING)||(!s->inflight&&!s->submitted))return GM_UNAVAILABLE;
 if(!s->action){s->info[0]=p[3];s->info[1]=p[4];s->info[2]=p[5];}
 s->ack=1;if(s->submitted&&!s->inflight)gm_vui_complete(s,now);
 /* Fixed events have no transaction ID. Protocol VUI sound-use state is
  * not proof of speaker rendering, microphone authority or display ownership. */
 return GM_OK;
}
void gm_vui_disconnect(GM_VUI_USE*s){if(!s)return;
 if(s->phase==GM_VUI_GRANTED||s->phase==GM_VUI_RELEASING||(s->phase==GM_VUI_ACQUIRING&&s->attempts))gm_vui_unknown(s,1167);
 else if(s->phase!=GM_VUI_UNKNOWN)s->phase=GM_VUI_DETACHED;
 s->ack=s->written=s->inflight=0;s->detached=1;
}
