#include "speech-retire.h"
void gm_speech_retire_init(GM_SPEECH_RETIRE*j){GM_U32 i;if(j)for(i=0;i<sizeof *j;i++)((GM_U8*)j)[i]=0;}
static GM_U32 gm_retire_task(void*p){GM_SPEECH_RETIRE*j=p;GM_U32 e;
 j->step=1;e=gm_speech_session_close_dialogue(j->session);if(e!=GM_OK)goto failed;
 j->step=2;e=gm_speech_session_engine_close(j->session);if(e!=GM_OK)goto failed;
 j->step=3;e=gm_speech_result_clear(j->result);if(e!=GM_OK)goto failed;
 j->step=4;e=gm_speech_session_close(j->session);if(e!=GM_OK)goto failed;
 j->step=5;j->status=GM_OK;j->done=1;return 0;
failed:j->status=e;j->done=1;return 0;
}
GM_U32 gm_speech_retire_start(GM_SPEECH_RETIRE*j,const GM_SPEECH_CONTROLLER*c){GM_SPEECH_SESSION*s;GM_SPEECH_RESULT*r;
 if(!j||!c)return GM_INVALID;if(j->phase==GM_WORKER_UNKNOWN||c->phase==GM_VC_UNKNOWN)return GM_UNKNOWN;
 if(j->phase!=GM_WORKER_EMPTY||j->thread)return GM_BUSY;
 if(c->phase!=GM_VC_QUIESCED||c->worker.run_thread||c->worker.stop_thread||c->collection.thread)return GM_BUSY;
 s=c->session;r=c->result;if(!s||!r||!c->epoch||s->epoch!=c->epoch||r->epoch!=c->epoch||r->session!=s||s->result_owner!=r)return GM_REJECTED;
 if(s->phase==GM_SESSION_UNKNOWN||r->phase==GM_RESULT_UNKNOWN)return GM_UNKNOWN;
 if(s->armed||s->run_active||s->stop_active||s->result_live||r->handle||r->phase!=GM_RESULT_BOUND)return GM_BUSY;
 if(!s->module||!s->library||s->library->phase!=GM_LIBRARY_READY||s->library->module!=s->module)return GM_UNAVAILABLE;
 if(!c->threads.start||!c->threads.poll||!c->threads.close)return GM_INVALID;
 j->session=s;j->result=r;j->epoch=c->epoch;j->threads=c->threads;j->phase=GM_WORKER_ACTIVE;
 j->thread=j->threads.start(j->threads.context,gm_retire_task,j);
 if(!j->thread){gm_speech_retire_init(j);return GM_UNAVAILABLE;}return GM_ACCEPTED;
}
GM_U32 gm_speech_retire_poll(GM_SPEECH_RETIRE*j){GM_U32 e;
 if(!j)return GM_INVALID;if(j->phase==GM_WORKER_UNKNOWN)return GM_UNKNOWN;
 if(j->phase==GM_WORKER_JOINED)return j->error;if(j->phase!=GM_WORKER_ACTIVE||!j->thread)return GM_BUSY;
 e=j->threads.poll(j->threads.context,j->thread);if(e==GM_BUSY)return e;
 if(e!=GM_OK){j->error=e;j->phase=GM_WORKER_UNKNOWN;return GM_UNKNOWN;}
 e=j->threads.close(j->threads.context,j->thread);if(e!=GM_OK){j->error=e;j->phase=GM_WORKER_UNKNOWN;return GM_UNKNOWN;}
 j->thread=0;
 /* Any partial retirement stops permanently: earlier closes cannot replay. */
 if(!j->done||j->status!=GM_OK||j->step!=5){j->error=j->status?j->status:GM_UNKNOWN;j->phase=GM_WORKER_UNKNOWN;return GM_UNKNOWN;}
 j->error=0;j->phase=GM_WORKER_JOINED;return GM_OK;
}
GM_U32 gm_speech_retire_clear(GM_SPEECH_RETIRE*j){
 if(!j)return GM_INVALID;if(j->phase==GM_WORKER_UNKNOWN)return GM_UNKNOWN;
 if(j->phase==GM_WORKER_ACTIVE||j->thread)return GM_BUSY;gm_speech_retire_init(j);return GM_OK;
}
