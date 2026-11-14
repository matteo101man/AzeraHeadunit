/* Private original-ROM worker shutdown test. Function replies are ring fixtures. */
#include "runtime/ce-runtime.c"
extern GM_U32 GetFileAttributesW(const GM_W*);
extern void Sleep(GM_U32);
extern int FlushFileBuffers(GM_H);
static GM_U32 step,release_injected;
static int inject(const GM_U8*p,GM_U32 n){GM_MIM_PACKET*q;GM_U32 i;
 if(WaitForSingleObject(gm_link.lock,100)!=0)return 0;
 if(gm_link.count>=GM_MIM_RING){ReleaseMutex(gm_link.lock);return 0;}
 q=&gm_link.ring[(gm_link.head+gm_link.count)%GM_MIM_RING];q->size=n;for(i=0;i<n;i++)q->bytes[i]=p[i];gm_link.count++;
 ReleaseMutex(gm_link.lock);gm_event_set(gm_wake);return 1;
}
static int wait_phase(GM_U32 phase,GM_U32 submitted){GM_U32 start=GetTickCount();int matched;
 while(GetTickCount()-start<1500){matched=0;
  if(gm_lock_now()){matched=gm_vui_route.use.phase==phase&&gm_vui_route.use.submitted==submitted;ReleaseMutex(gm_lock);}
  if(matched)return 1;Sleep(10);
 }return 0;
}
static GM_U32 release_peer(void*unused){GM_U8 ack[3]={0xd0,1,0x15};int open=0;(void)unused;
 if(!wait_phase(GM_VUI_RELEASING,1))return 1;
 if(gm_lock_now()){open=gm_link.port&&gm_link.reader&&gm_vui_route.attached;ReleaseMutex(gm_lock);}
 if(!open||!inject(ack,3))return 2;release_injected=1;return 0;
}
static void finish(int pass){GM_W text[100];const GM_W*s=pass?GM_L("PASS VUI worker granted shutdown release close"):GM_L("FAIL VUI worker granted shutdown release close");GM_H f;GM_U32 n=0,got=0;
 text[n++]=0xfeff;while(*s&&n<85)text[n++]=*s++;text[n++]=32;text[n++]='0'+step/10;text[n++]='0'+step%10;
 f=CreateFileW(GM_L("\\DiskB\\vui-shutdown-result.txt"),0x40000000u,0,0,2,0x80,0);
 if(f!=(GM_H)0xffffffffu){WriteFile(f,text,n*2,&got,0);FlushFileBuffers(f);CloseHandle(f);}Sleep(300);ExitThread(pass?0:9);
}
void CollectorEntry(void){GM_U32 start,result;GM_H peer=0;int ready=0;GM_MIM reopen={0};GM_U8 info[6]={0xeb,4,0x74,0x71,0x81,1},grant[3]={0xd0,1,0x14};
 step=1;if(GetFileAttributesW(GM_L("\\DiskB\\GM-VUI-SHUTDOWN-EMULATOR-ONLY.marker"))==0xffffffffu||!gm_factory_owners_absent()){finish(0);return;}
 step=2;if(!gm_runtime_start_mode(1)){gm_runtime_close();finish(0);return;}gm_runtime_media_ready();
 start=GetTickCount();while(GetTickCount()-start<6000){
  if(gm_lock_now()){ready=gm_core.boot.phase==GM_BOOT_HANDOFF&&gm_status_init.phase==GM_INIT_SUBMITTED&&gm_status_init.submitted==3&&gm_transport_view==GM_TRANSPORT_ATTACHED;ReleaseMutex(gm_lock);}
  if(ready)break;Sleep(10);
 }if(!ready)goto fail;
 step=3;result=GM_BUSY;start=GetTickCount();while(GetTickCount()-start<1000&&result==GM_BUSY){result=gm_runtime_vui_display(5,3);if(result==GM_BUSY)Sleep(10);}if(result!=GM_OK)goto fail;
 result=GM_BUSY;start=GetTickCount();while(GetTickCount()-start<1000&&result==GM_BUSY){result=gm_runtime_vui_request(0);if(result==GM_BUSY)Sleep(10);}if(result!=GM_ACCEPTED)goto fail;
 step=4;if(!wait_phase(GM_VUI_INFO,1)||!inject(info,6)||!wait_phase(GM_VUI_ACQUIRING,1)||!inject(grant,3)||!wait_phase(GM_VUI_GRANTED,1))goto fail;
 step=5;peer=CreateThread(0,0,release_peer,0,0,0);if(!peer)goto fail;
 /* No explicit release request: production worker must generate it when
  * close signals stop. The peer responds only after completed release write. */
 start=GetTickCount();gm_runtime_close();
 step=6;if(GetTickCount()-start>3500||WaitForSingleObject(peer,1000)!=0||!release_injected){finish(0);return;}CloseHandle(peer);peer=0;
 if(gm_transport!=GM_TRANSPORT_STOPPED||gm_transport_error||gm_link.port||gm_link.reader||gm_link.owner||gm_thread||gm_lock||gm_singleton||gm_vui_route.attached||!gm_vui_route.use.detached||gm_vui_route.use.action!=5||gm_vui_route.use.attempts!=1||gm_vui_route.use.submitted!=1||gm_vui_route.use.cause_error||gm_core.state.hardware_ready||gm_core.state.initialization_ready){finish(0);return;}
 step=7;if(!gm_factory_owners_absent()||!gm_mim_open(&reopen)||gm_mim_close(&reopen)!=GM_OK){finish(0);return;}
 step=8;finish(1);return;
fail:gm_runtime_close();if(peer&&WaitForSingleObject(peer,1000)==0)CloseHandle(peer);finish(0);
}
