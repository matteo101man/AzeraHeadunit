#ifndef GM_SPEECH_FRAME_H
#define GM_SPEECH_FRAME_H
#include "speech-history.h"
/* Serialized result owner after worker join. Copies actual SDK choice,
 * canonical non-navigation plan and first value of each exact factory key.
 * Empty slot arrays leave argument absent; present empty strings remain present.
 * Output and scratch are off-stack and distinct; failures clear both. */
GM_U32 gm_speech_frame_from_result(GM_SPEECH_RESULT*,GM_U32,GM_U32,GM_SPEECH_FRAME*,GM_SPEECH_SLOT*);
#endif
