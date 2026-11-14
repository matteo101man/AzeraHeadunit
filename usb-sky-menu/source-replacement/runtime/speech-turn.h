#ifndef GM_SPEECH_TURN_H
#define GM_SPEECH_TURN_H
#include "speech-frame.h"
enum {GM_TURN_EMPTY,GM_TURN_CAPTURING,GM_TURN_READY,GM_TURN_UNKNOWN};
typedef struct {GM_U32 phase,epoch,error,disposition;GM_SPEECH_FRAME frame;} GM_SPEECH_TURN;
/* Serialized worker/owner after Run AND Stop join. One collection per job.
 * GM_OK means collection and SDK result close completed; disposition says
 * whether an owned supported frame exists. No command dispatch or Run here. */
void gm_speech_turn_init(GM_SPEECH_TURN*);
GM_U32 gm_speech_turn_collect(GM_SPEECH_TURN*,GM_SPEECH_RESULT*,GM_U32,GM_U32,GM_SPEECH_SLOT*);
GM_U32 gm_speech_turn_clear(GM_SPEECH_TURN*);
#endif
