/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "control-channel-ip6.h"
static uint32_t channel_ip6_retire(CP_CHANNEL_IP6*c,uint32_t result,int abort){if(abort&&c->owned&&c->lease&&*c->lease==c->generation)cp_ip6_tcp_abort(c->slot);cp_channel_stop(&c->protocol);cp_crypto_wipe(c->rx,sizeof c->rx);c->lease=0;c->active=c->owned=c->closing=c->deadline=c->rx_bytes=c->rx_offset=0;c->error=result;return result;}
void cp_channel_ip6_stop(CP_CHANNEL_IP6*c){if(c)channel_ip6_retire(c,CP_CHANNEL_DEAD,1);}
uint32_t cp_channel_ip6_begin(CP_CHANNEL_IP6*c,uint32_t epoch,uint32_t slot,const uint32_t*lease,const CP_CHANNEL_CONFIG*cfg){uint32_t r,state;int32_t error;if(!c||!epoch||slot>=4||!lease||!*lease||c->active||c->owned||c->lease)return CP_CHANNEL_INVALID;
 state=cp_ip6_tcp_state(slot,&error);if(state!=CP_TCP_CONNECTED&&state!=CP_TCP_EOF)return CP_CHANNEL_WAIT;r=cp_channel_begin(&c->protocol,epoch,cfg);if(r)return r;
 c->lease=lease;c->epoch=epoch;c->generation=*lease;c->slot=slot;c->active=c->owned=1;c->error=c->closing=c->deadline=c->rx_bytes=c->rx_offset=c->received=c->sent=c->requests=c->responses=c->last_token=c->upgrades=c->enrollments=0;cp_crypto_wipe(c->rx,sizeof c->rx);return 0;
}
uint32_t cp_channel_ip6_enroll(CP_CHANNEL_IP6*c,const CP_SETUP_CONFIG*cfg,uint32_t now){if(!c||!c->active||!c->owned||!c->lease||*c->lease!=c->generation)return CP_CHANNEL_STALE;return cp_channel_enroll(&c->protocol,c->epoch,cfg,now);}
static uint32_t channel_ip6_close(CP_CHANNEL_IP6*c,uint32_t now){uint32_t r;if(!c->closing){c->closing=1;c->deadline=now+10000;}if((int32_t)(now-c->deadline)>=0)return channel_ip6_retire(c,CP_CHANNEL_TIMEOUT,1);r=cp_ip6_tcp_close(c->slot);if(r==CP_IP6_WAIT)return CP_CHANNEL_WAIT;if(r)return channel_ip6_retire(c,CP_CHANNEL_DEAD,1);return channel_ip6_retire(c,CP_CHANNEL_CLOSED,0);}
uint32_t cp_channel_ip6_step_gated(CP_CHANNEL_IP6*c,uint32_t now,CP_CHANNEL_SEND_GATE gate,void*user){const uint8_t*p;uint32_t pass,r,n,token,state,used,enrolled;int32_t error;
 if(!c)return CP_CHANNEL_INVALID;if(!c->active||!c->owned)return c->error?c->error:CP_CHANNEL_DEAD;if(!c->lease||*c->lease!=c->generation)return channel_ip6_retire(c,CP_CHANNEL_STALE,0);
 state=cp_ip6_tcp_state(c->slot,&error);if(state!=CP_TCP_CONNECTED&&state!=CP_TCP_EOF)return channel_ip6_retire(c,CP_CHANNEL_DEAD,1);if(c->closing)return channel_ip6_close(c,now);
 r=cp_channel_tick(&c->protocol,now);if(r)return channel_ip6_retire(c,r,1);
 for(pass=0;pass<4;pass++){
  r=cp_channel_output(&c->protocol,c->epoch,&p,&n,&token,now);
  if(!r){if(gate&&!gate(user))return CP_CHANNEL_WAIT;if(token!=c->last_token){c->last_token=token;c->requests++;}r=cp_ip6_tcp_write(c->slot,p,n,&used);if((r!=CP_IP6_OK&&r!=CP_IP6_WAIT)||used>n)return channel_ip6_retire(c,CP_CHANNEL_DEAD,1);c->sent+=used;if(!used)return CP_CHANNEL_WAIT;
   enrolled=c->protocol.setup_token&&c->protocol.setup.state==CP_PS_REPLY6&&used==n;
   r=cp_channel_advance(&c->protocol,c->epoch,token,used,now);if(r!=CP_CHANNEL_OK&&r!=CP_CHANNEL_CLOSED)return channel_ip6_retire(c,r,1);if(enrolled)c->enrollments++;
   if(!c->protocol.active||c->protocol.token!=token)c->responses++;if(c->protocol.active)c->upgrades=c->protocol.upgrades;
   if(r==CP_CHANNEL_CLOSED)return channel_ip6_close(c,now);continue;
  }
  if(r!=CP_CHANNEL_WAIT)return channel_ip6_retire(c,r,1);
  if(c->rx_offset<c->rx_bytes){r=cp_channel_feed(&c->protocol,c->epoch,c->rx+c->rx_offset,c->rx_bytes-c->rx_offset,&used,now);if(used>c->rx_bytes-c->rx_offset)return channel_ip6_retire(c,CP_CHANNEL_INVALID,1);c->rx_offset+=used;
   if(c->rx_offset==c->rx_bytes){cp_crypto_wipe(c->rx,sizeof c->rx);c->rx_offset=c->rx_bytes=0;}if(r!=CP_CHANNEL_OK&&r!=CP_CHANNEL_WAIT&&r!=CP_CHANNEL_CLOSED)return channel_ip6_retire(c,r,1);if(r==CP_CHANNEL_CLOSED)return channel_ip6_close(c,now);continue;
  }
  r=cp_ip6_tcp_read(c->slot,c->rx,sizeof c->rx,&n);if((r!=CP_IP6_OK&&r!=CP_IP6_WAIT)||n>sizeof c->rx)return channel_ip6_retire(c,CP_CHANNEL_DEAD,1);if(n){c->rx_bytes=n;c->received+=n;continue;}
  state=cp_ip6_tcp_state(c->slot,&error);if(state==CP_TCP_EOF){r=cp_channel_eof(&c->protocol,c->epoch,now);if(r==CP_CHANNEL_CLOSED)return channel_ip6_close(c,now);if(r!=CP_CHANNEL_WAIT&&r!=CP_CHANNEL_OK)return channel_ip6_retire(c,r,1);continue;}
  if(state!=CP_TCP_CONNECTED)return channel_ip6_retire(c,CP_CHANNEL_DEAD,1);return CP_CHANNEL_WAIT;
 }return CP_CHANNEL_WAIT;
}
uint32_t cp_channel_ip6_step(CP_CHANNEL_IP6*c,uint32_t now){return cp_channel_ip6_step_gated(c,now,0,0);}
