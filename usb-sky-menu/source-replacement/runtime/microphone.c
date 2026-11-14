#include "microphone.h"
static void gm_mic_clear(void*p,GM_U32 n){GM_U8*b=p;while(n--)*b++=0;}
void gm_mic_init(GM_MICROPHONE*s){if(s){gm_mic_clear(s,sizeof *s);s->gain=GM_MIC_GAIN_UNITY;}}
GM_U32 gm_mic_activate(GM_MICROPHONE*s,GM_U32 source,GM_U32 epoch){
 if(!s||source<GM_MIC_CAR||source>GM_MIC_IPHONE||!epoch)return GM_INVALID;
 if(s->source)return GM_BUSY;
 if(epoch<=s->epoch)return GM_REJECTED;
 s->source=source;s->epoch=epoch;s->sequence=0;gm_mic_clear(&s->meter,sizeof s->meter);return GM_OK;
}
void gm_mic_stop(GM_MICROPHONE*s){if(s){s->source=GM_MIC_NONE;s->sequence=0;gm_mic_clear(&s->meter,sizeof s->meter);}}
GM_U32 gm_mic_gain(GM_MICROPHONE*s,GM_U32 gain){
 if(!s||gain<GM_MIC_GAIN_MIN||gain>GM_MIC_GAIN_MAX)return GM_INVALID;
 if(s->gain!=gain){s->gain=gain;gm_mic_clear(&s->meter,sizeof s->meter);}return GM_OK;
}
GM_U32 gm_mic_process(GM_MICROPHONE*s,GM_U32 source,GM_U32 epoch,GM_U32 sequence,GM_U8*pcm,GM_U32 n,GM_U32 captured_at,GM_U32 now){
 GM_U32 i,raw_peak=0,peak=0,sum=0,clipped=0,gain;GM_MIC_METER*m;
 if(!s||!pcm||!n||n>GM_MIC_FRAME_MAX||!sequence)return GM_INVALID;
 if(!s->source||source!=s->source||epoch!=s->epoch||sequence<=s->sequence)return GM_REJECTED;
 if(now-captured_at>GM_MIC_FRESH_MS)return GM_REJECTED;
 /* Prevent a newer sequence from moving the local capture clock backward.
  * Unsigned subtraction still permits ordinary 32-bit tick rollover. */
 if(s->sequence&&captured_at-s->captured_at>0x7fffffffu)return GM_REJECTED;
 gain=s->gain;
 for(i=0;i<n;i++){GM_U32 at=i*2,raw=pcm[at]|((GM_U32)pcm[at+1]<<8),mag;int value=(raw&0x8000u)?(int)raw-65536:(int)raw;
  mag=value<0?(GM_U32)-value:(GM_U32)value;if(mag>raw_peak)raw_peak=mag;
  value=value*(int)gain/256;
  if(value>32767){value=32767;clipped++;}else if(value< -32768){value= -32768;clipped++;}
  mag=value<0?(GM_U32)-value:(GM_U32)value;if(mag>peak)peak=mag;sum+=mag;
  pcm[at]=(GM_U8)value;pcm[at+1]=(GM_U8)((GM_U32)value>>8);
 }
 s->sequence=sequence;s->captured_at=captured_at;m=&s->meter;m->source=source;m->epoch=epoch;m->sequence=sequence;m->gain=gain;
 m->raw_peak=raw_peak;m->peak=peak;m->mean_absolute=sum/n;m->clipped=clipped;m->samples=n;m->sampled_at=captured_at;m->valid=1;return GM_OK;
}
GM_U32 gm_mic_meter(const GM_MICROPHONE*s,GM_U32 now,GM_MIC_METER*out){
 if(!s||!out)return GM_INVALID;
 if(!s->source||!s->meter.valid||now-s->meter.sampled_at>GM_MIC_FRESH_MS){gm_mic_clear(out,sizeof *out);return GM_UNAVAILABLE;}
 *out=s->meter;return GM_OK;
}
