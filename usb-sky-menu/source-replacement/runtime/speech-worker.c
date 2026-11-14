#include "speech-worker.h"
void gm_speech_worker_init(GM_SPEECH_WORKER*w){GM_U32 i;if(w)for(i=0;i<sizeof *w;i++)((GM_U8*)w)[i]=0;}
static GM_U32 gm_worker_run(void*p){GM_SPEECH_WORKER*w=p;w->run_result=gm_speech_session_run(w->session);w->run_done=1;return 0;}
static GM_U32 gm_worker_stop(void*p){GM_SPEECH_WORKER*w=p;w->stop_result=gm_speech_session_stop(w->session,w->epoch);w->stop_done=1;return 0;}
static GM_U32 gm_worker_unknown(GM_SPEECH_WORKER*w,GM_U32 e){w->error=e;w->phase=GM_WORKER_UNKNOWN;return GM_UNKNOWN;}
GM_U32 gm_speech_worker_start(GM_SPEECH_WORKER*w,GM_SPEECH_SESSION*s,const GM_SPEECH_THREADS*t){
 if(!w||!s||!t||!t->start||!t->poll||!t->close)return GM_INVALID;
 if(w->phase==GM_WORKER_UNKNOWN)return GM_UNKNOWN;
 if(w->phase!=GM_WORKER_EMPTY||w->run_thread||w->stop_thread)return GM_BUSY;
 if(s->phase==GM_SESSION_UNKNOWN)return GM_UNKNOWN;
 if(s->phase!=GM_SESSION_LIVE||s->run_active||s->stop_active||s->result_live||!s->handle)return GM_BUSY;
 if(!s->armed||!s->epoch||!s->enter||!s->leave||!s->run||!s->stop)return GM_UNAVAILABLE;
 w->session=s;w->epoch=s->epoch;w->threads=*t;w->phase=GM_WORKER_ACTIVE;
 w->run_thread=t->start(t->context,gm_worker_run,w);
 /* Adapter guarantees NULL means no worker started. */
 if(!w->run_thread){gm_speech_worker_init(w);return GM_UNAVAILABLE;}
 return GM_ACCEPTED;
}
GM_U32 gm_speech_worker_cancel(GM_SPEECH_WORKER*w,GM_U32 epoch){
 if(!w||!epoch)return GM_INVALID;if(w->phase==GM_WORKER_UNKNOWN)return GM_UNKNOWN;
 if(epoch!=w->epoch)return GM_REJECTED;if(w->phase!=GM_WORKER_ACTIVE)return GM_BUSY;
 w->cancel_requested=1;return GM_ACCEPTED;
}
static GM_U32 gm_worker_join(GM_SPEECH_WORKER*w,void**h){GM_U32 e;
 if(!*h)return GM_OK;e=w->threads.poll(w->threads.context,*h);
 if(e==GM_BUSY)return e;if(e!=GM_OK)return gm_worker_unknown(w,e);
 e=w->threads.close(w->threads.context,*h);if(e!=GM_OK)return gm_worker_unknown(w,e);
 *h=0;return GM_OK;
}
GM_U32 gm_speech_worker_poll(GM_SPEECH_WORKER*w){GM_U32 e;GM_SPEECH_SESSION*s;
 if(!w)return GM_INVALID;if(w->phase==GM_WORKER_UNKNOWN)return GM_UNKNOWN;
 if(w->phase==GM_WORKER_JOINED)return w->error;if(w->phase!=GM_WORKER_ACTIVE)return GM_BUSY;
 s=w->session;
 /* Early cancellation is queued until Run enters. If Run wins the race and
  * returns, Stop may report BUSY; a successfully joined completed Run suffices. */
 if(w->cancel_requested&&!w->stop_started&&!w->run_done&&s->run_active){
  w->stop_thread=w->threads.start(w->threads.context,gm_worker_stop,w);
  if(w->stop_thread)w->stop_started=1;
  /* Known launch failure leaves request pending; next poll may retry. */
 }
 e=gm_worker_join(w,&w->run_thread);if(e==GM_UNKNOWN)return e;
 e=gm_worker_join(w,&w->stop_thread);if(e==GM_UNKNOWN)return e;
 if(w->run_thread||w->stop_thread)return GM_BUSY;
 if(!w->run_done||(w->stop_started&&!w->stop_done)||s->run_active||s->stop_active)return gm_worker_unknown(w,GM_UNKNOWN);
 if(s->phase==GM_SESSION_UNKNOWN||w->run_result==GM_UNKNOWN||w->stop_result==GM_UNKNOWN)return gm_worker_unknown(w,GM_UNKNOWN);
 w->error=s->completed&&!s->run_error&&!s->stop_error&&
  (w->run_result==GM_OK||w->run_result==GM_ACCEPTED)&&
  (!w->stop_started||w->stop_result==GM_OK||w->stop_result==GM_BUSY)?GM_OK:GM_UNAVAILABLE;
 if(w->error==GM_ACCEPTED)w->error=GM_UNAVAILABLE;
 w->phase=GM_WORKER_JOINED;return w->error;
}
GM_U32 gm_speech_worker_clear(GM_SPEECH_WORKER*w){
 if(!w)return GM_INVALID;if(w->phase==GM_WORKER_UNKNOWN)return GM_UNKNOWN;
 if(w->phase==GM_WORKER_ACTIVE||w->run_thread||w->stop_thread)return GM_BUSY;
 gm_speech_worker_init(w);return GM_OK;
}
