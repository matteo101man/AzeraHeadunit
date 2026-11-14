#ifndef GM_SPEECH_COLLECTION_H
#define GM_SPEECH_COLLECTION_H
#include "speech-worker.h"
#include "speech-turn.h"
typedef struct {
 GM_U32 phase,epoch,context,error;volatile GM_U32 done,status;
 void*thread;GM_SPEECH_THREADS threads;GM_SPEECH_RESULT*result;
 GM_SPEECH_TURN turn;GM_SPEECH_SLOT scratch;
} GM_SPEECH_COLLECTION;
/* Owner serialized, storage off stack and pinned through terminal join.
 * Start only after Run/Stop worker JOINED. SDK calls execute on new worker. */
void gm_speech_collection_init(GM_SPEECH_COLLECTION*);
GM_U32 gm_speech_collection_start(GM_SPEECH_COLLECTION*,const GM_SPEECH_WORKER*,GM_SPEECH_RESULT*,GM_U32);
GM_U32 gm_speech_collection_poll(GM_SPEECH_COLLECTION*);
GM_U32 gm_speech_collection_clear(GM_SPEECH_COLLECTION*);
#endif
