#ifndef GM_SPEECH_SERVICES_H
#define GM_SPEECH_SERVICES_H
#include "speech-engine.h"
#define GM_SERVICE_KEY 240u
#define GM_SERVICE_LIMIT (16u*1024u*1024u)
typedef struct {
 void*(*allocate)(GM_U32);GM_U32(*release)(void*);
 /* Commit complete immutable bytes to versioned storage; unknown is retained. */
 GM_U32(*profile)(GM_U32,const void*,GM_U32);
 GM_U32(*cache_load)(const char*,void**,GM_U32*);
 GM_U32(*cache_store)(const char*,const void*,GM_U32);
} GM_SPEECH_SERVICE_API;
typedef struct {
 GM_U32 ready,error,cause_error,unknown;
 GM_SPEECH_SERVICE_API api;GM_SPEECH_ASSETS*assets;
 const void*profile[2];GM_U32 profile_bytes[2],profile_owned[2];
 void*pending;GM_U32 pending_bytes,pending_slot;
 char write_key[GM_SERVICE_KEY],read_key[GM_SERVICE_KEY];
 void*write_data;GM_U32 write_total,write_received;
 void*read_data;GM_U32 read_bytes,read_borrowed;
} GM_SPEECH_SERVICES;
void gm_speech_services_init(GM_SPEECH_SERVICES*);
GM_U32 gm_speech_services_begin(GM_SPEECH_SERVICES*,GM_SPEECH_ASSETS*,const GM_SPEECH_SERVICE_API*);
GM_U32 gm_speech_services_table(GM_SPEECH_SERVICES*,GM_U32*);
GM_U32 gm_speech_services_clear(GM_SPEECH_SERVICES*);
/* Actual ARM service callback signatures, called only by the owning worker. */
GM_U32 gm_service_dsm(void*,GM_U32,GM_U32,const void*,GM_U32);
GM_U32 gm_service_profile(void*,GM_U32,GM_U32,const void*,GM_U32);
GM_U32 gm_service_cache_get(void*,const char*,void**);
GM_U32 gm_service_cache_put(void*,const char*,GM_U32,GM_U32,GM_U32,const void*);
GM_U32 gm_service_cache_release(void*);
#endif
