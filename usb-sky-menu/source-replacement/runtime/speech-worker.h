#ifndef GM_SPEECH_WORKER_H
#define GM_SPEECH_WORKER_H
#include "speech-session.h"
enum {GM_WORKER_EMPTY,GM_WORKER_ACTIVE,GM_WORKER_JOINED,GM_WORKER_UNKNOWN};
typedef struct {
 void*context;
 void*(*start)(void*,GM_U32(*)(void*),void*);
 /* Nonblocking: GM_BUSY while alive, GM_OK only after thread termination. */
 GM_U32(*poll)(void*,void*);
 GM_U32(*close)(void*,void*);
} GM_SPEECH_THREADS;
typedef struct {
 GM_U32 phase,epoch,cancel_requested,stop_started,error;
 volatile GM_U32 run_done,stop_done,run_result,stop_result;
 void*run_thread;void*stop_thread;
 GM_SPEECH_SESSION*session;GM_SPEECH_THREADS threads;
} GM_SPEECH_WORKER;
/* Serialized owner APIs. Storage, session, gate and adapters must outlive both
 * threads. No forced termination. Poll never calls the blocking SDK. */
void gm_speech_worker_init(GM_SPEECH_WORKER*);
GM_U32 gm_speech_worker_start(GM_SPEECH_WORKER*,GM_SPEECH_SESSION*,const GM_SPEECH_THREADS*);
GM_U32 gm_speech_worker_cancel(GM_SPEECH_WORKER*,GM_U32);
GM_U32 gm_speech_worker_poll(GM_SPEECH_WORKER*);
GM_U32 gm_speech_worker_clear(GM_SPEECH_WORKER*);
#endif
