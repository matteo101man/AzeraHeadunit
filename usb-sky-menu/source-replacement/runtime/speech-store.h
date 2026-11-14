#ifndef GM_SPEECH_STORE_H
#define GM_SPEECH_STORE_H
#include "protocol.h"
#define GM_STORE_KEY 256u
#define GM_STORE_LIMIT (16u*1024u*1024u)
#define GM_STORE_BUDGET (64u*1024u*1024u)
/* All paths are private basenames. The backend owns the fixed versioned root. */
typedef struct {
 void*ctx;
 GM_U32(*scan)(void*,const char*,GM_U32*,GM_U32*);
 GM_U32(*reserve)(void*,GM_U32);
 GM_U32(*open)(void*,const char*,GM_U32,GM_U32*);
 GM_U32(*read)(void*,GM_U32,void*,GM_U32,GM_U32*);
 GM_U32(*write)(void*,GM_U32,const void*,GM_U32,GM_U32*);
 GM_U32(*flush)(void*,GM_U32);
 GM_U32(*close)(void*,GM_U32);
 GM_U32(*publish)(void*,const char*,const char*);
 void*(*allocate)(GM_U32);
} GM_SPEECH_STORE_API;
typedef struct {
 GM_SPEECH_STORE_API api;GM_U32 ready,busy,unknown,error,handle,generation;
 char stage[48],final[48];
 GM_U8 scratch[4096] __attribute__((aligned(4096)));
} GM_SPEECH_STORE;
void gm_speech_store_init(GM_SPEECH_STORE*);
GM_U32 gm_speech_store_begin(GM_SPEECH_STORE*,const GM_SPEECH_STORE_API*);
GM_U32 gm_speech_store_save(GM_SPEECH_STORE*,const char*,const void*,GM_U32);
/* On error, any returned allocation remains caller-owned. Never overwrite out. */
GM_U32 gm_speech_store_load(GM_SPEECH_STORE*,const char*,void**,GM_U32*);
#endif
