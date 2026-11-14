#ifndef GM_DISPLAY_H
#define GM_DISPLAY_H
#include "protocol.h"
#define GM_DISPLAY_STEPS 6
enum { GM_DISPLAY_NOTIFY=1,GM_DISPLAY_WAIT=2 };
typedef struct {GM_U32 kind,recipient,delay_ms;GM_U8 packet[4];} GM_DISPLAY_STEP;
typedef struct {GM_U32 mode,count;GM_DISPLAY_STEP steps[GM_DISPLAY_STEPS];} GM_DISPLAY_PLAN;
enum {GM_DISPLAY_IDLE,GM_DISPLAY_PENDING,GM_DISPLAY_SUBMITTED,GM_DISPLAY_UNKNOWN,GM_DISPLAY_CANCELLED};
typedef struct {
 GM_U32 observed,valid,observed_at,epoch,phase,next,inflight,error,started_at,deadline_ms;
 GM_U32 waiting,wait_started;
 GM_DISPLAY_PLAN plan;
} GM_DISPLAY;
GM_U32 gm_display_plan(GM_DISPLAY_PLAN*,GM_U32,GM_U32,int);
void gm_display_reset(GM_DISPLAY*);
GM_U32 gm_display_observe(GM_DISPLAY*,GM_U32,int,GM_U32);
GM_U32 gm_display_begin(GM_DISPLAY*,GM_U32,int,GM_U32,GM_U32);
GM_U32 gm_display_next(GM_DISPLAY*,GM_U32,GM_DISPLAY_STEP*,GM_U32*);
GM_U32 gm_display_sent(GM_DISPLAY*,GM_U32,GM_U32,GM_U32,GM_U32,GM_U32);
GM_U32 gm_display_release(GM_DISPLAY*);
void gm_display_tick(GM_DISPLAY*,GM_U32);
void gm_display_disconnect(GM_DISPLAY*);
#endif
