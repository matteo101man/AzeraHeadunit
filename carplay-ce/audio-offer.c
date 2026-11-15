/* SPDX-License-Identifier: GPL-3.0-or-later
 * Stream types, format mapping and setup fields follow LIVI stack.rs/setup.rs
 * by Lasse Heitgres, pinned in tests/reference/audio-setup-reference.json. */
#include "audio-offer.h"
static void aoffer_copy(uint8_t*d,const uint8_t*s,uint32_t n){uint32_t i;for(i=0;i<n;i++)d[i]=s[i];}
static uint32_t aoffer_equal(const uint8_t*a,const uint8_t*b,uint32_t n){uint32_t i,d=0;for(i=0;i<n;i++)d|=a[i]^b[i];return !d;}
static uint32_t aoffer_text(const uint8_t*p,uint32_t n){uint32_t i;for(i=0;i<n;i++)if(p[i]<32||p[i]>126)return 0;return 1;}
static uint32_t aoffer_decimal(uint8_t*out,uint64_t value){uint8_t reverse[20];uint32_t n=0,i,rem;uint64_t quotient;
 do{quotient=0;rem=0;for(i=64;i;i--){rem=(rem<<1)|(uint32_t)((value>>(i-1))&1);if(rem>=10){rem-=10;quotient|=(uint64_t)1<<(i-1);}}reverse[n++]=(uint8_t)('0'+rem);value=quotient;}while(value);for(i=0;i<n;i++)out[i]=reverse[n-i-1];return n;
}
static uint32_t aoffer_number(const CP_BP_VIEW*v,uint32_t stream,const char*name,uint32_t required,uint32_t*out){uint32_t id,r;uint64_t n;*out=0;r=cp_bpv_find(v,stream,name,&id);if(r==CP_BPV_MISSING&&!required)return 0;if(r||v->nodes[id].type!=CP_BP_UINT||cp_bpv_uint(v,id,&n)||n>0xffffffffu)return CP_AUDIO_INVALID;*out=(uint32_t)n;return 0;}
uint32_t cp_audio_offer(CP_BP_VIEW*v,const uint8_t*p,uint32_t n,CP_AUDIO_OFFER*out){uint32_t a,s,id,r=CP_AUDIO_INVALID;
 if(out)cp_crypto_wipe(out,sizeof(*out));if(!v||!out)return CP_AUDIO_INVALID;
 r=cp_bpv_open(v,p,n);if(r)return r==CP_BP_LIMIT?CP_AUDIO_LIMIT:CP_AUDIO_INVALID;r=CP_AUDIO_INVALID;
 if(cp_bpv_find(v,v->root,"streams",&a)||v->nodes[a].type!=CP_BP_ARRAY||v->nodes[a].count!=1||cp_bpv_item(v,a,0,&s))goto done;
 if(aoffer_number(v,s,"type",1,&out->type)||out->type<100||out->type>102||aoffer_number(v,s,"audioFormat",1,&out->format))goto done;
 switch(out->format){case 0x10:case 0x20:out->rate=16000;break;case 0x40:case 0x80:out->rate=24000;break;case 0x400:case 0x800:out->rate=44100;break;case 0x4000:case 0x8000:out->rate=48000;break;default:goto done;}
 out->channels=(out->format==0x20||out->format==0x80||out->format==0x800||out->format==0x8000)?2:1;
 if(aoffer_number(v,s,"framesPerPacket",0,&out->frames)||aoffer_number(v,s,"audioLatencyMs",0,&out->latency_ms)||aoffer_number(v,s,"dataPort",0,&out->phone_port)||out->phone_port>65535)goto done;
 /* A supplied zero frame count is invalid; absent is left unspecified. */
 if(!cp_bpv_find(v,s,"framesPerPacket",&id)&&!out->frames)goto done;
 if(out->frames&&(out->frames>out->rate/20||out->frames>CP_AUDIO_MAX/(2*out->channels)))goto done;
 if(out->phone_port&&out->type!=100)goto done;
 if(cp_bpv_find(v,s,"streamConnectionID",&id))goto done;
 if(v->nodes[id].type==CP_BP_STRING){if(cp_bpv_ascii(v,id,out->id,sizeof out->id,&out->id_bytes))goto done;}
 else{if(v->nodes[id].type!=CP_BP_UINT||cp_bpv_uint(v,id,&out->id_number))goto done;out->id_integer=1;out->id_bytes=aoffer_decimal(out->id,out->id_number);}
 if(!out->id_bytes||!aoffer_text(out->id,out->id_bytes))goto done;
 r=cp_bpv_find(v,s,"audioType",&id);if(r==CP_BPV_MISSING){out->label_bytes=5;aoffer_copy(out->label,(const uint8_t*)"media",5);}else if(r||cp_bpv_ascii(v,id,out->label,sizeof out->label,&out->label_bytes)){r=CP_AUDIO_INVALID;goto done;}
 r=CP_AUDIO_INVALID;if(!aoffer_text(out->label,out->label_bytes))goto done;
 out->profile=CP_AUDIO_PROFILE_ALERT;
 if(out->label_bytes==5&&aoffer_equal(out->label,(const uint8_t*)"media",5))out->profile=CP_AUDIO_PROFILE_MEDIA;
 if(out->label_bytes==9&&aoffer_equal(out->label,(const uint8_t*)"telephony",9))out->profile=CP_AUDIO_PROFILE_CALL;
 if(out->label_bytes==17&&aoffer_equal(out->label,(const uint8_t*)"speechRecognition",17))out->profile=CP_AUDIO_PROFILE_SPEECH;
 r=0;
done:cp_bpv_stop(v);if(r)cp_crypto_wipe(out,sizeof(*out));return r;
}
uint32_t cp_audio_ids_prepare(CP_SCREEN_IDS_OWNER*c,CP_BP_VIEW*v,const uint8_t*p,uint32_t n,CP_AUDIO_OFFER*out,uint8_t*keys){uint8_t fingerprint[64];uint32_t r,i;const CP_CONTROL_CHANNEL*control;
 if(out)cp_crypto_wipe(out,sizeof(*out));cp_crypto_wipe(keys,64);if(v)cp_bpv_stop(v);
 if(!c||!v||!out||!keys||!c->active||!c->control||c->used>CP_SCREEN_IDS)return CP_AUDIO_INVALID;control=c->control;
 if(!c->epoch||!control->active||control->epoch!=c->epoch||!control->encrypted||control->input_closed||control->pair.epoch!=c->epoch||control->pair.state!=CP_PV_CLAIMED||!control->cipher.active||control->cipher.epoch!=c->epoch){cp_screen_ids_stop(c);return CP_AUDIO_STALE;}
 if(cp_crypto_sha512(fingerprint,control->pair.shared,32))return CP_AUDIO_INVALID;r=aoffer_equal(fingerprint,c->fingerprint,64);cp_crypto_wipe(fingerprint,64);if(!r){cp_screen_ids_stop(c);return CP_AUDIO_STALE;}
 r=cp_audio_offer(v,p,n,out);if(r)return r;
 for(i=0;i<c->used;i++)if(c->ids[i].bytes==out->id_bytes&&aoffer_equal(c->ids[i].id,out->id,out->id_bytes)){cp_crypto_wipe(out,sizeof(*out));return CP_AUDIO_REPLAY;}
 if(c->used==CP_SCREEN_IDS){cp_crypto_wipe(out,sizeof(*out));return CP_AUDIO_LIMIT;}
 c->ids[c->used].bytes=out->id_bytes;aoffer_copy(c->ids[c->used].id,out->id,out->id_bytes);c->used++;
 r=cp_audio_keys(keys,control->pair.shared,out->id,out->id_bytes);if(r)cp_crypto_wipe(out,sizeof(*out));return r;
}
