#ifndef GM_NAV_VOICE_H
#define GM_NAV_VOICE_H
#include "protocol.h"
#define GM_NAV_VOICE_BODY 2792u
#define GM_NAV_VOICE_FRAME (GM_NAV_VOICE_BODY+4u)
#define GM_NAV_VOICE_QUEUE 2u
/* Dedicated navigation speech ABI. This is not a MIM application packet.
 * This queue copies the raw body; speech-body provides separate bounded
 * decoding, with retained-engine integration still required. */
typedef struct {GM_U32 session,sequence;GM_U8 body[GM_NAV_VOICE_BODY];} GM_NAV_VOICE_REQUEST;
typedef struct {GM_U32 session,sequence,head,count;GM_NAV_VOICE_REQUEST queue[GM_NAV_VOICE_QUEUE];} GM_NAV_VOICE;
void gm_nav_voice_reset(GM_NAV_VOICE*,GM_U32);
GM_U32 gm_nav_voice_admit(GM_NAV_VOICE*,GM_U32,const void*,GM_U32,int);
GM_U32 gm_nav_voice_take(GM_NAV_VOICE*,GM_NAV_VOICE_REQUEST*);
void gm_nav_voice_disconnect(GM_NAV_VOICE*);
#endif
