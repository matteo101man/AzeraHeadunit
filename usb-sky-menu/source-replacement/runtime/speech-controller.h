#ifndef GM_SPEECH_CONTROLLER_H
#define GM_SPEECH_CONTROLLER_H
#include "speech-collection.h"
enum {GM_VC_EMPTY,GM_VC_IDLE,GM_VC_LISTENING,GM_VC_COLLECTING,GM_VC_READY,GM_VC_QUIESCED,GM_VC_UNKNOWN};
typedef struct {
 GM_U32 phase,epoch,context,closing,error;
 GM_SPEECH_SESSION*session;GM_SPEECH_RESULT*result;GM_SPEECH_THREADS threads;
 GM_SPEECH_WORKER worker;GM_SPEECH_COLLECTION collection;
} GM_SPEECH_CONTROLLER;
/* Serialized owner, off-stack storage. Existing prepared engine/session/result
 * and control gate remain pinned. All voice activity must use this owner. */
void gm_speech_controller_init(GM_SPEECH_CONTROLLER*);
GM_U32 gm_speech_controller_bind(GM_SPEECH_CONTROLLER*,GM_SPEECH_SESSION*,GM_SPEECH_RESULT*,const GM_SPEECH_THREADS*);
GM_U32 gm_speech_controller_start(GM_SPEECH_CONTROLLER*,GM_U32);
GM_U32 gm_speech_controller_cancel(GM_SPEECH_CONTROLLER*);
GM_U32 gm_speech_controller_poll(GM_SPEECH_CONTROLLER*);
/* READY exposes collection.turn only until acknowledge. No auto dispatch. */
GM_U32 gm_speech_controller_acknowledge(GM_SPEECH_CONTROLLER*);
/* Requests cancellation; repeated poll reaches QUIESCED only after all joins.
 * QUIESCED revokes session and permits separate owner-worker SDK teardown. */
GM_U32 gm_speech_controller_shutdown(GM_SPEECH_CONTROLLER*);
#endif
