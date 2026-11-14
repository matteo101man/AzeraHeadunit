/* Private original-ROM MIM/VUI probe. Replies/display state below are fixtures. */
#include "runtime/core.c"
#include "runtime/mim.c"
#include "runtime/owners.c"
#include "runtime/vui-use.c"
#include "runtime/vui-route.c"
extern GM_U32 GetTickCount(void);
extern GM_U32 GetFileAttributesW(const GM_MW*);
extern void Sleep(GM_U32);
extern void ExitThread(GM_U32);
extern int FlushFileBuffers(GM_MH);
static GM_MIM link;
static GM_VUI_ROUTE route;
static GM_U32 step,writes,actual_total;
static GM_U32 clock_now(void*context){(void)context;return GetTickCount();}
static GM_U32 transport(void*context,const GM_U8*p,GM_U32 n,GM_U32*actual,GM_U32*error){GM_U32 r;(void)context;
 writes++;r=gm_mim_write(&link,p,n,actual);*error=link.error;actual_total+=*actual;return r;
}
static void finish(int pass){GM_MW text[100];const GM_MW*s=pass?GM_ML("PASS VUI route MIM timeout fixture release close"):GM_ML("FAIL VUI route MIM timeout fixture release close");GM_MH f;GM_U32 n=0,got=0;
 text[n++]=0xfeff;while(*s&&n<85)text[n++]=*s++;text[n++]=32;text[n++]='0'+step/10;text[n++]='0'+step%10;
 f=CreateFileW(GM_ML("\\DiskB\\vui-route-result.txt"),0x40000000u,0,0,2,0x80,0);
 if(f!=(GM_MH)0xffffffffu){WriteFile(f,text,n*2,&got,0);FlushFileBuffers(f);CloseHandle(f);}Sleep(300);ExitThread(pass?0:9);
}
static int pump(GM_U32 expected,GM_U32 bound){GM_U8 p[GM_MAX_PACKET];GM_U32 start=GetTickCount(),n,r,now;
 while(GetTickCount()-start<bound){
  now=GetTickCount();r=gm_mim_take(&link,p,&n);if(r==GM_UNKNOWN)return 0;
  if(r==GM_OK)gm_vui_route_receive(&route,p,n,0,1,now);
  gm_vui_route_drive(&route,now);if(route.use.phase==expected)return 1;Sleep(10);
 }return 0;
}
static int open_route(void){gm_vui_route_reset(&route);
 return gm_mim_open(&link)&&gm_mim_start(&link)&&gm_vui_route_attach(&route,transport,clock_now,0)==GM_OK&&gm_vui_route_display(&route,3,1,1,GetTickCount())==GM_OK;
}
static int close_route(void){gm_vui_route_disconnect(&route);return gm_mim_close(&link)==GM_OK&&!link.port&&!link.reader&&!link.owner;}
void CollectorEntry(void){GM_U32 now;GM_U8 info[6]={0xeb,4,0x74,0x71,0x81,1},grant[3]={0xd0,1,0x14},release[3]={0xd0,1,0x15},display[4]={0xe0,2,0x1b,5};
 step=1;if(GetFileAttributesW(GM_ML("\\DiskB\\GM-VUI-EMULATOR-ONLY.marker"))==0xffffffffu||!gm_factory_owners_absent()){finish(0);return;}
 step=2;if(!open_route())goto fail;
 step=3;if(gm_vui_route_begin(&route,GetTickCount())!=GM_ACCEPTED||!pump(GM_VUI_UNKNOWN,4000)||route.use.cause_error!=1460||writes!=1||actual_total!=4||gm_vui_route_end(&route,GetTickCount())!=GM_UNAVAILABLE)goto fail;
 step=4;if(!close_route()||!open_route())goto fail;
 /* Explicit controller-owned display and reply injection, never MCU evidence. */
 step=5;now=GetTickCount();if(gm_vui_route_begin(&route,now)!=GM_ACCEPTED||gm_vui_route_drive(&route,now)!=GM_OK)goto fail;
 if(gm_vui_route_receive(&route,display,4,1,1,GetTickCount())!=GM_OK||gm_vui_route_receive(&route,info,6,0,1,GetTickCount())!=GM_OK)goto fail;
 step=6;if(gm_vui_route_drive(&route,GetTickCount())!=GM_OK||route.use.current_display!=5||route.use.previous_display!=3||writes!=3||actual_total!=14)goto fail;
 if(gm_vui_route_receive(&route,grant,3,0,1,GetTickCount())!=GM_OK||route.use.phase!=GM_VUI_GRANTED)goto fail;
 step=7;if(gm_vui_route_end(&route,GetTickCount())!=GM_ACCEPTED||gm_vui_route_drive(&route,GetTickCount())!=GM_OK||writes!=4||actual_total!=18)goto fail;
 if(gm_vui_route_receive(&route,release,3,0,1,GetTickCount())!=GM_OK||route.use.phase!=GM_VUI_RELEASED)goto fail;
 step=8;if(!close_route()||!gm_factory_owners_absent()||gm_vui_route_drive(&route,GetTickCount())!=GM_UNAVAILABLE)goto fail;
 step=9;if(!gm_mim_open(&link)||gm_mim_close(&link)!=GM_OK)goto fail;
 step=10;finish(1);return;
fail:gm_vui_route_disconnect(&route);gm_mim_close(&link);finish(0);
}
