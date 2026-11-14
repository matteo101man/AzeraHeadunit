#ifndef GM_SPEECH_RETIRE_H
#define GM_SPEECH_RETIRE_H
#include "speech-controller.h"
typedef struct {
 GM_U32 phase,epoch,error;volatile GM_U32 step,done,status;
 void*thread;GM_SPEECH_THREADS threads;
 GM_SPEECH_SESSION*session;GM_SPEECH_RESULT*result;
} GM_SPEECH_RETIRE;
/* Off-stack serialized owner. After QUIESCED, caller revokes all callback
 * adapters and closes capture/playback on their owner worker FIRST. Library,
 * name/provider, input attachment and callback storage remain pinned through
 * this job; the primary library reference is released separately afterward.
 * This job retires dialogue/engine/result binding/session loader ref only. */
void gm_speech_retire_init(GM_SPEECH_RETIRE*);
GM_U32 gm_speech_retire_start(GM_SPEECH_RETIRE*,const GM_SPEECH_CONTROLLER*);
GM_U32 gm_speech_retire_poll(GM_SPEECH_RETIRE*);
GM_U32 gm_speech_retire_clear(GM_SPEECH_RETIRE*);
#endif
