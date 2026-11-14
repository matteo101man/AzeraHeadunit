#include "speech-input.h"
static GM_SPEECH_INPUT*gm_input_sdk_owner;
static int gm_input_engine_empty(const GM_SPEECH_ENGINE*e){return e&&e->phase==GM_ENGINE_EMPTY&&!e->root&&!e->plain&&!e->ppl&&!e->vad&&!e->vde&&!e->cnc&&!e->orphaned&&!e->assets;}
static GM_SPEECH_INPUT*gm_input_context(void*context){
 if(!gm_input_sdk_owner)return context;
 if(context!=gm_input_sdk_owner->sdk_token||!context||*(GM_U32*)context!=(GM_U32)gm_input_sdk_owner)return 0;
 return gm_input_sdk_owner;
}
static GM_U32 gm_speech_input_open(void*context,GM_U32 rate){GM_SPEECH_INPUT*s=gm_input_sdk_owner?gm_input_sdk_owner:context;GM_U32 result;
 if(!s||!s->bound||!s->armed||!s->clock)return 1;
 if(gm_input_sdk_owner){
  /* Callback pointer is trusted SDK-owned writable storage. Never publish a
   * token until driver acquisition succeeds; retain association on ambiguity. */
  if(!context||context==(void*)s||s->capture.phase!=GM_INPUT_CLOSED||s->capture.wave)return 1;
  if(s->sdk_token&&s->sdk_token!=context)return 1;
  if(*(GM_U32*)context)return 1;
  s->sdk_token=context;
 }
 result=gm_input_open(&s->capture,&s->api,s->epoch,rate,s->clock());
 if(result!=GM_OK)return 1;
 if(gm_input_sdk_owner)*s->sdk_token=(GM_U32)s;
 return 0;
}
static GM_U32 gm_speech_input_close(void*context){GM_SPEECH_INPUT*s=gm_input_context(context);
 /* SDK may close an already released token; never resolve a foreign slot. */
 if(!s&&gm_input_sdk_owner&&context==gm_input_sdk_owner->sdk_token&&context&& !*(GM_U32*)context&&gm_input_sdk_owner->capture.phase==GM_INPUT_CLOSED&&!gm_input_sdk_owner->capture.wave)return 0;
 if(!s||gm_input_close(&s->capture)!=GM_OK)return 1;
 if(s->sdk_token)*s->sdk_token=0;return 0;
}
static GM_U32 gm_speech_input_start(void*context){GM_SPEECH_INPUT*s=gm_input_context(context);
 if(!s||!s->armed||!s->clock)return 1;
 return gm_input_start(&s->capture,s->epoch,s->clock())==GM_OK?0:1;
}
static GM_U32 gm_speech_input_get(void*context,const void**data,GM_U32*samples){GM_SPEECH_INPUT*s=gm_input_context(context);GM_U32 e;
 if(data)*data=0;if(samples)*samples=0;
 if(!s||!s->armed||!s->clock)return 1;
 e=gm_input_get(&s->capture,data,samples,s->clock());
 /* SDK Read accepts success with no bytes while awaiting the first/next
  * frame. Treating ordinary ring-empty backpressure as failure aborts Run.
  * A duplicate borrow, revoked owner or driver fault remains an error. */
 return e==GM_OK||(e==GM_BUSY&&!s->capture.borrowed)?0:1;
}
static GM_U32 gm_speech_input_return(void*context,const void*data){GM_SPEECH_INPUT*s=gm_input_context(context);return s&&gm_input_return(&s->capture,data)==GM_OK?0:1;}
static GM_U32 gm_speech_input_has(void*context){GM_SPEECH_INPUT*s=gm_input_context(context);return s&&s->armed?gm_input_has(&s->capture):0;}
static GM_U32 gm_speech_input_stop(void*context){GM_SPEECH_INPUT*s=gm_input_context(context);return s&&gm_input_stop(&s->capture)==GM_OK?0:1;}
void gm_speech_input_init(GM_SPEECH_INPUT*s){GM_U32 i;if(s==gm_input_sdk_owner)return;if(s)for(i=0;i<sizeof *s;i++)((GM_U8*)s)[i]=0;}
GM_U32 gm_speech_input_bind(GM_SPEECH_INPUT*s,const GM_INPUT_API*api,GM_U32 epoch,GM_U32(*clock)(void)){
 if(!s||!api||!epoch||!clock)return GM_INVALID;
 if(s->bound||s->capture.phase!=GM_INPUT_CLOSED||s->capture.wave)return GM_BUSY;
 if(!api->open||!api->prepare||!api->add||!api->start||!api->reset||!api->unprepare||!api->close)return GM_UNAVAILABLE;
 s->api=*api;s->epoch=epoch;s->clock=clock;s->bound=s->armed=1;
 s->table[0]=36;s->table[1]=(GM_U32)s;s->table[2]=(GM_U32)gm_speech_input_open;
 s->table[3]=(GM_U32)gm_speech_input_close;s->table[4]=(GM_U32)gm_speech_input_start;
 s->table[5]=(GM_U32)gm_speech_input_get;s->table[6]=(GM_U32)gm_speech_input_return;
 s->table[7]=(GM_U32)gm_speech_input_has;s->table[8]=(GM_U32)gm_speech_input_stop;
 return GM_OK;
}
void gm_speech_input_revoke(GM_SPEECH_INPUT*s){if(s){s->armed=0;gm_input_revoke(&s->capture);}}

GM_U32 gm_speech_input_sdk_attach(GM_SPEECH_INPUT*s,GM_SPEECH_ENGINE*e){
 if(!s||!e)return GM_INVALID;
 if(gm_input_sdk_owner||s->sdk_engine||s->sdk_token)return GM_BUSY;
 if(!s->bound||!s->armed||s->capture.phase!=GM_INPUT_CLOSED||s->capture.wave||!gm_input_engine_empty(e))return GM_UNAVAILABLE;
 s->sdk_engine=e;gm_input_sdk_owner=s;return GM_OK;
}
GM_U32 gm_speech_input_sdk_release(GM_SPEECH_INPUT*s){
 if(!s)return GM_INVALID;
 if(gm_input_sdk_owner!=s||!s->sdk_engine)return GM_REJECTED;
 if(s->armed||!gm_input_engine_empty(s->sdk_engine)||s->capture.phase!=GM_INPUT_CLOSED||s->capture.wave||s->capture.borrowed)return GM_BUSY;
 /* Slot belongs to the DLL and may no longer be mapped. Do not touch it after
  * SDK close; discard only our association, before library unload. */
 s->sdk_token=0;s->sdk_engine=0;gm_input_sdk_owner=0;return GM_OK;
}
