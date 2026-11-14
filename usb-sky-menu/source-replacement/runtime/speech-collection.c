#include "speech-collection.h"
void gm_speech_collection_init(GM_SPEECH_COLLECTION*c){GM_U32 i;if(c)for(i=0;i<sizeof *c;i++)((GM_U8*)c)[i]=0;}
static GM_U32 gm_collection_task(void*p){GM_SPEECH_COLLECTION*c=p;c->status=gm_speech_turn_collect(&c->turn,c->result,c->epoch,c->context,&c->scratch);c->done=1;return 0;}
GM_U32 gm_speech_collection_start(GM_SPEECH_COLLECTION*c,const GM_SPEECH_WORKER*w,GM_SPEECH_RESULT*r,GM_U32 context){
 if(!c||!w||!r||context<GM_FLOW_PHONE||context>GM_FLOW_MENU)return GM_INVALID;
 if(c->phase==GM_WORKER_UNKNOWN||w->phase==GM_WORKER_UNKNOWN)return GM_UNKNOWN;
 if(c->phase!=GM_WORKER_EMPTY||c->thread)return GM_BUSY;
 if(w->phase!=GM_WORKER_JOINED||w->run_thread||w->stop_thread)return GM_BUSY;
 if(w->error||!w->session||r->session!=w->session||r->epoch!=w->epoch||!w->epoch)return GM_REJECTED;
 if(!w->threads.start||!w->threads.poll||!w->threads.close)return GM_INVALID;
 c->epoch=w->epoch;c->context=context;c->result=r;c->threads=w->threads;c->phase=GM_WORKER_ACTIVE;
 c->thread=c->threads.start(c->threads.context,gm_collection_task,c);
 if(!c->thread){gm_speech_collection_init(c);return GM_UNAVAILABLE;}
 return GM_ACCEPTED;
}
GM_U32 gm_speech_collection_poll(GM_SPEECH_COLLECTION*c){GM_U32 e;
 if(!c)return GM_INVALID;if(c->phase==GM_WORKER_UNKNOWN)return GM_UNKNOWN;
 if(c->phase==GM_WORKER_JOINED)return c->error;if(c->phase!=GM_WORKER_ACTIVE||!c->thread)return GM_BUSY;
 e=c->threads.poll(c->threads.context,c->thread);if(e==GM_BUSY)return e;
 if(e!=GM_OK){c->error=e;c->phase=GM_WORKER_UNKNOWN;return GM_UNKNOWN;}
 e=c->threads.close(c->threads.context,c->thread);
 if(e!=GM_OK){c->error=e;c->phase=GM_WORKER_UNKNOWN;return GM_UNKNOWN;}
 c->thread=0;
 if(!c->done||c->status==GM_UNKNOWN||c->turn.phase==GM_TURN_UNKNOWN){c->error=GM_UNKNOWN;c->phase=GM_WORKER_UNKNOWN;return GM_UNKNOWN;}
 c->error=c->status;c->phase=GM_WORKER_JOINED;return c->error;
}
GM_U32 gm_speech_collection_clear(GM_SPEECH_COLLECTION*c){
 if(!c)return GM_INVALID;if(c->phase==GM_WORKER_UNKNOWN)return GM_UNKNOWN;
 if(c->phase==GM_WORKER_ACTIVE||c->thread)return GM_BUSY;
 gm_speech_collection_init(c);return GM_OK;
}
