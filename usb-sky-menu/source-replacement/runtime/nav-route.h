#ifndef GM_NAV_ROUTE_H
#define GM_NAV_ROUTE_H
#include "legacy.h"
/* Private worker entry for packets received from the exclusively owned MCU
 * transport. Never expose this trust parameter through application IPC. */
GM_U32 gm_route_navigation(GM_LEGACY*,const GM_U8*,GM_U32,int);
#endif
