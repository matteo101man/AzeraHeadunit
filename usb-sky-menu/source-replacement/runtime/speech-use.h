#ifndef GM_SPEECH_USE_H
#define GM_SPEECH_USE_H
#include "protocol.h"
enum {GM_SPEECH_IDLE,GM_SPEECH_ACQUIRING,GM_SPEECH_GRANTED,GM_SPEECH_RELEASING,GM_SPEECH_RELEASED,GM_SPEECH_UNKNOWN,GM_SPEECH_DETACHED};
typedef struct {
 GM_U32 phase,epoch,ticket,inflight,attempts,written,ack,started_at,wait_at,error,cause_error,action,submitted,detached;
 GM_U32 no_ack;   /* Media mode: the car's D0 12/13 reply goes to the factory voice handler, never to us: a submitted request counts as done */
} GM_SPEECH_USE;
void gm_speech_reset(GM_SPEECH_USE*);
GM_U32 gm_speech_begin(GM_SPEECH_USE*,GM_U32);
GM_U32 gm_speech_end(GM_SPEECH_USE*,GM_U32);
GM_U32 gm_speech_next(GM_SPEECH_USE*,GM_U32,GM_U8*,GM_U32*,GM_U32*);
GM_U32 gm_speech_written(GM_SPEECH_USE*,GM_U32,GM_U32,GM_U32,GM_U32,GM_U32,GM_U32);
GM_U32 gm_speech_receive(GM_SPEECH_USE*,const GM_U8*,GM_U32,int,GM_U32);
void gm_speech_tick(GM_SPEECH_USE*,GM_U32);
void gm_speech_disconnect(GM_SPEECH_USE*);
#endif
