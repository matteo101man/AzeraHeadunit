#include "speech-controller.h"
void gm_speech_controller_init(GM_SPEECH_CONTROLLER*c){GM_U32 i;if(c)for(i=0;i<sizeof *c;i++)((GM_U8*)c)[i]=0;}
static GM_U32 gm_vc_unknown(GM_SPEECH_CONTROLLER*c,GM_U32 e){c->error=e;c->phase=GM_VC_UNKNOWN;return GM_UNKNOWN;}
static GM_U32 gm_vc_quiesce(GM_SPEECH_CONTROLLER*c){
 GM_U32 e;e=gm_speech_collection_clear(&c->collection);if(e!=GM_OK)return gm_vc_unknown(c,e);
 e=gm_speech_worker_clear(&c->worker);if(e!=GM_OK)return gm_vc_unknown(c,e);
 gm_speech_session_revoke(c->session);c->phase=GM_VC_QUIESCED;return GM_OK;
}
GM_U32 gm_speech_controller_bind(GM_SPEECH_CONTROLLER*c,GM_SPEECH_SESSION*s,GM_SPEECH_RESULT*r,const GM_SPEECH_THREADS*t){
 if(!c||!s||!r||!t||!t->start||!t->poll||!t->close)return GM_INVALID;
 if(c->phase!=GM_VC_EMPTY)return c->phase==GM_VC_UNKNOWN?GM_UNKNOWN:GM_BUSY;
 if(s->phase==GM_SESSION_UNKNOWN||r->phase==GM_RESULT_UNKNOWN)return GM_UNKNOWN;
 if(s->phase!=GM_SESSION_LIVE||s->run_active||s->stop_active||s->result_live||r->phase!=GM_RESULT_BOUND||r->handle)return GM_BUSY;
 if(!s->armed||!s->epoch||!s->handle||!s->enter||!s->leave||r->session!=s||r->epoch!=s->epoch||s->result_owner!=r)return GM_UNAVAILABLE;
 c->session=s;c->result=r;c->epoch=s->epoch;c->threads=*t;c->phase=GM_VC_IDLE;return GM_OK;
}
GM_U32 gm_speech_controller_start(GM_SPEECH_CONTROLLER*c,GM_U32 context){GM_U32 e;
 if(!c||context<GM_FLOW_PHONE||context>GM_FLOW_MENU)return GM_INVALID;
 if(c->phase==GM_VC_UNKNOWN)return GM_UNKNOWN;if(c->closing)return GM_REJECTED;
 if(c->phase!=GM_VC_IDLE)return GM_BUSY;
 if(c->epoch!=c->session->epoch||c->epoch!=c->result->epoch)return GM_REJECTED;
 e=gm_speech_worker_start(&c->worker,c->session,&c->threads);
 if(e==GM_ACCEPTED){c->context=context;c->error=0;c->phase=GM_VC_LISTENING;}
 else if(e==GM_UNKNOWN)return gm_vc_unknown(c,e);return e;
}
GM_U32 gm_speech_controller_cancel(GM_SPEECH_CONTROLLER*c){
 if(!c)return GM_INVALID;if(c->phase==GM_VC_UNKNOWN)return GM_UNKNOWN;
 if(c->phase!=GM_VC_LISTENING)return GM_BUSY;
 return gm_speech_worker_cancel(&c->worker,c->epoch);
}
GM_U32 gm_speech_controller_poll(GM_SPEECH_CONTROLLER*c){GM_U32 e;
 if(!c)return GM_INVALID;if(c->phase==GM_VC_UNKNOWN)return GM_UNKNOWN;
 if(c->phase==GM_VC_EMPTY)return GM_UNAVAILABLE;
 if(c->phase==GM_VC_QUIESCED)return GM_OK;
 if(c->session->epoch!=c->epoch||c->result->epoch!=c->epoch)return gm_vc_unknown(c,GM_REJECTED);
 if(c->phase==GM_VC_LISTENING){
  e=gm_speech_worker_poll(&c->worker);if(e==GM_UNKNOWN)return gm_vc_unknown(c,e);if(e==GM_BUSY)return e;
  if(e!=GM_OK){c->error=e;if(c->closing)return gm_vc_quiesce(c);c->phase=GM_VC_READY;return e;}
  if(c->closing)return gm_vc_quiesce(c);
  e=gm_speech_collection_start(&c->collection,&c->worker,c->result,c->context);
  if(e==GM_UNKNOWN)return gm_vc_unknown(c,e);
  if(e==GM_UNAVAILABLE)return GM_BUSY; /* Known no-worker launch failure: retry. */
  if(e!=GM_ACCEPTED){c->error=e;c->phase=GM_VC_READY;return e;}
  c->phase=GM_VC_COLLECTING;return GM_BUSY;
 }
 if(c->phase==GM_VC_COLLECTING){
  e=gm_speech_collection_poll(&c->collection);if(e==GM_UNKNOWN)return gm_vc_unknown(c,e);if(e==GM_BUSY)return e;
  c->error=e;if(c->closing)return gm_vc_quiesce(c);c->phase=GM_VC_READY;return e;
 }
 return c->phase==GM_VC_READY?c->error:GM_BUSY;
}
GM_U32 gm_speech_controller_acknowledge(GM_SPEECH_CONTROLLER*c){GM_U32 e;
 if(!c)return GM_INVALID;if(c->phase==GM_VC_UNKNOWN)return GM_UNKNOWN;
 if(c->phase!=GM_VC_READY||c->closing)return GM_BUSY;
 e=gm_speech_collection_clear(&c->collection);if(e!=GM_OK)return gm_vc_unknown(c,e);
 e=gm_speech_worker_clear(&c->worker);if(e!=GM_OK)return gm_vc_unknown(c,e);
 c->error=0;c->phase=GM_VC_IDLE;return GM_OK;
}
GM_U32 gm_speech_controller_shutdown(GM_SPEECH_CONTROLLER*c){GM_U32 e;
 if(!c)return GM_INVALID;if(c->phase==GM_VC_UNKNOWN)return GM_UNKNOWN;
 if(c->phase==GM_VC_EMPTY)return GM_UNAVAILABLE;if(c->phase==GM_VC_QUIESCED)return GM_OK;
 c->closing=1;
 if(c->phase==GM_VC_LISTENING){e=gm_speech_controller_cancel(c);return e==GM_UNKNOWN?gm_vc_unknown(c,e):GM_BUSY;}
 if(c->phase==GM_VC_COLLECTING)return GM_BUSY;
 return gm_vc_quiesce(c);
}
