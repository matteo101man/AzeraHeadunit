/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "screen-setup.h"
static uint32_t setup_same(const uint8_t*a,const uint8_t*b,uint32_t n){uint32_t i,diff=0;for(i=0;i<n;i++)diff|=a[i]^b[i];return !diff;}
static uint32_t setup_current(CP_SCREEN_SETUP*c){return c->config.lease&&*c->config.lease==c->generation;}
static uint32_t setup_release(CP_SCREEN_SETUP*c){uint32_t r;
 /* Retire the consumer/key before retrying any listener cleanup. */
 cp_screen_ip6_stop(&c->stream);cp_crypto_wipe(c->key,32);cp_bpv_stop(&c->parser);cp_screen_ids_stop(&c->ids);c->committed=c->started=0;
 if(setup_current(c)){
  if(c->opened){r=cp_ip6_tcp_unlisten(c->config.listener);if(r)return CP_SCREEN_WAIT;c->opened=0;}
  if(c->prepared)cp_ip6_tcp_abort(c->config.slot);
 }c->opened=c->prepared=c->closing=c->token=c->deadline=0;cp_crypto_wipe(c->peer,16);
 if(c->final){c->bound=0;c->control=0;c->config.lease=0;c->config.body=c->config.plain=0;c->config.capacity=0;}return CP_SCREEN_CLOSED;
}
void cp_screen_setup_stop(CP_SCREEN_SETUP*c){if(!c)return;c->bound=0;c->control=0;c->final=c->closing=1;setup_release(c);}
static void setup_stop_callback(void*user){cp_screen_setup_stop(user);}
static uint32_t setup_prepare(void*user,uint32_t epoch,const uint8_t*body,uint32_t bytes,uint32_t now,const uint8_t**reply,uint32_t*reply_bytes,uint32_t*cookie){CP_SCREEN_SETUP*c=user;CP_SCREEN_OFFER offer;CP_BP_ENTRY fields[2],root_entry;CP_BP_VALUE stream,array,root;uint16_t peer_port;uint32_t r;
 *reply=0;*reply_bytes=*cookie=0;if(!c||!c->bound||!c->control||c->epoch!=epoch||!setup_current(c)||c->closing||c->prepared||c->next_token==0xffffffffu)return 500;
 if(!c->ids.active&&cp_screen_ids_begin(&c->ids,c->control,epoch))return 470;
 r=cp_screen_ids_prepare(&c->ids,&c->parser,body,bytes,&offer,c->key);if(r)return r==CP_SCREEN_INVALID?400:r==CP_SCREEN_AUTH?470:500;
 if(cp_ip6_tcp_peer(c->config.control_slot,c->peer,&peer_port)){cp_crypto_wipe(c->key,32);return 500;}
 r=cp_ip6_tcp_listen(c->config.listener,(uint16_t)c->config.port,c->config.slot);if(r){cp_crypto_wipe(c->key,32);cp_crypto_wipe(c->peer,16);return 500;}c->opened=c->prepared=1;c->committed=c->started=0;c->token=++c->next_token;c->deadline=now+10000;c->error=0;
 fields[0]=(CP_BP_ENTRY){(const uint8_t*)"type",4,{CP_BP_UINT,0,110,0}};fields[1]=(CP_BP_ENTRY){(const uint8_t*)"dataPort",8,{CP_BP_UINT,0,c->config.port,0}};
 stream=(CP_BP_VALUE){CP_BP_DICT,2,0,fields};array=(CP_BP_VALUE){CP_BP_ARRAY,1,0,&stream};root_entry=(CP_BP_ENTRY){(const uint8_t*)"streams",7,array};root=(CP_BP_VALUE){CP_BP_DICT,1,0,&root_entry};
 r=cp_bplist_encode(&c->control->info_build,&root);if(r){c->closing=1;setup_release(c);return 500;}*reply=c->control->info_build.data;*reply_bytes=c->control->info_build.bytes;*cookie=c->token;return 200;
}
static uint32_t setup_commit(void*user,uint32_t epoch,uint32_t cookie,uint32_t now){CP_SCREEN_SETUP*c=user;if(!c||!c->bound||!c->control||!setup_current(c)||c->epoch!=epoch||!c->prepared||c->closing||c->committed||!cookie||cookie!=c->token||(int32_t)(now-c->deadline)>=0)return CP_SCREEN_STALE;c->committed=1;c->deadline=0;return 0;}
static uint32_t setup_teardown(void*user,uint32_t epoch,const uint8_t*body,uint32_t bytes,uint32_t now){CP_SCREEN_SETUP*c=user;uint32_t array,id,type,r=0;uint64_t value;(void)now;if(!c||!c->bound||!c->control||c->epoch!=epoch||!setup_current(c))return 500;
 if(bytes){r=cp_bpv_open(&c->parser,body,bytes);if(r)return 400;if(c->parser.nodes[c->parser.root].type!=CP_BP_DICT)r=1;else{r=cp_bpv_find(&c->parser,c->parser.root,"streams",&array);if(r==CP_BPV_MISSING)r=0;else if(!r){if(c->parser.nodes[array].type!=CP_BP_ARRAY||c->parser.nodes[array].count>1)r=1;else if(c->parser.nodes[array].count)r=cp_bpv_item(&c->parser,array,0,&id)||cp_bpv_find(&c->parser,id,"type",&type)||cp_bpv_uint(&c->parser,type,&value)||value!=110;}}cp_bpv_stop(&c->parser);if(r)return 400;}
 c->closing=1;c->final=0;return setup_release(c)==CP_SCREEN_CLOSED?200:500;
}
static const CP_CHANNEL_MEDIA setup_ops={setup_prepare,setup_commit,setup_teardown,setup_stop_callback};
static uint32_t setup_overlap(const void*a,uint32_t an,const void*b,uint32_t bn){return (uintptr_t)a<(uintptr_t)b+bn&&(uintptr_t)b<(uintptr_t)a+an;}
uint32_t cp_screen_setup_attach(CP_SCREEN_SETUP*c,CP_CONTROL_CHANNEL*control,uint32_t epoch,const CP_SCREEN_SETUP_CONFIG*cfg,const CP_CHANNEL_MEDIA**ops){if(ops)*ops=0;if(!ops||!c||!control||!epoch||control->epoch!=epoch||!control->active||control->media||control->stream.bytes||control->response.bytes||control->pair.epoch||control->setup.epoch||control->encrypted||control->input_closed||!cfg||!cfg->lease||!*cfg->lease||cfg->listener>=2||cfg->slot>=4||cfg->control_slot>=4||cfg->slot==cfg->control_slot||!cfg->port||cfg->port>65535||!cfg->body||!cfg->plain||cfg->capacity<16||cfg->capacity>CP_SCREEN_MAX||c->bound||c->opened||c->prepared||c->closing||c->control||c->config.lease||c->stream.active||c->stream.owned)return CP_SCREEN_INVALID;
 if((uintptr_t)cfg->body>UINTPTR_MAX-cfg->capacity||(uintptr_t)cfg->plain>UINTPTR_MAX-cfg->capacity||setup_overlap(cfg->body,cfg->capacity,cfg->plain,cfg->capacity)||setup_overlap(c,sizeof(*c),cfg->body,cfg->capacity)||setup_overlap(c,sizeof(*c),cfg->plain,cfg->capacity)||setup_overlap(control,sizeof(*control),cfg->body,cfg->capacity)||setup_overlap(control,sizeof(*control),cfg->plain,cfg->capacity)||setup_overlap(cfg->lease,4,cfg->body,cfg->capacity)||setup_overlap(cfg->lease,4,cfg->plain,cfg->capacity)||setup_overlap(c,sizeof(*c),cfg->lease,4)||setup_overlap(control,sizeof(*control),cfg->lease,4))return CP_SCREEN_INVALID;
 c->control=control;c->config=*cfg;c->epoch=epoch;c->generation=*cfg->lease;c->bound=1;c->final=c->error=0;*ops=&setup_ops;return 0;
}
uint32_t cp_screen_setup_bind(CP_SCREEN_SETUP*c,CP_CONTROL_CHANNEL*control,uint32_t epoch,const CP_SCREEN_SETUP_CONFIG*cfg){const CP_CHANNEL_MEDIA*ops;uint32_t r=cp_screen_setup_attach(c,control,epoch,cfg,&ops);if(r)return r;r=cp_channel_media_bind(control,ops,c);if(r){cp_screen_setup_stop(c);return CP_SCREEN_INVALID;}return 0;}
static uint32_t setup_failed(CP_SCREEN_SETUP*c,uint32_t error){c->error=error;c->closing=1;c->final=0;setup_release(c);return error;}
uint32_t cp_screen_setup_step(CP_SCREEN_SETUP*c,uint32_t now){uint32_t state,r;int32_t error;uint8_t peer[16];uint16_t port;if(!c)return CP_SCREEN_INVALID;if(c->closing)return setup_release(c);if(!c->bound||!c->control)return CP_SCREEN_DEAD;
 if(!setup_current(c)||!c->control->active||c->control->epoch!=c->epoch){cp_screen_setup_stop(c);return CP_SCREEN_STALE;}if(!c->prepared)return CP_SCREEN_WAIT;
 if(!c->committed){if((int32_t)(now-c->deadline)>=0)return setup_failed(c,CP_SCREEN_TIMEOUT);return CP_SCREEN_WAIT;}
 if(!c->started){state=cp_ip6_tcp_state(c->config.slot,&error);if(state==CP_TCP_LISTENING)return CP_SCREEN_WAIT;if(state!=CP_TCP_CONNECTED&&state!=CP_TCP_EOF)return setup_failed(c,CP_SCREEN_DEAD);
  if(cp_ip6_tcp_peer(c->config.slot,peer,&port)||!setup_same(c->peer,peer,16))return setup_failed(c,CP_SCREEN_AUTH);
  /* One accepted connection per derived key. Never rearm that key on EOF. */
  if(c->opened){r=cp_ip6_tcp_unlisten(c->config.listener);if(r)return CP_SCREEN_WAIT;c->opened=0;}
  r=cp_screen_ip6_begin(&c->stream,c->epoch,c->config.slot,c->config.lease,c->key,c->config.body,c->config.plain,c->config.capacity);if(r)return setup_failed(c,r);c->started=1;cp_crypto_wipe(c->key,32);
 }r=cp_screen_ip6_step(&c->stream,now);if(r==CP_SCREEN_OK||r==CP_SCREEN_WAIT)return r;return setup_failed(c,r);
}
static uint32_t setup_view_current(CP_SCREEN_SETUP*c){return c&&c->bound&&c->control&&c->control->active&&c->control->epoch==c->epoch&&setup_current(c);}
uint32_t cp_screen_setup_output(CP_SCREEN_SETUP*c,const uint8_t**p,uint32_t*n,uint32_t*t,uint32_t now){uint32_t r;if(p)*p=0;if(n)*n=0;if(t)*t=0;if(!setup_view_current(c)){if(c&&c->bound)cp_screen_setup_stop(c);return CP_SCREEN_STALE;}if(!c->committed||!c->started||c->closing)return CP_SCREEN_WAIT;r=cp_screen_ip6_output(&c->stream,p,n,t,now);if(r!=CP_SCREEN_OK&&r!=CP_SCREEN_WAIT&&r!=CP_SCREEN_STALE&&r!=CP_SCREEN_INVALID)return setup_failed(c,r);return r;}
uint32_t cp_screen_setup_consume(CP_SCREEN_SETUP*c,uint32_t token,uint32_t now){uint32_t r;if(!setup_view_current(c)){if(c&&c->bound)cp_screen_setup_stop(c);return CP_SCREEN_STALE;}if(!c->committed||!c->started||c->closing)return CP_SCREEN_STALE;r=cp_screen_ip6_consume(&c->stream,token,now);if(r!=CP_SCREEN_OK&&r!=CP_SCREEN_STALE)return setup_failed(c,r);return r;}
