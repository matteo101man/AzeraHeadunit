/* Recovered LibSound packet contracts, bounded standalone ownership policy. */
#include "sound.h"
static int gm_sound_hold;   /* copy of GM_SOUND.hold_values for the helpers below */
static int gm_sound_fresh(GM_U32 now,GM_U32 at){return gm_sound_hold||(GM_U32)(now-at)<=3000;}
static int gm_sound_mute(GM_U32 raw){return raw==0||raw==1||raw==2||raw==0x99;}
void gm_sound_reset(GM_SOUND*s){GM_U32 n=sizeof(*s);GM_U8*p=(GM_U8*)s;while(n--)*p++=0;}
void gm_sound_revoke(GM_SOUND*s,GM_U32 error){s->exclusive=s->volume_valid=s->mute_valid=s->inflight=0;s->phase=GM_SOUND_REVOKED;s->error=error;
 if(s->pending){s->result=s->pending==2?GM_UNKNOWN:GM_CANCELLED;s->pending=0;}}
GM_U32 gm_sound_begin(GM_SOUND*s,const GM_BOOT*b,const GM_STATUS_INIT*i,GM_U32 transport,int exclusive,GM_U32 now){GM_U32 epoch=s->epoch;
 if(!b||!i||!transport||exclusive!=1)return GM_INVALID;
 if(s->exclusive||s->inflight||s->pending)return GM_BUSY;
 if(b->phase!=GM_BOOT_HANDOFF||!b->epoch||!b->seen_ready||!b->seen_acc||b->pending||b->inflight||i->phase!=GM_INIT_SUBMITTED||!i->epoch||i->submitted!=3||i->inflight||epoch==0xffffffffu)return GM_UNAVAILABLE;
 gm_sound_reset(s);s->epoch=epoch+1;s->transport_epoch=transport;s->exclusive=1;s->started_at=now;s->phase=GM_SOUND_OBSERVING;return GM_ACCEPTED;}
GM_U32 gm_sound_capable(const GM_SOUND*s,GM_U32 now){gm_sound_hold=(int)s->hold_values;return s->exclusive&&s->transport_epoch&&s->phase>=GM_SOUND_OBSERVING&&s->phase<=GM_SOUND_READY&&s->volume_valid&&s->mute_valid&&gm_sound_fresh(now,s->volume_at)&&gm_sound_fresh(now,s->mute_at);}
static GM_U32 gm_sound_packet(GM_SOUND*s,GM_U32 kind,GM_U8*p,GM_U32 bytes,GM_U32*n,GM_U32*ticket){
 if(s->ticket==0xffffffffu)return GM_UNAVAILABLE;*n=bytes;*ticket=++s->ticket;s->inflight=*ticket;s->expected_bytes=bytes;s->write_kind=kind;(void)p;return GM_OK;}
GM_U32 gm_sound_next(GM_SOUND*s,GM_U32 now,GM_U8*p,GM_U32*n,GM_U32*ticket){
 if(!p||!n||!ticket)return GM_INVALID;*n=*ticket=0;
 if(!s->exclusive||!s->transport_epoch||s->phase<GM_SOUND_OBSERVING||s->phase>GM_SOUND_UNKNOWN)return GM_UNAVAILABLE;
 if(s->pending||s->inflight)return GM_BUSY;
 if(s->query_valid&&(GM_U32)(now-s->queried_at)<1000)return GM_UNAVAILABLE;
 p[0]=0xd0;p[1]=1;p[2]=0x49;return gm_sound_packet(s,1,p,3,n,ticket);}
GM_U32 gm_sound_request(GM_SOUND*s,GM_U32 operation,int argument,GM_U32 now,GM_U8*p,GM_U32*n,GM_U32*ticket){GM_U32 r;
 if(!p||!n||!ticket)return GM_INVALID;*n=*ticket=0;
 if((operation!=GM_SOUND_VOLUME&&operation!=GM_SOUND_MUTE)||(operation==GM_SOUND_VOLUME?(argument<0||argument>63):(argument!=0&&argument!=1)))return GM_INVALID;
 if(s->pending||s->inflight)return GM_BUSY;if(!gm_sound_capable(s,now))return GM_UNAVAILABLE;
 p[0]=0xd0;p[1]=operation==GM_SOUND_VOLUME?3:2;p[2]=operation==GM_SOUND_VOLUME?0xa1:0xa2;p[3]=(GM_U8)(operation==GM_SOUND_VOLUME?argument:argument?0:1);if(operation==GM_SOUND_VOLUME)p[4]=1;
 r=gm_sound_packet(s,2,p,p[1]+2,n,ticket);if(r!=GM_OK)return r;
 s->pending=1;s->operation=operation;s->argument=(GM_U32)argument;s->submitted_revision=s->revision;s->result=GM_ACCEPTED;return GM_OK;}
GM_U32 gm_sound_written(GM_SOUND*s,GM_U32 epoch,GM_U32 ticket,GM_U32 result,GM_U32 actual,GM_U32 error,GM_U32 now){GM_U32 kind=s->write_kind;
 if(epoch!=s->epoch||!ticket||ticket!=s->inflight)return GM_REJECTED;s->inflight=0;s->write_kind=0;
 if(result!=GM_SUBMITTED||actual!=s->expected_bytes){s->result=GM_UNKNOWN;s->pending=0;s->phase=GM_SOUND_UNKNOWN;s->exclusive=0;s->volume_valid=s->mute_valid=0;s->error=error?error:13;return GM_UNKNOWN;}
 if(kind==1){s->query_valid=1;s->queried_at=now;return GM_SUBMITTED;}
 s->pending=2;s->submitted_at=now;s->submitted_revision=s->revision;s->result=GM_SUBMITTED;return GM_SUBMITTED;}
GM_U32 gm_sound_receive(GM_SOUND*s,const GM_U8*p,GM_U32 n,GM_U32 now){GM_U32 op,raw,observed=0;gm_sound_hold=(int)s->hold_values;
 if(!p||n<3||n>GM_MAX_PACKET||!p[1]||n!=(GM_U32)p[1]+2)return GM_INVALID;
 if(p[0]!=0xd0)return GM_UNAVAILABLE;if(!s->exclusive||!s->transport_epoch)return GM_UNAVAILABLE;op=p[2];
 if(op==0x59){if(p[1]<13||p[3]>63||!gm_sound_mute(p[4]))return GM_INVALID;
  s->volume=p[3];s->mute_code=p[4];s->volume_valid=s->mute_valid=1;s->volume_at=s->mute_at=now;observed=3;
 }else if(op==0xb1){if(p[1]<2)return GM_INVALID;s->volume=p[3]&63;s->volume_valid=1;s->volume_at=now;
  /* Original scalar parser unmutes ordinary mute/audio-off, preserving AV-off. */
  observed=1;if(s->mute_valid&&gm_sound_fresh(now,s->mute_at)&&s->mute_code!=0x99){s->mute_code=1;s->mute_at=now;observed|=2;}
 }else if(op==0xb2){if(p[1]<2)return GM_INVALID;raw=p[3];if(!gm_sound_mute(raw))return GM_INVALID;s->mute_code=raw;s->mute_valid=1;s->mute_at=now;observed=2;}
 else return GM_UNAVAILABLE;
 s->revision++;
 if(s->phase==GM_SOUND_UNKNOWN)s->phase=GM_SOUND_OBSERVING;
 if(gm_sound_capable(s,now))s->phase=GM_SOUND_READY;
 if(s->pending==2&&s->revision!=s->submitted_revision&&
  (s->operation==GM_SOUND_VOLUME?(observed&1)&&s->volume_valid&&s->volume==s->argument:(observed&2)&&s->mute_valid&&(s->mute_code!=1)==s->argument)){
  s->pending=0;s->result=GM_SOUND_OBSERVED;
 }
 return GM_OK;}
void gm_sound_tick(GM_SOUND*s,GM_U32 now){gm_sound_hold=(int)s->hold_values;
 if(s->volume_valid&&!gm_sound_fresh(now,s->volume_at))s->volume_valid=0;if(s->mute_valid&&!gm_sound_fresh(now,s->mute_at))s->mute_valid=0;
 if(s->pending==2&&(GM_U32)(now-s->submitted_at)>=2000){s->pending=0;s->result=GM_UNKNOWN;s->phase=GM_SOUND_UNKNOWN;s->error=1460;}
 if(s->phase==GM_SOUND_READY&&!gm_sound_capable(s,now)){s->phase=GM_SOUND_OBSERVING;s->started_at=now;}
 if(s->phase==GM_SOUND_OBSERVING&&(GM_U32)(now-s->started_at)>=5000&&!gm_sound_capable(s,now))gm_sound_revoke(s,1460);
}
