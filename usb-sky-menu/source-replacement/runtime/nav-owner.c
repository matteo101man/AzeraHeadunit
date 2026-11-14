#include "nav-owner.h"
#include "nav-route.c"
typedef void* GM_NH;
typedef struct {GM_U32 tag,bytes;const void*data;} GM_NCD;
extern GM_U32 GetWindowThreadProcessId(GM_NH,GM_U32*);
extern GM_U32 SendMessageTimeout(GM_NH,GM_U32,GM_U32,GM_U32,GM_U32,GM_U32,GM_U32*);
extern GM_U32 GetLastError(void);
extern GM_U32 GetProcessId(GM_NH);
extern GM_U32 WaitForSingleObject(GM_NH,GM_U32);
static int gm_nav_live(GM_NAV_OWNER*s,GM_U32 process,GM_U32 expected){GM_U32 actual,result;
 if(!process||!expected){s->last_error=6;return 0;}
 actual=GetProcessId((GM_NH)process);
 if(!actual){s->last_error=GetLastError();return 0;}
 if(actual!=expected){s->last_error=6;return 0;}
 result=WaitForSingleObject((GM_NH)process,0);
 if(result==258)return 1;
 s->last_error=result==0xffffffffu?GetLastError():6;return 0;
}
void gm_nav_reset(GM_NAV_OWNER*s){GM_U8*p=(GM_U8*)s;GM_U32 n=sizeof *s;while(n--)*p++=0;}
GM_U32 gm_nav_expect(GM_NAV_OWNER*s,GM_U32 id,GM_U32 pid,GM_U32 process){GM_U32*slot,*handle,window;
 if(!s||!pid||!process)return GM_INVALID;
 if(id==0x60){slot=&s->nav_pid;handle=&s->nav_process;window=s->registry.navigation;}
 else if(id==0x70){slot=&s->media_pid;handle=&s->media_process;window=s->registry.media;}
 else if(id==0x40){slot=&s->drfish_pid;handle=&s->drfish_process;window=s->registry.drfish;}
 else return GM_INVALID;
 if((*slot&&(*slot!=pid||*handle!=process))||window)return GM_REJECTED;
 if(!gm_nav_live(s,process,pid))return GM_REJECTED;
 *slot=pid;*handle=process;return GM_OK;
}
GM_U32 gm_nav_admit(GM_NAV_OWNER*s,GM_U32 tag,GM_U32 n,const void*data){GM_LEGACY_INPUT copy;GM_U32 result;
 if(!s)return GM_INVALID;result=gm_legacy_copy(&copy,tag,n,data);
 if(result!=GM_ACCEPTED)return result;
 if(copy.kind!=GM_LEGACY_REGISTER)return GM_UNAVAILABLE;
 if(s->count==GM_NAV_INPUTS)return GM_BUSY;
 s->input[(s->head+s->count)%GM_NAV_INPUTS]=copy;s->count++;s->admitted++;return GM_ACCEPTED;
}
GM_U32 gm_nav_mcu(GM_NAV_OWNER*s,const GM_U8*p,GM_U32 n){
 if(!s)return GM_INVALID;
 /* Caller is the owning controller worker, never a COPYDATA admission path.
  * The destination is authenticated again by gm_nav_send before delivery. */
 return gm_route_navigation(&s->registry,p,n,1);
}
int gm_nav_pop(GM_NAV_OWNER*s,GM_LEGACY_INPUT*out){
 if(!s||!out||!s->count)return 0;*out=s->input[s->head];s->head=(s->head+1)%GM_NAV_INPUTS;s->count--;return 1;
}
GM_U32 gm_nav_process(GM_NAV_OWNER*s,const GM_LEGACY_INPUT*in){GM_U32 expected,process,pid=0,result,id;
 if(!s||!in||in->kind!=GM_LEGACY_REGISTER||in->bytes!=1||!in->tag)return GM_INVALID;
 id=in->data[0];expected=id==0x60?s->nav_pid:id==0x70?s->media_pid:id==0x40?s->drfish_pid:0;
 process=id==0x60?s->nav_process:id==0x70?s->media_process:id==0x40?s->drfish_process:0;
 if(!gm_nav_live(s,process,expected)){s->rejected++;return GM_REJECTED;}
 result=GetWindowThreadProcessId((GM_NH)in->tag,&pid);
 if(!result){s->last_error=GetLastError();s->rejected++;return GM_REJECTED;}
 if(pid!=expected){s->last_error=6;s->rejected++;return GM_REJECTED;}
 result=gm_legacy_register(&s->registry,id,in->tag,1);
 if(result==GM_ACCEPTED)s->registered++;else if(result==GM_REJECTED)s->rejected++;
 return result;
}
GM_U32 gm_nav_send(GM_NAV_OWNER*s){GM_LEGACY_OUTPUT out;GM_NCD cd;GM_U32 result,response=0,expected,process,pid=0;
 if(!s)return GM_INVALID;result=gm_legacy_take(&s->registry,&out);if(result!=GM_OK)return result;
 s->last_send=out;
 expected=out.window==s->registry.navigation?s->nav_pid:out.window==s->registry.media?s->media_pid:0;
 process=out.window==s->registry.navigation?s->nav_process:out.window==s->registry.media?s->media_process:0;
 /* Verify again just before using a queued HWND, including after peer exit.
  * API delivery does not establish initialization or hardware completion. */
 if(!gm_nav_live(s,process,expected)){s->unknown++;return GM_UNKNOWN;}
 result=GetWindowThreadProcessId((GM_NH)out.window,&pid);
 if(!result){s->last_error=GetLastError();s->unknown++;return GM_UNKNOWN;}
 if(pid!=expected){s->unknown++;s->last_error=6;return GM_UNKNOWN;}
 cd.tag=out.tag;cd.bytes=out.bytes;cd.data=out.data;
 result=SendMessageTimeout((GM_NH)out.window,0x4a,0,(GM_U32)&cd,0,1000,&response);
 if(!result){s->last_error=GetLastError();s->unknown++;return GM_UNKNOWN;}
 s->delivered++;s->last_error=0;return GM_SUBMITTED;
}
