#include "speech-play.h"
extern void*GetProcAddressW(void*,const unsigned short*);
static void gm_play_zero(void*p,GM_U32 n){GM_U8*b=p;while(n--)*b++=0;}
void gm_speech_play_init(GM_SPEECH_PLAY*p){if(p)gm_play_zero(p,sizeof *p);}
GM_U32 gm_speech_play_clear(GM_SPEECH_PLAY*p){if(!p)return GM_INVALID;if(p->phase==GM_PLAY_ACTIVE)return GM_BUSY;if(p->phase==GM_PLAY_UNKNOWN)return GM_UNKNOWN;gm_play_zero(p,sizeof *p);return GM_OK;}
GM_U32 gm_speech_play_frame(GM_SPEECH_PLAY*p,GM_SPEECH_SESSION*s,const GM_SPEECH_FRAME*f,GM_U32 epoch){
 GM_U32 i,j,e,need_prompt=0,need_text=0;GM_SPEECH_ENGINE*engine;const char*slots[10];
 GM_U32(*prompt)(GM_U32,const char*,const char**,GM_U32)=0;GM_U32(*text)(GM_U32,const char*)=0;
 if(!p||!s||!f||!epoch)return GM_INVALID;
 if(p->phase==GM_PLAY_UNKNOWN||s->phase==GM_SESSION_UNKNOWN)return GM_UNKNOWN;
 if(p->phase!=GM_PLAY_EMPTY)return GM_BUSY;
 if(epoch!=s->epoch)return GM_REJECTED;
 if(s->phase!=GM_SESSION_LIVE||!s->handle||s->run_active||s->stop_active||s->result_live)return GM_BUSY;
 engine=s->engine;
 if(!s->armed||!s->module||!s->library||s->library->phase!=GM_LIBRARY_READY||s->library->module!=s->module||s->library->owner!=engine||!engine||engine->phase!=GM_ENGINE_READY||engine->step!=GM_ENGINE_DONE||!engine->root||!engine->ppl||engine->orphaned)return GM_UNAVAILABLE;
 e=gm_speech_render_prepare(f,epoch,&p->rendered);if(e!=GM_OK)return e;
 for(i=0;i<p->rendered.count;i++){if(p->rendered.segments[i].type==GM_SAY_PROMPT)need_prompt=1;else need_text=1;}
 if(need_prompt)prompt=(GM_U32(*)(GM_U32,const char*,const char**,GM_U32))GetProcAddressW(s->module,(const unsigned short*)L"lhs_pakPplPlayPrompt");
 if(need_text)text=(GM_U32(*)(GM_U32,const char*))GetProcAddressW(s->module,(const unsigned short*)L"lhs_pakPplSpeakText");
 if((need_prompt&&!prompt)||(need_text&&!text)){p->error=127;return GM_UNAVAILABLE;}
 p->phase=GM_PLAY_ACTIVE;p->epoch=epoch;p->error=p->completed=0;s->phase=GM_SESSION_CREATING;
 for(i=0;i<p->rendered.count;i++){
  GM_SPEECH_SEGMENT*segment=&p->rendered.segments[i];
  if(!s->armed){p->error=5;p->phase=GM_PLAY_DONE;s->phase=GM_SESSION_LIVE;return GM_REJECTED;}
  for(j=0;j<segment->count;j++)slots[j]=segment->slots[j];
  e=segment->type==GM_SAY_PROMPT?prompt(engine->ppl,segment->text,segment->count?slots:0,segment->count):text(engine->ppl,segment->text);
  if(e){p->error=e;p->phase=GM_PLAY_UNKNOWN;s->error=e;if(!s->cause_error)s->cause_error=e;s->phase=GM_SESSION_UNKNOWN;return GM_UNKNOWN;}
  p->completed++;
 }
 p->phase=GM_PLAY_DONE;s->phase=GM_SESSION_LIVE;return s->armed?GM_OK:GM_REJECTED;
}
