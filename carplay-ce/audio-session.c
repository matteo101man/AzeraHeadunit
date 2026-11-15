/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio-session.h"
static uint32_t as_current(const CP_AUDIO_SESSION*c){return c&&c->session&&c->session->config.screen.lease&&*c->session->config.screen.lease==c->generation;}
static uint32_t as_verified(const CP_AUDIO_SESSION*c,uint32_t epoch){const CP_CONTROL_CHANNEL*p=c?c->control:0;return c&&c->bound&&!c->closing&&epoch&&c->epoch==epoch&&as_current(c)&&p&&p->active&&p->epoch==epoch&&p->encrypted&&!p->input_closed&&p->pair.epoch==epoch&&p->pair.state==CP_PV_CLAIMED&&p->cipher.active&&p->cipher.epoch==epoch;}
static uint32_t as_clean(CP_AUDIO_SESSION*c){if(c->audio.closing)cp_audio_ip6_stop(&c->audio);if(c->session&&c->session->closing)cp_session_setup_step(c->session,0);if(c->audio.closing||c->audio.owned||(c->session&&c->session->closing))return CP_CHANNEL_WAIT;
 c->closing=0;c->session=0;c->control=0;c->base=0;cp_crypto_wipe(&c->config,sizeof c->config);cp_crypto_wipe(&c->offer,sizeof c->offer);return CP_CHANNEL_CLOSED;
}
void cp_audio_session_stop(CP_AUDIO_SESSION*c){if(!c)return;c->bound=c->prepared=c->kind=c->child_token=c->token=0;c->closing=1;cp_audio_ip6_stop(&c->audio);if(c->session)cp_session_setup_stop(c->session);c->control=0;as_clean(c);}
static void as_stop(void*user){cp_audio_session_stop(user);}
/* kind 0: initial/full; 1: screen; 2: audio; 3: empty stream teardown.
 * Full plist graph validation precedes routing; mixed offers never partially
 * allocate or tear down a child. Parser borrows end before any child call. */
static uint32_t as_kind(CP_AUDIO_SESSION*c,const uint8_t*p,uint32_t n,uint32_t teardown,uint32_t*kind,uint32_t*type){CP_BP_VIEW*v=&c->session->screen.parser;uint32_t a,s,id,r;uint64_t value;
 *kind=*type=0;if(!n)return teardown?0:400;r=cp_bpv_open(v,p,n);if(r)return 400;r=400;
 if(v->nodes[v->root].type!=CP_BP_DICT)goto done;id=cp_bpv_find(v,v->root,"streams",&a);if(id==CP_BPV_MISSING){r=0;goto done;}if(id||v->nodes[a].type!=CP_BP_ARRAY)goto done;
 if(teardown&&!v->nodes[a].count){*kind=3;r=0;goto done;}
 if(v->nodes[a].count!=1||cp_bpv_item(v,a,0,&s)||cp_bpv_find(v,s,"type",&id)||cp_bpv_uint(v,id,&value)||(value!=110&&v->nodes[id].type!=CP_BP_UINT))goto done;
 *type=(uint32_t)value;if(value==110)*kind=1;else if(value>=100&&value<=102)*kind=2;else goto done;r=0;
done:cp_bpv_stop(v);return r;
}
static uint32_t as_audio_prepare(CP_AUDIO_SESSION*c,const uint8_t*p,uint32_t n,uint32_t now,const uint8_t**reply,uint32_t*bytes){CP_AUDIO_IP6_CONFIG cfg;CP_BP_VIEW*v=&c->session->screen.parser;CP_SCREEN_IDS_OWNER*ids=&c->session->screen.ids;uint8_t keys[64],peer[16];uint16_t peer_port;uint32_t r,i;CP_BP_ENTRY fields[4],entry;CP_BP_VALUE stream,array,root;
 if(!c->session->committed)return 400;if(c->audio.active||c->audio.owned||c->audio.closing)return 500;
 r=cp_audio_offer(v,p,n,&c->offer);if(r)return 400;if(c->offer.frames>c->config.capacity/(2*c->offer.channels)){cp_crypto_wipe(&c->offer,sizeof c->offer);return 400;}
 if(!ids->active&&cp_screen_ids_begin(ids,c->control,c->epoch))return 470;
 r=cp_audio_ids_prepare(ids,v,p,n,&c->offer,keys);if(r)return r==CP_AUDIO_INVALID?400:500;
 if(cp_ip6_tcp_peer(c->session->config.screen.control_slot,peer,&peer_port)){cp_crypto_wipe(keys,64);return 500;}
 cfg=(CP_AUDIO_IP6_CONFIG){c->config.data_slot,c->config.control_slot,c->config.data_port,c->config.control_port,c->offer.phone_port,0,c->offer.type,c->offer.rate,c->offer.channels,c->offer.frames,c->session->config.screen.lease,c->config.input_lease,{0}};for(i=0;i<16;i++)cfg.peer[i]=peer[i];
 r=cp_audio_ip6_begin(&c->audio,c->epoch,&cfg,keys,c->config.plain,c->config.capacity,now);cp_crypto_wipe(keys,64);if(r)return 500;
 fields[0]=(CP_BP_ENTRY){(const uint8_t*)"type",4,{CP_BP_UINT,0,c->offer.type,0}};
 fields[1]=(CP_BP_ENTRY){(const uint8_t*)"dataPort",8,{CP_BP_UINT,0,c->config.data_port,0}};
 fields[2]=(CP_BP_ENTRY){(const uint8_t*)"controlPort",11,{CP_BP_UINT,0,c->config.control_port,0}};
 fields[3]=(CP_BP_ENTRY){(const uint8_t*)"streamConnectionID",18,c->offer.id_integer?(CP_BP_VALUE){CP_BP_UINT,0,c->offer.id_number,0}:(CP_BP_VALUE){CP_BP_STRING,c->offer.id_bytes,0,c->offer.id}};
 stream=(CP_BP_VALUE){CP_BP_DICT,4,0,fields};array=(CP_BP_VALUE){CP_BP_ARRAY,1,0,&stream};entry=(CP_BP_ENTRY){(const uint8_t*)"streams",7,array};root=(CP_BP_VALUE){CP_BP_DICT,1,0,&entry};
 r=cp_bplist_encode(&c->control->info_build,&root);if(r){cp_audio_ip6_stop(&c->audio);return 500;}*reply=c->control->info_build.data;*bytes=c->control->info_build.bytes;return 200;
}
static uint32_t as_prepare(void*user,uint32_t epoch,const uint8_t*p,uint32_t n,uint32_t now,const uint8_t**reply,uint32_t*bytes,uint32_t*cookie){CP_AUDIO_SESSION*c=user;uint32_t r,kind,type;
 *reply=0;*bytes=*cookie=0;if(!as_verified(c,epoch))return 470;if(c->prepared||c->next_token==0xffffffffu)return 500;
 r=as_kind(c,p,n,0,&kind,&type);if(r)return r;
 if(kind==2)r=as_audio_prepare(c,p,n,now,reply,bytes);else r=c->base->prepare(c->session,epoch,p,n,now,reply,bytes,&c->child_token);
 if(r!=200)return r;c->kind=kind==2?2:1;c->prepared=1;c->token=++c->next_token;*cookie=c->token;return 200;
}
static uint32_t as_record(void*user,uint32_t epoch,const uint8_t*p,uint32_t n,uint32_t now,const uint8_t**reply,uint32_t*bytes,uint32_t*cookie){CP_AUDIO_SESSION*c=user;uint32_t r;
 *reply=0;*bytes=*cookie=0;if(!as_verified(c,epoch))return 470;if(c->prepared||c->next_token==0xffffffffu)return 500;
 r=c->base->record(c->session,epoch,p,n,now,reply,bytes,&c->child_token);if(r!=200)return r;c->kind=3;c->prepared=1;c->token=++c->next_token;*cookie=c->token;return 200;
}
static uint32_t as_commit(void*user,uint32_t epoch,uint32_t cookie,uint32_t now){CP_AUDIO_SESSION*c=user;uint32_t r;
 if(!as_verified(c,epoch)||!c->prepared||!cookie||cookie!=c->token)return CP_CHANNEL_STALE;
 r=c->kind==2?cp_audio_ip6_commit(&c->audio,epoch,now):c->base->commit(c->session,epoch,c->child_token,now);if(r)return r;
 if(c->audio.active&&c->audio.committed&&!c->audio.recorded&&cp_session_setup_recorded(c->session)){r=cp_audio_ip6_record(&c->audio,epoch,now);if(r)return r;}
 c->prepared=c->kind=c->child_token=c->token=0;return 0;
}
static uint32_t as_decimal(uint8_t*out,uint64_t value){uint8_t reverse[20];uint32_t n=0,i,rem;uint64_t quotient;do{quotient=0;rem=0;for(i=64;i;i--){rem=(rem<<1)|(uint32_t)((value>>(i-1))&1);if(rem>=10){rem-=10;quotient|=(uint64_t)1<<(i-1);}}reverse[n++]=(uint8_t)('0'+rem);value=quotient;}while(value);for(i=0;i<n;i++)out[i]=reverse[n-i-1];return n;}
static uint32_t as_teardown_id(CP_AUDIO_SESSION*c,const uint8_t*p,uint32_t n){CP_BP_VIEW*v=&c->session->screen.parser;uint32_t a,s,id,r,count=0,i,d=0;uint64_t number;uint8_t text[96];
 r=cp_bpv_open(v,p,n);if(r)return 400;r=400;if(cp_bpv_find(v,v->root,"streams",&a)||cp_bpv_item(v,a,0,&s))goto done;
 r=cp_bpv_find(v,s,"streamConnectionID",&id);if(r==CP_BPV_MISSING){r=0;goto done;}r=400;
 if(v->nodes[id].type==CP_BP_STRING){if(cp_bpv_ascii(v,id,text,sizeof text,&count))goto done;}else{if(v->nodes[id].type!=CP_BP_UINT||cp_bpv_uint(v,id,&number))goto done;count=as_decimal(text,number);}
 if(count!=c->offer.id_bytes)goto done;for(i=0;i<count;i++)d|=text[i]^c->offer.id[i];if(!d)r=0;
done:cp_bpv_stop(v);return r;
}
static uint32_t as_teardown(void*user,uint32_t epoch,const uint8_t*p,uint32_t n,uint32_t now){CP_AUDIO_SESSION*c=user;uint32_t r,kind,type,a=CP_AUDIO_CLOSED;
 if(!as_verified(c,epoch))return 470;r=as_kind(c,p,n,1,&kind,&type);if(r)return r;
 if(kind==2){if(c->offer.type&&c->offer.type!=type)return 400;r=as_teardown_id(c,p,n);if(r)return r;return cp_audio_ip6_stop(&c->audio)==CP_AUDIO_CLOSED?200:500;}
 if(kind==0||kind==3)a=cp_audio_ip6_stop(&c->audio);
 r=c->base->teardown(c->session,epoch,p,n,now);return r==200&&a!=CP_AUDIO_CLOSED?500:r;
}
static const CP_CHANNEL_MEDIA as_ops={as_prepare,as_commit,as_teardown,as_stop,as_record};
static uint32_t as_span(const void*p,uint32_t n){return p&&(uintptr_t)p<=UINTPTR_MAX-n;}
static uint32_t as_overlap(const void*a,uint32_t an,const void*b,uint32_t bn){return (uintptr_t)a<(uintptr_t)b+bn&&(uintptr_t)b<(uintptr_t)a+an;}
uint32_t cp_audio_session_bind(CP_AUDIO_SESSION*c,CP_SESSION_SETUP*s,CP_CONTROL_CHANNEL*control,uint32_t epoch,const CP_SESSION_SETUP_CONFIG*sc,const CP_AUDIO_SESSION_CONFIG*ac){uint32_t r;const void*items[5];uint32_t sizes[5],i;
 if(!c||!s||!control||!sc||!ac||!epoch||c->bound||c->closing||c->session||c->control||c->audio.active||c->audio.owned||c->audio.closing||!as_span(ac->plain,ac->capacity)||!ac->capacity||ac->capacity>CP_AUDIO_UDP_PCM||ac->data_slot>=4||ac->control_slot>=4||ac->data_slot==ac->control_slot||ac->data_slot==sc->timing_slot||ac->control_slot==sc->timing_slot||!ac->data_port||ac->data_port>65535||!ac->control_port||ac->control_port>65535||ac->data_port==ac->control_port||ac->data_port==sc->timing_port||ac->control_port==sc->timing_port||!as_span(sc->screen.lease,4))return CP_CHANNEL_INVALID;
 if(ac->input_lease&&(!as_span(ac->input_lease,4)||ac->input_lease==sc->screen.lease))return CP_CHANNEL_INVALID;
 items[0]=c;sizes[0]=sizeof(*c);items[1]=s;sizes[1]=sizeof(*s);items[2]=control;sizes[2]=sizeof(*control);items[3]=sc->screen.body;sizes[3]=sc->screen.capacity;items[4]=sc->screen.plain;sizes[4]=sc->screen.capacity;
 for(i=0;i<5;i++)if(as_overlap(items[i],sizes[i],ac->plain,ac->capacity)||as_overlap(items[i],sizes[i],sc->screen.lease,4)||(ac->input_lease&&as_overlap(items[i],sizes[i],ac->input_lease,4)))return CP_CHANNEL_INVALID;
 if(as_overlap(c,sizeof(*c),s,sizeof(*s))||as_overlap(c,sizeof(*c),control,sizeof(*control))||as_overlap(c,sizeof(*c),sc,sizeof(*sc))||as_overlap(c,sizeof(*c),ac,sizeof(*ac))||as_overlap(c,sizeof(*c),sc->screen.body,sc->screen.capacity)||as_overlap(c,sizeof(*c),sc->screen.plain,sc->screen.capacity)||as_overlap(ac->plain,ac->capacity,sc->screen.lease,4)||(ac->input_lease&&as_overlap(ac->plain,ac->capacity,ac->input_lease,4)))return CP_CHANNEL_INVALID;
 r=cp_session_setup_bind(s,control,epoch,sc);if(r)return r;
 /* The underlying bind just proved an empty, unpaired channel. Replace its
  * callbacks synchronously before returning to any channel input. */
 c->base=control->media;c->session=s;c->control=control;c->config=*ac;c->epoch=epoch;c->generation=*sc->screen.lease;c->bound=1;c->error=0;c->prepared=c->kind=c->child_token=c->token=0;control->media=&as_ops;control->media_user=c;return 0;
}
uint32_t cp_audio_session_step(CP_AUDIO_SESSION*c,uint32_t now){uint32_t r;if(!c)return CP_CHANNEL_INVALID;if(c->closing)return as_clean(c);if(!c->bound)return CP_CHANNEL_CLOSED;
 if(!as_current(c)||!c->control||!c->control->active||c->control->epoch!=c->epoch||(c->audio.active&&!as_verified(c,c->epoch))){cp_audio_session_stop(c);return CP_CHANNEL_STALE;}
 r=cp_session_setup_step(c->session,now);if(r!=CP_CHANNEL_OK&&r!=CP_CHANNEL_WAIT){c->error=r;cp_audio_session_stop(c);return CP_CHANNEL_INVALID;}
 if(c->audio.active||c->audio.closing){r=cp_audio_ip6_step(&c->audio,now);if(r!=CP_AUDIO_OK&&r!=CP_AUDIO_WAIT&&r!=CP_AUDIO_CLOSED){c->error=r;cp_audio_session_stop(c);return CP_CHANNEL_INVALID;}}
 return 0;
}
