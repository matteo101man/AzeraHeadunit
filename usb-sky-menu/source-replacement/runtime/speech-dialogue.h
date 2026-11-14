#ifndef GM_SPEECH_DIALOGUE_H
#define GM_SPEECH_DIALOGUE_H
#include "protocol.h"
#define GM_DIALOGUE_TEXT_BYTES 512u
typedef struct {
 GM_U32 bound,armed,epoch,engine_available,pending,continuation,suppressed;
 GM_U32 busy,failed,unknown,error,cause_error;
 void*context;GM_U32(*emit)(void*,const char*);
} GM_SPEECH_DIALOGUE;
void gm_speech_dialogue_init(GM_SPEECH_DIALOGUE*);
/* engine_available reflects a live speech prompt handle, not audio authority. */
GM_U32 gm_speech_dialogue_bind(GM_SPEECH_DIALOGUE*,GM_U32(*)(void*,const char*),void*,GM_U32,GM_U32);
/* Synchronous worker policy before the generic prompt-begin notification.
 * Strings must be readable through their terminator; max 511 bytes. The sink
 * must be bounded and return after consuming/copying the static event string.
 * Serialize with engine calls; no UI lock. SDK reentrancy remains unverified. */
GM_U32 gm_speech_dialogue_prompt(GM_SPEECH_DIALOGUE*,GM_U32,const char*,const char*);
void gm_speech_dialogue_revoke(GM_SPEECH_DIALOGUE*);
#endif
