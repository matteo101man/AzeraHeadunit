#include "bluetooth-host.h"
static void bt_zero(void *p,GM_U32 n){GM_U8 *b=(GM_U8*)p;while(n--)*b++=0;}
static GM_U32 bt_word(const GM_U8 *p){return (GM_U32)p[0]|((GM_U32)p[1]<<8)|((GM_U32)p[2]<<16)|((GM_U32)p[3]<<24);}
static GM_U32 bt_active(const GM_BT_HOST*s){return s&&(s->phase==GM_BT_HOST_STARTING||s->phase==GM_BT_HOST_REGISTERED||s->phase==GM_BT_HOST_USABLE);}
void gm_bt_host_reset(GM_BT_HOST*s){if(s)bt_zero(s,sizeof(*s));}
GM_U32 gm_bt_host_begin(GM_BT_HOST*s,GM_U32 epoch,GM_U32 mim,const GM_BT_HOST_LAUNCH*p,GM_U32 now){
 GM_U32 revision;
 if(!s||!p||!epoch||!mim)return GM_INVALID;
 if(s->phase!=GM_BT_HOST_OFF&&s->phase!=GM_BT_HOST_CLOSED)return GM_BUSY;
 if(epoch<=s->epoch||!p->pcom_pid||!p->neo_pid||p->pcom_pid==p->neo_pid||!p->pcom_thread||!p->neo_thread||p->pcom_thread==p->neo_thread||p->exact_images_verified!=1||p->owned_processes!=1||p->exclusive_com4!=1||p->original_ucom_present||p->duplicate_service_present)return GM_REJECTED;
 revision=s->revision+1;bt_zero(s,sizeof(*s));s->revision=revision;s->epoch=epoch;s->mim_epoch=mim;s->started_at=now;s->phase=GM_BT_HOST_STARTING;s->result=GM_UNAVAILABLE;
 s->pcom_pid=p->pcom_pid;s->neo_pid=p->neo_pid;s->pcom_thread=p->pcom_thread;s->neo_thread=p->neo_thread;return GM_ACCEPTED;
}
GM_U32 gm_bt_host_endpoint(GM_BT_HOST*s,GM_U32 epoch,GM_U32 role,GM_U32 window,GM_U32 pid,GM_U32 thread){
 GM_U32 *slot;
 if(!bt_active(s)||epoch!=s->epoch)return GM_REJECTED;
 if(!window||role<1||role>3)return GM_INVALID;
 if(pid!=(role==GM_BT_PCOM?s->pcom_pid:s->neo_pid)||thread!=(role==GM_BT_PCOM?s->pcom_thread:s->neo_thread))return GM_REJECTED;
 slot=role==GM_BT_PCOM?&s->pcom_window:role==GM_BT_NEO?&s->neo_window:&s->bridge_window;
 if(*slot||window==s->pcom_window||window==s->neo_window||window==s->bridge_window)return GM_REJECTED;
 *slot=window;s->revision++;if(gm_bt_host_usable(s))s->phase=GM_BT_HOST_USABLE;return GM_ACCEPTED;
}
GM_U32 gm_bt_host_registration(GM_BT_HOST*s,GM_U32 epoch,GM_U32 role,GM_U32 window,GM_U32 tag,const GM_U8*p,GM_U32 n){
 GM_U32 bit=0;
 if(!bt_active(s)||epoch!=s->epoch)return GM_REJECTED;
 if(!p||!n||n>2)return GM_INVALID;
 if(role==GM_BT_NEO&&window&&window==s->neo_window){
  if(n==1&&p[0]==0x30&&tag==window)bit=1;
  else if(n==2&&p[0]==0x30&&p[1]==0x32&&tag==0&&(s->registration&2))bit=4;
 }else if(role==GM_BT_PCOM&&window&&window==s->pcom_window){
  if(n==2&&p[0]==0x30&&p[1]==0x31&&tag==0&&(s->registration&1))bit=2;
  else if(n==1&&p[0]==0xc9&&tag==window&&(s->registration&1))bit=8;
 }
 if(!bit||(s->registration&bit))return GM_REJECTED;
 s->registration|=bit;s->revision++;
 if((s->registration&15)==15)s->phase=GM_BT_HOST_REGISTERED;
 if(gm_bt_host_usable(s))s->phase=GM_BT_HOST_USABLE;
 return GM_ACCEPTED;
}
GM_U32 gm_bt_host_usable(const GM_BT_HOST*s){return bt_active(s)&&s->pcom_window&&s->neo_window&&s->bridge_window&&s->registration==15&&s->evidence==GM_BT_HOST_EVIDENCE;}
GM_U32 gm_bt_host_observe(GM_BT_HOST*s,GM_U32 epoch,GM_U32 proof){
 if(!bt_active(s)||epoch!=s->epoch)return GM_REJECTED;
 if(proof&~GM_BT_HOST_EVIDENCE)return GM_INVALID;
 s->evidence=proof;s->revision++;
 if(!(proof&GM_BT_PROCESS_LIVE)){s->phase=GM_BT_HOST_UNKNOWN;s->pending=0;s->result=GM_UNKNOWN;return GM_UNKNOWN;}
 s->phase=gm_bt_host_usable(s)?GM_BT_HOST_USABLE:s->registration==15?GM_BT_HOST_REGISTERED:GM_BT_HOST_STARTING;
 return GM_OK;
}
static GM_U32 bt_state_argument(GM_U32 a){return (a<=21&&a!=15&&a!=17)||(a>=100&&a<180&&(a-100)%16<11)||(a>=200&&a<204);}
static GM_U32 bt_argument(GM_U32 op,GM_U32 a){
 if(op>15)return 0;
 if(op==6)return bt_state_argument(a);
 if(op==7||op==15)return (a&7)<5&&(a>>27)==0;
 if(op==12)return (a>='0'&&a<='9')||a=='*'||a=='#';
 if(op==13||op==14)return a<=1;
 return a==0;
}
GM_U32 gm_bt_host_request(GM_BT_HOST*s,GM_U32 epoch,GM_U32 mim,GM_U32 tag,const GM_U8*p,GM_U32 n,GM_U32 now){
 GM_U32 seq,op,a,i,end=40;
 if(!s||epoch!=s->epoch||mim!=s->mim_epoch)return GM_REJECTED;
 if(!gm_bt_host_usable(s))return GM_UNAVAILABLE;
 if(s->pending)return GM_BUSY;
 if(!p||(n!=24&&n!=64)||(tag!=GM_BT_AB_TAG&&tag!=GM_BT_DIAL_TAG))return GM_INVALID;
 if(bt_word(p)!=GM_BT_AB_TAG||bt_word(p+4)!=1||bt_word(p+8)!=n)return GM_INVALID;
 seq=bt_word(p+12);op=bt_word(p+16);a=bt_word(p+20);
 if(!seq||seq<=s->request_sequence)return GM_REJECTED;
 if(!bt_argument(op,a)||((tag==GM_BT_DIAL_TAG)!=(op==15))||n!=(op==15?64u:24u))return GM_INVALID;
 if(op==15){
  for(i=0;i<40;i++){GM_U8 ch=p[24+i];if(!ch){end=i;break;}if(!((ch>='0'&&ch<='9')||(i==0&&ch=='+')))return GM_INVALID;}
  if(end<3||end>32||(p[24]=='+'&&end<4))return GM_INVALID;
  for(i=end;i<40;i++)if(p[24+i])return GM_INVALID;
 }
 bt_zero(&s->request,sizeof(s->request));s->request.magic=GM_BT_AB_TAG;s->request.version=1;s->request.bytes=n;s->request.sequence=seq;s->request.operation=op;s->request.argument=a;
 if(op==15)for(i=0;i<40;i++)s->request.number[i]=p[24+i];
 s->request_sequence=seq;s->pending=1;s->pending_at=now;s->result=GM_ACCEPTED;s->revision++;return GM_ACCEPTED;
}
GM_U32 gm_bt_host_response(GM_BT_HOST*s,GM_U32 epoch,GM_U32 window,GM_U32 seq,GM_U32 r){
 if(!s||epoch!=s->epoch||!window||window!=s->bridge_window||!s->pending||seq!=s->request_sequence)return GM_REJECTED;
 if(s->request.operation==0||s->request.operation==6){
  if(r&GM_BT_AB_VALUE){if(r&0xbf000000u)return GM_INVALID;if(s->request.operation==0&&r!=(GM_BT_AB_VALUE|1))return GM_INVALID;}
  else if(r<2||r>9)return GM_INVALID;
 }else if(r<1||r>9)return GM_INVALID;
 s->last_response=r;s->pending=0;s->revision++;
 s->result=(r&GM_BT_AB_VALUE)?GM_OK:r==1?GM_SUBMITTED:r==3?GM_UNAVAILABLE:r==4?GM_BUSY:r==5?GM_UNAVAILABLE:GM_REJECTED;
 /* AB_OK only means original backend accepted its work. No device ACK or
  * physical call/playback success is inferred from synchronous SendMessage. */
 return s->result;
}
void gm_bt_host_tick(GM_BT_HOST*s,GM_U32 now){
 if(!s)return;
 if(s->pending&&(GM_U32)(now-s->pending_at)>=GM_BT_HOST_REQUEST_MS){s->pending=0;s->phase=GM_BT_HOST_UNKNOWN;s->result=GM_UNKNOWN;s->revision++;}
 else if((s->phase==GM_BT_HOST_STARTING||s->phase==GM_BT_HOST_REGISTERED)&&(GM_U32)(now-s->started_at)>=GM_BT_HOST_START_MS){s->phase=GM_BT_HOST_UNKNOWN;s->result=GM_UNKNOWN;s->revision++;}
}
void gm_bt_host_stop(GM_BT_HOST*s){if(s&&s->phase!=GM_BT_HOST_OFF&&s->phase!=GM_BT_HOST_CLOSED&&s->phase!=GM_BT_HOST_STOPPING){s->phase=GM_BT_HOST_STOPPING;s->evidence=0;s->pending=0;s->result=GM_UNKNOWN;s->revision++;}}
GM_U32 gm_bt_host_drained(GM_BT_HOST*s,GM_U32 gone,GM_U32 joined,GM_U32 closed){
 if(!s||s->phase!=GM_BT_HOST_STOPPING)return GM_REJECTED;
 if(gone!=1||joined!=1||closed!=1)return GM_BUSY;
 s->phase=GM_BT_HOST_CLOSED;s->pcom_window=s->neo_window=s->bridge_window=0;s->registration=0;s->revision++;return GM_OK;
}
