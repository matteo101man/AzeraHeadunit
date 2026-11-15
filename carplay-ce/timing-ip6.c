/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "timing-ip6.h"
static void tip_zero(void*p,uint32_t n){volatile uint8_t*b=p;while(n--)*b++=0;}
static uint32_t tip_same(const uint8_t*a,const uint8_t*b){uint32_t i,d=0;for(i=0;i<16;i++)d|=a[i]^b[i];return !d;}
static uint32_t tip_current(const CP_TIMING_IP6*c){return c->config.lease&&*c->config.lease==c->generation;}
void cp_timing_ip6_stop(CP_TIMING_IP6*c){if(!c)return;if(c->owned&&tip_current(c))cp_ip6_udp_close(c->config.slot);cp_timing_stop(&c->clock);tip_zero(&c->config,sizeof c->config);tip_zero(c->rx,sizeof c->rx);tip_zero(c->tx,sizeof c->tx);c->epoch=c->generation=c->active=c->owned=c->committed=c->deadline=c->next_request=c->queued=c->queued_at=c->queued_port=c->queued_request=0;}
static uint32_t tip_fail(CP_TIMING_IP6*c,uint32_t r){cp_timing_ip6_stop(c);c->error=r;return r;}
uint32_t cp_timing_ip6_begin(CP_TIMING_IP6*c,uint32_t epoch,const CP_TIMING_IP6_CONFIG*cfg,uint32_t now,uint64_t ntp){uint32_t i,nonzero=0,r;
 if(!c||!epoch||!cfg||!cfg->lease||!*cfg->lease||cfg->slot>=4||!cfg->local_port||cfg->local_port>65535||cfg->peer_port>65535||cfg->peer[0]==255||c->active||c->owned||c->config.lease)return CP_TIME_INVALID;
 if((uintptr_t)cfg->lease>UINTPTR_MAX-4||((uintptr_t)cfg->lease<(uintptr_t)c+sizeof(*c)&&(uintptr_t)c<(uintptr_t)cfg->lease+4)||((uintptr_t)cfg<(uintptr_t)c+sizeof(*c)&&(uintptr_t)c<(uintptr_t)cfg+sizeof(*cfg)))return CP_TIME_INVALID;
 for(i=0;i<16;i++)nonzero|=cfg->peer[i];if(!nonzero)return CP_TIME_INVALID;
 r=cp_ip6_udp_open(cfg->slot,(uint16_t)cfg->local_port);if(r)return r==CP_IP6_WAIT?CP_TIME_WAIT:CP_TIME_DEAD;
 tip_zero(c,sizeof(*c));c->config=*cfg;c->generation=*cfg->lease;c->epoch=epoch;c->active=c->owned=1;c->deadline=now+10000;
 r=cp_timing_begin(&c->clock,epoch,now,ntp);if(r)return tip_fail(c,r);return 0;
}
uint32_t cp_timing_ip6_commit(CP_TIMING_IP6*c,uint32_t epoch,uint32_t now){if(!c||!c->active)return CP_TIME_DEAD;if(!tip_current(c))return tip_fail(c,CP_TIME_STALE);if(c->epoch!=epoch||!epoch||c->committed)return CP_TIME_STALE;if((int32_t)(now-c->deadline)>=0)return tip_fail(c,CP_TIME_STALE);c->committed=1;c->deadline=0;c->next_request=now;return 0;}
static uint32_t tip_send(CP_TIMING_IP6*c,uint32_t now){uint32_t r;if(now-c->queued_at>=1000){tip_zero(c->tx,32);c->queued=c->queued_request=c->queued_port=c->queued_at=0;c->expired++;return CP_TIME_WAIT;}
 r=cp_ip6_udp_send(c->config.slot,c->config.peer,(uint16_t)c->queued_port,c->tx,32);if(r==CP_IP6_WAIT)return CP_TIME_WAIT;if(r)return tip_fail(c,CP_TIME_DEAD);c->sent++;if(c->queued_request){c->requests++;c->next_request=now+1000;}else c->replies++;tip_zero(c->tx,32);c->queued=c->queued_request=c->queued_at=c->queued_port=0;return 0;
}
uint32_t cp_timing_ip6_step(CP_TIMING_IP6*c,uint32_t now){uint32_t r,n=0;uint64_t ntp;uint8_t peer[16];uint16_t port=0;
 if(!c||!c->active)return c&&c->error?c->error:CP_TIME_DEAD;if(!tip_current(c))return tip_fail(c,CP_TIME_STALE);
 r=cp_timing_now(&c->clock,c->epoch,now,&ntp);if(r)return tip_fail(c,r);
 if(!c->committed){if((int32_t)(now-c->deadline)>=0)return tip_fail(c,CP_TIME_STALE);return CP_TIME_WAIT;}
 if(c->queued)return tip_send(c,now);
 r=cp_ip6_udp_read(c->config.slot,c->rx,sizeof c->rx,&n,peer,&port);if(r!=CP_IP6_OK&&r!=CP_IP6_WAIT)return tip_fail(c,CP_TIME_DEAD);
 if(!r){c->received++;if(!tip_same(peer,c->config.peer)||!port||(c->config.peer_port&&port!=c->config.peer_port)){c->dropped++;tip_zero(c->rx,sizeof c->rx);return CP_TIME_WAIT;}
  r=cp_timing_packet(&c->clock,c->epoch,now,c->rx,n,c->tx,&n);tip_zero(c->rx,sizeof c->rx);
  if(r){c->dropped++;return CP_TIME_WAIT;}if(n){c->queued=1;c->queued_at=now;c->queued_port=port;c->queued_request=0;return tip_send(c,now);}
 }
 if(c->config.peer_port&&(int32_t)(now-c->next_request)>=0){r=cp_timing_request(&c->clock,c->epoch,now,c->tx);if(r==CP_TIME_WAIT)return r;if(r)return tip_fail(c,r);c->queued=c->queued_request=1;c->queued_at=now;c->queued_port=c->config.peer_port;return tip_send(c,now);}
 return CP_TIME_WAIT;
}
