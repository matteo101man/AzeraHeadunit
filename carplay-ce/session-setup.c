/* SPDX-License-Identifier: GPL-3.0-or-later
 * Initial SETUP shape follows LIVI stack/setup.rs by Lasse Heitgres. */
#include "session-setup.h"
static uint32_t session_same(const uint8_t*a,const uint8_t*b,uint32_t n){uint32_t i,d=0;for(i=0;i<n;i++)d|=a[i]^b[i];return !d;}
static uint32_t session_current(const CP_SESSION_SETUP*c){return c->config.screen.lease&&*c->config.screen.lease==c->generation;}
static uint32_t session_clean(CP_SESSION_SETUP*c){if(c->screen.closing)cp_screen_setup_step(&c->screen,0);if(c->event.closing)cp_event_ip6_step(&c->event,0);if(c->screen.closing||c->screen.opened||c->event.closing||c->event.opened)return CP_CHANNEL_WAIT;c->closing=0;c->config.screen.lease=0;c->config.event.lease=0;c->config.screen.body=c->config.screen.plain=0;c->config.screen.capacity=0;c->config.ntp=0;c->config.clock_user=0;c->screen_ops=0;return CP_CHANNEL_CLOSED;}
void cp_session_setup_stop(CP_SESSION_SETUP*c){if(!c)return;c->bound=0;c->control=0;c->closing=1;c->prepared=c->committed=c->token=c->kind=c->child_token=0;c->used&=1u;cp_screen_setup_stop(&c->screen);cp_timing_ip6_stop(&c->timing);cp_event_ip6_stop(&c->event);session_clean(c);}
static void session_stop_callback(void*user){cp_session_setup_stop(user);}
static uint32_t session_verified(const CP_SESSION_SETUP*c){CP_CONTROL_CHANNEL*p=c->control;return p&&p->active&&p->epoch==c->epoch&&p->encrypted&&!p->input_closed&&p->pair.epoch==c->epoch&&p->pair.state==CP_PV_CLAIMED&&p->cipher.active&&p->cipher.epoch==c->epoch;}
uint32_t cp_session_setup_recorded(const CP_SESSION_SETUP*c){return c&&c->bound&&!c->closing&&session_current(c)&&session_verified(c)&&c->committed&&c->timing.active&&c->timing.committed&&c->event.active&&c->event.committed&&(c->used&2u)!=0;}
static uint32_t session_initial(CP_SESSION_SETUP*c,const uint8_t*p,uint32_t n,uint32_t now,const uint8_t**reply,uint32_t*bytes){CP_BP_VIEW*v=&c->screen.parser;uint32_t r,id,unused,peer_port=0;uint64_t value;uint8_t text[8],fingerprint[64],peer[16];uint16_t source;CP_TIMING_IP6_CONFIG cfg;CP_BP_ENTRY fields[3];CP_BP_VALUE root;
 r=cp_bpv_open(v,p,n);if(r)return 400;if(v->nodes[v->root].type!=CP_BP_DICT){cp_bpv_stop(v);return 400;}
 r=cp_bpv_find(v,v->root,"timingPort",&id);if(!r){if(cp_bpv_uint(v,id,&value)||value>65535){cp_bpv_stop(v);return 400;}peer_port=(uint32_t)value;}else if(r!=CP_BPV_MISSING){cp_bpv_stop(v);return 400;}
 r=cp_bpv_find(v,v->root,"timingProtocol",&id);if(!r){if(cp_bpv_ascii(v,id,text,sizeof text,&unused)||unused!=3||text[0]!='N'||text[1]!='T'||text[2]!='P'){cp_bpv_stop(v);return 400;}}else if(r!=CP_BPV_MISSING){cp_bpv_stop(v);return 400;}
 r=cp_bpv_find(v,v->root,"keepAliveLowPower",&id);if(!r&&v->nodes[id].type!=CP_BP_BOOL){cp_bpv_stop(v);return 400;}if(!r&&v->nodes[id].number){cp_bpv_stop(v);return 500;}if(r&&r!=CP_BPV_MISSING){cp_bpv_stop(v);return 400;}cp_bpv_stop(v);
 if(cp_crypto_sha512(fingerprint,c->control->pair.shared,32))return 500;r=session_same(fingerprint,c->fingerprint,64);if(c->used&&r){cp_crypto_wipe(fingerprint,64);return 500;}{uint32_t i;for(i=0;i<64;i++)c->fingerprint[i]=fingerprint[i];}cp_crypto_wipe(fingerprint,64);c->used=1;
 if(cp_ip6_tcp_peer(c->config.event.control_slot,peer,&source))return 500;
 cfg=(CP_TIMING_IP6_CONFIG){c->config.timing_slot,c->config.timing_port,peer_port,c->config.screen.lease,{0}};{uint32_t i;for(i=0;i<16;i++)cfg.peer[i]=peer[i];}
 r=cp_timing_ip6_begin(&c->timing,c->epoch,&cfg,now,c->config.ntp(c->config.clock_user,now));if(r)return 500;
 r=cp_event_ip6_prepare(&c->event,c->control,c->epoch,&c->config.event,now);if(r){cp_timing_ip6_stop(&c->timing);return 500;}
 fields[0]=(CP_BP_ENTRY){(const uint8_t*)"timingPort",10,{CP_BP_UINT,0,c->config.timing_port,0}};fields[1]=(CP_BP_ENTRY){(const uint8_t*)"eventPort",9,{CP_BP_UINT,0,c->config.event.port,0}};fields[2]=(CP_BP_ENTRY){(const uint8_t*)"enabledFeatures",15,{CP_BP_ARRAY,0,0,0}};root=(CP_BP_VALUE){CP_BP_DICT,3,0,fields};
 r=cp_bplist_encode(&c->control->info_build,&root);if(r){cp_timing_ip6_stop(&c->timing);cp_event_ip6_stop(&c->event);return 500;}*reply=c->control->info_build.data;*bytes=c->control->info_build.bytes;return 200;
}
static uint32_t session_prepare(void*user,uint32_t epoch,const uint8_t*p,uint32_t n,uint32_t now,const uint8_t**reply,uint32_t*bytes,uint32_t*cookie){CP_SESSION_SETUP*c=user;uint32_t id,r,kind;CP_BP_VIEW*v;
 *reply=0;*bytes=*cookie=0;if(!c||!c->bound||!session_current(c)||c->epoch!=epoch||c->closing||c->prepared||c->next_token==0xffffffffu)return 500;if(!session_verified(c))return 470;
 v=&c->screen.parser;r=cp_bpv_open(v,p,n);if(r)return 400;if(v->nodes[v->root].type!=CP_BP_DICT){cp_bpv_stop(v);return 400;}r=cp_bpv_find(v,v->root,"streams",&id);kind=r==CP_BPV_MISSING?1:2;cp_bpv_stop(v);if(r&&r!=CP_BPV_MISSING)return 400;
 if(kind==1){if(c->committed||c->event.closing)return 500;r=session_initial(c,p,n,now,reply,bytes);}else{if(!c->committed)return 400;r=c->screen_ops->prepare(&c->screen,epoch,p,n,now,reply,bytes,&c->child_token);}
 if(r!=200)return r;c->kind=kind;c->prepared=1;c->token=++c->next_token;*cookie=c->token;return 200;
}
static uint32_t session_record_prepare(void*user,uint32_t epoch,const uint8_t*p,uint32_t n,uint32_t now,const uint8_t**reply,uint32_t*bytes,uint32_t*cookie){CP_SESSION_SETUP*c=user;(void)p;(void)now;*reply=0;*bytes=*cookie=0;
 if(!c||!c->bound||!session_current(c)||c->epoch!=epoch||c->closing||c->prepared||c->next_token==0xffffffffu)return 500;if(!session_verified(c))return 470;if(n)return 400;
 if(!c->committed||!c->timing.active||!c->timing.committed||!c->event.active||!c->event.committed)return 500;
 c->prepared=1;c->kind=3;c->token=++c->next_token;*cookie=c->token;return 200;
}
static uint32_t session_commit(void*user,uint32_t epoch,uint32_t token,uint32_t now){CP_SESSION_SETUP*c=user;uint32_t r=0;if(!c||!c->bound||!session_current(c)||!session_verified(c)||c->epoch!=epoch||!c->prepared||token!=c->token||!token)return CP_CHANNEL_STALE;
 if(c->kind==1){r=cp_timing_ip6_commit(&c->timing,epoch,now);if(!r)r=cp_event_ip6_commit(&c->event,epoch,now);if(!r)c->committed=1;}else if(c->kind==3){if(!c->committed||!c->timing.active||!c->timing.committed||!c->event.active||!c->event.committed)return CP_CHANNEL_STALE;c->used|=2u;}else r=c->screen_ops->commit(&c->screen,epoch,c->child_token,now);
 if(r)return r;c->prepared=c->token=c->kind=c->child_token=0;return 0;
}
static uint32_t session_teardown(void*user,uint32_t epoch,const uint8_t*p,uint32_t n,uint32_t now){CP_SESSION_SETUP*c=user;uint32_t r=0,id;CP_BP_VIEW*v;if(!c||!c->bound||!session_current(c)||c->epoch!=epoch)return 500;
 if(n){v=&c->screen.parser;r=cp_bpv_open(v,p,n);if(r)return 400;if(v->nodes[v->root].type!=CP_BP_DICT){cp_bpv_stop(v);return 400;}r=cp_bpv_find(v,v->root,"streams",&id);cp_bpv_stop(v);if(!r)return c->screen_ops->teardown(&c->screen,epoch,p,n,now);if(r!=CP_BPV_MISSING)return 400;}
 /* Control still needs this router until its teardown reply has drained.
  * Withdraw all channels but retain the nonsecret one-use ledgers/config. */
 cp_screen_setup_stop(&c->screen);cp_timing_ip6_stop(&c->timing);cp_event_ip6_stop(&c->event);c->committed=0;c->used&=1u;return c->screen.closing||c->event.closing?500:200;
}
static const CP_CHANNEL_MEDIA session_ops={session_prepare,session_commit,session_teardown,session_stop_callback,session_record_prepare};
static uint32_t session_overlap(const void*a,uint32_t an,const void*b,uint32_t bn){return (uintptr_t)a<(uintptr_t)b+bn&&(uintptr_t)b<(uintptr_t)a+an;}
uint32_t cp_session_setup_bind(CP_SESSION_SETUP*c,CP_CONTROL_CHANNEL*control,uint32_t epoch,const CP_SESSION_SETUP_CONFIG*cfg){uint32_t r;const uint32_t*lease;if(!c||!control||!cfg||!cfg->ntp||!cfg->timing_port||cfg->timing_port>65535||cfg->timing_slot>=4||c->bound||c->closing||c->control||c->config.screen.lease)return CP_CHANNEL_INVALID;
 if(session_overlap(c,sizeof(*c),control,sizeof(*control))||session_overlap(c,sizeof(*c),cfg->screen.body,cfg->screen.capacity)||session_overlap(c,sizeof(*c),cfg->screen.plain,cfg->screen.capacity)||session_overlap(c,sizeof(*c),cfg->screen.lease,4)||session_overlap(c,sizeof(*c),cfg,sizeof(*cfg)))return CP_CHANNEL_INVALID;
 lease=cfg->screen.lease;if(!lease||lease!=cfg->event.lease||cfg->screen.control_slot!=cfg->event.control_slot||cfg->event.listener>=3||cfg->event.listener==cfg->screen.listener||cfg->event.slot>=4||cfg->event.slot==cfg->screen.slot||cfg->event.slot==cfg->event.control_slot||!cfg->event.port||cfg->event.port>65535||cfg->event.port==cfg->screen.port||c->event.active||c->event.opened||c->event.closing||c->timing.active||c->timing.owned)return CP_CHANNEL_INVALID;
 r=cp_screen_setup_attach(&c->screen,control,epoch,&cfg->screen,&c->screen_ops);if(r)return CP_CHANNEL_INVALID;r=cp_channel_media_bind(control,&session_ops,c);if(r){cp_screen_setup_stop(&c->screen);c->screen_ops=0;return r;}c->control=control;c->config=*cfg;c->epoch=epoch;c->generation=*lease;c->bound=1;c->prepared=c->committed=c->token=c->kind=c->child_token=c->error=0;return 0;
}
uint32_t cp_session_setup_step(CP_SESSION_SETUP*c,uint32_t now){uint32_t r;if(!c)return CP_CHANNEL_INVALID;if(c->closing)return session_clean(c);if(!c->bound||!c->control)return CP_CHANNEL_CLOSED;if(!session_current(c)||!c->control->active||c->control->epoch!=c->epoch){cp_session_setup_stop(c);return CP_CHANNEL_STALE;}
 if(c->timing.active){r=cp_timing_ip6_step(&c->timing,now);if(r!=CP_TIME_OK&&r!=CP_TIME_WAIT){c->error=r;cp_session_setup_stop(c);return CP_CHANNEL_INVALID;}}
 if(c->event.active||c->event.closing){r=cp_event_ip6_step(&c->event,now);if(r!=CP_EVENT_OK&&r!=CP_EVENT_WAIT&&r!=CP_EVENT_CLOSED){c->error=r;cp_session_setup_stop(c);return CP_CHANNEL_INVALID;}}
 if(c->screen.bound||c->screen.closing){r=cp_screen_setup_step(&c->screen,now);if(r!=CP_SCREEN_OK&&r!=CP_SCREEN_WAIT&&r!=CP_SCREEN_CLOSED){c->error=r;cp_session_setup_stop(c);return CP_CHANNEL_INVALID;}}
 return 0;
}
