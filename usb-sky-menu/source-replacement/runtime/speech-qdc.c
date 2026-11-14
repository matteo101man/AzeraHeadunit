#include "speech-qdc.h"
GM_U32 gm_speech_qdc_phone_main(GM_SPEECH_SESSION*s){GM_U32 e;GM_SPEECH_ENGINE*engine;
 if(!s)return GM_INVALID;if(s->phase==GM_SESSION_UNKNOWN)return GM_UNKNOWN;
 if(s->phase!=GM_SESSION_BOUND||s->handle||s->run_active||s->stop_active||s->result_live)return GM_BUSY;
 engine=s->engine;
 if(!s->armed||!s->create||!s->module||!s->library||s->library->phase!=GM_LIBRARY_READY||s->library->module!=s->module||s->library->owner!=engine||!engine||engine->phase!=GM_ENGINE_READY||engine->step!=GM_ENGINE_DONE||!engine->root||!engine->cnc||engine->orphaned)return GM_UNAVAILABLE;
 s->completed=0;s->phase=GM_SESSION_CREATING;e=s->create(engine->cnc,"MainMenuVAD",&s->handle);
 if(e||!s->handle){if(!s->handle)s->orphaned=1;s->error=e?e:13;if(!s->cause_error)s->cause_error=s->error;s->phase=GM_SESSION_UNKNOWN;return GM_UNKNOWN;}
 s->phase=GM_SESSION_LIVE;return GM_OK;
}
