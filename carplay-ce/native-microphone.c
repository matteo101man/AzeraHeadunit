/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native-microphone.h"
static void nm_callback(uint32_t wave,uint32_t message,void*context,uint32_t header,uint32_t unused){CP_NATIVE_MIC*c=context;uint32_t k;if(!c)return;
 if(c->active&&!c->closing&&c->clock&&wave&&wave==c->capture.wave&&message==0x3c0&&(c->capture.phase==GM_INPUT_STARTING||c->capture.phase==GM_INPUT_RUNNING))
  for(k=0;k<GM_INPUT_SLOTS;k++){GM_INPUT_BUFFER*b=&c->capture.buffers[k];if(header==(uint32_t)(uintptr_t)&b->header&&(b->header.flags&1)&&(b->phase==GM_INPUT_SUBMITTING||b->phase==GM_INPUT_QUEUED)){c->captured[k]=c->clock();c->stamped[k]=1;break;}}
 gm_input_callback(wave,message,context,header,unused);
}
static uint32_t nm_open(uint32_t*h,uint32_t device,const GM_PCM_FORMAT*f,void*callback,void*context){CP_NATIVE_MIC*c=context;if(!c||callback!=(void*)gm_input_callback||!c->backend.open)return 13;return c->backend.open(h,device,f,(void*)nm_callback,context);}
uint32_t cp_native_mic_close(CP_NATIVE_MIC*c){uint32_t r,i;if(!c)return CP_AUDIO_INVALID;c->active=0;c->closing=1;
 if(c->uplink)cp_mic_uplink_stop(c->uplink);c->used=0;cp_crypto_wipe(c->staging,sizeof c->staging);gm_input_revoke(&c->capture);r=gm_input_close(&c->capture);if(r)return CP_AUDIO_WAIT;
 for(i=0;i<GM_INPUT_SLOTS;i++)c->captured[i]=c->stamped[i]=0;c->closing=0;c->uplink=0;c->clock=0;return 0;
}
uint32_t cp_native_mic_begin(CP_NATIVE_MIC*c,CP_MIC_UPLINK*u,const GM_INPUT_API*api,uint32_t(*clock)(void)){GM_INPUT_API wrapped;uint32_t r;
 if(!c||c->active||c->closing||c->capture.wave||!u||!cp_mic_uplink_current(u)||u->source!=GM_MIC_CAR||u->audio->config.rate!=16000||!api||!api->open||!clock)return CP_AUDIO_INVALID;
 c->backend=*api;c->uplink=u;c->clock=clock;c->epoch=u->capture_epoch;c->sequence=c->used=c->packets=c->dropped=0;c->active=1;wrapped=*api;wrapped.open=nm_open;
 gm_input_init(&c->capture);r=gm_input_open(&c->capture,&wrapped,c->epoch,16000,clock());if(!r)r=gm_input_start(&c->capture,c->epoch,clock());if(r){cp_native_mic_close(c);return CP_AUDIO_CLOSED;}return 0;
}
uint32_t cp_native_mic_step(CP_NATIVE_MIC*c,uint32_t now){const void*data;uint32_t n,slot,tick,at,j,need,packet,r,passes,before;
 if(!c)return CP_AUDIO_INVALID;if(c->closing)return cp_native_mic_close(c);if(!c->active)return CP_AUDIO_CLOSED;
 if(!cp_mic_uplink_current(c->uplink)){cp_native_mic_close(c);return CP_AUDIO_STALE;}
 if(gm_input_poll(&c->capture,now)){cp_native_mic_close(c);return CP_AUDIO_CLOSED;}
 packet=c->uplink->audio->config.frames*2;
 for(passes=0;passes<GM_INPUT_SLOTS&&gm_input_has(&c->capture);passes++){
  data=0;n=0;if(gm_input_get(&c->capture,&data,&n,now)){cp_native_mic_close(c);return CP_AUDIO_CLOSED;}slot=c->capture.borrowed-1;tick=c->captured[slot];at=0;
  if(!c->stamped[slot]||!n||now-tick>GM_MIC_FRESH_MS){c->used=0;c->dropped++;}
  else while(at<n*2){
   if(c->used&&now-c->first_at>GM_MIC_FRESH_MS){c->used=0;c->dropped++;}
   if(!c->used)c->first_at=tick-(n-at/2)*1000/16000;
   need=packet-c->used;if(need>n*2-at)need=n*2-at;
   for(j=0;j<need;j++)c->staging[c->used+j]=((const uint8_t*)data)[at+j];c->used+=need;at+=need;
   if(c->used==packet){if(c->sequence==0xffffffffu){gm_input_return(&c->capture,data);cp_native_mic_close(c);return CP_AUDIO_LIMIT;}
    before=c->uplink->accepted;r=cp_mic_uplink_submit(c->uplink,GM_MIC_CAR,c->epoch,++c->sequence,c->staging,packet/2,c->first_at,now);
    if(c->uplink->accepted>before&&(r==CP_AUDIO_OK||r==CP_AUDIO_WAIT))c->packets++;else c->dropped++;
    c->used=0;cp_crypto_wipe(c->staging,sizeof c->staging);
   }
  }
  c->stamped[slot]=0;if(gm_input_return(&c->capture,data)){cp_native_mic_close(c);return CP_AUDIO_CLOSED;}
 }return 0;
}
