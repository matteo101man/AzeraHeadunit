#ifndef GM_SPEECH_PLAY_H
#define GM_SPEECH_PLAY_H
#include "speech-render.h"
enum {GM_PLAY_EMPTY,GM_PLAY_ACTIVE,GM_PLAY_DONE,GM_PLAY_UNKNOWN};
typedef struct {GM_U32 phase,epoch,error,completed;GM_SPEECH_RENDER rendered;} GM_SPEECH_PLAY;
/* Initialize once, off-stack. Serialized dedicated owner worker. No independent
 * prompt cancellation yet; all SDK calls finish before clearing storage. */
void gm_speech_play_init(GM_SPEECH_PLAY*);
GM_U32 gm_speech_play_frame(GM_SPEECH_PLAY*,GM_SPEECH_SESSION*,const GM_SPEECH_FRAME*,GM_U32);
GM_U32 gm_speech_play_clear(GM_SPEECH_PLAY*);
#endif
