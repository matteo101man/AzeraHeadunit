#ifndef GM_SPEECH_ASSETS_H
#define GM_SPEECH_ASSETS_H
#include "protocol.h"
#define GM_SPEECH_ASSET_COUNT 6u
#define GM_SPEECH_ASSET_LIMIT (16u*1024u*1024u)
enum {GM_ASSETS_EMPTY,GM_ASSETS_LOADING,GM_ASSETS_READY,GM_ASSETS_FAILED,GM_ASSETS_UNKNOWN};
typedef struct {
 GM_U32 (*open)(const unsigned short*,GM_U32*);
 GM_U32 (*size)(GM_U32,GM_U32*);
 GM_U32 (*read)(GM_U32,void*,GM_U32,GM_U32*);
 GM_U32 (*close)(GM_U32);
 void* (*allocate)(GM_U32);
 GM_U32 (*release)(void*);
} GM_SPEECH_ASSET_API;
typedef struct {void*data;GM_U32 bytes,missing;} GM_SPEECH_ASSET;
typedef struct {
 GM_U32 phase,language,index,error,cause_error,file,pinned,orphaned;
 GM_SPEECH_ASSET_API api;
 GM_SPEECH_ASSET items[GM_SPEECH_ASSET_COUNT];
} GM_SPEECH_ASSETS;
const unsigned short*gm_speech_asset_path(GM_U32,GM_U32);
void gm_speech_assets_init(GM_SPEECH_ASSETS*);
/* Worker only. Retain this context and its data until all engine references end. */
GM_U32 gm_speech_assets_load(GM_SPEECH_ASSETS*,const GM_SPEECH_ASSET_API*,GM_U32);
GM_U32 gm_speech_assets_pin(GM_SPEECH_ASSETS*);
GM_U32 gm_speech_assets_unpin(GM_SPEECH_ASSETS*);
GM_U32 gm_speech_assets_clear(GM_SPEECH_ASSETS*);
#endif
