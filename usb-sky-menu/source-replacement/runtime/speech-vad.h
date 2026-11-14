#ifndef GM_SPEECH_VAD_H
#define GM_SPEECH_VAD_H
#include "speech-assets.h"
#define GM_VAD_NUMBER_BYTES 33u
typedef struct {
 void*(*allocate)(GM_U32);GM_U32(*release)(void*);
 /* Full immutable tag image committed to private versioned storage. */
 GM_U32(*save_tags)(const void*,GM_U32);
} GM_SPEECH_VAD_API;
typedef struct {
 GM_U32 bound,armed,epoch,error,cause_error,failed,unknown;
 GM_SPEECH_VAD_API api;const void*tags;GM_U32 tags_bytes,tags_owned;
 void*borrowed;GM_U32 borrowed_bytes;void*pending;GM_U32 pending_bytes;
 GM_U32 number_pending;char number[GM_VAD_NUMBER_BYTES];GM_U32 table[10];
} GM_SPEECH_VAD;
void gm_speech_vad_init(GM_SPEECH_VAD*);
GM_U32 gm_speech_vad_bind(GM_SPEECH_VAD*,const GM_SPEECH_ASSETS*,const GM_SPEECH_VAD_API*,GM_U32);
/* Owner-worker serialized; pending numbers never dial by themselves. */
GM_U32 gm_speech_vad_number(GM_SPEECH_VAD*,GM_U32,char[GM_VAD_NUMBER_BYTES]);
void gm_speech_vad_revoke(GM_SPEECH_VAD*);
/* Only after SDK device/engine close; unknown ownership prevents clearing. */
GM_U32 gm_speech_vad_clear(GM_SPEECH_VAD*);
#endif
