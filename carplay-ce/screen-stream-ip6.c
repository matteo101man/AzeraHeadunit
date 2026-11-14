/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "screen-stream-ip6.h"
static uint32_t screen_ip6_retire(CP_SCREEN_IP6*c,uint32_t r,int abort){if(abort&&c->owned&&c->lease&&*c->lease==c->generation)cp_ip6_tcp_abort(c->slot);cp_screen_stop(&c->protocol);cp_crypto_wipe(c->rx,sizeof c->rx);c->lease=0;c->active=c->owned=c->closing=c->deadline=c->rx_bytes=c->rx_offset=0;c->error=r;return r;}
void cp_screen_ip6_stop(CP_SCREEN_IP6*c){if(c)screen_ip6_retire(c,CP_SCREEN_DEAD,1);}
static uint32_t screen_ip6_current(CP_SCREEN_IP6*c){if(!c)return CP_SCREEN_INVALID;if(!c->active||!c->owned)return c->error?c->error:CP_SCREEN_DEAD;if(!c->lease||*c->lease!=c->generation)return screen_ip6_retire(c,CP_SCREEN_STALE,0);return 0;}
static int screen_ip6_overlap(const void*a,uint32_t an,const void*b,uint32_t bn){return (uintptr_t)a<(uintptr_t)b+bn&&(uintptr_t)b<(uintptr_t)a+an;}
uint32_t cp_screen_ip6_begin(CP_SCREEN_IP6*c,uint32_t epoch,uint32_t slot,const uint32_t*lease,const uint8_t*key,uint8_t*body,uint8_t*plain,uint32_t capacity){uint32_t r,state;int32_t error;if(!c||!epoch||slot>=4||!lease||!*lease||c->active||c->owned||c->lease)return CP_SCREEN_INVALID;
 if(!body||!plain||!key||capacity<16||capacity>CP_SCREEN_MAX||(uintptr_t)body>UINTPTR_MAX-capacity||(uintptr_t)plain>UINTPTR_MAX-capacity||screen_ip6_overlap(c,sizeof(*c),body,capacity)||screen_ip6_overlap(c,sizeof(*c),plain,capacity)||screen_ip6_overlap(c,sizeof(*c),lease,4)||screen_ip6_overlap(lease,4,body,capacity)||screen_ip6_overlap(lease,4,plain,capacity))return CP_SCREEN_INVALID;
 state=cp_ip6_tcp_state(slot,&error);if(state!=CP_TCP_CONNECTED&&state!=CP_TCP_EOF)return CP_SCREEN_WAIT;r=cp_screen_begin(&c->protocol,epoch,key,body,plain,capacity);if(r)return r;
 c->lease=lease;c->epoch=epoch;c->generation=*lease;c->slot=slot;c->active=c->owned=1;c->error=c->closing=c->deadline=c->rx_bytes=c->rx_offset=c->records=c->frames=c->configs=c->last_token=0;c->received=0;cp_crypto_wipe(c->rx,sizeof c->rx);return 0;
}
static uint32_t screen_ip6_close(CP_SCREEN_IP6*c,uint32_t now){uint32_t r;if(!c->closing){c->closing=1;c->deadline=now+10000;}if((int32_t)(now-c->deadline)>=0)return screen_ip6_retire(c,CP_SCREEN_TIMEOUT,1);r=cp_ip6_tcp_close(c->slot);if(r==CP_IP6_WAIT)return CP_SCREEN_WAIT;if(r)return screen_ip6_retire(c,CP_SCREEN_DEAD,1);return screen_ip6_retire(c,CP_SCREEN_CLOSED,0);}
static uint32_t screen_ip6_ready(CP_SCREEN_IP6*c){if(c->protocol.token!=c->last_token){c->last_token=c->protocol.token;c->records++;if(c->protocol.kind==CP_SCREEN_FRAME)c->frames++;else c->configs++;}return 0;}
uint32_t cp_screen_ip6_step(CP_SCREEN_IP6*c,uint32_t now){uint32_t pass,r,n,used,state;int32_t error;r=screen_ip6_current(c);if(r)return r;
 state=cp_ip6_tcp_state(c->slot,&error);if(state!=CP_TCP_CONNECTED&&state!=CP_TCP_EOF)return screen_ip6_retire(c,CP_SCREEN_DEAD,1);if(c->closing)return screen_ip6_close(c,now);
 r=cp_screen_tick(&c->protocol,now);if(r)return screen_ip6_retire(c,r,1);if(c->protocol.ready)return screen_ip6_ready(c);
 for(pass=0;pass<4;pass++){
  if(c->rx_offset<c->rx_bytes){r=cp_screen_feed(&c->protocol,c->epoch,c->rx+c->rx_offset,c->rx_bytes-c->rx_offset,&used,now);if(used>c->rx_bytes-c->rx_offset)return screen_ip6_retire(c,CP_SCREEN_INVALID,1);c->rx_offset+=used;if(c->rx_offset==c->rx_bytes){cp_crypto_wipe(c->rx,sizeof c->rx);c->rx_offset=c->rx_bytes=0;}if(r!=CP_SCREEN_OK&&r!=CP_SCREEN_WAIT)return screen_ip6_retire(c,r,1);if(c->protocol.ready)return screen_ip6_ready(c);if(!used)return CP_SCREEN_WAIT;continue;}
  r=cp_ip6_tcp_read(c->slot,c->rx,sizeof c->rx,&n);if((r!=CP_IP6_OK&&r!=CP_IP6_WAIT)||n>sizeof c->rx)return screen_ip6_retire(c,CP_SCREEN_DEAD,1);if(n){c->rx_bytes=n;c->received+=n;continue;}
  state=cp_ip6_tcp_state(c->slot,&error);if(state==CP_TCP_EOF){r=cp_screen_eof(&c->protocol,c->epoch,now);if(r==CP_SCREEN_CLOSED)return screen_ip6_close(c,now);if(r!=CP_SCREEN_WAIT)return screen_ip6_retire(c,r,1);return CP_SCREEN_WAIT;}
  if(state!=CP_TCP_CONNECTED)return screen_ip6_retire(c,CP_SCREEN_DEAD,1);return CP_SCREEN_WAIT;
 }return CP_SCREEN_WAIT;
}
uint32_t cp_screen_ip6_output(CP_SCREEN_IP6*c,const uint8_t**p,uint32_t*n,uint32_t*token,uint32_t now){uint32_t r;if(p)*p=0;if(n)*n=0;if(token)*token=0;r=screen_ip6_current(c);if(r)return r;r=cp_screen_output(&c->protocol,c->epoch,p,n,token,now);if(r!=CP_SCREEN_OK&&r!=CP_SCREEN_WAIT&&r!=CP_SCREEN_INVALID&&r!=CP_SCREEN_STALE)return screen_ip6_retire(c,r,1);return r;}
uint32_t cp_screen_ip6_consume(CP_SCREEN_IP6*c,uint32_t token,uint32_t now){uint32_t r=screen_ip6_current(c);if(r)return r;r=cp_screen_consume(&c->protocol,c->epoch,token,now);if(r!=CP_SCREEN_OK&&r!=CP_SCREEN_STALE)return screen_ip6_retire(c,r,1);return r;}
