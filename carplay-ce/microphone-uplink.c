/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "microphone-uplink.h"
uint32_t cp_mic_uplink_current(CP_MIC_UPLINK*c){CP_AUDIO_IP6*a;return c&&c->active&&(a=c->audio)&&a->active&&!a->closing&&a->epoch==c->session_epoch&&a->committed&&a->recorded&&a->config.input_lease&&*a->config.input_lease==c->input_generation&&a->input_generation==c->input_generation;}
void cp_mic_uplink_stop(CP_MIC_UPLINK*c){CP_AUDIO_IP6*a;if(!c)return;a=c->audio;
 /* Dedicated uplink owner only. Burn any queued nonce, preserve output/keys. */
 if(a&&a->epoch==c->session_epoch&&a->input_generation==c->input_generation){cp_crypto_wipe(a->tx,sizeof a->tx);a->queued=a->queued_at=a->queued_bytes=0;}
 gm_mic_stop(&c->dsp);cp_crypto_wipe(c->pcm,sizeof c->pcm);cp_crypto_wipe(c->wire,sizeof c->wire);c->active=0;c->audio=0;c->source=c->capture_epoch=c->session_epoch=c->input_generation=0;
}
uint32_t cp_mic_uplink_begin(CP_MIC_UPLINK*c,CP_AUDIO_IP6*a,uint32_t source,uint32_t capture_epoch,uint32_t gain){uint32_t r;
 if(!c||c->active||c->audio||!a||!a->active||a->closing||!a->committed||!a->recorded||a->queued||!a->config.input_lease||!*a->config.input_lease||*a->config.input_lease!=a->input_generation||a->config.channels!=1||!a->config.frames||a->config.frames>GM_MIC_FRAME_MAX||a->config.frames*2>sizeof c->pcm||gain<GM_MIC_GAIN_MIN||gain>GM_MIC_GAIN_MAX)return CP_AUDIO_INVALID;
 if(!c->dsp.gain)gm_mic_init(&c->dsp);r=gm_mic_activate(&c->dsp,source,capture_epoch);if(r)return CP_AUDIO_INVALID;if(gm_mic_gain(&c->dsp,gain)){gm_mic_stop(&c->dsp);return CP_AUDIO_INVALID;}
 c->audio=a;c->source=source;c->capture_epoch=capture_epoch;c->session_epoch=a->epoch;c->input_generation=a->input_generation;c->active=1;c->accepted=c->failed=0;return 0;
}
uint32_t cp_mic_uplink_submit(CP_MIC_UPLINK*c,uint32_t source,uint32_t capture_epoch,uint32_t sequence,const uint8_t*pcm,uint32_t samples,uint32_t captured_at,uint32_t now){uint32_t i,r;
 if(!cp_mic_uplink_current(c)){cp_mic_uplink_stop(c);return CP_AUDIO_STALE;}
 if(source!=c->source||capture_epoch!=c->capture_epoch||!pcm||samples!=c->audio->config.frames||samples*2>sizeof c->pcm)return CP_AUDIO_INVALID;
 if(c->audio->queued)return CP_AUDIO_WAIT;
 for(i=0;i<samples*2;i++)c->pcm[i]=pcm[i];r=gm_mic_process(&c->dsp,source,capture_epoch,sequence,c->pcm,samples,captured_at,now);
 if(r){cp_crypto_wipe(c->pcm,sizeof c->pcm);return CP_AUDIO_STALE;}
 r=cp_audio_pcm16(c->wire,c->pcm,samples*2);if(!r)r=cp_audio_ip6_send(c->audio,c->session_epoch,c->wire,samples*2,samples,now);
 cp_crypto_wipe(c->pcm,sizeof c->pcm);cp_crypto_wipe(c->wire,sizeof c->wire);
 if(r==CP_AUDIO_OK||r==CP_AUDIO_WAIT)c->accepted++;else c->failed++;return r;
}
