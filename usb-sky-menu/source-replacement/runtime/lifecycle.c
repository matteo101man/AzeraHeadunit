#include "lifecycle.h"
void gm_life_reset(GM_LIFECYCLE*s){GM_U8*p=(GM_U8*)s;GM_U32 n=sizeof *s;while(n--)*p++=0;s->raw_acc=0xffffffffu;}
int gm_life_begin(GM_LIFECYCLE*s){GM_U32 epoch;
 if(!s||s->phase!=GM_LIFE_DETACHED||s->epoch==0xffffffffu)return 0;
 epoch=s->epoch+1;gm_life_reset(s);s->epoch=epoch;s->phase=GM_LIFE_STANDBY;return 1;
}
GM_U32 gm_life_receive(GM_LIFECYCLE*s,const GM_U8*p,GM_U32 n,int from_app,int authenticated,GM_U32 now){
 GM_U32 i,fun;
 if(!s||!p||n<3||n>GM_MAX_PACKET||!p[1]||n!=(GM_U32)p[1]+2)return GM_INVALID;
 if(from_app&&!authenticated)return GM_REJECTED;
 if(s->phase==GM_LIFE_DETACHED||s->phase==GM_LIFE_SHUTDOWN||s->phase==GM_LIFE_UNKNOWN)return GM_UNAVAILABLE;
 if(p[0]!=0xe0)return GM_UNAVAILABLE;fun=p[2];
 if(from_app){
  if(fun!=4&&fun!=5)return GM_UNAVAILABLE;
  if(n!=4)return GM_INVALID;
  s->phase=fun==4?GM_LIFE_POWER_ON:GM_LIFE_POWER_OFF;
  /* UCom StandBy stores requested app for both branches; subsequent WinOn
   * stores it only for E0:04. This field records the request itself, not source. */
  s->requested_app=p[3];s->requested_av_off=fun==5&&p[3]==0;
  s->request_at=now;s->valid|=GM_LIFE_REQUEST_VALID;return GM_ACCEPTED;
 }
 if(fun==0x11){if(s->phase==GM_LIFE_STANDBY)return GM_UNAVAILABLE;s->phase=GM_LIFE_SHUTDOWN;s->valid=0;return GM_ACCEPTED;}
 if(fun==0x12){if(n!=4)return GM_INVALID;s->raw_acc=p[3];s->acc_at=now;s->valid|=GM_LIFE_ACC_VALID;return GM_OK;}
 if(fun==0x14||fun==0x15){
  if(n!=7)return GM_INVALID;
  for(i=0;i<4;i++)if(fun==0x14)s->power_on[i]=p[i+3];else s->power_off[i]=p[i+3];
  if(fun==0x14){s->on_at=now;s->valid|=GM_LIFE_ON_VALID;}else{s->off_at=now;s->valid|=GM_LIFE_OFF_VALID;}
  return GM_OK;
 }
 return GM_UNAVAILABLE;
}
void gm_life_disconnect(GM_LIFECYCLE*s){GM_U32 epoch;if(!s)return;epoch=s->epoch;gm_life_reset(s);s->epoch=epoch;}
