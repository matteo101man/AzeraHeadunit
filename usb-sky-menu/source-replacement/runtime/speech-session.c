#include "speech-session.h"
extern void*LoadLibraryW(const unsigned short*);
extern void*GetProcAddressW(void*,const unsigned short*);
extern int FreeLibrary(void*);
extern GM_U32 GetLastError(void);
static int gm_session_engine_empty(const GM_SPEECH_ENGINE*e){return e&&e->phase==GM_ENGINE_EMPTY&&!e->root&&!e->plain&&!e->ppl&&!e->vad&&!e->vde&&!e->cnc&&!e->orphaned&&!e->assets;}
static int gm_session_engine_ready(const GM_SPEECH_SESSION*s){return s&&s->engine&&s->library&&s->library->phase==GM_LIBRARY_READY&&s->library->module==s->module&&s->library->owner==s->engine&&s->engine->phase==GM_ENGINE_READY&&s->engine->step==GM_ENGINE_DONE&&s->engine->root&&s->engine->vad&&!s->engine->orphaned;}
static GM_U32 gm_session_error(GM_SPEECH_SESSION*s,GM_U32 e,GM_U32 unknown){s->error=e?e:13;if(!s->cause_error)s->cause_error=s->error;if(unknown)s->phase=GM_SESSION_UNKNOWN;return unknown?GM_UNKNOWN:GM_UNAVAILABLE;}
void gm_speech_session_init(GM_SPEECH_SESSION*s){GM_U32 i;if(s)for(i=0;i<sizeof *s;i++)((GM_U8*)s)[i]=0;}
GM_U32 gm_speech_session_open(GM_SPEECH_SESSION*s,GM_SPEECH_LIBRARY*l,const unsigned short*path,GM_U32 epoch){GM_U32 i;
 if(!s||!l||!path||!epoch||*path!='\\')return GM_INVALID;
 for(i=0;i<260&&path[i];i++){}if(i==260)return GM_INVALID;
 if(s->phase!=GM_SESSION_EMPTY||s->module||s->handle)return GM_BUSY;
 if(l->phase!=GM_LIBRARY_READY||!l->module||!gm_session_engine_empty(l->owner))return GM_UNAVAILABLE;
 s->module=LoadLibraryW(path);if(!s->module)return gm_session_error(s,GetLastError(),0);
 if(s->module==l->module){
  s->create=(GM_U32(*)(GM_U32,const char*,GM_U32*))GetProcAddressW(s->module,(const unsigned short*)L"lhs_pakDevCreateDialog");
  s->close=(GM_U32(*)(GM_U32*))GetProcAddressW(s->module,(const unsigned short*)L"lhs_pakDlgClose");
 }
 if(s->module==l->module)s->run=(GM_U32(*)(GM_U32))GetProcAddressW(s->module,(const unsigned short*)L"lhs_pakDlgRun");
 if(s->module==l->module)s->stop=(GM_U32(*)(GM_U32))GetProcAddressW(s->module,(const unsigned short*)L"lhs_pakDlgStop");
 if(s->module!=l->module||!s->create||!s->close||!s->run||!s->stop){
  gm_session_error(s,127,0);if(!FreeLibrary(s->module))return gm_session_error(s,GetLastError(),1);
  s->module=0;s->create=0;s->close=0;s->run=0;s->stop=0;return GM_UNAVAILABLE;
 }
 s->library=l;s->engine=l->owner;s->epoch=epoch;s->armed=1;s->phase=GM_SESSION_BOUND;return GM_OK;
}
GM_U32 gm_speech_session_phone_main(GM_SPEECH_SESSION*s){GM_U32 e;
 if(!s)return GM_INVALID;if(s->phase==GM_SESSION_UNKNOWN)return GM_UNKNOWN;
 if(s->phase!=GM_SESSION_BOUND||s->handle)return GM_BUSY;
 if(!s->armed||!gm_session_engine_ready(s))return GM_UNAVAILABLE;
 s->completed=0;s->phase=GM_SESSION_CREATING;e=s->create(s->engine->vad,"DialogMainMenu",&s->handle);
 if(e||!s->handle){if(!s->handle)s->orphaned=1;return gm_session_error(s,e?e:13,1);}
 s->phase=GM_SESSION_LIVE;return GM_OK;
}
GM_U32 gm_speech_session_current(void*context,GM_U32*out){GM_SPEECH_SESSION*s=context;
 if(!s||!out)return GM_INVALID;*out=0;if(s->phase==GM_SESSION_UNKNOWN)return GM_UNKNOWN;
 if(!s->armed||(s->phase!=GM_SESSION_LIVE&&s->phase!=GM_SESSION_RUNNING)||!s->handle||!gm_session_engine_ready(s))return GM_UNAVAILABLE;
 *out=s->handle;return GM_OK;
}
void gm_speech_session_revoke(GM_SPEECH_SESSION*s){if(s)s->armed=0;}
GM_U32 gm_speech_session_close_dialogue(GM_SPEECH_SESSION*s){GM_U32 e,before;
 if(!s)return GM_INVALID;if(s->result_live||s->run_active||s->stop_active||s->armed||(s->phase==GM_SESSION_CREATING||s->phase==GM_SESSION_RUNNING))return GM_BUSY;
 if(s->orphaned||s->phase==GM_SESSION_UNKNOWN)return GM_UNKNOWN;if(!s->handle)return s->phase==GM_SESSION_UNKNOWN?GM_UNKNOWN:GM_OK;
 if(!gm_session_engine_ready(s))return gm_session_error(s,170,1);
 before=s->handle;e=s->close(&s->handle);
 if(e){if(!s->handle)s->orphaned=1;s->handle=before;return gm_session_error(s,e,1);}
 if(s->handle)return gm_session_error(s,13,1);
 s->completed=0;s->phase=GM_SESSION_BOUND;return GM_OK;
}
GM_U32 gm_speech_session_close(GM_SPEECH_SESSION*s){
 if(!s)return GM_INVALID;if(s->phase==GM_SESSION_EMPTY&&!s->module)return GM_OK;
 if(s->phase==GM_SESSION_UNKNOWN||s->orphaned)return GM_UNKNOWN;
 if(s->result_owner||s->run_active||s->stop_active||s->armed||s->handle||!gm_session_engine_empty(s->engine))return GM_BUSY;
 if(!s->module||!FreeLibrary(s->module))return gm_session_error(s,GetLastError(),1);
 s->module=0;s->create=0;s->close=0;s->run=0;s->stop=0;s->library=0;s->engine=0;s->epoch=0;s->control=0;s->enter=0;s->leave=0;s->phase=GM_SESSION_EMPTY;return GM_OK;
}

GM_U32 gm_speech_session_engine_close(GM_SPEECH_SESSION*s){
 if(!s||!s->engine)return GM_INVALID;
 if(s->phase==GM_SESSION_UNKNOWN||s->orphaned)return GM_UNKNOWN;
 if(s->result_live||s->run_active||s->stop_active||s->armed||s->handle||s->phase!=GM_SESSION_BOUND)return GM_BUSY;
 return gm_speech_engine_close(s->engine);
}

static GM_U32 gm_session_enter(GM_SPEECH_SESSION*s){return s->enter?s->enter(s->control):GM_OK;}
static void gm_session_leave(GM_SPEECH_SESSION*s){if(s->leave)s->leave(s->control);}
GM_U32 gm_speech_session_control(GM_SPEECH_SESSION*s,void*context,GM_U32(*enter)(void*),void(*leave)(void*)){
 if(!s||!context||!enter||!leave)return GM_INVALID;
 if(s->enter||s->leave||s->phase!=GM_SESSION_BOUND||s->handle||!s->armed)return GM_BUSY;
 s->control=context;s->enter=enter;s->leave=leave;return GM_OK;
}
static GM_U32 gm_session_finish(GM_SPEECH_SESSION*s){
 if(s->run_active||s->stop_active)return GM_ACCEPTED;
 if(s->run_error||s->stop_error)return gm_session_error(s,s->run_error?s->run_error:s->stop_error,1);
 s->completed=1;s->phase=GM_SESSION_LIVE;return GM_OK;
}
GM_U32 gm_speech_session_run(GM_SPEECH_SESSION*s){GM_U32 e;
 if(!s)return GM_INVALID;e=gm_session_enter(s);if(e!=GM_OK)return e;
 if(s->phase==GM_SESSION_UNKNOWN){gm_session_leave(s);return GM_UNKNOWN;}
 if(s->result_live||s->run_active||s->stop_active||s->phase!=GM_SESSION_LIVE||!s->handle){gm_session_leave(s);return GM_BUSY;}
 if(!s->armed||!s->run||!gm_session_engine_ready(s)){gm_session_leave(s);return GM_UNAVAILABLE;}
 s->completed=0;s->stop_requested=s->run_error=s->stop_error=0;s->phase=GM_SESSION_RUNNING;s->run_active=1;gm_session_leave(s);
 e=s->run(s->handle);
 if(gm_session_enter(s)!=GM_OK)return GM_UNKNOWN; /* Retain active pin on uncertain synchronization. */
 s->run_error=e;s->run_active=0;e=gm_session_finish(s);gm_session_leave(s);return e;
}
GM_U32 gm_speech_session_stop(GM_SPEECH_SESSION*s,GM_U32 epoch){GM_U32 e,handle;
 if(!s||!epoch)return GM_INVALID;
 if(!s->enter||!s->leave)return GM_UNAVAILABLE;
 e=gm_session_enter(s);if(e!=GM_OK)return e;
 if(epoch!=s->epoch){gm_session_leave(s);return GM_REJECTED;}
 if(s->phase==GM_SESSION_UNKNOWN){gm_session_leave(s);return GM_UNKNOWN;}
 if(!s->run_active||s->phase!=GM_SESSION_RUNNING||!s->handle||s->stop_requested||s->stop_active){gm_session_leave(s);return GM_BUSY;}
 if(!s->stop||!gm_session_engine_ready(s)){gm_session_leave(s);return GM_UNAVAILABLE;}
 handle=s->handle;s->stop_requested=1;s->stop_active=1;gm_session_leave(s);
 e=s->stop(handle);
 if(gm_session_enter(s)!=GM_OK)return GM_UNKNOWN;
 s->stop_error=e;s->stop_active=0;
 if(!s->run_active)gm_session_finish(s);
 gm_session_leave(s);return e?GM_UNKNOWN:GM_OK;
}
