#include "speech-use.h"
void gm_speech_reset(GM_SPEECH_USE*s){GM_U32 keep=s->no_ack;GM_U8*p=(GM_U8*)s;GM_U32 n=sizeof *s;while(n--)*p++=0;s->no_ack=keep;}
static void gm_speech_unknown(GM_SPEECH_USE*s,GM_U32 error){s->phase=GM_SPEECH_UNKNOWN;s->error=error;if(!s->cause_error)s->cause_error=error;s->inflight=0;}
static GM_U32 gm_speech_start(GM_SPEECH_USE*s,GM_U32 now,GM_U32 action){
 if(s->epoch==0xffffffffu)return GM_REJECTED;
 s->epoch++;s->action=action;s->phase=action==2?GM_SPEECH_ACQUIRING:GM_SPEECH_RELEASING;
 s->ticket=s->inflight=s->attempts=s->written=s->ack=s->error=s->submitted=0;s->started_at=now;s->wait_at=0;return GM_ACCEPTED;
}
GM_U32 gm_speech_begin(GM_SPEECH_USE*s,GM_U32 now){
 if(!s)return GM_INVALID;if(s->phase!=GM_SPEECH_IDLE&&s->phase!=GM_SPEECH_RELEASED)return GM_BUSY;
 if(s->detached)return GM_UNAVAILABLE;if(s->epoch==0xffffffffu)return GM_REJECTED;
 /* Only a completed release permits a later acquisition; unknown ownership
  * must be released or recovered, never silently reused. */
 s->cause_error=0;return gm_speech_start(s,now,2);
}
GM_U32 gm_speech_end(GM_SPEECH_USE*s,GM_U32 now){
 if(!s)return GM_INVALID;
 if(s->detached)return GM_UNAVAILABLE;
 if(s->phase!=GM_SPEECH_GRANTED&&s->phase!=GM_SPEECH_UNKNOWN)return GM_BUSY;
 return gm_speech_start(s,now,3);
}
void gm_speech_tick(GM_SPEECH_USE*s,GM_U32 now){
 if(!s||(s->phase!=GM_SPEECH_ACQUIRING&&s->phase!=GM_SPEECH_RELEASING))return;
 /* Three completed submissions with one-second response waits, matching the
  * factory worker. Six seconds bounds transport stalls as a local policy. */
 if((GM_U32)(now-s->started_at)>=6000){gm_speech_unknown(s,1460);return;}
 if(s->written&&!s->ack&&(GM_U32)(now-s->wait_at)>=1000){
  if(s->attempts>=3)gm_speech_unknown(s,1460);else s->written=0;
 }
}
GM_U32 gm_speech_next(GM_SPEECH_USE*s,GM_U32 now,GM_U8*p,GM_U32*n,GM_U32*ticket){
 if(!s||!p||!n||!ticket)return GM_INVALID;*n=*ticket=0;gm_speech_tick(s,now);
 if(s->phase!=GM_SPEECH_ACQUIRING&&s->phase!=GM_SPEECH_RELEASING)return GM_UNAVAILABLE;
 if(s->inflight||s->written)return GM_BUSY;
 if(s->attempts>=3)return GM_UNAVAILABLE;
 s->attempts++;s->ticket++;s->inflight=s->ticket;
 p[0]=0xd0;p[1]=2;p[2]=0xfd;p[3]=(GM_U8)s->action;*n=4;*ticket=s->ticket;return GM_OK;
}
GM_U32 gm_speech_written(GM_SPEECH_USE*s,GM_U32 epoch,GM_U32 ticket,GM_U32 result,GM_U32 actual,GM_U32 error,GM_U32 now){
 if(!s)return GM_INVALID;gm_speech_tick(s,now);
 if((s->phase!=GM_SPEECH_ACQUIRING&&s->phase!=GM_SPEECH_RELEASING)||epoch!=s->epoch||!ticket||ticket!=s->inflight)return GM_REJECTED;
 s->inflight=0;
 if(result!=GM_SUBMITTED||actual!=4){gm_speech_unknown(s,error?error:13);return GM_UNKNOWN;}
 s->written=1;s->submitted++;s->wait_at=now;
 if(s->ack||s->no_ack)s->phase=s->action==2?GM_SPEECH_GRANTED:GM_SPEECH_RELEASED;
 return GM_OK;
}
GM_U32 gm_speech_receive(GM_SPEECH_USE*s,const GM_U8*p,GM_U32 n,int trusted_mcu,GM_U32 now){
 if(!s||!p||n<3||n>GM_MAX_PACKET||!p[1]||n!=(GM_U32)p[1]+2)return GM_INVALID;
 if(!trusted_mcu)return GM_REJECTED;gm_speech_tick(s,now);
 if(p[0]!=0xd0||p[2]!=(s->action==2?0x12:0x13))return GM_UNAVAILABLE;
 if((s->phase!=GM_SPEECH_ACQUIRING&&s->phase!=GM_SPEECH_RELEASING)||(!s->inflight&&!s->submitted))return GM_UNAVAILABLE;
 s->ack=1;if(s->submitted&&!s->inflight)s->phase=s->action==2?GM_SPEECH_GRANTED:GM_SPEECH_RELEASED;
 /* The fixed event has no request ID. This records the protocol grant/release
  * event, not proof of rendered audio or correlation with a UI command. */
 return GM_OK;
}
void gm_speech_disconnect(GM_SPEECH_USE*s){if(!s)return;
 if(s->phase==GM_SPEECH_GRANTED||s->phase==GM_SPEECH_RELEASING||(s->phase==GM_SPEECH_ACQUIRING&&s->attempts))gm_speech_unknown(s,1167);
 else if(s->phase!=GM_SPEECH_UNKNOWN)s->phase=GM_SPEECH_DETACHED;
 s->ack=s->written=s->inflight=0;s->detached=1;
}
