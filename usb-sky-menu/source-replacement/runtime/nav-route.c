#include "nav-route.h"
GM_U32 gm_route_navigation(GM_LEGACY*r,const GM_U8*p,GM_U32 n,int trusted_mcu){
 GM_LEGACY_OUTPUT*out;GM_U32 i;
 if(!r||!p||n<3||n>GM_MAX_PACKET||!p[1]||n!=(GM_U32)p[1]+2)return GM_INVALID;
 if(!trusted_mcu)return GM_REJECTED;
 /* Original UComH 215E0 direct navigation branches. Preserve opaque payloads;
  * device/function routing does not imply decoded button or audio semantics. */
 if(!((p[0]==0xe0&&p[2]==0xde)||(p[0]==0x60&&p[2]==0x7e)||
      ((p[0]==0x71||p[0]==0x81||p[0]==0x82)&&p[2]==0x59)))return GM_UNAVAILABLE;
 if(!r->navigation)return GM_UNAVAILABLE;
 if(r->count>=GM_LEGACY_QUEUE)return GM_BUSY;
 out=&r->output[(r->head+r->count)%GM_LEGACY_QUEUE];
 out->window=r->navigation;out->tag=0;out->bytes=n;
 for(i=0;i<n;i++)out->data[i]=p[i];r->count++;return GM_ACCEPTED;
}
