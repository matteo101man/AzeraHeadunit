#ifndef GM_LIFECYCLE_H
#define GM_LIFECYCLE_H
#include "protocol.h"
/* Phase is controller intent, never a hardware power confirmation.
 * Four MCU power bytes remain opaque until their individual meanings are proven. */
enum { GM_LIFE_DETACHED,GM_LIFE_STANDBY,GM_LIFE_POWER_ON,
       GM_LIFE_POWER_OFF,GM_LIFE_SHUTDOWN,GM_LIFE_UNKNOWN };
enum { GM_LIFE_ACC_VALID=1,GM_LIFE_ON_VALID=2,GM_LIFE_OFF_VALID=4,
       GM_LIFE_REQUEST_VALID=8 };
typedef struct {
 GM_U32 phase,valid,epoch,raw_acc,requested_app,requested_av_off;
 GM_U32 acc_at,on_at,off_at,request_at;
 GM_U8 power_on[4],power_off[4];
} GM_LIFECYCLE;
void gm_life_reset(GM_LIFECYCLE*);
int gm_life_begin(GM_LIFECYCLE*);
GM_U32 gm_life_receive(GM_LIFECYCLE*,const GM_U8*,GM_U32,int, int,GM_U32);
void gm_life_disconnect(GM_LIFECYCLE*);
#endif
