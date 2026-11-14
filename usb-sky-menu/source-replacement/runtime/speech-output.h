#ifndef GM_SPEECH_OUTPUT_H
#define GM_SPEECH_OUTPUT_H
#include "pcm-out.h"
/* Local worker limits, not recovered factory waits. */
#define GM_OUTPUT_QUEUE_WAIT_MS GM_PCM_STALL_MS
#define GM_OUTPUT_DRAIN_WAIT_MS 30000u
typedef struct {
 GM_PCM_OUT playback;GM_PCM_API api;const GM_SPEECH_USE*grant;
 GM_U32 bound,armed,playing;volatile GM_U32 cancelled;GM_U32 failed,error,cause_error;
 GM_U32(*clock)(void);void(*wait)(GM_U32);GM_U32 table[9];
} GM_SPEECH_OUTPUT;
void gm_speech_output_init(GM_SPEECH_OUTPUT*);
/* Bind once before passing the stable table to the SDK. Calls and grant
 * observations must serialize on the owner worker, outside the UI mutex.
 * Only Break may arrive on another SDK control thread; it publishes a flag.
 * The owner observes it and resets/closes playback after writes have returned.
 * wait may service revocation on that worker; it must return within its bound.
 * Actual exclusive speaker authority is a separate controller prerequisite. */
GM_U32 gm_speech_output_bind(GM_SPEECH_OUTPUT*,const GM_PCM_API*,const GM_SPEECH_USE*,GM_U32(*)(void),void(*)(GM_U32));
void gm_speech_output_revoke(GM_SPEECH_OUTPUT*);
#endif
