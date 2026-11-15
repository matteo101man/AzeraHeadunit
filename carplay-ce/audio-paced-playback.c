/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio-paced-playback.h"
static void ap_wipe(CP_AUDIO_PACED*c){c->pending=0;cp_crypto_wipe(c->pcm,sizeof c->pcm);cp_jitter_stop(&c->jitter);}
uint32_t cp_audio_paced_close(CP_AUDIO_PACED*c){uint32_t r;if(!c)return CP_AUDIO_INVALID;c->active=0;ap_wipe(c);r=cp_audio_play_close(&c->playback);if(!r)c->epoch=0;return r;}
uint32_t cp_audio_paced_begin(CP_AUDIO_PACED*c,const CP_AUDIO_WAVE_API*api,const uint32_t*lease,uint32_t epoch,uint32_t device,uint32_t rate,uint32_t channels,uint32_t frames,uint32_t latency,uint32_t now){uint32_t r;if(!c||c->active||c->playback.active||c->playback.closing||c->jitter.active)return CP_AUDIO_INVALID;
 r=cp_jitter_begin(&c->jitter,epoch,rate,channels,frames,latency);if(r)return CP_AUDIO_INVALID;
 r=cp_audio_play_begin(&c->playback,api,lease,epoch,device,rate,channels,now);if(r){cp_jitter_stop(&c->jitter);return r;}c->active=1;c->epoch=epoch;c->pending=c->dropped=c->submitted=0;return 0;
}
uint32_t cp_audio_paced_push(CP_AUDIO_PACED*c,uint32_t epoch,uint32_t sample,const uint8_t*p,uint32_t bytes,uint32_t now){if(!c||!c->active||epoch!=c->epoch)return CP_AUDIO_STALE;
 if(!c->playback.lease||*c->playback.lease!=c->playback.generation){cp_audio_paced_close(c);return CP_AUDIO_STALE;}
 if(c->playback.warming)return CP_AUDIO_WAIT;return cp_jitter_push(&c->jitter,epoch,sample,p,bytes,now);
}
uint32_t cp_audio_paced_step(CP_AUDIO_PACED*c,uint32_t now){uint32_t r,n,sample,i;if(!c)return CP_AUDIO_INVALID;if(!c->active)return c->playback.active?cp_audio_paced_close(c):CP_AUDIO_CLOSED;
 r=cp_audio_play_poll(&c->playback,now);if(r!=CP_AUDIO_OK&&r!=CP_AUDIO_WAIT){cp_audio_paced_close(c);return r;}if(c->playback.warming)return CP_AUDIO_WAIT;
 if(!c->pending){r=cp_jitter_pop(&c->jitter,c->epoch,c->pcm,sizeof c->pcm,&n,&sample,now);if(r==1)return CP_AUDIO_WAIT;if(r){cp_audio_paced_close(c);return r;}
  c->pending=n;c->pending_at=c->jitter.at+c->jitter.target_ms+(uint32_t)((uint64_t)(c->jitter.next-1)*c->jitter.frames*1000/c->jitter.rate);
 }
 if((int32_t)(now-c->pending_at)>(int32_t)(c->jitter.frames*1000/c->jitter.rate+20)){c->dropped++;c->pending=0;cp_crypto_wipe(c->pcm,sizeof c->pcm);return CP_AUDIO_WAIT;}
 r=cp_audio_play_submit(&c->playback,c->epoch,c->pcm,c->pending,now);if(r==CP_AUDIO_WAIT)return r;if(r){cp_audio_paced_close(c);return r;}
 c->pending=0;c->submitted++;for(i=0;i<sizeof c->pcm;i++)c->pcm[i]=0;return 0;
}
uint32_t cp_audio_paced_video_delay(CP_AUDIO_PACED*c,uint32_t epoch,uint32_t sample,uint32_t now,int32_t*delay){int32_t delta;int64_t ticks;if(delay)*delay=0;if(!c||!delay||!c->active||c->epoch!=epoch||!c->jitter.started||!c->playback.lease||*c->playback.lease!=c->playback.generation)return CP_AUDIO_STALE;
 delta=(int32_t)(sample-c->jitter.anchor);if(delta<0||delta>(int32_t)(c->jitter.rate*2))return CP_AUDIO_INVALID;ticks=(int64_t)delta*1000/c->jitter.rate;
 *delay=(int32_t)((c->jitter.at+c->jitter.target_ms+(uint32_t)ticks)-now);return 0;
}
