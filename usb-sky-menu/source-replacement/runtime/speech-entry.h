#ifndef GM_SPEECH_ENTRY_H
#define GM_SPEECH_ENTRY_H
#include "speech-session.h"
enum {GM_ENTRY_EMPTY,GM_ENTRY_PLAYING,GM_ENTRY_DONE,GM_ENTRY_UNKNOWN};
typedef struct {GM_U32 phase,epoch,error;} GM_SPEECH_ENTRY;
/* Initialize once before use. Serialized dedicated worker only, after QDC
 * MainMenuVAD creation and before Run. No prompt cancellation API yet. */
void gm_speech_entry_init(GM_SPEECH_ENTRY*);
GM_U32 gm_speech_entry_phone_main(GM_SPEECH_ENTRY*,GM_SPEECH_SESSION*,GM_U32);
#endif
