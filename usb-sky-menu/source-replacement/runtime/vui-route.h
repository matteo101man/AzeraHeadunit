#ifndef GM_VUI_ROUTE_H
#define GM_VUI_ROUTE_H
#include "vui-use.h"
/* Calls are serialized by the controller worker. Write may block: no UI or
 * snapshot mutex may be held. Callback/context must outlive the attached route. */
typedef GM_U32 (*GM_VUI_WRITE)(void*,const GM_U8*,GM_U32,GM_U32*,GM_U32*);
typedef GM_U32 (*GM_VUI_NOW)(void*);
typedef struct {
 GM_VUI_USE use;
 GM_VUI_WRITE write;GM_VUI_NOW now;void* context;
 GM_U32 attached,current,previous,display_valid,display_at,driving;
} GM_VUI_ROUTE;
void gm_vui_route_reset(GM_VUI_ROUTE*);
GM_U32 gm_vui_route_attach(GM_VUI_ROUTE*,GM_VUI_WRITE,GM_VUI_NOW,void*);
GM_U32 gm_vui_route_display(GM_VUI_ROUTE*,GM_U32,GM_U32,int,GM_U32);
GM_U32 gm_vui_route_receive(GM_VUI_ROUTE*,const GM_U8*,GM_U32,int,int,GM_U32);
GM_U32 gm_vui_route_begin(GM_VUI_ROUTE*,GM_U32);
GM_U32 gm_vui_route_end(GM_VUI_ROUTE*,GM_U32);
GM_U32 gm_vui_route_drive(GM_VUI_ROUTE*,GM_U32);
void gm_vui_route_disconnect(GM_VUI_ROUTE*);
#endif
