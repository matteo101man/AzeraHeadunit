#include "core.h"
#include "bootstrap.c"
#include "stream.c"
#include "lifecycle.c"
static void gm_zero(void*p,GM_U32 n){GM_U8*b=p;while(n--)*b++=0;}
void gm_reset(GM_CORE*c,GM_U32 session){
 gm_zero(c,sizeof *c);c->state.magic=GM_MAGIC;c->state.version=GM_VERSION;
 c->state.bytes=sizeof c->state;c->state.session=session;
 c->state.source=c->state.band=c->state.frequency=c->state.volume=-1;
 c->state.mute=c->state.power=c->state.reverse=c->state.ignition=c->state.illumination=-1;
 gm_boot_reset(&c->boot);
 gm_stream_reset(&c->stream);
 gm_life_reset(&c->life);
}
static int gm_args(const GM_COMMAND*q){
 switch(q->operation){
 case GM_STATUS:case GM_NAVIGATION:case GM_BACK:return !q->argument&&!q->argument2;
 case GM_SOURCE:return q->argument>=GM_AM&&q->argument<=GM_BT&&!q->argument2;
 case GM_SEEK:case GM_TUNE:return (q->argument==-1||q->argument==1)&&!q->argument2;
 case GM_BAND:return (q->argument==0x71||q->argument==0x81||q->argument==0x82)&&!q->argument2;
 case GM_VOLUME:return q->argument>=0&&q->argument<=63&&!q->argument2;
 case GM_MUTE:case GM_POWER:return (q->argument==0||q->argument==1)&&!q->argument2;
 case GM_PLAY:case GM_PAUSE:case GM_STOP:case GM_NEXT:case GM_PREVIOUS:return !q->argument&&!q->argument2;
 default:return 0; /* Complex adapters must define typed contracts first. */
 }
}
GM_U32 gm_enqueue(GM_CORE*c,const void*data,GM_U32 bytes){
 GM_COMMAND q;const GM_U8*p=data;GM_U8*out=(GM_U8*)&q;GM_U32 i;
 if(!data||bytes!=sizeof q)return GM_INVALID;
 for(i=0;i<sizeof q;i++)out[i]=p[i];
 if(q.magic!=GM_MAGIC||q.version!=GM_VERSION||q.bytes!=sizeof q||
    !q.session||q.session!=c->state.session||!q.sequence||!gm_args(&q))return GM_INVALID;
 /* A session has monotonic IDs. Reject replay even after the history wraps. */
 if(q.sequence<=c->highest_sequence)return GM_REJECTED;
 if(c->count==GM_QUEUE_CAPACITY)return GM_BUSY;
 c->queue[(c->head+c->count)%GM_QUEUE_CAPACITY]=q;c->count++;
 c->highest_sequence=q.sequence;return GM_ACCEPTED;
}
int gm_pop(GM_CORE*c,GM_COMMAND*q){if(!c->count)return 0;*q=c->queue[c->head];
 c->head=(c->head+1)%GM_QUEUE_CAPACITY;c->count--;return 1;}
GM_U32 gm_encode(const GM_CORE*c,const GM_COMMAND*q,GM_U8*p,GM_U32*n){
 *n=0;if(!gm_args(q))return GM_INVALID;
 if(q->operation==GM_STATUS)return GM_OK;
 if(!c->state.hardware_ready||!c->state.initialization_ready)return GM_UNAVAILABLE;
 /* Only independently recovered packets are exposed. Readiness does not
  * grant general raw MCU access. Audio/display arbitration still required. */
 if(q->operation==GM_SOURCE&&(q->argument==GM_AM||q->argument==GM_FM)){
  p[0]=q->argument==GM_AM?0x71:0x81;p[1]=1;p[2]=1;*n=3;return GM_OK;
 }
 if(q->operation==GM_SOURCE&&q->argument==GM_USB){
  p[0]=0xad;p[1]=2;p[2]=1;p[3]=0;*n=4;return GM_OK;
 }
 if(q->operation==GM_VOLUME){p[0]=0xd0;p[1]=3;p[2]=0xa1;p[3]=(GM_U8)q->argument;p[4]=1;*n=5;return GM_OK;}
 if(q->operation==GM_SEEK||q->operation==GM_TUNE){
  if(!(c->state.valid&GM_VALID_SOURCE)||!(c->state.valid&GM_VALID_RADIO)||
      (c->state.source!=GM_AM&&c->state.source!=GM_FM))return GM_UNAVAILABLE;
  p[0]=(GM_U8)c->state.band;p[1]=q->operation==GM_TUNE?2:1;
  p[2]=(GM_U8)(q->operation==GM_SEEK?(q->argument>0?0x27:0x28):(q->argument>0?0x24:0x25));
  p[3]=0;*n=p[1]+2;return GM_OK;
 }
 return GM_UNAVAILABLE;
}
void gm_submitted(GM_CORE*c,const GM_COMMAND*q,GM_U32 result,GM_U32 now){
 GM_RESULT*r=&c->history[c->history_next++%GM_HISTORY];
 r->session=q->session;r->sequence=q->sequence;r->operation=q->operation;
 r->argument=q->argument;r->result=result;r->submitted_at=now;
 r->revision_at_submit=c->state.revision;c->state.last=*r;
}
void gm_tick(GM_CORE*c,GM_U32 now){GM_U32 i;
 gm_boot_tick(&c->boot,now);
 if(c->boot.phase==GM_BOOT_HANDOFF&&c->life.phase==GM_LIFE_DETACHED)gm_life_begin(&c->life);
 if((GM_U32)(now-c->life.acc_at)>3000)c->life.valid&=~GM_LIFE_ACC_VALID;
 if((GM_U32)(now-c->life.on_at)>3000)c->life.valid&=~GM_LIFE_ON_VALID;
 if((GM_U32)(now-c->life.off_at)>3000)c->life.valid&=~GM_LIFE_OFF_VALID;
 for(i=0;i<GM_HISTORY;i++){GM_RESULT*r=&c->history[i];
  if(r->result==GM_SUBMITTED&&(GM_U32)(now-r->submitted_at)>=2000){
   r->result=GM_UNKNOWN;if(c->state.last.sequence==r->sequence)c->state.last=*r;
  }
 }
 if(c->keep_state)return;   /* values stay until a newer report or a disconnect */
 if((GM_U32)(now-c->state.radio_at)>3000)c->state.valid&=~GM_VALID_RADIO;
 if((GM_U32)(now-c->state.volume_at)>3000)c->state.valid&=~GM_VALID_VOLUME;
 if((GM_U32)(now-c->state.mute_at)>3000)c->state.valid&=~GM_VALID_MUTE;
 if((GM_U32)(now-c->state.system_at)>3000)c->state.valid&=~(GM_VALID_REVERSE|GM_VALID_IGNITION|GM_VALID_ILLUMINATION);
 if((GM_U32)(now-c->state.source_at)>3000)c->state.valid&=~(GM_VALID_SOURCE|GM_VALID_RADIO_AUTHORITY);
 if((GM_U32)(now-c->state.power_at)>3000)c->state.valid&=~GM_VALID_POWER;
}
/* MIM/LibComm application packet, not UART framing. Exact outer length is
 * mandatory; the OS driver owns UART sequence/checksum/ACK framing. */
int gm_receive(GM_CORE*c,const GM_U8*p,GM_U32 n,GM_U32 now){
 GM_U32 dev,op,band,frequency,life;int mute=-9;GM_SNAPSHOT state=c->state;
 if(!p||n<3||n>GM_MAX_PACKET||p[1]<1||n!=(GM_U32)p[1]+2)return 0;
 dev=p[0];op=p[2];
 life=gm_life_receive(&c->life,p,n,0,1,now);
 if(dev==0xe0&&(op==0x12||op==0x13))return gm_boot_receive(&c->boot,p,n)||life==GM_OK;
 if(dev>=0x70&&dev<=0x83&&op==0x59&&p[1]>=16){
  band=p[3];if(band!=0x71&&band!=0x81&&band!=0x82)return 0;
  frequency=band==0x71?(53+p[4])*10:(1750+p[4]*4+((p[6]>>1)&1))*5;
  if((band==0x71&&(frequency<100||frequency>3000))||
     (band!=0x71&&(frequency<6500||frequency>12000)))return 0;
  state.band=band;state.frequency=frequency;state.radio_at=now;state.valid|=GM_VALID_RADIO;
  if((state.valid&GM_VALID_RADIO_AUTHORITY)&&(GM_U32)(now-state.source_at)<=3000){
   state.source=band==0x71?GM_AM:GM_FM;state.valid|=GM_VALID_SOURCE;
  }
 }else if(dev==0xd0&&op==0xb1&&p[1]>=2){
  state.volume=p[3]&63;state.sound_at=state.volume_at=now;state.valid|=GM_VALID_VOLUME;
 }else if(dev==0xd0&&(op==0xb2||op==0x59)&&p[1]>=(op==0x59?13u:2u)){
  GM_U32 raw=p[op==0x59?4:3];if(raw==1)mute=0;else if(raw==0||raw==2||raw==0x99)mute=1;
  if(op==0x59){if(p[3]<=63){state.volume=p[3];state.volume_at=now;state.valid|=GM_VALID_VOLUME;}else state.valid&=~GM_VALID_VOLUME;}
  if(mute==-9)return 0;state.mute=mute;state.sound_at=state.mute_at=now;state.valid|=GM_VALID_MUTE;
 }else if(dev==0xe0&&op==0x95&&n>=5){
  /* Original LibSystem 0x101c9c: byte0 bit2 gives rear-view mode 0/2,
   * byte0 bit0 gives illumination. Require both original payload bytes;
   * its length check alone can overread a one-byte application payload.
   * These are observations, not authority to switch display or audio. */
  state.reverse=(p[3]>>2)&1;state.illumination=p[3]&1;
  state.system_at=now;state.valid|=GM_VALID_REVERSE|GM_VALID_ILLUMINATION;
 }else if(dev==0xe0&&op==0x14&&n==7){
  /* E0:14/71 is the recovered radio authority event. Other source values
   * require decoding: do not infer them from library command device IDs. */
  if(p[3]!=0x71)return life==GM_OK;state.power=1;state.power_at=now;state.valid|=GM_VALID_POWER;
  state.valid|=GM_VALID_RADIO_AUTHORITY;state.source_at=now;state.source=-1;state.valid&=~GM_VALID_SOURCE;
  if((state.valid&GM_VALID_RADIO)&&(GM_U32)(now-state.radio_at)<=3000){
   state.source=state.band==0x71?GM_AM:GM_FM;state.valid|=GM_VALID_SOURCE;
  }
 }else if(dev==0xe0&&op==0x15&&n==7){
  /* An off event revokes old authority immediately. Opaque payload fields
   * cannot establish the whole headunit's power/ignition state. */
  state.power=state.source=-1;state.valid&=~(GM_VALID_POWER|GM_VALID_SOURCE|GM_VALID_RADIO_AUTHORITY);
 }else if(life==GM_ACCEPTED&&c->life.phase==GM_LIFE_SHUTDOWN){
  state.hardware_ready=state.initialization_ready=state.valid=0;
  state.power=state.source=-1;
 }else return life==GM_OK||life==GM_ACCEPTED;
 state.received_at=now;state.revision++;
 /* Responses have no request ID: even matching state is an observation,
  * not proof that a particular command completed. No false confirmations. */
 c->state=state;return 1;
}
GM_U32 gm_app_event(GM_CORE*c,const GM_U8*p,GM_U32 n,int authenticated,GM_U32 now){
 return gm_life_receive(&c->life,p,n,1,authenticated,now);
}
GM_U32 gm_ingest(GM_CORE*c,const GM_U8*p,GM_U32 n,GM_U32 now,GM_U32*observed){
 GM_U32 i;int result;
 if(!observed)return GM_INVALID;*observed=0;
 if((!p&&n)||n>4096)return GM_INVALID;
 if(c->stream.fault)return GM_INVALID;
 for(i=0;i<n;i++){
  result=gm_stream_byte(&c->stream,p[i]);
  if(result<0){
   /* Do not guess where a malformed stream resumes. The transport owner must
    * close and explicitly reset before accepting another byte. */
   gm_disconnected(c,now);c->stream.fault=1;return GM_INVALID;
  }
  if(result>0&&gm_receive(c,c->stream.packet,c->stream.needed,now))(*observed)++;
 }
 return GM_OK;
}
void gm_disconnected(GM_CORE*c,GM_U32 now){
 GM_COMMAND q;GM_U32 i;
 c->state.hardware_ready=c->state.initialization_ready=c->state.valid=0;
 c->state.source=c->state.band=c->state.frequency=c->state.volume=-1;
 c->state.mute=c->state.power=c->state.reverse=c->state.ignition=c->state.illumination=-1;
 c->state.revision++;
 for(i=0;i<GM_HISTORY;i++){GM_RESULT*r=&c->history[i];
  if(r->result==GM_SUBMITTED){r->result=GM_UNKNOWN;if(c->state.last.sequence==r->sequence)c->state.last=*r;}
 }
 while(gm_pop(c,&q))gm_submitted(c,&q,GM_CANCELLED,now);
 gm_boot_detach(&c->boot);gm_stream_reset(&c->stream);
 gm_life_disconnect(&c->life);
}
int gm_ready_to_activate(GM_U32 required,GM_U32 implemented,GM_U32 native,GM_U32 physical){
 return required!=0&&(implemented&required)==required&&(native&required)==required&&(physical&required)==required;
}
