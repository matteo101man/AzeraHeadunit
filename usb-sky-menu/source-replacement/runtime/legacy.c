#include "legacy.h"
GM_U32 gm_legacy_copy(GM_LEGACY_INPUT*out,GM_U32 tag,GM_U32 n,const void*data){
 const GM_U8*p=data;GM_U32 i,kind;
 if(!out||!data||!n||n>GM_MAX_PACKET)return GM_INVALID;
 if(n==1){
  if(!tag||(p[0]!=0x60&&p[0]!=0x70&&p[0]!=0x40))return GM_INVALID;
  kind=GM_LEGACY_REGISTER;
 }else{
  if(tag||n<3||!p[1]||n!=(GM_U32)p[1]+2)return GM_INVALID;
  kind=GM_LEGACY_PACKET;
 }
 /* Preserve output byte-identically on invalid admission. No pointers escape. */
 out->kind=kind;out->tag=tag;out->bytes=n;for(i=0;i<n;i++)out->data[i]=p[i];return GM_ACCEPTED;
}
void gm_legacy_reset(GM_LEGACY*r){GM_U8*p=(GM_U8*)r;GM_U32 n=sizeof *r;while(n--)*p++=0;}
static void gm_legacy_output(GM_LEGACY*r,GM_U32 window,GM_U32 tag,const GM_U8*p,GM_U32 n){
 GM_LEGACY_OUTPUT*out=&r->output[(r->head+r->count)%GM_LEGACY_QUEUE];GM_U32 i;
 out->window=window;out->tag=tag;out->bytes=n;for(i=0;i<n;i++)out->data[i]=p[i];r->count++;
}
GM_U32 gm_legacy_register(GM_LEGACY*r,GM_U32 id,GM_U32 window,int authenticated){
 GM_U32*slot,need;GM_U8 nav=0x60,media=0x70,acc[3]={0xe0,1,0x12};
 if(!authenticated||!window)return GM_REJECTED;
 if(id==0x60)slot=&r->navigation;else if(id==0x70)slot=&r->media;else if(id==0x40)slot=&r->drfish;else return GM_INVALID;
 if(*slot&&*slot!=window)return GM_REJECTED;
 if(*slot&&id!=0x60)return GM_OK;
 /* UComH 179F0: when both endpoints exist, introduce their handles, then
  * deliver E0:12 to navigation. This covers window=false in the original config.
  * Other startup/registration effects are not claimed by this adapter. */
 need=id==0x60?(r->media?3:1):0;
 if(r->count+need>GM_LEGACY_QUEUE)return GM_BUSY;
 *slot=window;
 if(id==0x60){
  if(r->navigation&&r->media){
   gm_legacy_output(r,r->media,r->navigation,&nav,1);
   gm_legacy_output(r,r->navigation,r->media,&media,1);
  }
  if(r->navigation)gm_legacy_output(r,r->navigation,0,acc,3);
 }
 return GM_ACCEPTED;
}
GM_U32 gm_legacy_take(GM_LEGACY*r,GM_LEGACY_OUTPUT*out){
 if(!out)return GM_INVALID;if(!r->count)return GM_UNAVAILABLE;
 *out=r->output[r->head];r->head=(r->head+1)%GM_LEGACY_QUEUE;r->count--;return GM_OK;
}
void gm_legacy_disconnect(GM_LEGACY*r){gm_legacy_reset(r);}
