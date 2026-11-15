/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "opus-codec.h"
unsigned cp_opus_alloc_attempts;
/* Public Opus ABI, source pinned by build-opus.py. No create/destroy APIs. */
extern int opus_decoder_get_size(int);
extern int opus_encoder_get_size(int);
extern int opus_decoder_init(void*,int32_t,int);
extern int opus_encoder_init(void*,int32_t,int,int);
extern int opus_encoder_ctl(void*,int,...);
extern int opus_encode(void*,const int16_t*,int,uint8_t*,int32_t);
extern int opus_decode(void*,const uint8_t*,int32_t,int16_t*,int,int);
extern int opus_packet_get_nb_samples(const uint8_t*,int32_t,int32_t);
static void oc_zero(void*p,uint32_t n){uint32_t i;volatile uint8_t*b=p;for(i=0;i<n;i++)b[i]=0;}
void cp_opus_stop(CP_OPUS*c){if(!c)return;if(c->state&&c->bytes<=CP_OPUS_STATE_MAX)oc_zero(c->state,c->bytes);oc_zero(c,sizeof *c);}
uint32_t cp_opus_begin(CP_OPUS*c,void*state,uint32_t cap,uint32_t epoch,uint32_t rate,uint32_t channels,uint32_t frames,uint32_t encode){int n,error;if(!c||c->active||c->state||!state||((uintptr_t)state&7)||cap>CP_OPUS_STATE_MAX||!epoch||channels<1||channels>2||encode>1||(rate!=8000&&rate!=12000&&rate!=16000&&rate!=24000&&rate!=48000)||(frames!=rate/100&&frames!=rate/50))return 2;
 n=encode?opus_encoder_get_size((int)channels):opus_decoder_get_size((int)channels);if(n<=0||(uint32_t)n>cap)return 2;oc_zero(state,(uint32_t)n);
 error=encode?opus_encoder_init(state,(int32_t)rate,(int)channels,2048):opus_decoder_init(state,(int32_t)rate,(int)channels);
 if(!error&&encode){error=opus_encoder_ctl(state,4010,2);if(!error)error=opus_encoder_ctl(state,4002,channels==1?24000:64000);}
 if(error){oc_zero(state,(uint32_t)n);return 2;}c->state=state;c->bytes=(uint32_t)n;c->epoch=epoch;c->rate=rate;c->channels=channels;c->frames=frames;c->encode=encode;c->active=1;return 0;
}
uint32_t cp_opus_encode(CP_OPUS*c,uint32_t epoch,const int16_t*pcm,uint32_t samples,uint8_t*out,uint32_t cap,uint32_t*bytes){int n;if(bytes)*bytes=0;if(!c||!c->active||!c->encode||c->epoch!=epoch||!pcm||!out||!bytes||samples!=c->frames*c->channels||!cap||cap>CP_OPUS_PACKET_MAX)return 2;
 n=opus_encode(c->state,pcm,(int)c->frames,out,(int32_t)cap);if(n<1||(uint32_t)n>cap){oc_zero(out,cap);c->error=(uint32_t)(-n);return 2;}*bytes=(uint32_t)n;return 0;
}
uint32_t cp_opus_decode(CP_OPUS*c,uint32_t epoch,const uint8_t*packet,uint32_t bytes,int16_t*pcm,uint32_t cap,uint32_t*samples,uint32_t conceal){int n;if(samples)*samples=0;if(!c||!c->active||c->encode||c->epoch!=epoch||!pcm||!samples||cap<c->frames*c->channels||cap>1920||conceal>1||bytes>CP_OPUS_PACKET_MAX||(!conceal&&(!packet||!bytes))||(conceal&&(packet||bytes)))return 2;
 if(!conceal&&opus_packet_get_nb_samples(packet,(int32_t)bytes,(int32_t)c->rate)!=(int)c->frames)return 2;
 n=opus_decode(c->state,packet,(int32_t)bytes,pcm,(int)c->frames,0);if(n!=(int)c->frames){oc_zero(pcm,cap*2);c->error=(uint32_t)(-n);return 2;}*samples=(uint32_t)n*c->channels;return 0;
}
