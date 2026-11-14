#ifndef GM_NAV_OWNER_H
#define GM_NAV_OWNER_H
#include "legacy.h"
#define GM_NAV_INPUTS 16
/* Worker owns registry, expected PIDs and sends. Caller protects only the
 * copied input ring while admitting/popping; never hold that lock during send.
 * Legacy app packets lack authenticated sender identity: reject them until a
 * specific, independently safe notification contract is implemented. */
typedef struct {
 GM_LEGACY registry;
 GM_LEGACY_INPUT input[GM_NAV_INPUTS];
 GM_U32 head,count,nav_pid,media_pid,drfish_pid;
 /* Borrowed handles from the trusted launcher. Keep them open until worker
  * shutdown/reset; this component never closes or kills a retained process. */
 GM_U32 nav_process,media_process,drfish_process;
 GM_U32 admitted,registered,rejected,delivered,unknown,last_error;
 GM_LEGACY_OUTPUT last_send;
} GM_NAV_OWNER;
void gm_nav_reset(GM_NAV_OWNER*);
GM_U32 gm_nav_expect(GM_NAV_OWNER*,GM_U32,GM_U32,GM_U32);
GM_U32 gm_nav_admit(GM_NAV_OWNER*,GM_U32,GM_U32,const void*);
GM_U32 gm_nav_mcu(GM_NAV_OWNER*,const GM_U8*,GM_U32);
int gm_nav_pop(GM_NAV_OWNER*,GM_LEGACY_INPUT*);
GM_U32 gm_nav_process(GM_NAV_OWNER*,const GM_LEGACY_INPUT*);
GM_U32 gm_nav_send(GM_NAV_OWNER*);
#endif
