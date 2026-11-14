#include "speech-prompts.h"
static void gm_prompt_zero(void*p,GM_U32 n){GM_U8*b=p;while(n--)*b++=0;}
static int gm_prompt_copy(char*out,const char*text){GM_U32 i;if(!text)return 0;
 for(i=0;i<512;i++){out[i]=text[i];if(!text[i])return 1;}return 0;
}
static int gm_prompt_equal(const char*a,const char*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static int gm_prompt_prefix(const char*prefix,const char*text){while(*prefix)if(*prefix++!=*text++)return 0;return 1;}
void gm_speech_prompts_init(GM_SPEECH_PROMPTS*s){if(s)gm_prompt_zero(s,sizeof *s);}
static GM_U32 gm_prompt_fail(GM_SPEECH_PROMPTS*s,GM_U32 e,GM_U32 unknown){
 if(s){s->failed=1;s->error=e?e:13;if(!s->cause_error)s->cause_error=s->error;if(unknown)s->unknown=1;}return 1;
}
static int gm_prompt_allowed(GM_SPEECH_PROMPTS*s){return s&&s->bound&&s->armed&&!s->failed&&s->policy&&s->policy->bound&&s->policy->armed&&!s->policy->failed&&s->policy->epoch==s->epoch;}
static GM_U32 gm_prompt_notify(GM_SPEECH_PROMPTS*s,GM_U32 message,GM_U32 subtype){GM_U32 e=s->api.notify(s->api.context,message,subtype,&s->record);
 if(e)return gm_prompt_fail(s,e,e==GM_UNKNOWN);
 if(!gm_prompt_allowed(s))return gm_prompt_fail(s,5,s->policy->unknown);return 0;
}
static GM_U32 gm_prompt_call(GM_SPEECH_PROMPTS*s,const char*prompt,const char*const*slots,GM_U32 count,GM_U32 begin){
 GM_U32 i,e;const char*name;
 if(!gm_prompt_allowed(s))return gm_prompt_fail(s,5,s&&s->policy?s->policy->unknown:0);
 if(s->busy)return gm_prompt_fail(s,170,0);
 if(count>GM_PROMPT_SLOTS||(count&&!slots)||(begin&&!prompt)||s->sequence==0xffffffffu)return gm_prompt_fail(s,87,0);
 s->busy=1;gm_prompt_zero(&s->record,sizeof s->record);
 s->record.epoch=s->epoch;s->record.slot_count=count;s->record.prompt_present=prompt!=0;
 if(prompt&&!gm_prompt_copy(s->record.prompt,prompt)){e=gm_prompt_fail(s,87,0);goto done;}
 for(i=0;i<count;i++)if(slots[i]){
  if(!gm_prompt_copy(s->record.slots[i],slots[i])){e=gm_prompt_fail(s,87,0);goto done;}
  s->record.slot_mask|=1u<<i;
 }
 if(begin){
  name=0;e=s->api.borrow_name(s->api.context,&name);
  if(e){e=gm_prompt_fail(s,e,e==GM_UNKNOWN);goto done;}
  if(!gm_prompt_allowed(s)){e=gm_prompt_fail(s,5,s->policy->unknown);goto done;}
  if(!gm_prompt_copy(s->record.dialogue,name?name:"<null>")){e=gm_prompt_fail(s,87,0);goto done;}
 }
 s->record.sequence=++s->sequence;
 if(begin){
  /* Original order: slot notification, dialogue policy, flags, prompt begin. */
  if(count){e=gm_prompt_notify(s,0x8010,2);if(e)goto done;}
  e=gm_speech_dialogue_prompt(s->policy,s->epoch,s->record.dialogue,s->record.prompt);
  if(e){e=gm_prompt_fail(s,s->policy->cause_error?s->policy->cause_error:e,s->policy->unknown);goto done;}
  if(!gm_prompt_allowed(s)){e=gm_prompt_fail(s,5,s->policy->unknown);goto done;}
  s->press_pti=gm_prompt_prefix("<press_PTI(d.name",s->record.prompt);
  if(!s->muted&&s->policy->suppressed&&(gm_prompt_equal(s->record.prompt,"<beep>")||gm_prompt_equal(s->record.prompt,"<beep_expert>")||
   gm_prompt_equal(s->record.prompt,"<PRMPT_BEEP_ACK>")||gm_prompt_equal(s->record.prompt,"<PRMPT_BEEP_ACK_expert>")))s->policy->suppressed=0;
  e=gm_prompt_notify(s,0x8009,0);
 }else e=gm_prompt_notify(s,0x800a,0);
done:s->busy=0;return e;
}
static GM_U32 gm_prompt_begin(void*ctx,const char*p,const char*const*slots,GM_U32 count){return gm_prompt_call(ctx,p,slots,count,1);}
static GM_U32 gm_prompt_end(void*ctx,const char*p,const char*const*slots,GM_U32 count){return gm_prompt_call(ctx,p,slots,count,0);}
GM_U32 gm_speech_prompts_bind(GM_SPEECH_PROMPTS*s,GM_SPEECH_DIALOGUE*p,const GM_SPEECH_PROMPT_API*api,GM_U32 epoch){
 if(!s||!p||!api||!epoch)return GM_INVALID;if(s->bound)return GM_BUSY;
 if(!p->bound||!p->armed||p->failed||p->epoch!=epoch||!api->borrow_name||!api->notify)return GM_UNAVAILABLE;
 s->policy=p;s->api=*api;s->epoch=epoch;s->bound=s->armed=1;
 s->table[0]=16;s->table[1]=(GM_U32)s;s->table[2]=(GM_U32)gm_prompt_begin;s->table[3]=(GM_U32)gm_prompt_end;return GM_OK;
}
GM_U32 gm_speech_prompts_stream(GM_SPEECH_PROMPTS*s,GM_U32 epoch,GM_U32 message){
 if(!s||!epoch||message<0x8006||message>0x8008)return GM_INVALID;
 if(!gm_prompt_allowed(s)||epoch!=s->epoch)return GM_REJECTED;
 if(s->busy)return GM_BUSY;if(message==0x8006)s->policy->suppressed=0;return GM_OK;
}
void gm_speech_prompts_revoke(GM_SPEECH_PROMPTS*s){if(s){s->armed=0;if(s->policy)gm_speech_dialogue_revoke(s->policy);}}
