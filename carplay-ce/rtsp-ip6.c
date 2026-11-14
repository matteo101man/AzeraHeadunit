/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "rtsp-ip6.h"
static void ri_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
static uint32_t ri_retire(CP_RTSP_IP6*c,uint32_t result,uint32_t abort){if(abort&&c->owned&&c->lease&&*c->lease==c->generation)cp_ip6_tcp_abort(c->slot);
 cp_rtsp_stop(&c->stream);ri_zero(c->output.data,c->output.bytes<=CP_RTSP_MAX?c->output.bytes:CP_RTSP_MAX);c->output.bytes=c->output.error=0;ri_zero(c->rx,sizeof c->rx);c->lease=0;c->active=c->owned=c->token=c->taken=c->deadline=c->closing=c->rx_bytes=c->rx_offset=c->tx_offset=0;c->error=result;return result;}
void cp_rtsp_ip6_stop(CP_RTSP_IP6*c){if(c)ri_retire(c,CP_RTSP_DEAD,1);}
static uint32_t ri_check(CP_RTSP_IP6*c){int32_t error;uint32_t state;if(!c)return CP_RTSP_INVALID;if(!c->active||!c->owned)return c->error?c->error:CP_RTSP_DEAD;if(!c->lease||*c->lease!=c->generation)return ri_retire(c,CP_RTSP_STALE,0);
 state=cp_ip6_tcp_state(c->slot,&error);if(state!=CP_TCP_CONNECTED&&state!=CP_TCP_EOF)return ri_retire(c,CP_RTSP_DEAD,1);return 0;}
uint32_t cp_rtsp_ip6_begin(CP_RTSP_IP6*c,uint32_t epoch,uint32_t slot,const uint32_t*lease){uint32_t sequence,state;int32_t error;if(!c||!epoch||slot>=4||!lease||!*lease||c->active||c->owned||c->lease||c->stream.active)return CP_RTSP_INVALID;
 state=cp_ip6_tcp_state(slot,&error);if(state!=CP_TCP_CONNECTED&&state!=CP_TCP_EOF)return CP_RTSP_WAIT;sequence=c->next_token;ri_zero(c,sizeof *c);c->next_token=sequence;c->epoch=epoch;c->generation=*lease;c->slot=slot;c->lease=lease;c->active=c->owned=1;return cp_rtsp_begin(&c->stream,epoch);
}
uint32_t cp_rtsp_ip6_step(CP_RTSP_IP6*c,uint32_t now){uint32_t r,k,n,used,state;int32_t error;r=ri_check(c);if(r)return r;c->now=now;if((c->token||c->closing)&&(int32_t)(now-c->deadline)>=0)return ri_retire(c,CP_RTSP_DEAD,1);r=cp_rtsp_tick(&c->stream,c->epoch,now);if(r)return ri_retire(c,r,1);
 for(k=0;k<4;k++){
  if(c->output.bytes){r=cp_ip6_tcp_write(c->slot,c->output.data+c->tx_offset,c->output.bytes-c->tx_offset,&n);if((r!=CP_IP6_OK&&r!=CP_IP6_WAIT)||n>c->output.bytes-c->tx_offset)return ri_retire(c,CP_RTSP_DEAD,1);c->tx_offset+=n;c->sent+=n;if(c->tx_offset<c->output.bytes)return CP_RTSP_WAIT;
   ri_zero(c->output.data,c->output.bytes);c->output.bytes=0;c->tx_offset=c->token=c->taken=c->deadline=0;c->responses++;r=cp_rtsp_consume(&c->stream,c->epoch);if(r)return ri_retire(c,r,1);continue;
  }
  if(c->token)return CP_RTSP_WAIT;
  if(c->stream.ready){if(c->next_token==0xffffffffu)return ri_retire(c,CP_RTSP_LIMIT,1);c->token=++c->next_token;c->deadline=now+10000;c->requests++;return 0;}
  if(c->rx_offset<c->rx_bytes){r=cp_rtsp_feed(&c->stream,c->epoch,c->rx+c->rx_offset,c->rx_bytes-c->rx_offset,now,&used);if(used>c->rx_bytes-c->rx_offset)return ri_retire(c,CP_RTSP_INVALID,1);c->rx_offset+=used;if(r!=CP_RTSP_OK&&r!=CP_RTSP_WAIT)return ri_retire(c,r,1);if(c->rx_offset==c->rx_bytes){ri_zero(c->rx,c->rx_bytes);c->rx_bytes=c->rx_offset=0;}continue;}
  r=cp_ip6_tcp_read(c->slot,c->rx,sizeof c->rx,&n);if((r!=CP_IP6_OK&&r!=CP_IP6_WAIT)||n>sizeof c->rx)return ri_retire(c,CP_RTSP_DEAD,1);if(n){c->rx_bytes=n;c->received+=n;continue;}
  state=cp_ip6_tcp_state(c->slot,&error);if(state==CP_TCP_EOF){if(c->stream.bytes)return ri_retire(c,CP_RTSP_INVALID,1);if(!c->closing){c->closing=1;c->deadline=now+10000;}r=cp_ip6_tcp_close(c->slot);if(r==CP_IP6_WAIT)return CP_RTSP_WAIT;if(r)return ri_retire(c,CP_RTSP_DEAD,1);return ri_retire(c,CP_RTSP_CLOSED,0);}
  if(state!=CP_TCP_CONNECTED)return ri_retire(c,CP_RTSP_DEAD,1);return CP_RTSP_WAIT;
 }return CP_RTSP_WAIT;
}
uint32_t cp_rtsp_ip6_request(CP_RTSP_IP6*c,const uint8_t**p,uint32_t*n,uint32_t*token){uint32_t r;if(!p||!n||!token)return CP_RTSP_INVALID;*p=0;*n=*token=0;r=ri_check(c);if(r)return r;if(!c->token||c->taken||c->output.bytes)return CP_RTSP_WAIT;*p=c->stream.data;*n=c->stream.view.bytes;*token=c->token;c->taken=1;return 0;}
uint32_t cp_rtsp_ip6_complete(CP_RTSP_IP6*c,uint32_t epoch,uint32_t token,uint32_t status,const CP_RTSP_FIELD*f,uint32_t fields,const uint8_t*body,uint32_t bytes,uint32_t now){uint32_t r;if(!c)return CP_RTSP_INVALID;if(c->epoch!=epoch)return CP_RTSP_STALE;r=ri_check(c);if(r)return r;if(!c->token||!c->taken||c->token!=token||c->output.bytes)return CP_RTSP_STALE;if((int32_t)(now-c->deadline)>=0)return ri_retire(c,CP_RTSP_DEAD,1);
 r=cp_rtsp_response(&c->output,c->stream.data,c->stream.view.bytes,status,f,fields,body,bytes);if(r)return r;c->deadline=now+10000;return 0;
}
