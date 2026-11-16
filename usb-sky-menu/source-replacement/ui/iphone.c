/* iPhone screen page: wired QuickTime screen capture through AzeraIPhone.dll.
 * The UI only touches the registry (driver binding) and the driver's public
 * shared-memory status; no USB work happens on the UI thread. Every mutex wait
 * here has a zero timeout, so a busy driver never blocks painting.
 * Video display needs the head unit's DSP decoder (VID1:), which is not
 * implemented yet: this page shows connection, capture and stream status. */
#include "../runtime/iphone/iphone-shared.h"
/* Header fields only: the configs/capture arrays stay in the shared view. */
typedef struct {U32 magic,size,generation,state,error,heartbeat,command,vid,pid,release,config_count,active_config;} GM_IP_STATUS_HEAD;
typedef struct {U32 magic,size,generation,state,error,steps,config_count,active_config,qt_config,qt_interface,ep_in,ep_out,
 enable_count,session,display_w,display_h,clear_halt,width,height,codec,profile,level,pings,syncs,asyns,feeds,eats,rels,unknown,feed_bytes,max_feed,
 start_tick,first_feed_tick,last_feed_tick,end_tick,rx_bytes,tx_frames;} GM_IP_MIRROR_HEAD;
static GM_IP_STATUS_HEAD gm_iphone_status;static GM_IP_MIRROR_HEAD gm_iphone_mirror;
static H gm_iphone_status_map,gm_iphone_status_lock,gm_iphone_mirror_map,gm_iphone_mirror_lock;
static GM_IP_STATUS*gm_iphone_status_view;static GM_IP_MIRROR*gm_iphone_mirror_view;
static U32 gm_iphone_registered,gm_iphone_reg_error,gm_iphone_reg_stage,gm_iphone_available,gm_iphone_status_valid,gm_iphone_mirror_valid;
static U32 gm_iphone_armed,gm_iphone_scheduled,gm_iphone_polled,gm_iphone_visible,gm_iphone_stop_pending,gm_iphone_presence_wanted;
/* Other pages (microphone) ask for USB presence; nonzero while they are open. */
static int gm_iphone_present(void){return gm_iphone_status_valid&&gm_iphone_status.state!=GM_IP_OFFLINE;}
#define GM_IP_HKLM ((H)0x80000002u)
#define GM_IP_DWORD 4
#define GM_IP_SZ 1
static const W*gm_iphone_identity=L("Drivers\\USB\\ClientDrivers\\GMarketIPhone.v1");
/* All modern iPhones enumerate as 05AC:12A8 (1452_4776); iPads as 12AB. */
static const W*gm_iphone_parents[]={L("Drivers\\USB\\LoadClients\\1452_4776\\Default\\Default"),L("Drivers\\USB\\LoadClients\\1452_4779\\Default\\Default")};
static int gm_iphone_same(const W*a,const W*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static int gm_iphone_dll_path(W*path){U32 n=GetModuleFileNameW(0,path,260),i;const W*name=L("AzeraIPhone.dll");
 if(!n||n>=230)return 0;while(n&&path[n-1]!='\\'&&path[n-1]!='/')n--;if(!n)return 0;for(i=0;name[i];i++)path[n+i]=name[i];path[n+i]=0;
 return GetFileAttributesW(path)!=0xffffffffu;}
/* Bind the driver for one product ID. Ownership rules match the iPhone lab:
 * only our own key is written; a bConfigurationValue someone else set is left
 * alone (and reported), never replaced. Capture configuration 5 is preferred:
 * a phone in normal mode does not offer it, so CE uses its default config and
 * the driver can still switch the phone into capture mode. */
static int gm_iphone_bind(const W*parent,const W*dll){W binding[200],*p;H key=0;U32 disposition,type,bytes,value,owned=0;int e;
 p=controller_copy(binding,parent);controller_copy(p,L("\\GMarketIPhone.v1"));
 gm_iphone_reg_stage=2;e=RegCreateKeyExW(GM_IP_HKLM,binding,0,0,0,0,0,&key,&disposition);if(e){gm_iphone_reg_error=e;return 0;}
 {U32 n=0;while(dll[n])n++;e=RegSetValueExW(key,L("DLL"),0,GM_IP_SZ,(const unsigned char*)dll,(n+1)*2);}RegCloseKey(key);key=0;if(e){gm_iphone_reg_error=e;return 0;}
 gm_iphone_reg_stage=3;e=RegOpenKeyExW(GM_IP_HKLM,parent,0,0,&key);if(e){gm_iphone_reg_error=e;return 0;}
 bytes=4;type=0;value=0;e=RegQueryValueExW(key,L("bConfigurationValue"),0,&type,(unsigned char*)&value,&bytes);
 if(!e&&type==GM_IP_DWORD&&bytes==4&&value==5){RegCloseKey(key);return 1;}
 if(e==2){/* Missing: claim it, recording ownership first so it stays removable. */
  H id=0;owned=1;if(!RegCreateKeyExW(GM_IP_HKLM,gm_iphone_identity,0,0,0,0,0,&id,&disposition)){RegSetValueExW(id,L("ConfigOwned.v1"),0,GM_IP_DWORD,(const unsigned char*)&owned,4);RegCloseKey(id);}
  value=5;e=RegSetValueExW(key,L("bConfigurationValue"),0,GM_IP_DWORD,(const unsigned char*)&value,4);RegCloseKey(key);if(e){gm_iphone_reg_error=e;return 0;}return 1;}
 RegCloseKey(key);gm_iphone_reg_stage=4;gm_iphone_reg_error=e?e:183;return 0; /* foreign or unreadable value: leave it */
}
static void gm_iphone_register(void){W dll[260];H id=0;U32 disposition;unsigned i;int ok=1;
 gm_iphone_registered=1;gm_iphone_reg_error=0;gm_iphone_reg_stage=1;
 if(!gm_iphone_dll_path(dll)){gm_iphone_available=0;return;}gm_iphone_available=1;
 if(RegCreateKeyExW(GM_IP_HKLM,gm_iphone_identity,0,0,0,0,0,&id,&disposition)){gm_iphone_reg_error=1;return;}RegCloseKey(id);
 for(i=0;i<sizeof gm_iphone_parents/sizeof*gm_iphone_parents;i++)if(!gm_iphone_bind(gm_iphone_parents[i],dll))ok=0;
 if(ok)gm_iphone_reg_stage=0;
}
static int gm_iphone_map_status(void){
 if(!gm_iphone_status_lock)gm_iphone_status_lock=CreateMutexW(0,0,GM_IP_LOCK);
 if(!gm_iphone_status_map)gm_iphone_status_map=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(GM_IP_STATUS),GM_IP_NAME);
 if(!gm_iphone_status_view&&gm_iphone_status_map)gm_iphone_status_view=MapViewOfFile(gm_iphone_status_map,2,0,0,sizeof(GM_IP_STATUS));
 return gm_iphone_status_lock&&gm_iphone_status_view;}
static int gm_iphone_map_mirror(void){
 if(!gm_iphone_mirror_lock)gm_iphone_mirror_lock=CreateMutexW(0,0,GM_IP_MIRROR_LOCK);
 if(!gm_iphone_mirror_map)gm_iphone_mirror_map=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(GM_IP_MIRROR),GM_IP_MIRROR_NAME);
 if(!gm_iphone_mirror_view&&gm_iphone_mirror_map)gm_iphone_mirror_view=MapViewOfFile(gm_iphone_mirror_map,2,0,0,sizeof(GM_IP_MIRROR_HEAD));
 return gm_iphone_mirror_lock&&gm_iphone_mirror_view;}
static void gm_iphone_unmap(void){
 while(gm_iphone_mirror_view){if(UnmapViewOfFile(gm_iphone_mirror_view))gm_iphone_mirror_view=0;else Sleep(20);}
 while(gm_iphone_mirror_map){if(CloseHandle(gm_iphone_mirror_map))gm_iphone_mirror_map=0;else Sleep(20);}
 while(gm_iphone_mirror_lock){if(CloseHandle(gm_iphone_mirror_lock))gm_iphone_mirror_lock=0;else Sleep(20);}
 while(gm_iphone_status_view){if(UnmapViewOfFile(gm_iphone_status_view))gm_iphone_status_view=0;else Sleep(20);}
 while(gm_iphone_status_map){if(CloseHandle(gm_iphone_status_map))gm_iphone_status_map=0;else Sleep(20);}
 while(gm_iphone_status_lock){if(CloseHandle(gm_iphone_status_lock))gm_iphone_status_lock=0;else Sleep(20);}}
/* Send a driver command under the status lock (zero wait: retried next poll). */
static int gm_iphone_command(U32 command){U32 r;if(!gm_iphone_map_status())return 0;r=WaitForSingleObject(gm_iphone_status_lock,0);if(r!=0&&r!=0x80)return 0;
 if(gm_iphone_status_view->magic==GM_IP_MAGIC)gm_iphone_status_view->command=command;ReleaseMutex(gm_iphone_status_lock);return 1;}
static void gm_iphone_poll(void){U32 r,now=GetTickCount();
 if(!gm_iphone_registered)gm_iphone_register();
 if(!gm_iphone_available||(U32)(now-gm_iphone_polled)<250)return;gm_iphone_polled=now;
 if(!gm_iphone_visible&&!gm_iphone_armed&&!gm_iphone_stop_pending&&!gm_iphone_presence_wanted)return;
 if(gm_iphone_map_status()){r=WaitForSingleObject(gm_iphone_status_lock,0);if(r==0||r==0x80){
  gm_iphone_status_valid=gm_iphone_status_view->magic==GM_IP_MAGIC&&gm_iphone_status_view->size==sizeof(GM_IP_STATUS);
  if(gm_iphone_status_valid){ab_zero(&gm_iphone_status,sizeof gm_iphone_status);
   gm_iphone_status.magic=gm_iphone_status_view->magic;gm_iphone_status.generation=gm_iphone_status_view->generation;gm_iphone_status.state=gm_iphone_status_view->state;
   gm_iphone_status.error=gm_iphone_status_view->error;gm_iphone_status.command=gm_iphone_status_view->command;gm_iphone_status.pid=gm_iphone_status_view->pid;
   gm_iphone_status.config_count=gm_iphone_status_view->config_count;gm_iphone_status.active_config=gm_iphone_status_view->active_config;
   /* Ask the driver for capture once per USB attachment (the phone re-enumerates into capture mode). */
   if(gm_iphone_armed&&gm_iphone_status.state==GM_IP_DESCRIPTORS&&!gm_iphone_status.command&&gm_iphone_status.generation!=gm_iphone_scheduled){
    gm_iphone_status_view->command=GM_IP_CMD_CAPTURE;gm_iphone_scheduled=gm_iphone_status.generation;}
   if(gm_iphone_stop_pending){gm_iphone_status_view->command=GM_IP_CMD_STOP;gm_iphone_stop_pending=0;}
  }ReleaseMutex(gm_iphone_status_lock);}}
 if((gm_iphone_armed||gm_iphone_visible)&&gm_iphone_map_mirror()){r=WaitForSingleObject(gm_iphone_mirror_lock,0);if(r==0||r==0x80){
  gm_iphone_mirror_valid=gm_iphone_mirror_view->magic==GM_IP_MIRROR_MAGIC&&gm_iphone_mirror_view->size==sizeof(GM_IP_MIRROR);
  if(gm_iphone_mirror_valid)ab_copy(&gm_iphone_mirror,gm_iphone_mirror_view,sizeof gm_iphone_mirror);
  ReleaseMutex(gm_iphone_mirror_lock);}}
}
static void gm_iphone_open(void){gm_iphone_visible=1;gm_iphone_polled=0;}
static void gm_iphone_leave(void){gm_iphone_visible=0;}
static void gm_iphone_close(void){if(gm_iphone_armed){gm_iphone_armed=0;gm_iphone_command(GM_IP_CMD_STOP);}gm_iphone_visible=0;gm_iphone_unmap();}
static int gm_iphone_drained(void){return !gm_iphone_status_view&&!gm_iphone_mirror_view;}
static int gm_iphone_streaming(void){return gm_iphone_mirror_valid&&gm_iphone_mirror.state==GM_IP_QT_STREAM&&gm_iphone_mirror.generation==gm_iphone_status.generation;}
static const W*gm_iphone_fault(U32 e){switch(e){
 case 0x2120:return L("Capture mode is present but not selected. Unplug and reconnect the iPhone.");
 case 0x2121:return L("The iPhone did not restart its USB link. Unlock it and try again.");
 case 0x2122:return L("The iPhone did not offer screen capture. Unlock it, tap Trust if asked, and try again.");
 case 0x2126:return L("Screen capture stopped: USB receive error.");case 0x2127:return L("Screen capture stopped: unexpected data from the iPhone.");
 case 0x212a:return L("Capture opened but no video arrived.");case 0x212c:return L("Resetting a stale capture session...");
 default:return L("iPhone screen capture stopped.");}}
/* Full-screen mirror view: shown while the phone streams. The picture itself
 * needs the head unit's hardware H.264 decoder (DSP, VID1:), which is not
 * implemented yet; until then the frame area shows the phone's outline. */
static int gm_iphone_fullscreen(void){return gm_iphone_streaming();}
static void gm_iphone_fullscreen_draw(H dc){int ph=468,pw,px,py=6;U32 w=gm_iphone_mirror.width,h=gm_iphone_mirror.height;
 shape(dc,0,0,0,800,480,0,rgb(0,0,0),rgb(0,0,0),1);
 pw=(w&&h)?(int)(w*(U32)ph/h):216;if(pw>780)pw=780;px=(800-pw)/2;
 shape(dc,1,px,py,pw,ph,28,rgb(12,14,18),rgb(60,66,76),2);
 label(dc,L("iPhone screen connected"),px,py+ph/2-30,pw,26,16,rgb(150,160,175),0);
 label(dc,L("Picture needs the video decoder (coming soon)"),px,py+ph/2,pw,22,12,rgb(110,118,130),0);
 /* Small exit button, top-left. */
 shape(dc,1,10,10,64,44,20,rgb(235,240,245),rgb(72,117,171),2);gm_symbol(dc,GM_ICON_CANCEL,24,14,36,1);
}
static void gm_iphone_draw(H dc){const W*note;U32 present;
 present=gm_iphone_status_valid&&gm_iphone_status.state!=GM_IP_OFFLINE;
 shape(dc,1,80,72,640,206,22,rgb(241,251,255),rgb(72,117,171),2);gm_action_icon(dc,GM_ICON_IPHONE,327,86,146,64,present);
 if(!gm_iphone_available)note=L("iPhone mirroring is not installed.");
 else if(gm_iphone_reg_stage)note=L("iPhone mirroring could not be set up on this head unit.");
 else if(!present)note=gm_iphone_armed?L("Plug in your iPhone and unlock it."):L("Plug in your iPhone, unlock it, then tap Start.");
 else if(gm_iphone_status.state==GM_IP_FAULT&&gm_iphone_status.error!=0x212c&&!(gm_iphone_armed&&gm_iphone_status.error==0x2001))note=gm_iphone_fault(gm_iphone_status.error);
 else if(gm_iphone_mirror_valid&&gm_iphone_mirror.state==GM_IP_FAULT&&gm_iphone_mirror.generation==gm_iphone_status.generation&&gm_iphone_mirror.error!=0x212c)note=gm_iphone_fault(gm_iphone_mirror.error);
 else if(gm_iphone_armed)note=L("Connecting to your iPhone screen...");
 else note=L("iPhone connected. Tap Start to mirror its screen.");
 label(dc,note,100,170,600,60,20,rgb(29,61,99),0);
 gm_puffy_button(dc,234,300,146,64,gm_iphone_available&&!gm_iphone_armed,0);gm_action_icon(dc,GM_ICON_PLAY,234,300,146,64,gm_iphone_available&&!gm_iphone_armed);
 gm_puffy_button(dc,420,300,146,64,gm_iphone_armed,0);gm_action_icon(dc,GM_ICON_STOP,420,300,146,64,gm_iphone_armed);
}
static void gm_iphone_tap(int x,int y){
 if(gm_iphone_fullscreen()){ /* exit: stop mirroring, back to the Phone menu */
  if(x<84&&y<64){gm_iphone_armed=0;gm_iphone_stop_pending=1;gm_iphone_polled=0;gm_iphone_leave();gm_page=2;}return;}
 if(y<300||y>=364||!gm_iphone_available)return;
 if(x>=234&&x<380&&!gm_iphone_armed){gm_iphone_armed=1;gm_iphone_scheduled=0;gm_iphone_polled=0;}
 else if(x>=420&&x<566&&gm_iphone_armed){gm_iphone_armed=0;gm_iphone_stop_pending=1;gm_iphone_polled=0;}}
