#ifndef GM_LEGACY_H
#define GM_LEGACY_H
#include "protocol.h"
#define GM_LEGACY_QUEUE 8
/* Inline bounded copies of factory COPYDATA. Window authentication belongs to
 * the CE owner before registry mutation; an inline integer is not a trusted HWND. */
enum { GM_LEGACY_REGISTER=1,GM_LEGACY_PACKET=2 };
typedef struct {GM_U32 kind,tag,bytes;GM_U8 data[GM_MAX_PACKET];} GM_LEGACY_INPUT;
typedef struct {GM_U32 window,tag,bytes;GM_U8 data[GM_MAX_PACKET];} GM_LEGACY_OUTPUT;
typedef struct {
 GM_U32 navigation,media,drfish,head,count;
 GM_LEGACY_OUTPUT output[GM_LEGACY_QUEUE];
} GM_LEGACY;
GM_U32 gm_legacy_copy(GM_LEGACY_INPUT*,GM_U32,GM_U32,const void*);
void gm_legacy_reset(GM_LEGACY*);
GM_U32 gm_legacy_register(GM_LEGACY*,GM_U32,GM_U32,int);
GM_U32 gm_legacy_take(GM_LEGACY*,GM_LEGACY_OUTPUT*);
void gm_legacy_disconnect(GM_LEGACY*);
#endif
