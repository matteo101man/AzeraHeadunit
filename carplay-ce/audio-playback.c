/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio-playback.h"
static int play_span(const void*p,uint32_t n){return p&&(uintptr_t)p<=UINTPTR_MAX-n;}
static int play_overlap(const void*a,uint32_t an,const void*b,uint32_t bn){return an&&bn&&(uintptr_t)a<(uintptr_t)b+bn&&(uintptr_t)b<(uintptr_t)a+an;}
static uint32_t play_fail(CP_AUDIO_PLAYBACK*c,uint32_t r){c->closing=1;if(!c->error)c->error=r;return r;}
static uint32_t play_driver(CP_AUDIO_PLAYBACK*c,uint32_t r,uint32_t result){if(!c->driver_error)c->driver_error=r;return play_fail(c,result);}
static int play_current(const CP_AUDIO_PLAYBACK*c){return c->lease&&*c->lease==c->generation;}
uint32_t cp_audio_play_close(CP_AUDIO_PLAYBACK*c){uint32_t i,r;if(!c)return CP_AUDIO_INVALID;if(!c->active)return 0;c->closing=1;
 if(c->wave){r=c->api.reset(c->wave);if(r)return play_driver(c,r,CP_AUDIO_WAIT);
  for(i=0;i<CP_AUDIO_PLAY_SLOTS;i++){CP_AUDIO_PLAY_BUFFER*b=&c->buffers[i];if(b->phase){r=c->api.unprepare(c->wave,&b->header);if(r)return play_driver(c,r,CP_AUDIO_WAIT);cp_crypto_wipe(b,sizeof(*b));}}
  r=c->api.close(c->wave);if(r)return play_driver(c,r,CP_AUDIO_WAIT);
 }cp_crypto_wipe(c,sizeof(*c));return 0;
}
uint32_t cp_audio_play_begin(CP_AUDIO_PLAYBACK*c,const CP_AUDIO_WAVE_API*api,const uint32_t*lease,uint32_t epoch,uint32_t device,uint32_t rate,uint32_t channels,uint32_t now){CP_AUDIO_WAVE_FORMAT f={0};uint32_t r;
 if(!c||c->active||c->wave||!epoch||!play_span(lease,4)||!*lease||!play_span(api,sizeof(*api))||play_overlap(c,sizeof(*c),lease,4)||play_overlap(c,sizeof(*c),api,sizeof(*api))||!api->open||!api->prepare||!api->write||!api->unprepare||!api->reset||!api->close||(channels!=1&&channels!=2)||(rate!=16000&&rate!=22050&&rate!=24000&&rate!=44100&&rate!=48000))return CP_AUDIO_INVALID;
 cp_crypto_wipe(c,sizeof(*c));c->api=*api;c->lease=lease;c->generation=*lease;c->epoch=epoch;c->rate=rate;c->channels=channels;c->active=1;c->warming=1;c->warm_at=now;
 f.format=1;f.channels=(uint16_t)channels;f.rate=rate;f.bytes_per_second=rate*channels*2;f.alignment=(uint16_t)(channels*2);f.bits=16;
 r=c->api.open(&c->wave,device,&f,(void*)cp_audio_play_callback,c);if(r||!c->wave)return play_driver(c,r?r:13,CP_AUDIO_CLOSED);return 0;
}
void cp_audio_play_callback(uint32_t wave,uint32_t msg,void*owner,uint32_t header,uint32_t unused){CP_AUDIO_PLAYBACK*c=owner;uint32_t i;(void)unused;if(!c||!c->active||msg!=0x3bd||!wave||wave!=c->wave)return;
 for(i=0;i<CP_AUDIO_PLAY_SLOTS;i++){CP_AUDIO_PLAY_BUFFER*b=&c->buffers[i];if((uintptr_t)&b->header==header&&(b->phase==2||b->phase==3)&&(b->header.flags&1))b->done=1;}
}
static uint32_t play_write(CP_AUDIO_PLAYBACK*c,CP_AUDIO_PLAY_BUFFER*b,const uint8_t*p,uint32_t n,uint32_t now){uint32_t j,r;for(j=0;j<n;j++)b->data[j]=p?p[j]:0;b->header.data=b->data;b->header.bytes=n;b->phase=1;
 r=c->api.prepare(c->wave,&b->header);if(r)return play_driver(c,r,CP_AUDIO_CLOSED);b->phase=2;r=c->api.write(c->wave,&b->header);if(r)return play_driver(c,r,CP_AUDIO_CLOSED);b->at=now;b->phase=3;return 0;
}
uint32_t cp_audio_play_poll(CP_AUDIO_PLAYBACK*c,uint32_t now){uint32_t i,r,pending=0;if(!c||!c->active)return CP_AUDIO_CLOSED;if(c->closing)return CP_AUDIO_CLOSED;if(!play_current(c))return play_fail(c,CP_AUDIO_STALE);
 if(c->warming&&(uint32_t)(now-c->warm_at)>=1500)return play_fail(c,CP_AUDIO_TIMEOUT);
 if(c->warming==1){for(i=0;i<CP_AUDIO_PLAY_SLOTS;i++){r=play_write(c,&c->buffers[i],0,c->rate/100*c->channels*2,now);if(r)return r;}c->warming=2;}
 for(i=0;i<CP_AUDIO_PLAY_SLOTS;i++){CP_AUDIO_PLAY_BUFFER*b=&c->buffers[i];if(b->phase==3){if(b->done&&(b->header.flags&1)){r=c->api.unprepare(c->wave,&b->header);if(r)return play_driver(c,r,CP_AUDIO_CLOSED);cp_crypto_wipe(b,sizeof(*b));}else{pending=1;if(!c->warming&&(uint32_t)(now-b->at)>=500)return play_fail(c,CP_AUDIO_TIMEOUT);}}}
 if(c->warming&&!pending)c->warming=0;return c->warming?CP_AUDIO_WAIT:0;
}
uint32_t cp_audio_play_submit(CP_AUDIO_PLAYBACK*c,uint32_t epoch,const uint8_t*p,uint32_t n,uint32_t now){uint32_t i,r;CP_AUDIO_PLAY_BUFFER*b=0;
 if(!c||!c->active||!epoch||epoch!=c->epoch)return CP_AUDIO_STALE;if(c->closing)return CP_AUDIO_CLOSED;if(!play_current(c))return play_fail(c,CP_AUDIO_STALE);
 if(!n||n>CP_AUDIO_MAX||n%(c->channels*2)||n>c->rate/20*c->channels*2||!play_span(p,n)||play_overlap(p,n,c,sizeof(*c)))return CP_AUDIO_INVALID;
 r=cp_audio_play_poll(c,now);if(r)return r;for(i=0;i<CP_AUDIO_PLAY_SLOTS;i++)if(!c->buffers[i].phase){b=&c->buffers[i];break;}if(!b)return CP_AUDIO_WAIT;
 return play_write(c,b,p,n,now);
}
