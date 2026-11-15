/* SPDX-License-Identifier: GPL-3.0-or-later
 * LIVI audio packet layout, adapted to bounded native CE ownership. */
#include "audio-stream.h"
static int audio_span(const void*p,uint32_t n){return p&&(uintptr_t)p<=UINTPTR_MAX-n;}
static int audio_overlap(const void*a,uint32_t an,const void*b,uint32_t bn){return an&&bn&&(uintptr_t)a<(uintptr_t)b+bn&&(uintptr_t)b<(uintptr_t)a+an;}
static void audio_copy(uint8_t*d,const uint8_t*s,uint32_t n){uint32_t i;for(i=0;i<n;i++)d[i]=s[i];}
static uint32_t audio_be32(const uint8_t*p){return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];}
static void audio_put32(uint8_t*p,uint32_t v){p[0]=(uint8_t)(v>>24);p[1]=(uint8_t)(v>>16);p[2]=(uint8_t)(v>>8);p[3]=(uint8_t)v;}
static int audio_current(const CP_AUDIO_STREAM*c,uint32_t e){return c&&e&&c->active&&c->epoch==e;}
static int audio_external(const CP_AUDIO_STREAM*c,const void*p,uint32_t n){return audio_span(p,n)&&!audio_overlap(p,n,c,sizeof(*c))&&!audio_overlap(p,n,c->plain,c->capacity);}
static void audio_clear(CP_AUDIO_STREAM*c){cp_crypto_wipe(c->plain,c->capacity);c->ready=c->bytes=c->sample=c->ssrc=c->sequence=c->token=c->at=0;}
void cp_audio_stop(CP_AUDIO_STREAM*c){uint32_t token;if(!c)return;token=c->next_token;if(c->active&&c->capacity&&c->capacity<=CP_AUDIO_MAX)cp_crypto_wipe(c->plain,c->capacity);cp_crypto_wipe(c,sizeof(*c));c->next_token=token;}
uint32_t cp_audio_keys(uint8_t*out,const uint8_t*shared,const uint8_t*id,uint32_t n){uint8_t salt[111];uint32_t i,r;static const uint8_t prefix[]="DataStream-Salt",read[]="DataStream-Output-Encryption-Key",write[]="DataStream-Input-Encryption-Key";
 if(!audio_span(out,64)||!audio_span(shared,32)||!n||n>96||!audio_span(id,n)||audio_overlap(out,64,shared,32)||audio_overlap(out,64,id,n))return CP_AUDIO_INVALID;
 cp_crypto_wipe(out,64);for(i=0;i<n;i++)if(id[i]<32||id[i]>126)return CP_AUDIO_INVALID;
 audio_copy(salt,prefix,15);audio_copy(salt+15,id,n);r=cp_crypto_hkdf32(out,shared,32,salt,15+n,read,sizeof(read)-1);if(!r)r=cp_crypto_hkdf32(out+32,shared,32,salt,15+n,write,sizeof(write)-1);cp_crypto_wipe(salt,sizeof salt);if(r){cp_crypto_wipe(out,64);return CP_AUDIO_INVALID;}return 0;
}
uint32_t cp_audio_begin(CP_AUDIO_STREAM*c,uint32_t epoch,const uint8_t*keys,uint32_t pt,uint8_t*plain,uint32_t cap){
 if(!c||c->active||!epoch||pt>127||!cap||cap>CP_AUDIO_MAX||!audio_span(plain,cap)||!audio_span(keys,64)||audio_overlap(c,sizeof(*c),keys,64)||audio_overlap(c,sizeof(*c),plain,cap)||audio_overlap(keys,64,plain,cap))return CP_AUDIO_INVALID;
 if(c->next_token==UINT32_MAX)return CP_AUDIO_LIMIT;cp_audio_stop(c);c->epoch=epoch;c->payload_type=pt;c->capacity=cap;c->plain=plain;audio_copy(c->read_key,keys,32);audio_copy(c->write_key,keys+32,32);cp_crypto_wipe(plain,cap);c->active=1;return 0;
}
uint32_t cp_audio_tick(CP_AUDIO_STREAM*c,uint32_t now){if(!c||!c->active)return CP_AUDIO_CLOSED;if(c->ready&&(uint32_t)(now-c->at)>=CP_AUDIO_FRESH_MS){audio_clear(c);return CP_AUDIO_TIMEOUT;}return 0;}
uint32_t cp_audio_receive(CP_AUDIO_STREAM*c,uint32_t epoch,const uint8_t*p,uint32_t n,uint32_t now){uint8_t nonce[12]={0};uint64_t v=0,d;uint32_t i,r,bytes;
 if(!audio_current(c,epoch))return CP_AUDIO_STALE;r=cp_audio_tick(c,now);if(r)return r;if(c->ready)return CP_AUDIO_WAIT;
 if(n<CP_AUDIO_HEADER+CP_AUDIO_TAIL||n>c->capacity+CP_AUDIO_HEADER+CP_AUDIO_TAIL||!audio_span(p,n)||audio_overlap(p,n,c,sizeof(*c))||audio_overlap(p,n,c->plain,c->capacity))return CP_AUDIO_INVALID;
 if(p[0]!=0x80||(p[1]&127)!=c->payload_type)return CP_AUDIO_INVALID;
 for(i=0;i<8;i++)v|=(uint64_t)p[n-8+i]<<(i*8);
 if(c->seen&&v<=c->high){d=c->high-v;if(d>=64||(c->window&((uint64_t)1<<d)))return CP_AUDIO_REPLAY;}
 if(c->next_token==UINT32_MAX)return CP_AUDIO_LIMIT;
 audio_copy(nonce+4,p+n-8,8);r=cp_crypto_open(c->plain,c->capacity,&bytes,c->read_key,nonce,p+4,8,p+12,n-20);cp_crypto_wipe(nonce,sizeof nonce);if(r)return CP_AUDIO_AUTH;
 if(!c->seen){c->seen=1;c->high=v;c->window=1;}else if(v>c->high){d=v-c->high;c->window=d>=64?1:(c->window<<d)|1;c->high=v;}else c->window|=(uint64_t)1<<(c->high-v);
 c->sample=audio_be32(p+4);c->ssrc=audio_be32(p+8);c->sequence=((uint32_t)p[2]<<8)|p[3];c->bytes=bytes;c->ready=1;c->token=++c->next_token;c->at=now;return 0;
}
uint32_t cp_audio_output(CP_AUDIO_STREAM*c,uint32_t epoch,const uint8_t**p,uint32_t*n,uint32_t*t,uint32_t now){uint32_t r;
 if(!audio_current(c,epoch))return CP_AUDIO_STALE;if(!audio_external(c,p,sizeof(*p))||!audio_external(c,n,4)||!audio_external(c,t,4)||audio_overlap(p,sizeof(*p),n,4)||audio_overlap(p,sizeof(*p),t,4)||audio_overlap(n,4,t,4))return CP_AUDIO_INVALID;r=cp_audio_tick(c,now);*p=0;*n=*t=0;if(r)return r;if(!c->ready)return CP_AUDIO_WAIT;*p=c->plain;*n=c->bytes;*t=c->token;return 0;
}
uint32_t cp_audio_consume(CP_AUDIO_STREAM*c,uint32_t epoch,uint32_t t,uint32_t now){uint32_t r;if(!audio_current(c,epoch))return CP_AUDIO_STALE;r=cp_audio_tick(c,now);if(r)return r;if(!c->ready||!t||t!=c->token)return CP_AUDIO_STALE;audio_clear(c);return 0;}
uint32_t cp_audio_seal(CP_AUDIO_STREAM*c,uint32_t epoch,uint8_t*out,uint32_t cap,uint32_t*n,const uint8_t*p,uint32_t bytes,uint32_t samples){uint8_t nonce[12]={0};uint32_t i,r,w;
 if(!audio_current(c,epoch))return CP_AUDIO_STALE;
 if(!audio_span(out,cap)||cap>CP_AUDIO_MAX+36||cap<36||!audio_span(n,4)||!audio_span(p,bytes)||!bytes||bytes>CP_AUDIO_MAX||bytes>cap-36||!samples||audio_overlap(out,cap,c,sizeof(*c))||audio_overlap(out,cap,c->plain,c->capacity)||audio_overlap(out,cap,p,bytes)||audio_overlap(n,4,out,cap)||audio_overlap(n,4,p,bytes)||audio_overlap(n,4,c,sizeof(*c))||audio_overlap(n,4,c->plain,c->capacity)||audio_overlap(p,bytes,c,sizeof(*c))||audio_overlap(p,bytes,c->plain,c->capacity))return CP_AUDIO_INVALID;
 *n=0;cp_crypto_wipe(out,cap);if(c->nonce==UINT64_MAX)return CP_AUDIO_LIMIT;
 out[0]=0x80;out[1]=(uint8_t)c->payload_type;out[2]=(uint8_t)(c->tx_sequence>>8);out[3]=(uint8_t)c->tx_sequence;audio_put32(out+4,c->tx_sample);
 for(i=0;i<8;i++)nonce[4+i]=(uint8_t)(c->nonce>>(i*8));r=cp_crypto_seal(out+12,cap-12,&w,c->write_key,nonce,out+4,8,p,bytes);cp_crypto_wipe(nonce,sizeof nonce);if(r){cp_crypto_wipe(out,cap);return CP_AUDIO_INVALID;}
 for(i=0;i<8;i++)out[12+w+i]=(uint8_t)(c->nonce>>(i*8));*n=12+w+8;c->nonce++;c->tx_sequence=(c->tx_sequence+1)&65535;c->tx_sample+=samples;return 0;
}
uint32_t cp_audio_pcm16(uint8_t*out,const uint8_t*in,uint32_t n){uint32_t i;uint8_t a,b;if(n>CP_AUDIO_MAX||(n&1)||!audio_span(out,n)||!audio_span(in,n)||(out!=in&&audio_overlap(out,n,in,n)))return CP_AUDIO_INVALID;for(i=0;i<n;i+=2){a=in[i];b=in[i+1];out[i]=b;out[i+1]=a;}return 0;}
