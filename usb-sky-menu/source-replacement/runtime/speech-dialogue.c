#include "speech-dialogue.h"
#include "speech-dialogue-table.h"
static int gm_dialogue_equal(const char*a,const char*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static int gm_dialogue_prefix(const char*prefix,const char*text){while(*prefix)if(*prefix++!=*text++)return 0;return 1;}
static int gm_dialogue_text(const char*s){GM_U32 i;for(i=0;i<GM_DIALOGUE_TEXT_BYTES;i++)if(!s[i])return 1;return 0;}
void gm_speech_dialogue_init(GM_SPEECH_DIALOGUE*s){GM_U32 i;if(!s)return;for(i=0;i<sizeof *s;i++)((GM_U8*)s)[i]=0;s->pending=0xffffffffu;}
static GM_U32 gm_dialogue_fail(GM_SPEECH_DIALOGUE*s,GM_U32 error,GM_U32 unknown){
 s->failed=1;s->error=error;if(!s->cause_error)s->cause_error=error;if(unknown)s->unknown=1;return unknown?GM_UNKNOWN:GM_REJECTED;
}
GM_U32 gm_speech_dialogue_bind(GM_SPEECH_DIALOGUE*s,GM_U32(*emit)(void*,const char*),void*ctx,GM_U32 epoch,GM_U32 engine){
 if(!s||!emit||!epoch||engine>1)return GM_INVALID;if(s->bound)return GM_BUSY;
 s->emit=emit;s->context=ctx;s->epoch=epoch;s->engine_available=engine;s->bound=s->armed=1;return GM_OK;
}
static GM_U32 gm_dialogue_emit(GM_SPEECH_DIALOGUE*s,const char*event){GM_U32 e=s->emit(s->context,event);
 if(e)return gm_dialogue_fail(s,e,e==GM_UNKNOWN);
 if(s->failed)return s->unknown?GM_UNKNOWN:GM_REJECTED;
 if(!s->armed)return gm_dialogue_fail(s,5,0);return GM_OK;
}
static GM_U32 gm_dialogue_apply(GM_SPEECH_DIALOGUE*s,const char*dialogue,const char*prompt){GM_U32 i,e;const char*const*r;
 if(!s->continuation){
  if(gm_dialogue_equal(dialogue,"DialogDialNumber")&&gm_dialogue_equal(prompt,"<please_continue(d.block)>"))s->continuation=1;
 }else{
  if(gm_dialogue_equal(dialogue,"DialogDialNumber")){
   if(!gm_dialogue_equal(prompt,"<number_please>"))goto rules;
   e=gm_dialogue_emit(s,">correction<");if(e)return e;
  }
  s->continuation=0;
 }
rules:
 if(!gm_dialogue_prefix("Dialog",dialogue))return GM_OK;
 if(s->pending<42){
  r=gm_dialogue_rules[s->pending];
  if(gm_dialogue_prefix(r[1],prompt)&&gm_dialogue_prefix(r[2],dialogue)){
   if(!*r[3])return GM_OK;e=gm_dialogue_emit(s,r[3]);if(e)return e;s->pending=0xffffffffu;return GM_OK;
  }
 }
 s->pending=0xffffffffu;
 for(i=0;i<42;i++){
  r=gm_dialogue_rules[i];
  if(!gm_dialogue_prefix(r[0],prompt)||!gm_dialogue_prefix(r[2],dialogue))continue;
  if(*r[1]){s->pending=i;return GM_OK;}
  if(gm_dialogue_equal(r[3],">PTI_PRESSED<"))s->suppressed=0;
  if(*r[3]&&s->engine_available){e=gm_dialogue_emit(s,r[3]);if(e)return e;}
  return GM_OK;
 }
 return GM_OK;
}
GM_U32 gm_speech_dialogue_prompt(GM_SPEECH_DIALOGUE*s,GM_U32 epoch,const char*dialogue,const char*prompt){GM_U32 e;
 if(!s||!epoch)return GM_INVALID;if(!s->bound||!s->armed||s->epoch!=epoch)return GM_REJECTED;
 if(s->failed)return s->unknown?GM_UNKNOWN:GM_REJECTED;
 if(s->busy)return gm_dialogue_fail(s,170,0);
 /* Factory null inputs are inert, including a pending two-prompt rule. */
 if(!dialogue||!prompt)return GM_OK;
 if(!gm_dialogue_text(dialogue)||!gm_dialogue_text(prompt))return gm_dialogue_fail(s,87,0);
 s->busy=1;e=gm_dialogue_apply(s,dialogue,prompt);s->busy=0;return e;
}
void gm_speech_dialogue_revoke(GM_SPEECH_DIALOGUE*s){if(s){s->armed=0;s->pending=0xffffffffu;s->continuation=0;}}
