/* Explicit original-ROM worker/transport integration fixture. Never deploy. */
#include "runtime/ce-runtime.c"
extern GM_U32 GetFileAttributesW(const GM_W*);
extern void Sleep(GM_U32);
extern int FlushFileBuffers(GM_H);
extern void OutputDebugStringW(const GM_W*);
static GM_U32 step;
/* Private receive-ring fixture, using the reader's actual CE mutex. These
 * packets bypass ReadFile and must never be described as MCU delivery. */
static int inject_vui(const GM_U8*p,GM_U32 n){GM_MIM_PACKET*q;GM_U32 i;
 if(WaitForSingleObject(gm_link.lock,100)!=0)return 0;
 if(gm_link.count>=GM_MIM_RING){ReleaseMutex(gm_link.lock);return 0;}
 q=&gm_link.ring[(gm_link.head+gm_link.count)%GM_MIM_RING];q->size=n;for(i=0;i<n;i++)q->bytes[i]=p[i];gm_link.count++;
 ReleaseMutex(gm_link.lock);gm_event_set(gm_wake);return 1;
}
static int wait_vui(GM_U32 phase,GM_U32 submitted){GM_U32 start=GetTickCount();int matched=0;
 while(GetTickCount()-start<1500){
  if(gm_lock_now()){matched=gm_vui_route.use.phase==phase&&gm_vui_route.use.submitted==submitted;ReleaseMutex(gm_lock);}
  if(matched)return 1;Sleep(10);
 }return 0;
}
static void finish(int pass){GM_W text[100];const GM_W*s=pass?GM_L("PASS controller worker MIM handshake queues close"):GM_L("FAIL controller worker MIM handshake queues close");GM_H f;GM_U32 n=0,written=0;
 text[n++]=0xfeff;while(*s&&n<80)text[n++]=*s++;text[n++]=32;text[n++]='0'+step/10;text[n++]='0'+step%10;
 f=CreateFileW(GM_L("\\DiskB\\controller-result.txt"),0x40000000u,0,0,2,0x80,0);
 if(f!=(GM_H)0xffffffffu){WriteFile(f,text,n*2,&written,0);FlushFileBuffers(f);CloseHandle(f);}
 OutputDebugStringW(pass?GM_L("GM CONTROLLER WORKER PASS"):GM_L("GM CONTROLLER WORKER FAIL"));Sleep(300);ExitThread(pass?0:9);
}
void CollectorEntry(void){GM_U32 start,status_seq=0,volume_seq=0,result,i,status=99,volume=99;GM_H conflict;GM_MIM reopen={0};int handoff=0;
 step=1;if(GetFileAttributesW(GM_L("\\DiskB\\GM-CONTROLLER-EMULATOR-ONLY.marker"))==0xffffffffu||!gm_factory_owners_absent()){finish(0);return;}
 step=2;if(!gm_runtime_start_mode(1)){gm_runtime_close();finish(0);return;}
 gm_runtime_media_ready();
 start=GetTickCount();
 while(GetTickCount()-start<6000){
  if(gm_lock_now()){
   handoff=gm_core.boot.phase==GM_BOOT_HANDOFF&&gm_core.life.phase==GM_LIFE_STANDBY&&gm_status_init.phase==GM_INIT_SUBMITTED&&gm_status_init.submitted==3&&gm_transport_view==GM_TRANSPORT_ATTACHED&&!gm_core.state.hardware_ready&&!gm_core.state.initialization_ready&&gm_vui_route.attached&&gm_vui_route.use.phase==GM_VUI_IDLE&&!gm_vui_route.display_valid;
   ReleaseMutex(gm_lock);
  }
  if(handoff)break;Sleep(10);
 }
 if(!handoff){gm_runtime_close();finish(0);return;}
 step=3;conflict=CreateFileW(GM_L("MIM1:"),0xc0000000u,0,0,3,0,0);
 if(conflict&&conflict!=(GM_H)0xffffffffu){CloseHandle(conflict);gm_runtime_close();finish(0);return;}
 step=4;start=GetTickCount();
 while(GetTickCount()-start<1000){
  if(!status_seq){result=gm_runtime_command(GM_STATUS,0);if(result==GM_ACCEPTED)status_seq=gm_sequence;}
  if(!volume_seq){result=gm_runtime_command(GM_VOLUME,10);if(result==GM_ACCEPTED)volume_seq=gm_sequence;}
  if(status_seq&&volume_seq)break;Sleep(10);
 }
 if(!status_seq||!volume_seq){gm_runtime_close();finish(0);return;}
 step=5;start=GetTickCount();
 while(GetTickCount()-start<1000){
  if(gm_lock_now()){
   for(i=0;i<GM_HISTORY;i++){
    if(gm_core.history[i].sequence==status_seq)status=gm_core.history[i].result;
    if(gm_core.history[i].sequence==volume_seq)volume=gm_core.history[i].result;
   }
   ReleaseMutex(gm_lock);
  }
  if(status==GM_OK&&volume==GM_UNAVAILABLE)break;Sleep(10);
 }
 if(status!=GM_OK||volume!=GM_UNAVAILABLE||!gm_factory_owners_absent()){gm_runtime_close();finish(0);return;}
 /* Owned display seed is a fixture; real worker writes go through MIM.
  * First inject replies through the reader ring for a complete session. */
 step=10;start=GetTickCount();result=GM_BUSY;
 while(GetTickCount()-start<1000&&result==GM_BUSY){result=gm_runtime_vui_display(5,3);if(result==GM_BUSY)Sleep(10);}
 if(result!=GM_OK){gm_runtime_close();finish(0);return;}
 result=GM_BUSY;start=GetTickCount();
 while(GetTickCount()-start<1000&&result==GM_BUSY){result=gm_runtime_vui_request(0);if(result==GM_BUSY)Sleep(10);}
 if(result!=GM_ACCEPTED){gm_runtime_close();finish(0);return;}
 step=11;{
  GM_U8 info[6]={0xeb,4,0x74,0x71,0x81,1},grant[3]={0xd0,1,0x14},release[3]={0xd0,1,0x15};
  if(!wait_vui(GM_VUI_INFO,1)||!inject_vui(info,6)||!wait_vui(GM_VUI_ACQUIRING,1)||!inject_vui(grant,3)||!wait_vui(GM_VUI_GRANTED,1)){gm_runtime_close();finish(0);return;}
  result=GM_BUSY;start=GetTickCount();
  while(GetTickCount()-start<1000&&result==GM_BUSY){result=gm_runtime_vui_request(1);if(result==GM_BUSY)Sleep(10);}
  if(result!=GM_ACCEPTED||!wait_vui(GM_VUI_RELEASING,1)||!inject_vui(release,3)||!wait_vui(GM_VUI_RELEASED,1)){gm_runtime_close();finish(0);return;}
 }
 /* A later request has no injected info reply: actual peer supplies only
  * UART wire ACKs, which cannot act as a VUI function acknowledgment. */
 step=10;result=GM_BUSY;start=GetTickCount();
 while(GetTickCount()-start<1000&&result==GM_BUSY){result=gm_runtime_vui_request(0);if(result==GM_BUSY)Sleep(10);}
 if(result!=GM_ACCEPTED){gm_runtime_close();finish(0);return;}
 start=GetTickCount();result=0;
 while(GetTickCount()-start<3000){
  if(gm_lock_now()){result=gm_vui_route.use.phase==GM_VUI_UNKNOWN&&gm_vui_route.use.action==0&&gm_vui_route.use.attempts==1&&gm_vui_route.use.submitted==1&&gm_vui_route.use.cause_error==1460;ReleaseMutex(gm_lock);}
  if(result)break;Sleep(10);
 }
 if(!result){gm_runtime_close();finish(0);return;}
 /* Explicit fixture injection under the real CE worker mutex. This proves
  * decoder/snapshot composition, not delivery of this packet over MIM. */
 step=9;start=GetTickCount();result=0;
 while(GetTickCount()-start<1000){
  if(gm_lock_now()){
   GM_U8 observed[5]={0xe0,3,0x95,5,0},short_packet[4]={0xe0,2,0x95,4};GM_U32 receipt=GetTickCount();
   result=gm_receive(&gm_core,observed,5,receipt)&&
    gm_core.state.reverse==1&&gm_core.state.illumination==1&&
    (gm_core.state.valid&(GM_VALID_REVERSE|GM_VALID_ILLUMINATION))==(GM_VALID_REVERSE|GM_VALID_ILLUMINATION)&&
    !gm_receive(&gm_core,short_packet,4,receipt+1)&&gm_core.state.system_at==receipt&&
    !gm_core.state.hardware_ready&&!gm_core.state.initialization_ready;
   ReleaseMutex(gm_lock);break;
  }Sleep(10);
 }
 if(!result){gm_runtime_close();finish(0);return;}
 gm_runtime_snapshot();
 if(gm_ui_snapshot.reverse!=1||gm_ui_snapshot.illumination!=1){gm_runtime_close();finish(0);return;}
 step=6;start=GetTickCount();gm_runtime_close();
 if(GetTickCount()-start>3500||gm_link.port||gm_link.reader||gm_link.owner||gm_transport!=GM_TRANSPORT_STOPPED||gm_thread||gm_lock||gm_singleton||gm_core.state.valid||gm_core.boot.phase!=GM_BOOT_DETACHED||gm_core.life.phase!=GM_LIFE_DETACHED||gm_vui_route.attached||gm_vui_route.display_valid||!gm_vui_route.use.detached){finish(0);return;}
 step=7;if(!gm_mim_open(&reopen)||gm_mim_close(&reopen)!=GM_OK){finish(0);return;}
 step=8;finish(1);
}
