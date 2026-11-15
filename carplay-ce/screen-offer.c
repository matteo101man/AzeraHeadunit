/* SPDX-License-Identifier: GPL-3.0-or-later
 * Setup names/type and stream-ID salt follow pinned LIVI stack/setup.rs. */
#include "screen-offer.h"
static void offer_copy(uint8_t*d,const uint8_t*s,uint32_t n){uint32_t i;for(i=0;i<n;i++)d[i]=s[i];}
static uint32_t offer_decimal(uint8_t*out,uint64_t value){uint8_t reverse[20];uint32_t n=0,i,rem;uint64_t quotient;
 do{quotient=0;rem=0;for(i=64;i;i--){rem=(rem<<1)|(uint32_t)((value>>(i-1))&1);if(rem>=10){rem-=10;quotient|=(uint64_t)1<<(i-1);}}reverse[n++]=(uint8_t)('0'+rem);value=quotient;}while(value);for(i=0;i<n;i++)out[i]=reverse[n-i-1];return n;
}
uint32_t cp_screen_offer(CP_BP_VIEW*v,const uint8_t*p,uint32_t bytes,CP_SCREEN_OFFER*out){uint32_t array,stream,type,id,r,i;uint64_t value;if(out)cp_crypto_wipe(out,sizeof(*out));if(!v||!out)return CP_SCREEN_INVALID;r=cp_bpv_open(v,p,bytes);if(r)return r==CP_BP_LIMIT?CP_SCREEN_LIMIT:CP_SCREEN_INVALID;
 r=CP_SCREEN_INVALID;if(cp_bpv_find(v,v->root,"streams",&array)||v->nodes[array].type!=CP_BP_ARRAY||v->nodes[array].count!=1||cp_bpv_item(v,array,0,&stream)||cp_bpv_find(v,stream,"type",&type)||cp_bpv_uint(v,type,&value)||value!=110||cp_bpv_find(v,stream,"streamConnectionID",&id))goto finish;
 out->type=110;if(v->nodes[id].type==CP_BP_STRING){if(cp_bpv_ascii(v,id,out->id,sizeof out->id,&out->id_bytes))goto finish;}else{if(cp_bpv_uint(v,id,&value))goto finish;if(v->nodes[id].type==CP_BP_REAL&&value>0x7fffffffffffffffu)value=0x7fffffffffffffffu;out->id_bytes=offer_decimal(out->id,value);}
 if(!out->id_bytes)goto finish;for(i=0;i<out->id_bytes;i++)if(out->id[i]<32||out->id[i]>126)goto finish;r=0;
finish:cp_bpv_stop(v);if(r)cp_crypto_wipe(out,sizeof(*out));return r;
}
static uint32_t offer_verified(const CP_CONTROL_CHANNEL*c,uint32_t epoch){return c&&epoch&&c->active&&c->epoch==epoch&&c->encrypted&&!c->input_closed&&c->pair.epoch==epoch&&c->pair.state==CP_PV_CLAIMED&&c->cipher.active&&c->cipher.epoch==epoch;}
void cp_screen_ids_stop(CP_SCREEN_IDS_OWNER*c){if(!c)return;c->control=0;c->epoch=c->active=0;}
uint32_t cp_screen_ids_begin(CP_SCREEN_IDS_OWNER*c,const CP_CONTROL_CHANNEL*control,uint32_t epoch){uint8_t fingerprint[64];uint32_t i,diff=0;if(!c||c->active||c->control)return CP_SCREEN_INVALID;if(!offer_verified(control,epoch))return CP_SCREEN_AUTH;if(c->used>CP_SCREEN_IDS)return CP_SCREEN_INVALID;
 if(cp_crypto_sha512(fingerprint,control->pair.shared,32))return CP_SCREEN_INVALID;for(i=0;i<64;i++)diff|=c->fingerprint[i]^fingerprint[i];if(diff){cp_crypto_wipe(c->ids,sizeof c->ids);c->used=0;}offer_copy(c->fingerprint,fingerprint,64);cp_crypto_wipe(fingerprint,sizeof fingerprint);c->control=control;c->epoch=epoch;c->active=1;return 0;
}
uint32_t cp_screen_ids_prepare(CP_SCREEN_IDS_OWNER*c,CP_BP_VIEW*v,const uint8_t*p,uint32_t bytes,CP_SCREEN_OFFER*out,uint8_t*key){uint8_t fingerprint[64];uint32_t r,i,j,diff=0;if(out)cp_crypto_wipe(out,sizeof(*out));cp_crypto_wipe(key,32);if(v)cp_bpv_stop(v);if(!c||!v||!out||!key||!c->active||!c->control||c->used>CP_SCREEN_IDS)return CP_SCREEN_INVALID;
 if(!offer_verified(c->control,c->epoch)){cp_screen_ids_stop(c);return CP_SCREEN_STALE;}if(cp_crypto_sha512(fingerprint,c->control->pair.shared,32))return CP_SCREEN_INVALID;for(i=0;i<64;i++)diff|=c->fingerprint[i]^fingerprint[i];cp_crypto_wipe(fingerprint,sizeof fingerprint);if(diff){cp_screen_ids_stop(c);return CP_SCREEN_STALE;}
 r=cp_screen_offer(v,p,bytes,out);if(r)return r;for(i=0;i<c->used;i++)if(c->ids[i].bytes==out->id_bytes){diff=0;for(j=0;j<out->id_bytes;j++)diff|=c->ids[i].id[j]^out->id[j];if(!diff){cp_crypto_wipe(out,sizeof(*out));return CP_SCREEN_STALE;}}
 if(c->used==CP_SCREEN_IDS){cp_crypto_wipe(out,sizeof(*out));return CP_SCREEN_LIMIT;}c->ids[c->used].bytes=out->id_bytes;offer_copy(c->ids[c->used].id,out->id,out->id_bytes);c->used++;
 r=cp_screen_key(key,c->control->pair.shared,out->id,out->id_bytes);if(r)cp_crypto_wipe(out,sizeof(*out));return r;
}
