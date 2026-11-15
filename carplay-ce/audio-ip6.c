/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio-ip6.h"
static uint32_t aip_same(const uint8_t*a,const uint8_t*b){uint32_t i,d=0;for(i=0;i<16;i++)d|=a[i]^b[i];return !d;}
static uint32_t aip_current(const CP_AUDIO_IP6*c){return c->config.lease&&*c->config.lease==c->generation;}
static uint32_t aip_input(const CP_AUDIO_IP6*c){return c->config.input_lease&&c->input_generation&&*c->config.input_lease==c->input_generation;}
static uint32_t aip_span(const void*p,uint32_t n){return p&&(uintptr_t)p<=UINTPTR_MAX-n;}
static uint32_t aip_overlap(const void*a,uint32_t an,const void*b,uint32_t bn){return (uintptr_t)a<(uintptr_t)b+bn&&(uintptr_t)b<(uintptr_t)a+an;}
static uint32_t aip_external(const CP_AUDIO_IP6*c,const void*p,uint32_t n){return aip_span(p,n)&&!aip_overlap(p,n,c,sizeof(*c))&&!aip_overlap(p,n,c->stream.plain,c->stream.capacity);}
static void aip_tx_clear(CP_AUDIO_IP6*c){cp_crypto_wipe(c->tx,sizeof c->tx);c->queued=c->queued_at=c->queued_bytes=0;}
uint32_t cp_audio_ip6_stop(CP_AUDIO_IP6*c){uint32_t r;if(!c)return CP_AUDIO_INVALID;
 c->active=c->committed=c->recorded=0;c->closing=1;cp_audio_stop(&c->stream);cp_crypto_wipe(c->rx,sizeof c->rx);aip_tx_clear(c);
 if(aip_current(c)){
  if(c->owned&1u){r=cp_ip6_udp_close(c->config.data_slot);if(r)return CP_AUDIO_WAIT;c->owned&=~1u;}
  if(c->owned&2u){r=cp_ip6_udp_close(c->config.control_slot);if(r)return CP_AUDIO_WAIT;c->owned&=~2u;}
 }
 cp_crypto_wipe(&c->config,sizeof c->config);c->owned=c->closing=c->epoch=c->generation=c->input_generation=c->deadline=0;return CP_AUDIO_CLOSED;
}
static uint32_t aip_fail(CP_AUDIO_IP6*c,uint32_t r){c->error=r;cp_audio_ip6_stop(c);return r;}
static uint32_t aip_live(CP_AUDIO_IP6*c,uint32_t epoch){if(!c||!c->active)return CP_AUDIO_CLOSED;if(!aip_current(c))return aip_fail(c,CP_AUDIO_STALE);return epoch&&epoch==c->epoch?0:CP_AUDIO_STALE;}
static uint32_t aip_pcm(const CP_AUDIO_IP6*c,uint32_t bytes,uint32_t samples){return samples&&bytes==samples*c->config.channels*2u&&samples<=c->config.rate/20u&&bytes<=CP_AUDIO_UDP_PCM&&(!c->config.frames||samples==c->config.frames);}
uint32_t cp_audio_ip6_begin(CP_AUDIO_IP6*c,uint32_t epoch,const CP_AUDIO_IP6_CONFIG*cfg,const uint8_t*keys,uint8_t*plain,uint32_t capacity,uint32_t now){uint32_t i,r,nonzero=0;
 if(!c||!cfg||!epoch||c->active||c->owned||c->closing||c->config.lease||!aip_span(cfg,sizeof(*cfg))||!aip_span(cfg->lease,4)||!*cfg->lease||cfg->data_slot>=4||cfg->control_slot>=4||cfg->data_slot==cfg->control_slot||!cfg->data_port||cfg->data_port>65535||!cfg->control_port||cfg->control_port>65535||cfg->data_port==cfg->control_port||cfg->phone_port>65535||cfg->peer_data_port>65535||cfg->payload_type<100||cfg->payload_type>102||cfg->peer[0]==255||!capacity||capacity>CP_AUDIO_UDP_PCM||!aip_span(plain,capacity)||!aip_span(keys,64))return CP_AUDIO_INVALID;
 if((cfg->rate!=16000&&cfg->rate!=24000&&cfg->rate!=44100&&cfg->rate!=48000)||(cfg->channels!=1&&cfg->channels!=2)||cfg->frames>cfg->rate/20||cfg->frames>capacity/(2*cfg->channels))return CP_AUDIO_INVALID;
 if(cfg->input_lease&&(!aip_span(cfg->input_lease,4)||cfg->input_lease==cfg->lease))return CP_AUDIO_INVALID;
 if(cfg->phone_port&&cfg->payload_type!=100)return CP_AUDIO_INVALID;
 if(aip_overlap(c,sizeof(*c),cfg,sizeof(*cfg))||aip_overlap(c,sizeof(*c),plain,capacity)||aip_overlap(c,sizeof(*c),keys,64)||aip_overlap(c,sizeof(*c),cfg->lease,4)||aip_overlap(plain,capacity,keys,64)||aip_overlap(plain,capacity,cfg->lease,4)||aip_overlap(plain,capacity,cfg,sizeof(*cfg)))return CP_AUDIO_INVALID;
 if(cfg->input_lease&&(aip_overlap(c,sizeof(*c),cfg->input_lease,4)||aip_overlap(plain,capacity,cfg->input_lease,4)))return CP_AUDIO_INVALID;
 for(i=0;i<16;i++)nonzero|=cfg->peer[i];if(!nonzero)return CP_AUDIO_INVALID;
 r=cp_audio_begin(&c->stream,epoch,keys,cfg->payload_type,plain,capacity);if(r)return r;
 c->config=*cfg;c->epoch=epoch;c->generation=*cfg->lease;c->input_generation=cfg->input_lease?*cfg->input_lease:0;c->deadline=now+10000;c->error=0;
 c->received=c->dropped=c->controls=c->sent=c->expired=0;
 r=cp_ip6_udp_open(cfg->data_slot,(uint16_t)cfg->data_port);if(r)return aip_fail(c,r==CP_IP6_WAIT?CP_AUDIO_WAIT:CP_AUDIO_INVALID);c->owned=1;
 r=cp_ip6_udp_open(cfg->control_slot,(uint16_t)cfg->control_port);if(r)return aip_fail(c,r==CP_IP6_WAIT?CP_AUDIO_WAIT:CP_AUDIO_INVALID);c->owned|=2u;c->active=1;return 0;
}
uint32_t cp_audio_ip6_commit(CP_AUDIO_IP6*c,uint32_t epoch,uint32_t now){uint32_t r=aip_live(c,epoch);if(r)return r;if(c->committed)return CP_AUDIO_STALE;if((int32_t)(now-c->deadline)>=0)return aip_fail(c,CP_AUDIO_TIMEOUT);c->committed=1;return 0;}
static uint32_t aip_read(CP_AUDIO_IP6*c,uint32_t slot,uint32_t*bytes,uint8_t*peer,uint16_t*port){uint32_t r=cp_ip6_udp_read(slot,c->rx,sizeof c->rx,bytes,peer,port);return r==CP_IP6_OK?0:r==CP_IP6_WAIT?CP_AUDIO_WAIT:aip_fail(c,CP_AUDIO_INVALID);}
uint32_t cp_audio_ip6_record(CP_AUDIO_IP6*c,uint32_t epoch,uint32_t now){uint32_t r,n,i;uint8_t peer[16];uint16_t port;
 r=aip_live(c,epoch);if(r)return r;if(!c->committed||c->recorded)return CP_AUDIO_STALE;if((int32_t)(now-c->deadline)>=0)return aip_fail(c,CP_AUDIO_TIMEOUT);
 /* Each backend slot has one bounded datagram. Drop anything predating RECORD. */
 for(i=0;i<2;i++){r=aip_read(c,i?c->config.control_slot:c->config.data_slot,&n,peer,&port);cp_crypto_wipe(c->rx,sizeof c->rx);if(r!=0&&r!=CP_AUDIO_WAIT)return r;}
 c->recorded=1;c->deadline=0;return 0;
}
static uint32_t aip_send(CP_AUDIO_IP6*c,uint32_t now){uint32_t r;if(!c->queued)return 0;
 if(!aip_input(c)){aip_tx_clear(c);return CP_AUDIO_STALE;}
 if(now-c->queued_at>=CP_AUDIO_FRESH_MS){c->expired++;aip_tx_clear(c);return CP_AUDIO_TIMEOUT;}
 r=cp_ip6_udp_send(c->config.data_slot,c->config.peer,(uint16_t)c->config.phone_port,c->tx,c->queued_bytes);if(r==CP_IP6_WAIT)return CP_AUDIO_WAIT;if(r)return aip_fail(c,CP_AUDIO_INVALID);c->sent++;aip_tx_clear(c);return 0;
}
uint32_t cp_audio_ip6_step(CP_AUDIO_IP6*c,uint32_t now){uint32_t r,n;uint8_t peer[16];uint16_t port;
 if(c&&c->closing)return cp_audio_ip6_stop(c);r=aip_live(c,c?c->epoch:0);if(r)return r;
 if(!c->recorded){if((int32_t)(now-c->deadline)>=0)return aip_fail(c,CP_AUDIO_TIMEOUT);return CP_AUDIO_WAIT;}
 r=cp_audio_tick(&c->stream,now);if(r==CP_AUDIO_TIMEOUT)c->expired++;else if(r)return aip_fail(c,r);
 r=aip_send(c,now);if(!c->active)return r;
 r=aip_read(c,c->config.control_slot,&n,peer,&port);if(r!=0&&r!=CP_AUDIO_WAIT)return r;
 if(!r){if(port&&aip_same(peer,c->config.peer))c->controls++;else c->dropped++;}cp_crypto_wipe(c->rx,sizeof c->rx);
 r=aip_read(c,c->config.data_slot,&n,peer,&port);if(r==CP_AUDIO_WAIT)return c->stream.ready?0:CP_AUDIO_WAIT;if(r)return r;c->received++;
 if(!port||!aip_same(peer,c->config.peer)||(c->config.peer_data_port&&port!=c->config.peer_data_port)||c->stream.ready){c->dropped++;cp_crypto_wipe(c->rx,sizeof c->rx);return c->stream.ready?0:CP_AUDIO_WAIT;}
 r=cp_audio_receive(&c->stream,c->epoch,c->rx,n,now);cp_crypto_wipe(c->rx,sizeof c->rx);
 if(r==CP_AUDIO_AUTH||r==CP_AUDIO_REPLAY||r==CP_AUDIO_INVALID){c->dropped++;return CP_AUDIO_WAIT;}if(r)return aip_fail(c,r);
 if(!aip_pcm(c,c->stream.bytes,c->stream.bytes/(2*c->config.channels))){cp_audio_consume(&c->stream,c->epoch,c->stream.token,now);c->dropped++;return CP_AUDIO_WAIT;}return 0;
}
uint32_t cp_audio_ip6_output(CP_AUDIO_IP6*c,uint32_t epoch,const uint8_t**p,uint32_t*n,uint32_t*t,uint32_t now){uint32_t r;if(!c||!aip_external(c,p,sizeof(*p))||!aip_external(c,n,4)||!aip_external(c,t,4)||aip_overlap(p,sizeof(*p),n,4)||aip_overlap(p,sizeof(*p),t,4)||aip_overlap(n,4,t,4))return CP_AUDIO_INVALID;*p=0;*n=*t=0;r=aip_live(c,epoch);if(r)return r;if(!c->recorded)return CP_AUDIO_WAIT;return cp_audio_output(&c->stream,epoch,p,n,t,now);}
uint32_t cp_audio_ip6_consume(CP_AUDIO_IP6*c,uint32_t epoch,uint32_t token,uint32_t now){uint32_t r=aip_live(c,epoch);if(r)return r;if(!c->recorded)return CP_AUDIO_STALE;return cp_audio_consume(&c->stream,epoch,token,now);}
uint32_t cp_audio_ip6_send(CP_AUDIO_IP6*c,uint32_t epoch,const uint8_t*pcm,uint32_t bytes,uint32_t samples,uint32_t now){uint32_t r=aip_live(c,epoch);if(r)return r;if(!c->recorded||!c->config.phone_port||!aip_input(c)){aip_tx_clear(c);return CP_AUDIO_STALE;}
 if(c->queued)return CP_AUDIO_WAIT;if(!aip_pcm(c,bytes,samples)||!aip_external(c,pcm,bytes))return CP_AUDIO_INVALID;
 r=cp_audio_seal(&c->stream,epoch,c->tx,sizeof c->tx,&c->queued_bytes,pcm,bytes,samples);if(r)return r;c->queued=1;c->queued_at=now;return aip_send(c,now);
}
