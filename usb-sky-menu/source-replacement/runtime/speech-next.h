#ifndef GM_SPEECH_NEXT_H
#define GM_SPEECH_NEXT_H
#include "speech-flow.h"
/* Serialized session owner after Run/Stop join and result close. Revalidates
 * owned plans, refuses slot/history/control transitions, selects factory VAD
 * or CNC, closes old dialogue, then creates next. Prompt/Run remain separate. */
GM_U32 gm_speech_next_apply(GM_SPEECH_SESSION*,const GM_SPEECH_FLOW*,GM_U32);
#endif
