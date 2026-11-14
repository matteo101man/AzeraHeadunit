#ifndef GM_SPEECH_ENGINE_H
#define GM_SPEECH_ENGINE_H
#include "speech-assets.h"
enum {GM_ENGINE_EMPTY,GM_ENGINE_STARTING,GM_ENGINE_READY,GM_ENGINE_UNKNOWN};
enum {GM_ENGINE_ROOT,GM_ENGINE_PLAIN,GM_ENGINE_PROMPTS,GM_ENGINE_VAD,GM_ENGINE_VDE,GM_ENGINE_CNC,GM_ENGINE_SUFFIX,GM_ENGINE_DICTIONARY,GM_ENGINE_DONE};
/* Native ARM callback tables have a byte-size prefix and caller context. */
typedef struct {
 GM_U32 service[7],audio_in[9],audio_out[9],generic[4],stream[6],vad[10],vde[7],cnc[3];
} GM_SPEECH_CALLBACKS;
typedef struct {
 GM_U32 (*create)(const void*,GM_U32,const void*,GM_U32,const void*,GM_U32,void*,void*,void*,GM_U32,GM_U32*);
 GM_U32 (*ppl)(GM_U32,const void*,GM_U32,GM_U32*);
 GM_U32 (*vad)(GM_U32,const void*,GM_U32,const void*,GM_U32,const void*,GM_U32,void*,void*,void*,GM_U32*);
 GM_U32 (*vde)(GM_U32,GM_U32,const void*,GM_U32,GM_U32,GM_U32,void*,void*,void*,GM_U32*);
 GM_U32 (*cnc)(GM_U32,const void*,GM_U32,void*,void*,void*,GM_U32*);
 GM_U32 (*suffix)(GM_U32,const char*);
 GM_U32 (*dictionary)(GM_U32,GM_U32);
 GM_U32 (*device_close)(GM_U32*);
 GM_U32 (*ppl_close)(GM_U32*);
 GM_U32 (*close)(GM_U32*);
} GM_SPEECH_ENGINE_API;
typedef struct {
 GM_U32 phase,step,error,cause_error,recognition,expert,orphaned;
 GM_U32 root,plain,ppl,vad,vde,cnc;
 GM_SPEECH_ASSETS*assets;
 GM_SPEECH_ENGINE_API api;
 GM_SPEECH_CALLBACKS callbacks;
} GM_SPEECH_ENGINE;
void gm_speech_engine_init(GM_SPEECH_ENGINE*);
GM_U32 gm_speech_engine_begin(GM_SPEECH_ENGINE*,GM_SPEECH_ASSETS*,const GM_SPEECH_ENGINE_API*,const GM_SPEECH_CALLBACKS*,GM_U32);
/* Worker only: one synchronous native call per step. No UI mutex may be held. */
GM_U32 gm_speech_engine_step(GM_SPEECH_ENGINE*);
/* Caller must first stop synthesis/recognition and release callback-owned I/O. */
GM_U32 gm_speech_engine_close(GM_SPEECH_ENGINE*);
#endif
