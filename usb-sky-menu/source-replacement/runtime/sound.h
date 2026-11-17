#ifndef GM_SOUND_H
#define GM_SOUND_H
#include "bootstrap.h"
#include "status-init.h"
enum {GM_SOUND_DETACHED,GM_SOUND_OBSERVING,GM_SOUND_READY,GM_SOUND_UNKNOWN,GM_SOUND_REVOKED};
enum {GM_SOUND_VOLUME=1,GM_SOUND_MUTE};
#define GM_SOUND_OBSERVED 10u
typedef struct {
 GM_U32 phase,epoch,transport_epoch,exclusive,started_at;
 GM_U32 volume,volume_at,volume_valid,mute_code,mute_at,mute_valid;
 GM_U32 revision,queried_at,query_valid,ticket,inflight,expected_bytes,write_kind;
 GM_U32 pending,operation,argument,submitted_at,submitted_revision,result,error;
 /* Media mode: UComH forwards the car's sound state only when it changes, so the
  * last report stays valid (no 3 s expiry). Set by the runtime after each begin. */
 GM_U32 hold_values;
} GM_SOUND;
void gm_sound_reset(GM_SOUND*);
GM_U32 gm_sound_begin(GM_SOUND*,const GM_BOOT*,const GM_STATUS_INIT*,GM_U32,int,GM_U32);
void gm_sound_revoke(GM_SOUND*,GM_U32);
GM_U32 gm_sound_capable(const GM_SOUND*,GM_U32);
GM_U32 gm_sound_next(GM_SOUND*,GM_U32,GM_U8*,GM_U32*,GM_U32*);
GM_U32 gm_sound_request(GM_SOUND*,GM_U32,int,GM_U32,GM_U8*,GM_U32*,GM_U32*);
GM_U32 gm_sound_written(GM_SOUND*,GM_U32,GM_U32,GM_U32,GM_U32,GM_U32,GM_U32);
GM_U32 gm_sound_receive(GM_SOUND*,const GM_U8*,GM_U32,GM_U32);
void gm_sound_tick(GM_SOUND*,GM_U32);
#endif
