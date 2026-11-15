/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio-receiver.h"
static void ar_unpace(CP_AUDIO_RECEIVER*c){if(c->config.jitter)cp_jitter_stop(c->config.jitter);c->paced_bytes=c->paced_at=0;}
static uint32_t ar_current(const CP_AUDIO_RECEIVER*c){return c&&c->bound&&!c->closing&&c->control&&c->control->active&&c->control->epoch==c->epoch&&c->session&&c->session->bound;}
static uint32_t ar_granted(const CP_AUDIO_RECEIVER*c){return c->config.output_lease&&*c->config.output_lease&&(!c->playback.active||*c->config.output_lease==c->playback.generation);}
static uint32_t ar_clean(CP_AUDIO_RECEIVER*c){uint32_t r=cp_audio_play_close(&c->playback);if(c->session&&c->session->closing)cp_audio_session_step(c->session,0);if(r||c->playback.active||(c->session&&c->session->closing))return CP_CHANNEL_WAIT;c->closing=0;c->session=0;c->control=0;c->base=0;cp_crypto_wipe(&c->config,sizeof c->config);return CP_CHANNEL_CLOSED;}
void cp_audio_receiver_stop(CP_AUDIO_RECEIVER*c){if(!c)return;ar_unpace(c);c->bound=c->pending_token=0;c->closing=1;cp_crypto_wipe(c->pcm,sizeof c->pcm);cp_audio_play_close(&c->playback);if(c->session)cp_audio_session_stop(c->session);c->control=0;ar_clean(c);}
static void ar_stop(void*user){cp_audio_receiver_stop(user);}
static void ar_drop(CP_AUDIO_RECEIVER*c){ar_unpace(c);cp_crypto_wipe(c->pcm,sizeof c->pcm);cp_audio_ip6_stop(&c->session->audio);cp_audio_play_close(&c->playback);}
uint32_t cp_audio_receiver_output_ready(void*user){CP_AUDIO_RECEIVER*c=user;if(!ar_current(c))return 0;if(!c->pending_token)return 1;return ar_granted(c)&&c->playback.active&&!c->playback.closing&&!c->playback.warming;}
static uint32_t ar_prepare(void*user,uint32_t epoch,const uint8_t*p,uint32_t n,uint32_t now,const uint8_t**reply,uint32_t*bytes,uint32_t*cookie){CP_AUDIO_RECEIVER*c=user;CP_AUDIO_OFFER offer;uint32_t audio=0,r;
 *reply=0;*bytes=*cookie=0;if(!ar_current(c)||epoch!=c->epoch)return 470;
 /* The child performs complete authentication/offer validation before keys.
  * Parsing here only identifies an exact implemented PCM output format. */
 r=cp_audio_offer(&c->session->session->screen.parser,p,n,&offer);audio=!r;
 if(audio){
  if(!c->control->encrypted||c->control->input_closed||c->control->pair.state!=CP_PV_CLAIMED)return 470;
  if(!c->session->session->committed)return 400;
  if(!ar_granted(c)||c->playback.active||c->session->audio.active||c->session->audio.owned||c->session->audio.closing)return 500;
  if(offer.frames>c->session->config.capacity/(offer.channels*2))return 400;
  if(c->config.jitter){
   if(!offer.frames||c->config.latency_ms>offer.frames*8000u/offer.rate||cp_jitter_begin(c->config.jitter,epoch,offer.rate,offer.channels,offer.frames,c->config.latency_ms))return 400;
  }
  r=cp_audio_play_begin(&c->playback,c->config.wave,c->config.output_lease,epoch,c->config.device,offer.rate,offer.channels,now);
  if(!r)r=cp_audio_play_poll(&c->playback,now);
  if(r!=CP_AUDIO_OK&&r!=CP_AUDIO_WAIT){ar_unpace(c);c->error=r;cp_audio_play_close(&c->playback);return 500;}
 }
 r=c->base->prepare(c->session,epoch,p,n,now,reply,bytes,cookie);
 if(audio){if(r==200)c->pending_token=*cookie;else{ar_unpace(c);cp_audio_play_close(&c->playback);}}return r;
}
static uint32_t ar_record(void*user,uint32_t epoch,const uint8_t*p,uint32_t n,uint32_t now,const uint8_t**reply,uint32_t*bytes,uint32_t*cookie){CP_AUDIO_RECEIVER*c=user;if(!ar_current(c)||epoch!=c->epoch){*reply=0;*bytes=*cookie=0;return 470;}return c->base->record(c->session,epoch,p,n,now,reply,bytes,cookie);}
static uint32_t ar_commit(void*user,uint32_t epoch,uint32_t cookie,uint32_t now){CP_AUDIO_RECEIVER*c=user;uint32_t r;if(!ar_current(c)||epoch!=c->epoch)return CP_CHANNEL_STALE;if(c->pending_token==cookie&&!cp_audio_receiver_output_ready(c))return CP_CHANNEL_STALE;r=c->base->commit(c->session,epoch,cookie,now);if(!r&&cookie==c->pending_token)c->pending_token=0;return r;}
static uint32_t ar_teardown(void*user,uint32_t epoch,const uint8_t*p,uint32_t n,uint32_t now){CP_AUDIO_RECEIVER*c=user;uint32_t r;if(!ar_current(c)||epoch!=c->epoch)return 470;r=c->base->teardown(c->session,epoch,p,n,now);if(!c->session->audio.active){ar_unpace(c);cp_crypto_wipe(c->pcm,sizeof c->pcm);if(cp_audio_play_close(&c->playback)&&r==200)r=500;}return r;}
static const CP_CHANNEL_MEDIA ar_ops={ar_prepare,ar_commit,ar_teardown,ar_stop,ar_record};
static uint32_t ar_span(const void*p,uint32_t n){return p&&(uintptr_t)p<=UINTPTR_MAX-n;}
static uint32_t ar_overlap(const void*a,uint32_t an,const void*b,uint32_t bn){return (uintptr_t)a<(uintptr_t)b+bn&&(uintptr_t)b<(uintptr_t)a+an;}
uint32_t cp_audio_receiver_bind(CP_AUDIO_RECEIVER*c,CP_AUDIO_SESSION*a,CP_SESSION_SETUP*s,CP_CONTROL_CHANNEL*control,uint32_t epoch,const CP_SESSION_SETUP_CONFIG*sc,const CP_AUDIO_SESSION_CONFIG*ac,const CP_AUDIO_RECEIVER_CONFIG*cfg){uint32_t r;
 if(!c||!a||!s||!control||!sc||!ac||!cfg||!cfg->wave||!ar_span(cfg->output_lease,4)||cfg->output_lease==sc->screen.lease||cfg->output_lease==ac->input_lease||c->bound||c->closing||c->session||c->control||c->playback.active)return CP_CHANNEL_INVALID;
 if(!cfg->wave->open||!cfg->wave->prepare||!cfg->wave->write||!cfg->wave->unprepare||!cfg->wave->reset||!cfg->wave->close)return CP_CHANNEL_INVALID;
 if(cfg->jitter&&(!ar_span(cfg->jitter,sizeof(*cfg->jitter))||cfg->jitter->active||cfg->latency_ms<20||cfg->latency_ms>120||ar_overlap(cfg->jitter,sizeof(*cfg->jitter),c,sizeof(*c))||ar_overlap(cfg->jitter,sizeof(*cfg->jitter),a,sizeof(*a))||ar_overlap(cfg->jitter,sizeof(*cfg->jitter),s,sizeof(*s))||ar_overlap(cfg->jitter,sizeof(*cfg->jitter),control,sizeof(*control))||ar_overlap(cfg->jitter,sizeof(*cfg->jitter),cfg,sizeof(*cfg))||ar_overlap(cfg->jitter,sizeof(*cfg->jitter),cfg->output_lease,4)||ar_overlap(cfg->jitter,sizeof(*cfg->jitter),ac->plain,ac->capacity)||ar_overlap(cfg->jitter,sizeof(*cfg->jitter),sc->screen.plain,sc->screen.capacity)||ar_overlap(cfg->jitter,sizeof(*cfg->jitter),sc->screen.body,sc->screen.capacity)))return CP_CHANNEL_INVALID;
 if(ar_overlap(c,sizeof(*c),a,sizeof(*a))||ar_overlap(c,sizeof(*c),s,sizeof(*s))||ar_overlap(c,sizeof(*c),control,sizeof(*control))||ar_overlap(c,sizeof(*c),sc,sizeof(*sc))||ar_overlap(c,sizeof(*c),ac,sizeof(*ac))||ar_overlap(c,sizeof(*c),cfg,sizeof(*cfg))||ar_overlap(c,sizeof(*c),cfg->output_lease,4)||ar_overlap(c,sizeof(*c),cfg->wave,sizeof(*cfg->wave))||ar_overlap(c,sizeof(*c),sc->screen.body,sc->screen.capacity)||ar_overlap(c,sizeof(*c),sc->screen.plain,sc->screen.capacity)||ar_overlap(c,sizeof(*c),ac->plain,ac->capacity))return CP_CHANNEL_INVALID;
 if(ar_overlap(cfg->output_lease,4,a,sizeof(*a))||ar_overlap(cfg->output_lease,4,s,sizeof(*s))||ar_overlap(cfg->output_lease,4,control,sizeof(*control))||ar_overlap(cfg->output_lease,4,ac->plain,ac->capacity)||ar_overlap(cfg->output_lease,4,sc->screen.body,sc->screen.capacity)||ar_overlap(cfg->output_lease,4,sc->screen.plain,sc->screen.capacity))return CP_CHANNEL_INVALID;
 r=cp_audio_session_bind(a,s,control,epoch,sc,ac);if(r)return r;c->session=a;c->control=control;c->base=control->media;c->config=*cfg;c->epoch=epoch;c->bound=1;c->pending_token=c->error=c->submitted=c->expired=c->paced_bytes=c->paced_at=0;control->media=&ar_ops;control->media_user=c;return 0;
}
static uint32_t ar_paced(CP_AUDIO_RECEIVER*c,uint32_t now){uint32_t r,n,token,sample;const uint8_t*p;CP_AUDIO_JITTER*j=c->config.jitter;
 if(!c->paced_bytes){
  r=cp_audio_ip6_output(&c->session->audio,c->epoch,&p,&n,&token,now);
  if(!r){r=cp_audio_pcm16(c->pcm,p,n);if(!r)r=cp_jitter_push(j,c->epoch,c->session->audio.stream.sample,c->pcm,n,now);cp_crypto_wipe(c->pcm,sizeof c->pcm);
   if(r&&r!=CP_AUDIO_STALE&&r!=CP_AUDIO_REPLAY){c->error=r;ar_drop(c);return 0;}
   r=cp_audio_ip6_consume(&c->session->audio,c->epoch,token,now);if(r){c->error=r;ar_drop(c);return 0;}
  }else if(r!=CP_AUDIO_WAIT&&r!=CP_AUDIO_TIMEOUT){c->error=r;ar_drop(c);return 0;}
  r=cp_jitter_pop(j,c->epoch,c->pcm,sizeof c->pcm,&n,&sample,now);if(r==CP_AUDIO_WAIT)return 0;if(r){c->error=r;ar_drop(c);return 0;}
  c->paced_bytes=n;c->paced_at=j->at+j->target_ms+(uint32_t)((uint64_t)(j->next-1)*j->frames*1000/j->rate);
 }
 if((int32_t)(now-c->paced_at)>(int32_t)(j->frames*1000/j->rate+20)){c->expired++;c->paced_bytes=0;cp_crypto_wipe(c->pcm,sizeof c->pcm);return 0;}
 r=cp_audio_play_submit(&c->playback,c->epoch,c->pcm,c->paced_bytes,now);if(r==CP_AUDIO_WAIT)return 0;if(r){c->error=r;ar_drop(c);return 0;}
 c->paced_bytes=0;c->submitted++;cp_crypto_wipe(c->pcm,sizeof c->pcm);return 0;
}
uint32_t cp_audio_receiver_step(CP_AUDIO_RECEIVER*c,uint32_t now){uint32_t r,n,token,expired;const uint8_t*p;
 if(!c)return CP_CHANNEL_INVALID;if(c->closing)return ar_clean(c);if(!ar_current(c)){if(c->bound)cp_audio_receiver_stop(c);return CP_CHANNEL_CLOSED;}
 if(c->playback.active){
  if(c->playback.closing){cp_audio_play_close(&c->playback);}
  else{r=cp_audio_play_poll(&c->playback,now);if(r!=CP_AUDIO_OK&&r!=CP_AUDIO_WAIT){c->error=r;ar_drop(c);if(c->pending_token){cp_audio_receiver_stop(c);return CP_CHANNEL_INVALID;}}}
 }
 expired=c->session->audio.expired;r=cp_audio_session_step(c->session,now);c->expired+=c->session->audio.expired-expired;if(r!=CP_CHANNEL_OK&&r!=CP_CHANNEL_WAIT){c->error=r;cp_audio_receiver_stop(c);return CP_CHANNEL_INVALID;}
 if(!c->session->audio.active){ar_unpace(c);if(c->playback.active)cp_audio_play_close(&c->playback);return 0;}
 if(c->pending_token||!c->session->audio.recorded||!c->playback.active||c->playback.warming)return CP_CHANNEL_WAIT;
 if(c->config.jitter)return ar_paced(c,now);
 r=cp_audio_ip6_output(&c->session->audio,c->epoch,&p,&n,&token,now);if(r==CP_AUDIO_WAIT)return 0;if(r==CP_AUDIO_TIMEOUT){c->expired++;return 0;}if(r){c->error=r;ar_drop(c);return 0;}
 r=cp_audio_pcm16(c->pcm,p,n);if(!r)r=cp_audio_play_submit(&c->playback,c->epoch,c->pcm,n,now);cp_crypto_wipe(c->pcm,sizeof c->pcm);if(r==CP_AUDIO_WAIT)return 0;if(r){c->error=r;ar_drop(c);return 0;}
 r=cp_audio_ip6_consume(&c->session->audio,c->epoch,token,now);if(r){c->error=r;ar_drop(c);return 0;}c->submitted++;return 0;
}
