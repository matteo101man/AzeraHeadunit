#ifndef GM_SPEECH_PROMPTS_H
#define GM_SPEECH_PROMPTS_H
#include "speech-dialogue.h"
#define GM_PROMPT_SLOTS 10u
typedef struct {
 GM_U32 epoch,sequence,slot_count,slot_mask,prompt_present;
 char dialogue[512],prompt[512],slots[GM_PROMPT_SLOTS][512];
} GM_SPEECH_PROMPT_RECORD;
typedef struct {
 /* GM_OK with null name is valid; other results stop the callback. */
 void*context;GM_U32(*borrow_name)(void*,const char**);
 /* Synchronous bounded sink. Copy what must survive the next callback.
  * Record contains no SDK pointers and remains stable until that callback. */
 GM_U32(*notify)(void*,GM_U32,GM_U32,const GM_SPEECH_PROMPT_RECORD*);
} GM_SPEECH_PROMPT_API;
typedef struct {
 GM_U32 bound,armed,epoch,busy,failed,unknown,error,cause_error,sequence;
 GM_U32 muted,press_pti;GM_SPEECH_DIALOGUE*policy;GM_SPEECH_PROMPT_API api;
 GM_U32 table[4];GM_SPEECH_PROMPT_RECORD record;
} GM_SPEECH_PROMPTS;
void gm_speech_prompts_init(GM_SPEECH_PROMPTS*);
/* One worker must serialize this owner, policy, sinks and SDK invocation. */
GM_U32 gm_speech_prompts_bind(GM_SPEECH_PROMPTS*,GM_SPEECH_DIALOGUE*,const GM_SPEECH_PROMPT_API*,GM_U32);
GM_U32 gm_speech_prompts_stream(GM_SPEECH_PROMPTS*,GM_U32,GM_U32);
void gm_speech_prompts_revoke(GM_SPEECH_PROMPTS*);
#endif
