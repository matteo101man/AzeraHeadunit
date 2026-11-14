#include "speech-output.h"
static int gm_output_allowed(GM_SPEECH_OUTPUT*s){
 return s&&s->bound&&s->armed&&s->grant&&s->grant->phase==GM_SPEECH_GRANTED&&
  !s->grant->detached&&s->grant->epoch&&
  (s->playback.phase==GM_PCM_CLOSED||s->grant->epoch==s->playback.grant_epoch);
}
static GM_U32 gm_output_failure(GM_SPEECH_OUTPUT*s,GM_U32 e){
 if(s){s->failed=1;s->error=e?e:13;if(!s->cause_error)s->cause_error=s->error;}return 1;
}
static GM_U32 gm_output_noop(void*context){(void)context;return 0;}
static GM_U32 gm_output_open(void*context){GM_SPEECH_OUTPUT*s=context;GM_U32 result;
 if(!gm_output_allowed(s))return gm_output_failure(s,5);
 if(s->playback.phase!=GM_PCM_CLOSED||s->playback.wave)return gm_output_failure(s,170);
 result=gm_pcm_open(&s->playback,&s->api,s->grant);
 if(result!=GM_OK)return gm_output_failure(s,s->playback.error);
 s->playing=1;s->cancelled=s->failed=s->error=s->cause_error=0;return 0;
}
static GM_U32 gm_output_put(void*context,const void*data,GM_U32 samples){
 GM_SPEECH_OUTPUT*s=context;GM_U32 start,tries=0,result;
 if(!s)return 1;
 if(!gm_output_allowed(s)||!s->playing||s->failed)return gm_output_failure(s,5);
 if(samples>GM_PCM_BYTES/2||(!data&&samples))return gm_output_failure(s,87);
 /* Factory Break interrupts pending writes without reporting driver failure.
  * The owner closes/reset playback in Close, after this write has returned. */
 if(s->cancelled)return 0;
 if(!samples)return 0;
 start=s->clock();
 for(;;){
  if(!gm_output_allowed(s))return gm_output_failure(s,5);
  if(s->cancelled)return 0;
  result=gm_pcm_submit(&s->playback,s->grant,data,samples*2,s->clock());
  if(result==GM_SUBMITTED)return 0;
  if(result!=GM_BUSY)return gm_output_failure(s,s->playback.error);
  /* Only queue-full refusal is retried: it has not submitted this buffer.
   * Unknown driver writes are never replayed. Bound even a stopped clock. */
  if((GM_U32)(s->clock()-start)>=GM_OUTPUT_QUEUE_WAIT_MS||tries++>=GM_OUTPUT_QUEUE_WAIT_MS/10)
   return gm_output_failure(s,1460);
  s->wait(10);
 }
}
static GM_U32 gm_output_break(void*context){GM_SPEECH_OUTPUT*s=context;
 if(!s||!s->bound)return 1;
 /* May arrive on the SDK Stop thread. Never mutate driver-owned buffers here. */
 s->cancelled=1;return 0;
}
static GM_U32 gm_output_close(void*context){GM_SPEECH_OUTPUT*s=context;GM_U32 i,pending,start,tries=0,result,failed;
 if(!s||!s->bound)return 1;
 start=s->clock();
 while(s->playback.phase==GM_PCM_READY&&!s->cancelled&&!s->failed){
  if(!gm_output_allowed(s)){gm_output_failure(s,5);break;}
  result=gm_pcm_poll(&s->playback,s->clock());
  if(result!=GM_OK){gm_output_failure(s,s->playback.error);break;}
  pending=0;for(i=0;i<GM_PCM_SLOTS;i++)if(s->playback.buffers[i].phase!=GM_PCM_FREE)pending++;
  if(!pending)break;
  if((GM_U32)(s->clock()-start)>=GM_OUTPUT_DRAIN_WAIT_MS||tries++>=GM_OUTPUT_DRAIN_WAIT_MS/10){
   gm_output_failure(s,1460);break;
  }
  s->wait(10);
 }
 failed=s->failed;
 /* Explicit close may clean an uncertain stream, but cannot turn its failed
  * playback/drain outcome into success. Driver-owned storage remains static. */
 result=gm_pcm_close(&s->playback);
 if(result!=GM_OK)return gm_output_failure(s,s->playback.error);
 s->playing=0;return failed?1:0;
}
void gm_speech_output_init(GM_SPEECH_OUTPUT*s){GM_U32 i;if(s)for(i=0;i<sizeof *s;i++)((GM_U8*)s)[i]=0;}
GM_U32 gm_speech_output_bind(GM_SPEECH_OUTPUT*s,const GM_PCM_API*api,const GM_SPEECH_USE*grant,GM_U32(*clock)(void),void(*wait)(GM_U32)){
 if(!s||!api||!grant||!clock||!wait)return GM_INVALID;
 if(s->bound||s->playback.phase!=GM_PCM_CLOSED||s->playback.wave)return GM_BUSY;
 if(!api->open||!api->prepare||!api->write||!api->unprepare||!api->reset||!api->close)return GM_UNAVAILABLE;
 s->api=*api;s->grant=grant;s->clock=clock;s->wait=wait;s->bound=s->armed=1;
 s->table[0]=36;s->table[1]=(GM_U32)s;
 s->table[2]=(GM_U32)gm_output_noop;s->table[3]=(GM_U32)gm_output_noop;
 s->table[4]=(GM_U32)gm_output_open;s->table[5]=(GM_U32)gm_output_put;
 s->table[6]=(GM_U32)gm_output_break;s->table[7]=(GM_U32)gm_output_close;
 s->table[8]=(GM_U32)gm_output_noop;return GM_OK;
}
void gm_speech_output_revoke(GM_SPEECH_OUTPUT*s){if(s)s->armed=0;}
