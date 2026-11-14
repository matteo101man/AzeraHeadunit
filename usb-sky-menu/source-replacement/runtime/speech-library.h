#ifndef GM_SPEECH_LIBRARY_H
#define GM_SPEECH_LIBRARY_H
#include "speech-engine.h"
enum {GM_LIBRARY_EMPTY,GM_LIBRARY_READY,GM_LIBRARY_UNKNOWN};
typedef struct {
 GM_U32 phase,error,cause_error;void*module;GM_SPEECH_ENGINE*owner;
 GM_SPEECH_ENGINE_API api;
} GM_SPEECH_LIBRARY;
void gm_speech_library_init(GM_SPEECH_LIBRARY*);
/* Private worker only. Caller holds process/hardware ownership guards. */
GM_U32 gm_speech_library_open(GM_SPEECH_LIBRARY*,GM_SPEECH_ENGINE*,const unsigned short*);
GM_U32 gm_speech_library_close(GM_SPEECH_LIBRARY*);
#endif
