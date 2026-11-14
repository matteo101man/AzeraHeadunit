#ifndef GM_SPEECH_HISTORY_H
#define GM_SPEECH_HISTORY_H
#include "speech-flow.h"
#define GM_SPEECH_HISTORY_DEPTH 8u
typedef struct {GM_U32 valid,epoch,mask,lengths[10];char values[10][512];} GM_SPEECH_ARGUMENTS;
typedef struct {GM_SPEECH_FLOW plan;GM_SPEECH_ARGUMENTS arguments;} GM_SPEECH_FRAME;
typedef struct {GM_U32 epoch,armed,count;GM_SPEECH_FRAME frames[GM_SPEECH_HISTORY_DEPTH];} GM_SPEECH_HISTORY;
/* Allocate off the CE worker stack. Initialize once; serialized owner only. */
void gm_speech_history_init(GM_SPEECH_HISTORY*,GM_U32);
GM_U32 gm_speech_history_push(GM_SPEECH_HISTORY*,const GM_SPEECH_FRAME*);
/* Repeat returns current frame. Back atomically removes current frame and
 * returns its predecessor; the initial frame is retained. Clear on failure. */
GM_U32 gm_speech_history_restore(GM_SPEECH_HISTORY*,GM_U32,GM_U32,GM_SPEECH_FRAME*);
void gm_speech_history_clear(GM_SPEECH_HISTORY*);
#endif
