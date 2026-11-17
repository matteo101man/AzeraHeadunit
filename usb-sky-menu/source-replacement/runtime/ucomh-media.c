#include "ucomh-media.h"
static void gm_um_zero(void*p,GM_U32 n){GM_U8*b=p;while(n--)*b++=0;}
void gm_um_reset(GM_UCOMH_MEDIA*m){gm_um_zero(m,sizeof *m);}
GM_U32 gm_um_frame(GM_U8*out,GM_U32 capacity,GM_U32 device,GM_U32 function,const GM_U8*payload,GM_U32 count,GM_U32*bytes){GM_U32 i;
 if(!out||!bytes||device>255||function>255||(count&&!payload)||count>254||count+3>capacity||count+3>GM_MAX_PACKET)return GM_INVALID;
 out[0]=(GM_U8)device;out[1]=(GM_U8)(count+1);out[2]=(GM_U8)function;
 for(i=0;i<count;i++)out[3+i]=payload[i];*bytes=count+3;return GM_OK;
}
GM_U32 gm_um_admit(GM_UM_INPUT*out,GM_U32 tag,GM_U32 n,const void*data){const GM_U8*p=data;GM_U32 i,kind;
 if(!out||!data||!n||n>GM_MAX_PACKET)return GM_INVALID;
 if(n==1){if(!tag||p[0]!=0x60)return GM_INVALID;kind=GM_UM_INPUT_INTRODUCTION;}
 else{if(tag||n<3||!p[1]||n!=(GM_U32)p[1]+2)return GM_INVALID;kind=GM_UM_INPUT_PACKET;}
 /* Output untouched on rejection; no caller pointer is retained. */
 out->kind=kind;out->tag=tag;out->bytes=n;for(i=0;i<n;i++)out->data[i]=p[i];return GM_ACCEPTED;
}
GM_U32 gm_um_attach(GM_UCOMH_MEDIA*m,GM_U32 peer,GM_U32 self,GM_U32 now){GM_U32 epoch=m->epoch;
 if(!peer||!self||m->phase!=GM_UM_DETACHED||epoch==0xffffffffu)return GM_REJECTED;
 gm_um_reset(m);m->epoch=epoch+1;m->phase=GM_UM_REGISTERING;m->peer=peer;m->self=self;m->attached_at=now;return GM_ACCEPTED;
}
GM_U32 gm_um_registration(const GM_UCOMH_MEDIA*m,GM_U32*tag,GM_U8*byte){
 if(!tag||!byte||m->phase==GM_UM_DETACHED||m->phase==GM_UM_FAILED||!m->self)return GM_UNAVAILABLE;
 *tag=m->self;*byte=GM_UM_MEDIA_ID;return GM_OK;
}
GM_U32 gm_um_registered(GM_UCOMH_MEDIA*m,GM_U32 epoch,int delivered,GM_U32 error,GM_U32 now){
 if(epoch!=m->epoch)return GM_REJECTED;
 /* Init packets nested inside the registration send may already have
  * promoted the endpoint; never move it backwards. */
 if(m->phase==GM_UM_REGISTERED||m->phase==GM_UM_READY){m->registered_at=now;return GM_OK;}
 if(m->phase!=GM_UM_REGISTERING)return GM_REJECTED;
 if(delivered){m->phase=GM_UM_REGISTERED;m->registered_at=now;return GM_OK;}
 m->phase=GM_UM_UNKNOWN;m->error=error?error:1460;return GM_UNKNOWN;
}
GM_U32 gm_um_introduction(GM_UCOMH_MEDIA*m,const GM_UM_INPUT*in){
 if(!in||in->kind!=GM_UM_INPUT_INTRODUCTION||m->phase==GM_UM_DETACHED||m->phase==GM_UM_FAILED)return GM_UNAVAILABLE;
 m->navigation_window=in->tag;return GM_OK; /* opaque: never used as a send target */
}
static GM_U32 gm_um_queue(GM_UCOMH_MEDIA*m,const GM_U8*p,GM_U32 n){GM_U32 i,slot;
 if(m->count>=GM_UM_QUEUE){m->dropped++;return GM_BUSY;}
 slot=(m->head+m->count)%GM_UM_QUEUE;for(i=0;i<n;i++)m->out[slot][i]=p[i];m->out_n[slot]=n;m->count++;return GM_OK;
}
static GM_U32 gm_um_reply(GM_UCOMH_MEDIA*m,GM_U32 function,const GM_U8*payload,GM_U32 count){GM_U8 p[8];GM_U32 n;
 if(gm_um_frame(p,sizeof p,0xe0,function,payload,count,&n)!=GM_OK)return GM_INVALID;return gm_um_queue(m,p,n);
}
GM_U32 gm_um_receive(GM_UCOMH_MEDIA*m,const GM_U8*p,GM_U32 n,GM_U32 now){GM_U32 dev,fun,i;GM_U8 media=GM_UM_MEDIA_ID;(void)now;
 if(!p||n<3||n>GM_MAX_PACKET||!p[1]||n!=(GM_U32)p[1]+2)return GM_INVALID;
 if(m->phase==GM_UM_DETACHED||m->phase==GM_UM_FAILED)return GM_UNAVAILABLE;
 /* UComH addresses only registered windows: a packet proves registration
  * even when the registering SendMessage itself timed out. */
 if(m->phase==GM_UM_REGISTERING||m->phase==GM_UM_UNKNOWN){m->phase=GM_UM_REGISTERED;m->error=0;}
 dev=p[0];fun=p[2];m->received++;
 if(dev==0xe0){
  if(fun==0x12){m->acc_on++;
   if(m->phase==GM_UM_REGISTERED){m->phase=GM_UM_READY;m->ready_reason=GM_UM_READY_ACC;}
   return gm_um_reply(m,2,&media,1);                       /* LibSystem 0x1015F4 */
  }
  if(fun==0x03){m->readiness_queries++;return gm_um_reply(m,3,&media,1);} /* 0x10328C */
  if(fun==0x11){m->acc_off++;return GM_OK;}                /* ACK owned by mode.c */
  if((fun==0x14||fun==0x15)&&n==7){
   for(i=0;i<4;i++){if(fun==0x14)m->power_on_bytes[i]=p[3+i];else m->power_off_bytes[i]=p[3+i];}
   if(fun==0x14)m->power_on++;else m->power_off++;
   if(m->phase==GM_UM_REGISTERED){m->phase=GM_UM_READY;m->ready_reason=GM_UM_READY_POWER;}
   return GM_OK;
  }
  if(fun==0x1b&&n>=4){GM_U8 ack[5];
   /* LibSystem 0x101740 keeps the mode; 0x101974 MAIN with an unmapped
    * request acknowledges that saved mode: <mode> 01 18 01 00. */
   m->display_mode=p[3];m->display_valid=1;m->display_changes++;
   ack[0]=p[3];ack[1]=1;ack[2]=0x18;ack[3]=1;ack[4]=0;
   if(gm_um_reply(m,0x0b,ack,5)!=GM_OK)return GM_BUSY;m->display_acks++;return GM_OK;
  }
  if(fun==0x31&&n>=4){m->window_flag=p[3];m->window_valid=1;return GM_OK;}
  if(fun==0x95&&n>=5){GM_U32 r=(p[3]>>2)&1u;m->car_info_valid=1;   /* bit 2: reverse (LibSystem 0x101c9c -> LibVideo rear view) */
   if(!m->reverse_valid||r!=m->reverse)m->reverse_changes++;m->reverse=r;m->reverse_valid=1;return GM_OK;}
  if(fun==0x04&&n>=4&&p[3]==0x50){m->bt_pending++;return GM_OK;} /* UComH 0x1DBD4 */
 }else if(dev==0xd0&&fun==0xba&&n>=4){m->sound_enabled=p[3]!=0;m->sound_valid=1;return GM_OK;}
 else if(dev==0xd4&&fun==0x64){m->navigation_ready=1;return GM_OK;}
 m->ignored++;return GM_OK;
}
int gm_um_next(GM_UCOMH_MEDIA*m,GM_U8*p,GM_U32*n){GM_U32 i;
 if(!p||!n||!m->count)return 0;
 for(i=0;i<m->out_n[m->head];i++)p[i]=m->out[m->head][i];*n=m->out_n[m->head];
 m->head=(m->head+1)%GM_UM_QUEUE;m->count--;return 1;
}
int gm_um_ready(const GM_UCOMH_MEDIA*m){return m->phase==GM_UM_READY;}
void gm_um_gates(const GM_UCOMH_MEDIA*m,GM_BOOT*b,GM_STATUS_INIT*s){
 if(m->phase==GM_UM_READY){
  b->phase=GM_BOOT_HANDOFF;b->epoch=m->epoch;b->seen_ready=b->seen_acc=1;b->raw_acc=0xffffffffu;
  b->pending=b->inflight=0;b->error=0;b->started_at=m->attached_at;b->deadline_ms=0;
  s->phase=GM_INIT_SUBMITTED;s->epoch=m->epoch;s->submitted=3;s->next=s->inflight=0;s->error=0;
  s->started_at=m->registered_at;s->deadline_ms=0;
 }else{
  if(b->phase!=GM_BOOT_DETACHED)gm_boot_detach(b);
  if(s->phase!=GM_INIT_DETACHED)gm_init_detach(s);
 }
}
void gm_um_detach(GM_UCOMH_MEDIA*m){GM_U32 epoch=m->epoch;gm_um_reset(m);m->epoch=epoch;}
