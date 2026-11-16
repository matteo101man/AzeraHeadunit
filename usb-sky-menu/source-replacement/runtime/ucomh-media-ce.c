/* CE side of the UComH Media endpoint (included by ce-runtime.c after
 * owners.c and the worker globals). A dedicated thread owns a hidden
 * "GMarketMedia-v1" window: UComH SendMessages land there while the worker
 * may itself be blocked inside a SendMessage to UComH, so neither side can
 * deadlock and UComH never waits behind the UI/snapshot mutex.
 * Window APIs are bound from coredll at run time: only Media mode needs them,
 * and the ARM harnesses that stub this runtime's static imports stay valid. */
#include "ucomh-media.c"
#define GM_UMCE_RING 64u
typedef struct {GM_U32 tag,bytes;const void*data;} GM_UMCE_CD;
typedef struct {GM_U32 style;void*proc;int cls,win;GM_OH instance,icon,cursor,brush;const GM_OW*menu,*name;} GM_UMCE_WC;
typedef struct {
 GM_OH(*find)(const GM_OW*,const GM_OW*);
 GM_U32(*register_class)(const void*);
 int(*unregister_class)(const GM_OW*,GM_OH);
 GM_OH(*create)(GM_U32,const GM_OW*,const GM_OW*,GM_U32,int,int,int,int,GM_OH,GM_OH,GM_OH,void*);
 int(*destroy)(GM_OH);
 int(*def)(GM_OH,GM_U32,GM_U32,GM_U32);
 int(*peek)(void*,GM_OH,GM_U32,GM_U32,GM_U32);
 GM_U32(*wait)(GM_U32,GM_OH*,GM_U32,GM_U32,GM_U32);
 int(*send)(GM_OH,GM_U32,GM_U32,GM_U32,GM_U32,GM_U32,GM_U32*);
 GM_OH(*module)(const GM_OW*);
 GM_OW*(*command_line)(void);
} GM_UMCE_API;
static struct {
 GM_UMCE_API api;GM_OH library,lock,stop,ready,thread,window,peer,instance;
 GM_U32 head,count,overflow,rejected,lost,error,started;
 GM_UM_INPUT ring[GM_UMCE_RING];
} gm_umce;
static GM_UCOMH_MEDIA gm_um;
static int gm_umce_bind(void){GM_UMCE_API*a=&gm_umce.api;GM_OH l;
 if(gm_umce.library)return 1;
 l=LoadLibraryW(GM_L("coredll.dll"));if(!l)return 0;
 a->find=(void*)GetProcAddressW(l,GM_L("FindWindowW"));a->register_class=(void*)GetProcAddressW(l,GM_L("RegisterClassW"));
 a->unregister_class=(void*)GetProcAddressW(l,GM_L("UnregisterClassW"));a->create=(void*)GetProcAddressW(l,GM_L("CreateWindowExW"));
 a->destroy=(void*)GetProcAddressW(l,GM_L("DestroyWindow"));a->def=(void*)GetProcAddressW(l,GM_L("DefWindowProcW"));
 a->peek=(void*)GetProcAddressW(l,GM_L("PeekMessageW"));a->wait=(void*)GetProcAddressW(l,GM_L("MsgWaitForMultipleObjectsEx"));
 a->send=(void*)GetProcAddressW(l,GM_L("SendMessageTimeout"));a->module=(void*)GetProcAddressW(l,GM_L("GetModuleHandleW"));
 a->command_line=(void*)GetProcAddressW(l,GM_L("GetCommandLineW"));
 if(!a->find||!a->register_class||!a->unregister_class||!a->create||!a->destroy||!a->def||!a->peek||!a->wait||!a->send||!a->module||!a->command_line){FreeLibrary(l);return 0;}
 gm_umce.library=l;return 1;
}
/* GMarketBoot.exe (PATH_Av) passes /ucomh-media. Nothing else selects it. */
static int gm_runtime_media_requested(void){const GM_OW*c,*t=GM_L("/ucomh-media");GM_U32 i;
 if(!gm_umce_bind()||!(c=gm_umce.api.command_line()))return 0;
 for(;*c;c++){for(i=0;t[i];i++){GM_OW x=c[i];if(x>='A'&&x<='Z')x+=32;if(x!=t[i])break;}
  if(!t[i]&&(c[i]==0||c[i]==' '||c[i]=='\t'))return 1;}
 return 0;
}
static int gm_umce_proc(GM_OH h,GM_U32 message,GM_U32 w,GM_U32 l){const GM_UMCE_CD*cd=(const GM_UMCE_CD*)l;GM_UM_INPUT*slot;
 if(message!=0x4a)return gm_umce.api.def(h,message,w,l);
 if(!cd||!cd->data||!cd->bytes||cd->bytes>GM_MAX_PACKET){gm_umce.rejected++;return 0;}
 if(WaitForSingleObject(gm_umce.lock,100)!=0){gm_umce.lost++;return 0;}
 if(gm_umce.count>=GM_UMCE_RING){gm_umce.overflow++;ReleaseMutex(gm_umce.lock);return 0;}
 slot=&gm_umce.ring[(gm_umce.head+gm_umce.count)%GM_UMCE_RING];
 if(gm_um_admit(slot,cd->tag,cd->bytes,cd->data)!=GM_ACCEPTED){gm_umce.rejected++;ReleaseMutex(gm_umce.lock);return 0;}
 gm_umce.count++;ReleaseMutex(gm_umce.lock);if(gm_wake)gm_event_set(gm_wake);return 1;
}
static GM_U32 gm_umce_thread(void*unused){GM_UMCE_WC c;GM_U32 m[8],i;GM_OH stop=gm_umce.stop;(void)unused;
 for(i=0;i<sizeof c/4;i++)((GM_U32*)&c)[i]=0;
 c.proc=(void*)gm_umce_proc;c.instance=gm_umce.instance;c.name=GM_L("GMarketMedia-v1");
 if(gm_umce.api.register_class(&c))gm_umce.window=gm_umce.api.create(0,c.name,c.name,0,0,0,0,0,0,0,gm_umce.instance,0);
 gm_event_set(gm_umce.ready);
 if(!gm_umce.window){gm_umce.api.unregister_class(c.name,gm_umce.instance);return 1;}
 for(;;){ /* QS_ALLINPUT; sent messages are dispatched inside PeekMessage. */
  gm_umce.api.wait(1,&stop,50,0xff,0);
  while(gm_umce.api.peek(m,0,0,0,1)){}
  if(WaitForSingleObject(stop,0)==0)break;
 }
 gm_umce.api.destroy(gm_umce.window);gm_umce.window=0;gm_umce.api.unregister_class(c.name,gm_umce.instance);return 0;
}
static void gm_umce_close(void){
 if(gm_umce.stop)gm_event_set(gm_umce.stop);
 if(gm_umce.thread){WaitForSingleObject(gm_umce.thread,2000);CloseHandle(gm_umce.thread);}
 if(gm_umce.stop)CloseHandle(gm_umce.stop);if(gm_umce.ready)CloseHandle(gm_umce.ready);if(gm_umce.lock)CloseHandle(gm_umce.lock);
 gm_umce.thread=gm_umce.stop=gm_umce.ready=gm_umce.lock=gm_umce.peer=0;gm_umce.head=gm_umce.count=0;gm_umce.started=0;
}
/* Endpoint window up and UComH found. Factory owner checks happen before. */
static int gm_umce_open(void){GM_U32 i;
 if(!gm_umce_bind()){gm_umce.error=127;return 0;}
 gm_umce.head=gm_umce.count=gm_umce.overflow=gm_umce.rejected=gm_umce.lost=gm_umce.error=0;
 gm_umce.instance=gm_umce.api.module(0);
 gm_umce.lock=CreateMutexW(0,0,0);gm_umce.stop=CreateEventW(0,1,0,0);gm_umce.ready=CreateEventW(0,1,0,0);
 if(!gm_umce.lock||!gm_umce.stop||!gm_umce.ready){gm_umce.error=8;gm_umce_close();return 0;}
 gm_umce.thread=CreateThread(0,0,gm_umce_thread,0,0,0);
 if(!gm_umce.thread||WaitForSingleObject(gm_umce.ready,3000)!=0||!gm_umce.window){gm_umce.error=1407;gm_umce_close();return 0;}
 /* UComH launches PATH_Av itself; allow it a bounded moment to be findable. */
 for(i=0;i<50&&!(gm_umce.peer=gm_umce.api.find(GM_L("UComH"),0));i++)if(WaitForSingleObject(gm_stop,100)==0)break;
 if(!gm_umce.peer){gm_umce.error=1400;gm_umce_close();return 0;}
 gm_umce.started=1;return 1;
}
static GM_U32 gm_umce_take(GM_UM_INPUT*out){
 if(gm_umce.overflow||gm_umce.lost){gm_umce.error=gm_umce.overflow?122:170;return GM_UNKNOWN;}
 if(WaitForSingleObject(gm_umce.lock,100)!=0){gm_umce.error=170;return GM_UNKNOWN;}
 if(!gm_umce.count){ReleaseMutex(gm_umce.lock);return GM_UNAVAILABLE;}
 *out=gm_umce.ring[gm_umce.head];gm_umce.head=(gm_umce.head+1)%GM_UMCE_RING;gm_umce.count--;ReleaseMutex(gm_umce.lock);return GM_OK;
}
/* Outside every runtime mutex. A nonzero SendMessageTimeout result means
 * UComH's window procedure returned, i.e. submitted; never MCU completion. */
static GM_U32 gm_umce_send(GM_U32 tag,const GM_U8*p,GM_U32 n,GM_U32 timeout,GM_U32*actual){GM_UMCE_CD cd;GM_U32 response=0;
 *actual=0;if(!gm_umce.started||!gm_umce.peer||!p||!n||n>GM_MAX_PACKET){gm_umce.error=87;return GM_INVALID;}
 if(gm_umce.api.find(GM_L("UComH"),0)!=gm_umce.peer){gm_umce.error=1400;return GM_UNKNOWN;}
 cd.tag=tag;cd.bytes=n;cd.data=p;
 if(!gm_umce.api.send(gm_umce.peer,0x4a,0,(GM_U32)&cd,0,timeout,&response)){gm_umce.error=GetLastError();if(!gm_umce.error)gm_umce.error=1460;return GM_UNKNOWN;}
 *actual=n;return GM_SUBMITTED;
}
static GM_U32 gm_umce_write(const GM_U8*p,GM_U32 n,GM_U32*actual){return gm_umce_send(0,p,n,1000,actual);}
static GM_U32 gm_umce_register(GM_U32 tag,GM_U8 id){GM_U32 actual;return gm_umce_send(tag,&id,1,5000,&actual);}
