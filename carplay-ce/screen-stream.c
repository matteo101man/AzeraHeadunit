/* SPDX-License-Identifier: GPL-3.0-or-later
 * Wire layout/codec detection from pinned LIVI; bounded owned adaptation. */
#include "screen-stream.h"
#include "third_party/monocypher/src/monocypher.h"
static void screen_copy(uint8_t*d,const uint8_t*s,uint32_t n){uint32_t i;for(i=0;i<n;i++)d[i]=s[i];}
static int screen_span(const void*p,uint32_t n){return p&&(uintptr_t)p<=UINTPTR_MAX-n;}
static int screen_overlap(const void*a,uint32_t an,const void*b,uint32_t bn){return an&&bn&&(uintptr_t)a<(uintptr_t)b+bn&&(uintptr_t)b<(uintptr_t)a+an;}
void cp_screen_stop(CP_SCREEN_STREAM*c){uint32_t token;if(!c)return;token=c->next_token;if(c->active&&c->capacity>=16&&c->capacity<=CP_SCREEN_MAX){cp_crypto_wipe(c->body,c->capacity);cp_crypto_wipe(c->plain,c->capacity);}cp_crypto_wipe(c,sizeof(*c));c->next_token=token;}
static uint32_t screen_fail(CP_SCREEN_STREAM*c,uint32_t r){cp_screen_stop(c);c->error=r;return r;}
static int screen_current(CP_SCREEN_STREAM*c,uint32_t epoch){return c&&epoch&&c->active&&c->epoch==epoch;}
uint32_t cp_screen_key(uint8_t*out,const uint8_t*shared,const uint8_t*id,uint32_t n){uint8_t salt[111];uint32_t i,r;static const uint8_t label[]="DataStream-Output-Encryption-Key",prefix[]="DataStream-Salt";
 if(!out||!shared||!id||!n||n>96){cp_crypto_wipe(out,32);return CP_SCREEN_INVALID;}for(i=0;i<n;i++)if(id[i]<32||id[i]>126){cp_crypto_wipe(out,32);return CP_SCREEN_INVALID;}
 screen_copy(salt,prefix,15);screen_copy(salt+15,id,n);r=cp_crypto_hkdf32(out,shared,32,salt,15+n,label,sizeof(label)-1);cp_crypto_wipe(salt,sizeof salt);return r?CP_SCREEN_INVALID:0;
}
uint32_t cp_screen_begin(CP_SCREEN_STREAM*c,uint32_t epoch,const uint8_t*key,uint8_t*body,uint8_t*plain,uint32_t cap){if(!c||c->active||!epoch||!key||cap<16||cap>CP_SCREEN_MAX||!screen_span(body,cap)||!screen_span(plain,cap)||!screen_span(key,32)||screen_overlap(body,cap,plain,cap)||screen_overlap(c,sizeof(*c),body,cap)||screen_overlap(c,sizeof(*c),plain,cap)||screen_overlap(c,sizeof(*c),key,32)||screen_overlap(body,cap,key,32)||screen_overlap(plain,cap,key,32))return CP_SCREEN_INVALID;
 cp_screen_stop(c);if(c->next_token==0xffffffffu)return screen_fail(c,CP_SCREEN_LIMIT);c->epoch=epoch;c->body=body;c->plain=plain;c->capacity=cap;screen_copy(c->key,key,32);c->active=1;cp_crypto_wipe(body,cap);cp_crypto_wipe(plain,cap);return 0;
}
uint32_t cp_screen_tick(CP_SCREEN_STREAM*c,uint32_t now){if(!c||!c->active)return CP_SCREEN_INVALID;if((c->header_have||c->ready)&&(int32_t)(now-c->deadline)>=0)return screen_fail(c,CP_SCREEN_TIMEOUT);return 0;}
static void screen_codec(CP_SCREEN_STREAM*c){uint32_t i,n,sps;c->codec=CP_SCREEN_H265;c->offset=0;for(i=4;i+4<=c->bytes;i++)if((c->plain[i]=='a'&&c->plain[i+1]=='v'&&c->plain[i+2]=='c'&&c->plain[i+3]=='C')||(c->plain[i]=='h'&&c->plain[i+1]=='v'&&c->plain[i+2]=='c'&&c->plain[i+3]=='C')){c->codec=c->plain[i]=='a'?CP_SCREEN_H264:CP_SCREEN_H265;c->offset=i+4;return;}
 n=c->bytes;if(n<9||!(c->plain[5]&31))return;sps=((uint32_t)c->plain[6]<<8)|c->plain[7];if(sps<=n-8&&(c->plain[8]&31)==7)c->codec=CP_SCREEN_H264;
}
static uint32_t screen_message(CP_SCREEN_STREAM*c,uint32_t now){crypto_aead_ctx aead;uint8_t nonce[12]={0};uint32_t i;int r;c->kind=c->header[4];c->authenticated=0;c->offset=0;
 if(c->kind!=CP_SCREEN_FRAME&&c->kind!=CP_SCREEN_CONFIG){cp_crypto_wipe(c->header,sizeof c->header);cp_crypto_wipe(c->body,c->body_have);c->header_have=c->body_have=c->body_need=c->deadline=0;return CP_SCREEN_WAIT;}
 if(c->next_token==0xffffffffu)return screen_fail(c,CP_SCREEN_LIMIT);
 if(c->kind==CP_SCREEN_CONFIG||c->body_need<16){screen_copy(c->plain,c->body,c->body_need);c->bytes=c->body_need;}
 else{if(c->counter==UINT64_MAX)return screen_fail(c,CP_SCREEN_LIMIT);for(i=0;i<8;i++)nonce[i+4]=(uint8_t)(c->counter>>(i*8));crypto_aead_init_ietf(&aead,c->key,nonce);r=crypto_aead_read(&aead,c->plain,c->body+c->body_need-16,c->header,128,c->body,c->body_need-16);cp_crypto_wipe(&aead,sizeof aead);cp_crypto_wipe(nonce,sizeof nonce);if(r)return screen_fail(c,CP_SCREEN_AUTH);c->bytes=c->body_need-16;c->counter++;c->authenticated=1;}
 if(c->kind==CP_SCREEN_CONFIG)screen_codec(c);cp_crypto_wipe(c->body,c->body_have);c->ready=1;c->token=++c->next_token;c->deadline=now+10000;return 0;
}
uint32_t cp_screen_feed(CP_SCREEN_STREAM*c,uint32_t epoch,const uint8_t*p,uint32_t bytes,uint32_t*used,uint32_t now){uint32_t r,n,pass;if(used)*used=0;if(!screen_current(c,epoch))return CP_SCREEN_STALE;if(!used||(!p&&bytes)|| (bytes&&(!screen_span(p,bytes)||screen_overlap(p,bytes,c,sizeof(*c))||screen_overlap(p,bytes,c->body,c->capacity)||screen_overlap(p,bytes,c->plain,c->capacity))))return screen_fail(c,CP_SCREEN_INVALID);r=cp_screen_tick(c,now);if(r)return r;if(c->ready)return CP_SCREEN_WAIT;if(c->input_closed)return bytes?screen_fail(c,CP_SCREEN_INVALID):CP_SCREEN_WAIT;
 for(pass=0;pass<4;pass++){if(c->header_have<128){n=128-c->header_have;if(n>bytes-*used)n=bytes-*used;if(!n)return CP_SCREEN_WAIT;if(!c->header_have)c->deadline=now+10000;screen_copy(c->header+c->header_have,p+*used,n);c->header_have+=n;*used+=n;if(c->header_have<128)return CP_SCREEN_WAIT;c->body_need=(uint32_t)c->header[0]|((uint32_t)c->header[1]<<8)|((uint32_t)c->header[2]<<16)|((uint32_t)c->header[3]<<24);if(c->body_need>c->capacity)return screen_fail(c,CP_SCREEN_LIMIT);}
  n=c->body_need-c->body_have;if(n>bytes-*used)n=bytes-*used;if(n){screen_copy(c->body+c->body_have,p+*used,n);c->body_have+=n;*used+=n;}if(c->body_have<c->body_need)return CP_SCREEN_WAIT;r=screen_message(c,now);if(r!=CP_SCREEN_WAIT)return r;
 }return CP_SCREEN_WAIT;
}
uint32_t cp_screen_output(CP_SCREEN_STREAM*c,uint32_t epoch,const uint8_t**p,uint32_t*n,uint32_t*token,uint32_t now){uint32_t r;if(p)*p=0;if(n)*n=0;if(token)*token=0;if(!screen_current(c,epoch))return CP_SCREEN_STALE;if(!p||!n||!token)return CP_SCREEN_INVALID;r=cp_screen_tick(c,now);if(r)return r;if(!c->ready)return CP_SCREEN_WAIT;*p=c->plain+c->offset;*n=c->bytes-c->offset;*token=c->token;return 0;}
uint32_t cp_screen_consume(CP_SCREEN_STREAM*c,uint32_t epoch,uint32_t token,uint32_t now){uint32_t r;if(!screen_current(c,epoch))return CP_SCREEN_STALE;r=cp_screen_tick(c,now);if(r)return r;if(!c->ready||!token||token!=c->token)return CP_SCREEN_STALE;cp_crypto_wipe(c->plain,c->bytes);cp_crypto_wipe(c->header,sizeof c->header);c->ready=c->header_have=c->body_have=c->body_need=c->offset=c->bytes=c->token=c->deadline=c->authenticated=0;return c->input_closed?screen_fail(c,CP_SCREEN_CLOSED):0;}
uint32_t cp_screen_eof(CP_SCREEN_STREAM*c,uint32_t epoch,uint32_t now){uint32_t r;if(!screen_current(c,epoch))return CP_SCREEN_STALE;r=cp_screen_tick(c,now);if(r)return r;c->input_closed=1;if(c->ready)return CP_SCREEN_WAIT;return screen_fail(c,c->header_have?CP_SCREEN_INVALID:CP_SCREEN_CLOSED);}
