/* iPhone screen page: wired QuickTime screen capture through AzeraIPhone.dll.
 * The UI only touches the registry (driver binding) and the driver's public
 * shared-memory status; no USB work happens on the UI thread. Every mutex wait
 * here has a zero timeout, so a busy driver never blocks painting.
 * The picture comes from AzeraIPhoneVideo.exe (FFmpeg H.264 on the CPU), started
 * next to GMarket.exe while the full-screen view is open; this page only copies
 * its finished RGB565 frames (AzeraIPhone.Frame.v1) into a DIB and blits them. */
#include "../runtime/iphone/iphone-shared.h"
/* Header fields only: the configs/capture arrays stay in the shared view. */
typedef struct {U32 magic,size,generation,state,error,heartbeat,command,vid,pid,release,config_count,active_config;} GM_IP_STATUS_HEAD;
typedef struct {U32 magic,size,generation,state,error,steps,config_count,active_config,qt_config,qt_interface,ep_in,ep_out,
 enable_count,session,display_w,display_h,clear_halt,width,height,codec,profile,level,pings,syncs,asyns,feeds,eats,rels,unknown,feed_bytes,max_feed,
 start_tick,first_feed_tick,last_feed_tick,end_tick,rx_bytes,tx_frames,
 capture_used,capture_records,capture_truncated,last_usb_error,mux_values,reserved[5];} GM_IP_MIRROR_HEAD;   /* reserved[0]: trust/pairing code (2.0.1) */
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
static int gm_iphone_sibling(W*path,const W*name){U32 n=GetModuleFileNameW(0,path,260),i;
 if(n&&n<230){while(n&&path[n-1]!='\\'&&path[n-1]!='/')n--;if(n){for(i=0;name[i];i++)path[n+i]=name[i];path[n+i]=0;if(GetFileAttributesW(path)!=0xffffffffu)return 1;}}
 {static const W*dirs[2]={L("\\DiskA3\\GMarket\\"),L("\\DiskB\\GMarketSetup\\")};U32 d;
  for(d=0;d<2;d++){U32 k=0;for(i=0;dirs[d][i];i++)path[k++]=dirs[d][i];for(i=0;name[i]&&k<258;i++)path[k++]=name[i];path[k]=0;
   if(GetFileAttributesW(path)!=0xffffffffu)return 1;}}
 return 0;}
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
static int gm_iphone_dll_path(W*path){return gm_iphone_sibling(path,L("AzeraIPhone.dll"));}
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
/* ---- Decoded picture (AzeraIPhoneVideo.exe) ---- */
extern H CreateDIBSection(H,const void*,U32,void**,H,U32);
extern int BitBlt(H,int,int,int,int,H,int,int,U32);
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
static H gm_iphone_frame_map;static GM_IP_FRAME*gm_iphone_frame;
static U32 gm_iphone_launched_at,gm_iphone_launches,gm_iphone_frame_seq,gm_iphone_frame_dims;
static U32 gm_iphone_rotate=1; /* view mode: 0 portrait, 1 landscape (default, phone top on the left), 2 portrait stretched to 800x480 */
#define GM_IPHONE_VIEW_X 596  /* three 60-wide buttons, 4 apart: 596..790 */
#define GM_IPHONE_VIEW_W 60
#define GM_IPHONE_VIEW_STEP 64
static H gm_iphone_dib_dc,gm_iphone_dib,gm_iphone_dib_old;static unsigned short*gm_iphone_dib_pixels;
static int gm_iphone_map_frame(void){
 if(!gm_iphone_frame_map)gm_iphone_frame_map=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(GM_IP_FRAME),GM_IP_FRAME_NAME);
 if(!gm_iphone_frame&&gm_iphone_frame_map)gm_iphone_frame=MapViewOfFile(gm_iphone_frame_map,2,0,0,sizeof(GM_IP_FRAME));
 return gm_iphone_frame!=0;}
static int gm_iphone_decoder_alive(U32 now){GM_IP_FRAME*f=gm_iphone_frame;
 return f&&f->magic==GM_IP_FRAME_MAGIC&&f->size==sizeof(GM_IP_FRAME)&&f->state!=GM_IP_FRAME_ENDED&&(int)(now-f->heartbeat)<6000;}
/* While the full-screen view is open: keep the decoder's viewer lease fresh and
 * (re)start the decoder if it is not running, at most every 4 s. */
static void gm_iphone_decoder_keep(U32 now){W path[260];U32 pi[4]={0,0,0,0};
 gm_sfx_hold=1; /* keep the car's prompt-audio route for the mirror's sound */
 if(!gm_iphone_map_frame())return;gm_iphone_frame->viewer=now|1u;gm_iphone_frame->rotate=gm_iphone_rotate;
 if(gm_iphone_decoder_alive(now)||(gm_iphone_launches&&(U32)(now-gm_iphone_launched_at)<4000))return;
 gm_iphone_launched_at=now;gm_iphone_launches++;
 if(!gm_iphone_sibling(path,L("AzeraIPhoneVideo.exe"))||!CreateProcessW(path,0,0,0,0,0,0,0,0,pi))return;
 if(pi[0])CloseHandle((H)pi[0]);if(pi[1])CloseHandle((H)pi[1]);}
/* Mirror view repaint pacing: only when the decoder published a new picture,
 * or every 400 ms for the button/status overlay; idle repaints of the full
 * screen would take CPU from the decoder. Outside the full-screen view: always. */
static int gm_iphone_fullscreen(void);
static int gm_iphone_needs_paint(void){static U32 last;U32 now=GetTickCount();
 if(!gm_iphone_fullscreen())return 1;
 if(gm_iphone_frame&&gm_iphone_frame->sequence!=gm_iphone_frame_seq)return 1;
 if((U32)(now-last)>=400){last=now;return 1;}return 0;}
/* Leaving the view: viewer 0 asks the decoder to exit now. */
static void gm_iphone_decoder_release(void){if(gm_iphone_frame)gm_iphone_frame->viewer=0;gm_iphone_frame_seq=0;gm_sfx_hold=0;}
static int gm_iphone_dib_open(H dc){U32 info[13]={40,GM_IP_FRAME_W,0-(U32)GM_IP_FRAME_H,1|(16u<<16),3,GM_IP_FRAME_W*GM_IP_FRAME_H*2,0,0,0,0,0xf800,0x7e0,0x1f};
 if(gm_iphone_dib_dc)return 1;
 gm_iphone_dib_dc=CreateCompatibleDC(dc);if(!gm_iphone_dib_dc)return 0;
 gm_iphone_dib=CreateDIBSection(dc,info,0,(void**)&gm_iphone_dib_pixels,0,0);
 if(!gm_iphone_dib||!gm_iphone_dib_pixels){if(gm_iphone_dib)DeleteObject(gm_iphone_dib);DeleteDC(gm_iphone_dib_dc);gm_iphone_dib=gm_iphone_dib_dc=0;gm_iphone_dib_pixels=0;return 0;}
 gm_iphone_dib_old=SelectObject(gm_iphone_dib_dc,gm_iphone_dib);return 1;}
static void gm_iphone_dib_close(void){
 if(gm_iphone_dib_dc&&gm_iphone_dib_old)SelectObject(gm_iphone_dib_dc,gm_iphone_dib_old);gm_iphone_dib_old=0;
 if(gm_iphone_dib){DeleteObject(gm_iphone_dib);gm_iphone_dib=0;}gm_iphone_dib_pixels=0;
 if(gm_iphone_dib_dc){DeleteDC(gm_iphone_dib_dc);gm_iphone_dib_dc=0;}gm_iphone_frame_seq=gm_iphone_frame_dims=0;}
/* Copy the newest picture (if new) and blit it centred; 0 when there is none. */
static int gm_iphone_picture(H dc){GM_IP_FRAME*f=gm_iphone_frame;U32 now=GetTickCount(),seq,d,w,h,y,x;const U32*src;U32*dst;
 /* Keep showing the last picture while the decoder works on the next one. */
 if(!f||!gm_iphone_dib_open(dc))return 0;
 seq=f->sequence;
 if(gm_iphone_decoder_alive(now)&&seq&&seq!=gm_iphone_frame_seq){unsigned b=f->front&1u;d=f->dims[b];w=d&0xffffu;h=d>>16;
  if(w>=2&&h>=2&&w<=GM_IP_FRAME_W&&h<=GM_IP_FRAME_H&&!(w&1)){
   for(y=0;y<h;y++){src=(const U32*)(f->pixels[b]+y*w);dst=(U32*)(gm_iphone_dib_pixels+y*GM_IP_FRAME_W);for(x=0;x<w/2;x++)dst[x]=src[x];}
   /* A newer frame landed mid-copy: show this one, copy again next tick. */
   gm_iphone_frame_seq=f->sequence==seq?seq:0;gm_iphone_frame_dims=d;}}
 d=gm_iphone_frame_dims;w=d&0xffffu;h=d>>16;if(!d)return 0;
 BitBlt(dc,(int)(GM_IP_FRAME_W-w)/2,(int)(GM_IP_FRAME_H-h)/2,(int)w,(int)h,gm_iphone_dib_dc,0,0,0x00cc0020);return 1;}
static void gm_iphone_unmap(void){gm_iphone_decoder_release();gm_iphone_dib_close();
 while(gm_iphone_frame){if(UnmapViewOfFile(gm_iphone_frame))gm_iphone_frame=0;else Sleep(20);}
 while(gm_iphone_frame_map){if(CloseHandle(gm_iphone_frame_map))gm_iphone_frame_map=0;else Sleep(20);}
 while(gm_iphone_mirror_view){if(UnmapViewOfFile(gm_iphone_mirror_view))gm_iphone_mirror_view=0;else Sleep(20);}
 while(gm_iphone_mirror_map){if(CloseHandle(gm_iphone_mirror_map))gm_iphone_mirror_map=0;else Sleep(20);}
 while(gm_iphone_mirror_lock){if(CloseHandle(gm_iphone_mirror_lock))gm_iphone_mirror_lock=0;else Sleep(20);}
 while(gm_iphone_status_view){if(UnmapViewOfFile(gm_iphone_status_view))gm_iphone_status_view=0;else Sleep(20);}
 while(gm_iphone_status_map){if(CloseHandle(gm_iphone_status_map))gm_iphone_status_map=0;else Sleep(20);}
 while(gm_iphone_status_lock){if(CloseHandle(gm_iphone_status_lock))gm_iphone_status_lock=0;else Sleep(20);}}
/* Send a driver command under the status lock (zero wait: retried next poll). */
static int gm_iphone_command(U32 command){U32 r;if(!gm_iphone_map_status())return 0;r=WaitForSingleObject(gm_iphone_status_lock,0);if(r!=0&&r!=0x80)return 0;
 if(gm_iphone_status_view->magic==GM_IP_MAGIC)gm_iphone_status_view->command=command;ReleaseMutex(gm_iphone_status_lock);return 1;}
static U32 gm_iphone_retry_at,gm_iphone_retries;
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
   if(gm_iphone_armed&&(gm_iphone_status.state==GM_IP_DESCRIPTORS||gm_iphone_status.state==GM_IP_QT_DONE)&&!gm_iphone_status.command&&gm_iphone_status.generation!=gm_iphone_scheduled){   /* 2.0.1: QT_DONE = stopped earlier on this plug-in */
    gm_iphone_status_view->command=GM_IP_CMD_CAPTURE;gm_iphone_scheduled=gm_iphone_status.generation;gm_iphone_retry_at=now;}
   /* 1.9.9: a capture that failed because the phone was locked or not yet trusted
    * is retried every 5 s while Start is on (the driver accepts a new attempt after a
    * capture fault without unplugging), and at once when the page is reopened. */
   else if(gm_iphone_armed&&!gm_iphone_status.command&&(U32)(now-gm_iphone_retry_at)>=5000u&&
    ((gm_iphone_status.state==GM_IP_FAULT&&gm_iphone_status.error>=0x2100&&gm_iphone_status.error<0x2200)||gm_iphone_status.state==GM_IP_QT_DONE)){   /* 2.0.1: 0x212c (stale session reset) and QT_DONE are retried too */gm_iphone_status_view->command=GM_IP_CMD_CAPTURE;gm_iphone_retry_at=now;gm_iphone_retries++;}
   if(gm_iphone_stop_pending){gm_iphone_status_view->command=GM_IP_CMD_STOP;gm_iphone_stop_pending=0;}
  }ReleaseMutex(gm_iphone_status_lock);}}
 if((gm_iphone_armed||gm_iphone_visible)&&gm_iphone_map_mirror()){r=WaitForSingleObject(gm_iphone_mirror_lock,0);if(r==0||r==0x80){
  gm_iphone_mirror_valid=gm_iphone_mirror_view->magic==GM_IP_MIRROR_MAGIC&&gm_iphone_mirror_view->size==sizeof(GM_IP_MIRROR);
  if(gm_iphone_mirror_valid)ab_copy(&gm_iphone_mirror,gm_iphone_mirror_view,sizeof gm_iphone_mirror);
  ReleaseMutex(gm_iphone_mirror_lock);}}
}
static void gm_iphone_open(void){gm_iphone_visible=1;gm_iphone_polled=0;gm_iphone_retry_at=GetTickCount()-6000u;}
static void gm_iphone_leave(void){gm_iphone_visible=0;gm_iphone_decoder_release();gm_iphone_dib_close();}
static void gm_iphone_close(void){if(gm_iphone_armed){gm_iphone_armed=0;gm_iphone_command(GM_IP_CMD_STOP);}gm_iphone_visible=0;gm_iphone_unmap();}
static int gm_iphone_drained(void){return !gm_iphone_status_view&&!gm_iphone_mirror_view&&!gm_iphone_frame&&!gm_iphone_dib_dc;}
static int gm_iphone_streaming(void){return gm_iphone_mirror_valid&&gm_iphone_mirror.state==GM_IP_QT_STREAM&&gm_iphone_mirror.generation==gm_iphone_status.generation;}
static const W*gm_iphone_fault(U32 e){switch(e){
 case 0x2120:return L("Capture mode is present but not selected. Unplug and reconnect the iPhone.");
 case 0x2121:return L("The iPhone did not restart its USB link. Unlock it and try again.");
 case 0x2122:return L("The iPhone did not offer screen capture yet. Unlock it and tap Trust if asked; G Market keeps retrying.");
 case 0x2126:return L("Screen capture stopped: USB receive error.");case 0x2127:return L("Screen capture stopped: unexpected data from the iPhone.");
 case 0x212a:return L("Capture opened but no video arrived.");case 0x212c:return L("Resetting a stale capture session...");
 default:return L("iPhone screen capture stopped.");}}
/* Full-screen mirror view: shown while the phone streams. Shows the decoder's
 * newest picture centred on black; the phone outline until the first picture. */
static int gm_iphone_fullscreen(void){return gm_iphone_streaming();}
static int gm_iphone_had_picture;   /* 2.0.10: auto log copy when mirroring never showed a picture */
static void gm_autolog_user(const char*reason);
static void gm_iphone_fullscreen_draw(H dc){int ph=468,pw,px,py=6;U32 w=gm_iphone_mirror.width,h=gm_iphone_mirror.height;W exe[260];
 gm_iphone_decoder_keep(GetTickCount());
 shape(dc,0,0,0,800,480,0,rgb(0,0,0),rgb(0,0,0),1);
 if(gm_iphone_picture(dc))gm_iphone_had_picture=1;
 else{
  pw=(w&&h)?(int)(w*(U32)ph/h):216;if(pw>780)pw=780;px=(800-pw)/2;
  shape(dc,1,px,py,pw,ph,28,rgb(12,14,18),rgb(60,66,76),2);
  label(dc,L("iPhone screen connected"),px,py+ph/2-30,pw,26,16,rgb(150,160,175),0);
  label(dc,gm_iphone_sibling(exe,L("AzeraIPhoneVideo.exe"))?L("Starting picture..."):L("Video decoder is not installed"),px,py+ph/2,pw,22,12,rgb(110,118,130),0);}
 /* Small exit button, top-left; view-mode buttons, top-right: portrait, landscape, stretched. */
 shape(dc,1,10,10,64,44,20,rgb(235,240,245),rgb(72,117,171),2);gm_symbol(dc,GM_ICON_CANCEL,24,14,36,1);
 {int m;for(m=0;m<3;m++){int bx=GM_IPHONE_VIEW_X+m*GM_IPHONE_VIEW_STEP,gw=m==1?28:m==2?34:16,gh=m==1?16:m==2?22:28;U32 on=gm_iphone_rotate==(U32)m;
  shape(dc,1,bx,10,GM_IPHONE_VIEW_W,44,16,on?rgb(206,232,255):rgb(235,240,245),rgb(72,117,171),2);
  shape(dc,1,bx+(GM_IPHONE_VIEW_W-gw)/2,32-gh/2,gw,gh,3,on?rgb(72,117,171):rgb(235,240,245),rgb(29,61,99),2);
  if(m==2){shape(dc,0,bx+(GM_IPHONE_VIEW_W-6)/2,32-gh/2+3,6,gh-6,0,rgb(235,240,245),rgb(235,240,245),1);}}}
}
/* 2.0.1: the driver pairs the car with the iPhone itself (iphone-usb/core/pairing.h).
 * Its trust code (mirror reserved[0], core/lockdown.h IP_TRUST_*) explains the wait. */
static const W*gm_iphone_trust_note(void){U32 t;
 if(!gm_iphone_armed||!gm_iphone_mirror_valid||gm_iphone_mirror.generation!=gm_iphone_status.generation)return 0;
 t=gm_iphone_mirror.reserved[0];
 switch(t){
 case 10:return L("Setting up iPhone pairing for this car (first time only, up to a minute)...");
 case 11:return L("Tap Trust on your iPhone, then enter its passcode.");
 case 12:return L("Unlock your iPhone to see the Trust prompt.");
 case 13:return L("Don't Trust was tapped. Unplug and reconnect the iPhone to be asked again.");
 case 14:return L("Pairing with the iPhone failed. Unplug and reconnect it to try again.");
 case 15:return L("iPhone trusted. Starting screen capture...");
 default:return 0;}}
static void gm_iphone_draw(H dc){const W*note,*trust;U32 present;
 present=gm_iphone_status_valid&&gm_iphone_status.state!=GM_IP_OFFLINE;
 shape(dc,1,80,72,640,206,22,rgb(241,251,255),rgb(72,117,171),2);gm_action_icon(dc,GM_ICON_IPHONE,327,86,146,64,present);
 if(!gm_iphone_available)note=L("iPhone mirroring is not installed.");
 else if(gm_iphone_reg_stage)note=L("iPhone mirroring could not be set up on this head unit.");
 else if(!present)note=gm_iphone_armed?L("Plug in your iPhone and unlock it."):L("Plug in your iPhone, unlock it, then tap Start.");
 else if((trust=gm_iphone_trust_note())!=0)note=trust;
 else if(gm_iphone_status.state==GM_IP_FAULT&&gm_iphone_status.error!=0x212c)note=gm_iphone_status.error==0x2001?L("The iPhone's USB link stopped. Unplug the iPhone and plug it back in."):gm_iphone_fault(gm_iphone_status.error);   /* 2.0.1: 0x2001 is never retried, so say so */
 else if(gm_iphone_mirror_valid&&gm_iphone_mirror.state==GM_IP_FAULT&&gm_iphone_mirror.generation==gm_iphone_status.generation&&gm_iphone_mirror.error!=0x212c)note=gm_iphone_fault(gm_iphone_mirror.error);
 else if(gm_iphone_armed)note=L("Connecting to your iPhone screen...");
 else note=L("iPhone connected. Tap Start to mirror its screen.");
 label(dc,note,100,170,600,60,20,rgb(29,61,99),0);
 gm_puffy_button(dc,234,300,146,64,gm_iphone_available&&!gm_iphone_armed,0);gm_action_icon(dc,GM_ICON_PLAY,234,300,146,64,gm_iphone_available&&!gm_iphone_armed);
 gm_puffy_button(dc,420,300,146,64,gm_iphone_armed,0);gm_action_icon(dc,GM_ICON_STOP,420,300,146,64,gm_iphone_armed);
}
static void gm_iphone_tap(int x,int y){
 if(gm_iphone_fullscreen()){ /* exit: stop mirroring, back to the Phone menu */
  if(x<84&&y<64){if(!gm_iphone_had_picture)gm_autolog_user("iPhone mirroring ended without a picture");gm_iphone_had_picture=0;
   gm_iphone_armed=0;gm_iphone_stop_pending=1;gm_iphone_polled=0;gm_iphone_leave();gm_page=2;}
  else if(y<64&&x>=GM_IPHONE_VIEW_X&&x<GM_IPHONE_VIEW_X+3*GM_IPHONE_VIEW_STEP){U32 m=(U32)(x-GM_IPHONE_VIEW_X)/GM_IPHONE_VIEW_STEP;
   if(m!=gm_iphone_rotate){gm_iphone_rotate=m;gm_iphone_frame_seq=0;if(gm_iphone_frame)gm_iphone_frame->rotate=m;}gm_ui_sound(GM_SFX_SELECT);}return;}
 if(y<300||y>=364||!gm_iphone_available)return;
 if(x>=234&&x<380&&!gm_iphone_armed){gm_iphone_armed=1;gm_iphone_scheduled=0;gm_iphone_polled=0;gm_iphone_retry_at=GetTickCount()-6000u;gm_iphone_retries=0;}
 else if(x>=420&&x<566&&gm_iphone_armed){gm_iphone_armed=0;gm_iphone_stop_pending=1;gm_iphone_polled=0;}}
