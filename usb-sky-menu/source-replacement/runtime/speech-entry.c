#include "speech-entry.h"
extern void*GetProcAddressW(void*,const unsigned short*);
void gm_speech_entry_init(GM_SPEECH_ENTRY*p){if(p){p->phase=GM_ENTRY_EMPTY;p->epoch=0;p->error=0;}}
GM_U32 gm_speech_entry_phone_main(GM_SPEECH_ENTRY*p,GM_SPEECH_SESSION*s,GM_U32 epoch){
 GM_U32 e;GM_SPEECH_ENGINE*engine;GM_U32(*play)(GM_U32,const char*,const char**,GM_U32);
 if(!p||!s||!epoch)return GM_INVALID;
 if(p->phase==GM_ENTRY_UNKNOWN||s->phase==GM_SESSION_UNKNOWN)return GM_UNKNOWN;
 if(p->phase!=GM_ENTRY_EMPTY)return GM_BUSY;
 if(epoch!=s->epoch)return GM_REJECTED;
 if(s->phase!=GM_SESSION_LIVE||!s->handle||s->run_active||s->stop_active||s->result_live||s->completed)return GM_BUSY;
 engine=s->engine;
 if(!s->armed||!s->module||!s->library||s->library->phase!=GM_LIBRARY_READY||s->library->module!=s->module||s->library->owner!=engine||!engine||engine->phase!=GM_ENGINE_READY||engine->step!=GM_ENGINE_DONE||!engine->root||!engine->ppl||!engine->cnc||engine->orphaned)return GM_UNAVAILABLE;
 play=(GM_U32(*)(GM_U32,const char*,const char**,GM_U32))GetProcAddressW(s->module,(const unsigned short*)L"lhs_pakPplPlayPrompt");
 if(!play){p->error=127;return GM_UNAVAILABLE;}
 /* CREATING excludes Run and session teardown across synchronous SDK playback.
  * All owner operations are serialized; only dialogue Stop has a control gate. */
 p->phase=GM_ENTRY_PLAYING;p->epoch=epoch;s->phase=GM_SESSION_CREATING;
 e=play(engine->ppl,"<F_say_command>",0,0);
 if(e){p->error=e;p->phase=GM_ENTRY_UNKNOWN;s->error=e;if(!s->cause_error)s->cause_error=e;s->phase=GM_SESSION_UNKNOWN;return GM_UNKNOWN;}
 p->phase=GM_ENTRY_DONE;s->phase=GM_SESSION_LIVE;return GM_OK;
}

