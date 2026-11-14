#ifndef GM_SPEECH_INPUT_H
#define GM_SPEECH_INPUT_H
#include "pcm-in.h"
#include "speech-engine.h"
typedef struct {
 GM_PCM_IN capture;GM_INPUT_API api;GM_U32 epoch,armed,bound;
 GM_U32(*clock)(void);GM_U32 table[9];
 GM_U32*sdk_token;GM_SPEECH_ENGINE*sdk_engine;
} GM_SPEECH_INPUT;
void gm_speech_input_init(GM_SPEECH_INPUT*);
/* Configure once before giving table to the SDK. Caller must serialize SDK
 * callbacks on its owner worker and hold actual exclusive microphone authority.
 * The table/context cannot be freed until the SDK releases its references. */
GM_U32 gm_speech_input_bind(GM_SPEECH_INPUT*,const GM_INPUT_API*,GM_U32,GM_U32(*)(void));
/* Original SDK owns a handle slot and does not pass table[1] to open.
 * Attach one exclusive owner before SDK construction. Its token slot is learned
 * on open, never cast to GM_SPEECH_INPUT. Keep attachment through SDK close.
 * Release refuses until engine is completely empty and microphone is closed. */
GM_U32 gm_speech_input_sdk_attach(GM_SPEECH_INPUT*,GM_SPEECH_ENGINE*);
GM_U32 gm_speech_input_sdk_release(GM_SPEECH_INPUT*);
void gm_speech_input_revoke(GM_SPEECH_INPUT*);
#endif
