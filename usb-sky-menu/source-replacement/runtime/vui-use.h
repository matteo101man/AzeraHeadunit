#ifndef GM_VUI_USE_H
#define GM_VUI_USE_H
#include "protocol.h"
enum {GM_VUI_IDLE,GM_VUI_INFO,GM_VUI_ACQUIRING,GM_VUI_GRANTED,GM_VUI_RELEASING,GM_VUI_RELEASED,GM_VUI_UNKNOWN,GM_VUI_DETACHED};
typedef struct {
 GM_U32 phase,epoch,ticket,inflight,attempts,written,ack,started_at,wait_at,error,cause_error,action,submitted,detached;
 GM_U32 current_display,previous_display;GM_U8 info[3];
} GM_VUI_USE;
void gm_vui_reset(GM_VUI_USE*);
GM_U32 gm_vui_begin(GM_VUI_USE*,GM_U32,GM_U32,GM_U32);
/* Trusted controller-owned E0:1B snapshot, refreshed during INFO or before
 * first acquisition submission. Frozen for all acquisition retries. */
GM_U32 gm_vui_display(GM_VUI_USE*,GM_U32,GM_U32);
GM_U32 gm_vui_end(GM_VUI_USE*,GM_U32);
GM_U32 gm_vui_next(GM_VUI_USE*,GM_U32,GM_U8*,GM_U32*,GM_U32*);
GM_U32 gm_vui_written(GM_VUI_USE*,GM_U32,GM_U32,GM_U32,GM_U32,GM_U32,GM_U32);
GM_U32 gm_vui_receive(GM_VUI_USE*,const GM_U8*,GM_U32,int,GM_U32);
void gm_vui_tick(GM_VUI_USE*,GM_U32);
void gm_vui_disconnect(GM_VUI_USE*);
#endif
