#include "radio.h"
static int gm_radio_band(GM_U32 band){return band==0x71||band==0x81||band==0x82;}
/* Media mode: UComH forwards radio state on change only; keep the last report (set by ce-runtime.c). */
static int gm_radio_hold;
static int gm_radio_fresh(GM_U32 now,GM_U32 at){return gm_radio_hold||(GM_U32)(now-at)<=3000;}
static int gm_radio_frequency(GM_U32 band,GM_U32 channel,GM_U32 half,GM_U32*out){
 GM_U32 value=band==0x71?(53+channel)*10:(1750+channel*4+half)*5;
 if(!gm_radio_band(band)||(band==0x71?(value<100||value>3000):(value<6500||value>12000)))return 0;
 *out=value;return 1;
}
void gm_radio_reset(GM_RADIO*r){GM_U32 n=sizeof *r;GM_U8*p=(GM_U8*)r;while(n--)*p++=0;}
GM_U32 gm_radio_attach(GM_RADIO*r,GM_U32 transport_epoch){GM_U32 epoch=r->epoch;
 if(!transport_epoch)return GM_INVALID;if(r->exclusive||r->pending||r->inflight)return GM_BUSY;
 gm_radio_reset(r);r->epoch=epoch;r->transport_epoch=transport_epoch;return GM_OK;
}
void gm_radio_revoke(GM_RADIO*r,GM_U32 error){
 r->refresh=0;r->exclusive=r->authority_valid=r->basic_valid=r->preset_valid=0;r->inflight=0;r->phase=GM_RADIO_REVOKED;r->error=error;
 if(r->pending){r->result=r->pending==2?GM_UNKNOWN:GM_CANCELLED;r->pending=0;}
}
/* Coordinator ModeEnd: drops the exclusive grant but keeps the separate fresh
 * source observation, so a following ModeStart can use it. */
void gm_radio_end(GM_RADIO*r,GM_U32 error){GM_U32 valid=r->authority_valid,at=r->authority_at;gm_radio_revoke(r,error);r->authority_valid=valid;r->authority_at=at;}
void gm_radio_disconnect(GM_RADIO*r){GM_U32 epoch=r->epoch;gm_radio_revoke(r,1167);r->transport_epoch=0;r->epoch=epoch;}
GM_U32 gm_radio_begin(GM_RADIO*r,const GM_BOOT*b,const GM_STATUS_INIT*s,GM_U32 transport_epoch,int exclusive,GM_U32 band,GM_U32 now){
 GM_U32 epoch=r->epoch,authority_at=r->authority_at;
 if(!b||!s||!transport_epoch||exclusive!=1||!gm_radio_band(band))return GM_INVALID;
 if(r->phase==GM_RADIO_STARTING||r->phase==GM_RADIO_OBSERVING||r->phase==GM_RADIO_READY||r->inflight||r->pending)return GM_BUSY;
 if(b->phase!=GM_BOOT_HANDOFF||!b->epoch||!b->seen_ready||!b->seen_acc||b->inflight||b->pending||s->phase!=GM_INIT_SUBMITTED||!s->epoch||s->submitted!=3||s->inflight)return GM_UNAVAILABLE;
 if(r->transport_epoch!=transport_epoch||!r->authority_valid||!gm_radio_fresh(now,r->authority_at))return GM_UNAVAILABLE;
 if(epoch==0xffffffffu)return GM_UNAVAILABLE;
 gm_radio_reset(r);r->epoch=epoch+1;r->transport_epoch=transport_epoch;r->boot_epoch=b->epoch;r->status_epoch=s->epoch;
 r->authority_valid=1;r->authority_at=authority_at;r->exclusive=1;r->band=band;r->phase=GM_RADIO_STARTING;r->stage=1;r->started_at=now;return GM_ACCEPTED;
}
GM_U32 gm_radio_capable(const GM_RADIO*r,GM_U32 now){
 return r->exclusive&&r->transport_epoch&&r->phase>=GM_RADIO_OBSERVING&&r->phase<=GM_RADIO_READY&&r->written==4&&r->basic_valid&&r->preset_valid&&gm_radio_fresh(now,r->basic_at)&&gm_radio_fresh(now,r->preset_at);
}
GM_U32 gm_radio_next(GM_RADIO*r,GM_U8*p,GM_U32*n,GM_U32*ticket){
 if(!p||!n||!ticket)return GM_INVALID;*n=*ticket=0;
 if(r->phase!=GM_RADIO_STARTING)return GM_UNAVAILABLE;if(r->inflight||r->pending)return GM_BUSY;
 if(r->stage<1||r->stage>4||r->ticket==0xffffffffu)return GM_UNAVAILABLE;
 p[0]=(GM_U8)r->band;p[1]=r->stage==1?1:r->stage==2?3:2;p[2]=r->stage==1?0x60:r->stage==2?0x64:r->stage==3?0x49:0x4a;
 p[3]=r->stage==2?0:(GM_U8)r->band;p[4]=0;*n=p[1]+2;*ticket=++r->ticket;r->inflight=*ticket;r->expected_bytes=*n;return GM_OK;
}
GM_U32 gm_radio_written(GM_RADIO*r,GM_U32 epoch,GM_U32 ticket,GM_U32 result,GM_U32 actual,GM_U32 error,GM_U32 now){
 if(epoch!=r->epoch||!ticket||ticket!=r->inflight)return GM_REJECTED;r->inflight=0;
 if(result!=GM_SUBMITTED||actual!=r->expected_bytes){r->refresh=0;r->result=GM_UNKNOWN;r->pending=0;r->phase=GM_RADIO_UNKNOWN;r->exclusive=0;r->error=error?error:13;return GM_UNKNOWN;}
 if(r->refresh){if(r->refresh==1)r->basic_query_at=now;else r->preset_query_at=now;r->refresh=0;r->refreshes++;return GM_SUBMITTED;}
 if(r->pending==1){r->pending=2;r->pending_at=now;r->result=GM_SUBMITTED;return GM_SUBMITTED;}
 if(r->phase!=GM_RADIO_STARTING)return GM_REJECTED;
 if(r->stage==3)r->basic_query_at=now;if(r->stage==4)r->preset_query_at=now;r->written++;r->stage++;
 if(r->written==4)r->phase=GM_RADIO_OBSERVING;return GM_SUBMITTED;
}
GM_U32 gm_radio_receive(GM_RADIO*r,const GM_U8*p,GM_U32 n,GM_U32 now){
 GM_U32 band,frequency,values[6],i;int basic=0,preset=0;
 if(!p||n<3||n>GM_MAX_PACKET||!p[1]||n!=(GM_U32)p[1]+2)return GM_INVALID;
 if(!r->transport_epoch)return GM_UNAVAILABLE;
 if(p[0]==0xe0&&p[2]==0x15&&n==7){gm_radio_revoke(r,0);return GM_ACCEPTED;}
 /* LibSystem dispatches radio sources71/81/82 to ModeStart with that band. */
 if(p[0]==0xe0&&p[2]==0x14&&n==7){if(!gm_radio_band(p[3])){gm_radio_revoke(r,0);return GM_ACCEPTED;}r->authority_valid=1;r->authority_at=now;r->revision++;return GM_OK;}
 if(!r->exclusive||r->phase<GM_RADIO_STARTING||r->phase>GM_RADIO_READY)return GM_UNAVAILABLE;
 if(p[0]<0x70||p[0]>0x83)return GM_UNAVAILABLE;
 if(p[2]==0x59){
  if(n<18||r->written<3)return GM_INVALID;band=p[3];if(band!=r->band||!gm_radio_frequency(band,p[4],(p[6]>>1)&1,&frequency))return GM_INVALID;
  r->frequency=frequency;r->basic_at=now;r->basic_valid=1;basic=1;
 }else if(p[2]==0x5a){
  /* Full original parser reads72 payload bytes, independent of claimed length. */
  if(n<75||r->written<4)return GM_INVALID;band=p[3];if(band!=r->band)return GM_INVALID;
  for(i=0;i<6;i++)if(!gm_radio_frequency(band,p[4+i],(p[10]>>i)&1,&values[i]))return GM_INVALID;
  for(i=0;i<6;i++)r->presets[i]=values[i];r->preset_at=now;r->preset_valid=1;preset=1;
 }else return GM_UNAVAILABLE;
 r->revision++;
 if(r->pending==2&&r->revision>r->pending_revision&&((r->operation==GM_RADIO_STORE&&preset)||(r->operation!=GM_RADIO_STORE&&basic))){
  /* Changed/matching unsolicited readback remains an observation, no ACK ID. */
  r->pending=0;r->result=GM_RADIO_OBSERVED;
 }
 if(gm_radio_capable(r,now))r->phase=GM_RADIO_READY;return GM_OK;
}
GM_U32 gm_radio_request(GM_RADIO*r,GM_U32 operation,int argument,GM_U32 now,GM_U8*p,GM_U32*n,GM_U32*ticket){
 GM_U32 band=r->band;
 if(!p||!n||!ticket)return GM_INVALID;*n=*ticket=0;
 if(operation<GM_RADIO_BAND||operation>GM_RADIO_RECALL||(operation==GM_RADIO_BAND?!gm_radio_band((GM_U32)argument):(operation==GM_RADIO_TUNE||operation==GM_RADIO_SEEK)?argument!=-1&&argument!=1:argument<1||argument>6))return GM_INVALID;
 if(r->pending||r->inflight)return GM_BUSY;if(!gm_radio_capable(r,now)||r->ticket==0xffffffffu)return GM_UNAVAILABLE;
 p[0]=(GM_U8)(operation==GM_RADIO_BAND?(GM_U32)argument:band);p[1]=operation==GM_RADIO_BAND||operation==GM_RADIO_SEEK?1:2;
 p[2]=(GM_U8)(operation==GM_RADIO_BAND?1:operation==GM_RADIO_TUNE?(argument>0?0x24:0x25):operation==GM_RADIO_SEEK?(argument>0?0x27:0x28):operation==GM_RADIO_STORE?0x29:0x2a);
 p[3]=(GM_U8)(operation==GM_RADIO_STORE||operation==GM_RADIO_RECALL?argument:0);*n=p[1]+2;*ticket=++r->ticket;
 r->inflight=*ticket;r->expected_bytes=*n;r->pending=1;r->operation=operation;r->argument=(GM_U32)argument;r->pending_at=now;r->pending_revision=r->revision;r->result=GM_ACCEPTED;
 /* New band needs matching fresh responses; retaining old presets is unsafe. */
 if(operation==GM_RADIO_BAND){r->band=(GM_U32)argument;r->basic_valid=r->preset_valid=0;r->phase=GM_RADIO_OBSERVING;r->started_at=now;}
 return GM_OK;
}
void gm_radio_tick(GM_RADIO*r,GM_U32 now){
 /* SoundAuthority is event-driven (LibSystem 1014AC has no lease): age ends
  * only the source observation needed by a new begin, never an active grant. */
 if(r->authority_valid&&!gm_radio_fresh(now,r->authority_at))r->authority_valid=0;
 if(r->basic_valid&&!gm_radio_fresh(now,r->basic_at))r->basic_valid=0;if(r->preset_valid&&!gm_radio_fresh(now,r->preset_at))r->preset_valid=0;
 if(r->pending&&(GM_U32)(now-r->pending_at)>=2000){r->result=GM_UNKNOWN;r->pending=r->inflight=0;}
 if((r->phase==GM_RADIO_STARTING||r->phase==GM_RADIO_OBSERVING)&&(GM_U32)(now-r->started_at)>=5000&&!gm_radio_capable(r,now)){r->phase=GM_RADIO_UNKNOWN;r->exclusive=0;r->inflight=0;r->error=1460;}
 if(r->phase==GM_RADIO_READY&&!gm_radio_capable(r,now))r->phase=GM_RADIO_OBSERVING;
}
GM_U32 gm_radio_refresh(GM_RADIO*r,GM_U32 now,GM_U8*p,GM_U32*n,GM_U32*ticket){GM_U32 kind;
 if(!p||!n||!ticket)return GM_INVALID;*n=*ticket=0;
 if(!r->exclusive||!r->transport_epoch||r->written!=4||r->phase<GM_RADIO_OBSERVING||r->phase>GM_RADIO_READY)return GM_UNAVAILABLE;
 /* A submitted band change needs readback of the new band; only matching-band
  * frames are accepted, so its queries cannot satisfy a seek/tune observation. */
 if(r->inflight||(r->pending&&!(r->pending==2&&r->operation==GM_RADIO_BAND)))return GM_BUSY;
 kind=(GM_U32)(now-r->basic_query_at)>=1000?1:(GM_U32)(now-r->preset_query_at)>=2000?2:0;
 if(!kind||r->ticket==0xffffffffu)return GM_UNAVAILABLE;
 p[0]=(GM_U8)r->band;p[1]=2;p[2]=kind==1?0x49:0x4a;p[3]=(GM_U8)r->band;*n=4;*ticket=++r->ticket;
 r->inflight=*ticket;r->expected_bytes=4;r->refresh=kind;return GM_OK;
}
