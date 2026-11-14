#include "vui-route.h"
void gm_vui_route_reset(GM_VUI_ROUTE*s){GM_U8*p=(GM_U8*)s;GM_U32 n=sizeof *s;while(n--)*p++=0;}
GM_U32 gm_vui_route_attach(GM_VUI_ROUTE*s,GM_VUI_WRITE write,GM_VUI_NOW clock,void*context){
 if(!s||!write||!clock)return GM_INVALID;
 if(s->attached||s->use.detached||s->use.phase!=GM_VUI_IDLE)return GM_BUSY;
 s->write=write;s->now=clock;s->context=context;s->attached=1;return GM_OK;
}
GM_U32 gm_vui_route_display(GM_VUI_ROUTE*s,GM_U32 current,GM_U32 previous,int trusted,GM_U32 now){
 if(!s||current>255||previous>255)return GM_INVALID;
 if(!trusted)return GM_REJECTED;if(!s->attached)return GM_UNAVAILABLE;
 s->current=current;s->previous=previous;s->display_valid=1;s->display_at=now;
 /* Active acquisition keeps its frozen bytes; the owned history still
  * advances for the next session. */
 gm_vui_display(&s->use,current,previous);return GM_OK;
}
GM_U32 gm_vui_route_receive(GM_VUI_ROUTE*s,const GM_U8*p,GM_U32 n,int from_display,int trusted,GM_U32 now){
 if(!s||!p||n<3||n>GM_MAX_PACKET||!p[1]||n!=(GM_U32)p[1]+2)return GM_INVALID;
 if(!trusted)return GM_REJECTED;if(!s->attached)return GM_UNAVAILABLE;
 if(from_display){
  if(p[0]!=0xe0||p[2]!=0x1b)return GM_UNAVAILABLE;if(n!=4)return GM_INVALID;
  /* A notification alone cannot reconstruct the previous value after attach.
   * Seed from the controller's existing owned pair before accepting changes. */
  if(!s->display_valid)return GM_UNAVAILABLE;
  return gm_vui_route_display(s,p[3],s->current,1,now);
 }
 return gm_vui_receive(&s->use,p,n,1,now);
}
GM_U32 gm_vui_route_begin(GM_VUI_ROUTE*s,GM_U32 now){
 if(!s)return GM_INVALID;if(!s->attached||!s->display_valid)return GM_UNAVAILABLE;
 return gm_vui_begin(&s->use,now,s->current,s->previous);
}
GM_U32 gm_vui_route_end(GM_VUI_ROUTE*s,GM_U32 now){
 if(!s)return GM_INVALID;if(!s->attached)return GM_UNAVAILABLE;return gm_vui_end(&s->use,now);
}
GM_U32 gm_vui_route_drive(GM_VUI_ROUTE*s,GM_U32 now){
 GM_U8 packet[6];GM_U32 n,ticket,epoch,result,actual=0,error=0;
 GM_VUI_NOW clock;void*context;
 if(!s)return GM_INVALID;if(!s->attached||!s->write)return GM_UNAVAILABLE;if(s->driving)return GM_BUSY;
 result=gm_vui_next(&s->use,now,packet,&n,&ticket);if(result!=GM_OK)return result;
 epoch=s->use.epoch;clock=s->now;context=s->context;s->driving=1;result=s->write(context,packet,n,&actual,&error);s->driving=0;
 /* Asynchronous transports need next/written directly; this adapter expects
  * a completed driver write and never treats an ACK as a byte count. */
 return gm_vui_written(&s->use,epoch,ticket,result,actual,error,clock(context));
}
void gm_vui_route_disconnect(GM_VUI_ROUTE*s){if(!s)return;
 /* Caller disconnects only after an active drive returns. */
 gm_vui_disconnect(&s->use);s->attached=s->display_valid=0;s->write=0;s->now=0;s->context=0;
}
