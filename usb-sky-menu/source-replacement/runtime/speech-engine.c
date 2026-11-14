#include "speech-engine.h"
void gm_speech_engine_init(GM_SPEECH_ENGINE*s){GM_U32 i;GM_U8*p=(GM_U8*)s;if(s)for(i=0;i<sizeof *s;i++)p[i]=0;}
static int gm_engine_table(const GM_U32*p,GM_U32 words,GM_U32 functions){GM_U32 i;if(p[0]!=words*4||!p[1])return 0;for(i=2;i<functions+2;i++)if(!p[i])return 0;return 1;}
static GM_U32 gm_engine_unknown(GM_SPEECH_ENGINE*s,GM_U32 e){s->phase=GM_ENGINE_UNKNOWN;s->error=e?e:13;if(!s->cause_error)s->cause_error=s->error;return GM_UNKNOWN;}
GM_U32 gm_speech_engine_begin(GM_SPEECH_ENGINE*s,GM_SPEECH_ASSETS*a,const GM_SPEECH_ENGINE_API*api,const GM_SPEECH_CALLBACKS*c,GM_U32 expert){GM_U32 i;GM_U8*p;
 if(!s||!a||!api||!c||expert>1)return GM_INVALID;
 if(s->phase!=GM_ENGINE_EMPTY)return GM_BUSY;
 if(a->phase!=GM_ASSETS_READY||a->pinned||a->language<1||a->language>3||!a->items[1].data||!a->items[1].bytes||!a->items[2].data||!a->items[2].bytes)return GM_UNAVAILABLE;
 if(!api->create||!api->ppl||!api->vad||!api->vde||!api->cnc||!api->suffix||!api->dictionary||!api->device_close||!api->ppl_close||!api->close)return GM_UNAVAILABLE;
 if(!gm_engine_table(c->service,7,5)||!gm_engine_table(c->audio_in,9,7)||!gm_engine_table(c->audio_out,9,7)||!gm_engine_table(c->generic,4,2)||!gm_engine_table(c->stream,6,4)||!gm_engine_table(c->vad,10,4)||!gm_engine_table(c->vde,7,5)||!gm_engine_table(c->cnc,3,0))return GM_INVALID;
 if(gm_speech_assets_pin(a)!=GM_OK)return GM_UNAVAILABLE;
 s->assets=a;s->api=*api;p=(GM_U8*)&s->callbacks;for(i=0;i<sizeof *c;i++)p[i]=((const GM_U8*)c)[i];
 s->phase=GM_ENGINE_STARTING;s->step=GM_ENGINE_ROOT;s->recognition=a->language==1;s->expert=expert;s->error=s->cause_error=s->orphaned=0;return GM_ACCEPTED;
}
GM_U32 gm_speech_engine_step(GM_SPEECH_ENGINE*s){GM_U32 e=0,*out=0;GM_SPEECH_ASSET*a;GM_SPEECH_CALLBACKS*c;
 if(!s)return GM_INVALID;if(s->phase!=GM_ENGINE_STARTING)return GM_UNAVAILABLE;
 if(!s->assets||s->assets->phase!=GM_ASSETS_READY||!s->assets->pinned)return gm_engine_unknown(s,13);
 a=s->assets->items;c=&s->callbacks;
 switch(s->step){
 case GM_ENGINE_ROOT:out=&s->root;e=s->api.create(a[1].data,a[1].bytes,a[4].data,a[4].bytes,a[5].data,a[5].bytes,c->service,c->audio_in,c->audio_out,0,out);break;
 case GM_ENGINE_PLAIN:out=&s->plain;e=s->api.ppl(s->root,0,0,out);break;
 case GM_ENGINE_PROMPTS:out=&s->ppl;e=s->api.ppl(s->root,a[2].data,a[2].bytes,out);break;
 case GM_ENGINE_VAD:if(s->recognition){out=&s->vad;e=s->api.vad(s->root,a[2].data,a[2].bytes,a[0].data,a[0].bytes,a[3].data,a[3].bytes,c->generic,c->stream,c->vad,out);}break;
 case GM_ENGINE_VDE:out=&s->vde;e=s->api.vde(s->root,s->ppl,a[2].data,a[2].bytes,0,0,c->generic,c->stream,c->vde,out);break;
 case GM_ENGINE_CNC:if(s->recognition){out=&s->cnc;e=s->api.cnc(s->root,a[2].data,a[2].bytes,c->generic,c->stream,c->cnc,out);}break;
 case GM_ENGINE_SUFFIX:if(!s->expert)e=s->api.suffix(s->ppl,"_expert");break;
 case GM_ENGINE_DICTIONARY:e=s->api.dictionary(s->ppl,2);break;
 default:return gm_engine_unknown(s,13);
 }
 if(e||(out&&!*out)){
  /* A failing creation without an output cannot identify everything the DLL
   * may have retained. Do not unpin/free it through a guessed cleanup. */
  if(out&&!*out)s->orphaned=1;
  return gm_engine_unknown(s,e?e:13);
 }
 s->step++;if(s->step==GM_ENGINE_DONE){s->phase=GM_ENGINE_READY;return GM_OK;}return GM_ACCEPTED;
}
GM_U32 gm_speech_engine_close(GM_SPEECH_ENGINE*s){GM_U32 i,e,*handles[6];
 if(!s)return GM_INVALID;if(s->phase==GM_ENGINE_EMPTY)return GM_OK;
 if(s->orphaned)return GM_UNKNOWN;
 /* Factory order at 0x454FC: VDE, VAD, CNC, configured PPL, plain PPL, root. */
 handles[0]=&s->vde;handles[1]=&s->vad;handles[2]=&s->cnc;handles[3]=&s->ppl;handles[4]=&s->plain;handles[5]=&s->root;
 for(i=0;i<6;i++)if(*handles[i]){
  GM_U32 before=*handles[i];
  e=i<3?s->api.device_close(handles[i]):i<5?s->api.ppl_close(handles[i]):s->api.close(handles[i]);
  if(e){/* A cleared token with an error has an ambiguous release outcome. */if(!*handles[i])s->orphaned=1;*handles[i]=before;return gm_engine_unknown(s,e);}
  if(*handles[i])return gm_engine_unknown(s,13);
 }
 if(s->assets&&s->assets->pinned){e=gm_speech_assets_unpin(s->assets);if(e!=GM_OK)return gm_engine_unknown(s,13);}
 s->assets=0;s->phase=GM_ENGINE_EMPTY;s->error=0;return GM_OK;
}
