/* OEM-supported optional MatMessage callback. Never patches OEM code or MSG.
 * GUI is parented to the existing AV application's frame; no controller I/O. */
typedef unsigned int U32;typedef unsigned short W;typedef void *H;
#define L(s) ((const W*)L##s)
extern H GetModuleHandleW(const W*);
extern void *GetProcAddressW(H,const W*);
extern U32 RegisterClassW(const void*);
extern H CreateWindowExW(U32,const W*,const W*,U32,int,int,int,int,H,H,H,void*);
extern int DefWindowProcW(H,U32,U32,U32);
extern int DestroyWindow(H);
extern int IsWindow(H);
extern int IsWindowVisible(H);
extern H GetParent(H);
extern U32 GetWindowThreadProcessId(H,U32*);
extern int GetClientRect(H,void*);
extern int GetWindowTextW(H,W*,int);
extern H GetForegroundWindow(void);
extern H GetWindow(H,U32);
extern int SetWindowPos(H,H,int,int,int,int,U32);
extern H BeginPaint(H,void*);
extern int EndPaint(H,const void*);
extern int DrawTextW(H,const W*,int,void*,U32);
extern int SetBkMode(H,int);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern U32 GetLastError(void);
typedef struct{U32 style;void*proc;int cls,win;H instance,icon,cursor,brush;const W*menu,*name;} WC;
typedef struct{int left,top,right,bottom;} RECT;
typedef struct{H hwnd;U32 msg,wp,lp,time;int x,y;} MSG;
static H instance,button,app,parent;static U32 creating,registered,disabled;
static H logh=(H)0xffffffffu;static U32 triedlog;
static void logline(const W*s){U32 n=0,w;while(s[n])n++;if(logh!=(H)0xffffffffu){WriteFile(logh,s,n*2,&w,0);WriteFile(logh,L("\r\n"),4,&w,0);FlushFileBuffers(logh);}}
static void startlog(void){W p[80];const W*stem=L("\\DiskB\\Azera-menu-runtime-");const W*hex=L("0123456789ABCDEF");U32 n=0,i,j,w;unsigned char bom[2]={255,254};while(stem[n]){p[n]=stem[n];n++;}
 for(i=1;i<1000;i++){for(j=0;j<8;j++)p[n+j]=hex[(i>>(28-j*4))&15];for(j=0;j<5;j++)p[n+8+j]=L(".txt")[j];logh=CreateFileW(p,0x40000000u,1,0,1,0x80,0);if(logh!=(H)0xffffffffu)break;if(GetLastError()!=80&&GetLastError()!=183)break;}
 if(logh!=(H)0xffffffffu){WriteFile(logh,bom,2,&w,0);logline(L("MatM_WndProc invoked by OEM menu loop."));}}
volatile U32 menu_app_version=7;
static int usable(H h,RECT*r,U32 expectedpid){U32 pid=0;return h&&IsWindow(h)&&IsWindowVisible(h)&&GetWindowThreadProcessId(h,&pid)&&pid==expectedpid&&GetClientRect(h,r)&&r->right-r->left>=400&&r->bottom-r->top>=240;}
static int same(const W*a,const W*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static int entryshot(H h,RECT*r,U32 pid){W title[64]={0};
 if(!usable(h,r,pid))return 0;
 GetWindowTextW(h,title,64);
 return same(title,L("IDC_SHOT_HMIRADIO"))||same(title,L("IDC_SHOT_HMISOUND"))||same(title,L("IDC_SHOT_CHMICLOCKSETUP"));
}
static H menuframe(const MSG*message,RECT*r){H h,best=0;RECT candidate;U32 n,pid=0;
 if(!message->hwnd||!IsWindow(message->hwnd)||!GetWindowThreadProcessId(message->hwnd,&pid)||!pid)return 0;
 /* Only inspect windows in the media process, on the OEM callback thread.
  * Prefer the active shot; never parent to Navigation/Explorer/another app. */
 h=message->hwnd;for(n=0;h&&n<16;n++){if(!IsWindow(h))break;if(entryshot(h,r,pid))return h;h=GetParent(h);}
 h=GetForegroundWindow();if(entryshot(h,r,pid))return h;
 if(h)h=GetWindow(h,0);
 for(n=0;h&&n<64;n++,h=GetWindow(h,2))if(entryshot(h,r,pid))return h;
 /* Keep the existing verified fallback for initial Agree/main-frame access. */
 {H module=GetModuleHandleW(L("osapi.dll"));H(*getframe)(void);
  if(module){getframe=(H(*)(void))GetProcAddressW(module,L("osGetMainFrameWnd"));if(getframe){h=getframe();if(usable(h,r,pid))return h;}}}
 h=message->hwnd;for(n=0;h&&n<16;n++){if(!IsWindow(h))break;if(usable(h,&candidate,pid)){best=h;*r=candidate;}h=GetParent(h);}return best;
}
/* Animated 800x480 homebrew scene with the verified OEM controller bridge.
 * Source selection and audio controls call existing OEM exports in-process.
 * Shared by the native USB executable and optional Hyundai menu plugin. */
extern H CreateSolidBrush(U32);
extern H CreatePen(int,int,U32);
extern H SelectObject(H,H);
extern int DeleteObject(H);
extern int Rectangle(H,int,int,int,int);
extern int FillRect(H,const void*,H);
extern int RoundRect(H,int,int,int,int,int,int);
extern int Ellipse(H,int,int,int,int);
extern int Polygon(H,const void*,int);
extern H CreateFontIndirectW(const void*);
extern U32 SetTextColor(H,U32);
extern H CreateCompatibleDC(H);
extern H CreateCompatibleBitmap(H,int,int);
extern int BitBlt(H,int,int,int,int,H,int,int,U32);
extern int DeleteDC(H);
extern U32 SetTimer(H,U32,U32,void*);
extern int KillTimer(H,U32);
extern int InvalidateRect(H,const void*,int);
extern int ShowWindow(H,int);
typedef struct{int height,width,escapement,orientation,weight;unsigned char italic,underline,strikeout,charset,outprecision,clipprecision,quality,pitch;W face[32];} FONT;
typedef struct{int x,y;} POINT;
extern U32 GetTickCount(void);
extern int PlaySoundW(const W*,H,U32);
/* Verified exported C wrappers in the recovered OEM DLLs. Use existing
 * process state, never LoadLibrary or initialize duplicate controllers. */
extern H FindWindowW(const W*,const W*);
typedef void (*COMMAND)(void);
typedef int (*GETTER)(void);
typedef void (*BANDCOMMAND)(int);
static COMMAND seekup,seekdown,tuneup,tunedown,audioon,audiooff,mutetoggle,volup,voldown;
typedef const unsigned char *(*RADIOSTATUS)(void);
static GETTER getband,getvolume,getmute,getauthority,getbasic;
static RADIOSTATUS getradiostatus;
static COMMAND xmstart,usbstart;
static BANDCOMMAND setband;
static int controller_ready,controller_band=-1,controller_volume=-1,controller_mute=-1;
static int controller_active_source=-1,controller_frequency=-1,controller_authority=-1,controller_default_started;
static int controller_seek_active,controller_seek_direction=-1;
static W controller_freq_label[40],controller_vol_label[40];
static const W *controller_status=L("Open Homebrew from Hyundai Radio or Sound.");
static void *oemexport(H module,const W *name){return module?GetProcAddressW(module,name):0;}
static void controller_init(void){
 controller_default_started=0;
#ifndef AZERA_STANDALONE
 H radio=GetModuleHandleW(L("LibRadio.dll")),sound=GetModuleHandleW(L("LibSound.dll"));
 setband=(BANDCOMMAND)oemexport(radio,L("lRadioSetBand"));
 seekup=(COMMAND)oemexport(radio,L("lRadioSeekUp"));seekdown=(COMMAND)oemexport(radio,L("lRadioSeekDown"));
 tuneup=(COMMAND)oemexport(radio,L("lRadioTuneUp"));tunedown=(COMMAND)oemexport(radio,L("lRadioTuneDown"));
 getband=(GETTER)oemexport(radio,L("lRadioGetBand"));
 getradiostatus=(RADIOSTATUS)oemexport(radio,L("lRadioGetRadioStatusData"));
 audioon=(COMMAND)oemexport(sound,L("lSoundSendAudioOnCode"));audiooff=(COMMAND)oemexport(sound,L("lSoundSendAudioOffCode"));
 mutetoggle=(COMMAND)oemexport(sound,L("lSoundSendMuteToggleCode"));
 volup=(COMMAND)oemexport(sound,L("lSoundSendVolumeUpCode"));voldown=(COMMAND)oemexport(sound,L("lSoundSendVolumeDnCode"));
 getauthority=(GETTER)oemexport(sound,L("lSoundGetSoundAuthority"));
 getbasic=(GETTER)oemexport(sound,L("lSoundGetBasicStatusReceived"));
 getvolume=(GETTER)oemexport(sound,L("lSoundGetVolumeValue"));getmute=(GETTER)oemexport(sound,L("lSoundGetMuteValue"));
 xmstart=(COMMAND)oemexport(GetModuleHandleW(L("LibXM.dll")),L("lXMRequestModeStart"));
 usbstart=(COMMAND)oemexport(GetModuleHandleW(L("LibUSB.dll")),L("lUSBRequestModeStart"));
 controller_ready=setband&&getband&&getauthority&&audioon;
 controller_status=controller_ready?L("Hyundai controls ready."):L("Hyundai control library unavailable.");
#else
 controller_status=L("Desktop launch: open from Hyundai to control audio.");
#endif
 logline(controller_status);
}
/* These getters read OEM caches maintained by the normal MICOM handlers.
 * A local source request does not change the reported source/frequency. */
static void controller_poll(void){
 const unsigned char *data=0;int v;
 controller_band=getband?getband():-1;
 controller_authority=getauthority?getauthority():-1;
 controller_active_source=-1;controller_frequency=-1;controller_seek_active=0;controller_seek_direction=-1;
 if(controller_authority==1){
  if(controller_band==0x71)controller_active_source=0;
  else if(controller_band==0x81||controller_band==0x82)controller_active_source=1;
  if(controller_active_source>=0&&getradiostatus){
   data=getradiostatus();
   if(data&&data[4]==controller_band){
    /* OEM UI labels operation states4/5 Seek; direction order is unknown. */
    controller_seek_active=data[5]==4||data[5]==5;
    v=(int)(data[0]|((U32)data[1]<<8)|((U32)data[2]<<16)|((U32)data[3]<<24));
    if((controller_active_source==0&&v>=100&&v<=3000)||(controller_active_source==1&&v>=6500&&v<=12000))controller_frequency=v;
   }
  }
 }
 if(controller_authority==6)controller_active_source=2;
 else if(controller_authority==0x0a||(controller_authority>=0x13&&controller_authority<=0x16))controller_active_source=3;
 controller_volume=-1;controller_mute=-1;
 if(getbasic&&getbasic()){
  v=getvolume?getvolume():-1;if(v>=0&&v<=63)controller_volume=v;
  controller_mute=getmute?getmute():-1;
 }
}
static W *controller_copy(W *out,const W *in){while(*in)*out++=*in++;*out=0;return out;}
static W *controller_number(W *out,int v){W tmp[12];int n=0;do{tmp[n++]=(W)('0'+v%10);v/=10;}while(v);while(n)*out++=tmp[--n];*out=0;return out;}
static const W *controller_frequency_text(void){
 W *out=controller_freq_label;
 if(controller_frequency<0)return L("Station unavailable");
 if(controller_active_source==0){out=controller_number(out,controller_frequency);controller_copy(out,L(" kHz"));}
 else{out=controller_number(out,controller_frequency/100);*out++='.';*out++=(W)('0'+(controller_frequency/10)%10);*out++=(W)('0'+controller_frequency%10);controller_copy(out,L(" MHz"));}
 return controller_freq_label;
}
static const W *controller_volume_text(void){
 W *out=controller_vol_label;
 if(controller_volume<0)return L("Volume unavailable");
 out=controller_copy(out,L("Volume "));out=controller_number(out,controller_volume);
 if(controller_mute==1||controller_mute==-3)controller_copy(out,L(" (muted)"));
 else if(controller_mute==-2)controller_copy(out,L(" (off / muted)"));
 return controller_vol_label;
}
static const W *controller_source_text(void){
 if(controller_active_source==0)return L("AM");
 if(controller_active_source==1)return L("FM");
 if(controller_active_source==2)return L("Satellite");
 if(controller_active_source==3)return L("Media");
 if(controller_authority==0x12)return L("AUX");
 return L("Source unavailable");
}
static int controller_transport(void){
#ifndef AZERA_STANDALONE
 return FindWindowW(L("UComH"),0)!=0;
#else
 return 0;
#endif
}
/* Once per opening, never repeated by polling. Preserve explicit hardware mute. */
static void controller_start_default(void){
 if(controller_default_started)return;
 controller_default_started=1;controller_poll();
 if(controller_authority!=1&&controller_authority!=6&&controller_authority!=0x0a&&!(controller_authority>=0x13&&controller_authority<=0x16))return;
 if(getbasic&&getbasic()&&controller_mute!= -1)return;
 if(audioon&&controller_transport()){audioon();controller_status=L("Audio on requested; following Hyundai controls.");logline(controller_status);}
}
static void controller_send(COMMAND command,const W *submitted){
 if(command&&controller_transport()){command();controller_status=submitted;}else controller_status=L("Controller unavailable; request not sent.");logline(controller_status);
}
static void controller_source(int index){
 if(index==0||index==1){if(controller_ready&&controller_transport()){setband(index?0x81:0x71);controller_status=index?L("FM requested; waiting for Hyundai."):L("AM requested; waiting for Hyundai.");}else controller_status=L("Controller unavailable; request not sent.");logline(controller_status);}
 else if(index==2)controller_send(xmstart,L("Satellite requested; waiting for Hyundai."));
 else if(index==3)controller_send(usbstart,L("USB media requested; waiting for Hyundai."));
 else {
#ifndef AZERA_STANDALONE
  W title[64]={0};GetWindowTextW(parent,title,64);
  if(same(title,L("IDC_SHOT_HMISOUND"))||same(title,L("IDC_SHOT_CHMICLOCKSETUP"))){logline(L("Returning to original Hyundai settings."));DestroyWindow(app);return;}
#endif
  controller_status=L("Use Hyundai Sound / Clock for settings.");logline(controller_status);
 }
 controller_poll();
}
static void controller_action(int index){
 static const W *submitted[9]={L("Audio on requested."),L("Audio off requested."),L("Seek down requested."),L("Seek up requested."),L("Tune down requested."),L("Tune up requested."),L("Volume down requested."),L("Volume up requested."),L("Mute toggle requested.")};
 COMMAND command=0;
 if(index<0||index>8)return;
 if(index==0)command=audioon;else if(index==1)command=audiooff;
 else if(index==2)command=seekdown;else if(index==3)command=seekup;
 else if(index==4)command=tunedown;else if(index==5)command=tuneup;
 else if(index==6)command=voldown;else if(index==7)command=volup;else if(index==8)command=mutetoggle;
 /* Tuning operates only on an actual reported radio band. Do not use a UI
  * highlight as evidence that source switching has completed. */
 controller_poll();
 if(index>=2&&index<=5&&(!getauthority||getauthority()!=1)){controller_status=L("Select AM or FM; wait for Hyundai source change.");logline(controller_status);return;}
 if(index>=2&&index<=5&&controller_band!=0x71&&controller_band!=0x81&&controller_band!=0x82){controller_status=L("Select AM or FM; wait for Hyundai radio status.");logline(controller_status);return;}
 controller_send(command,submitted[index]);controller_poll();
}

/* Bluetooth lives in btNeoP.exe/HGaPcomH.exe, outside the media process.
 * LibSystem's exported BT module flag is not a paired-phone/A2DP status.
 * Music status is the factory LibTMU cache of btNeo's C9/07 notification:
 * btNeo state D17 -> packet byte3 (1 active / 2 inactive) -> LibTMU +6C.
 * The enum's BT_CONNECTING label is historical; the producing code reads the
 * streaming state, not module presence. Missing/other values remain unknown.
 * Previous/next use the exact OEM Media -> PComh WM_COPYDATA envelope;
 * the Bluetooth owner retains its original connection/capability gates.
 * No COM4 ownership, stack initialization or private-address calls.
 * Included after controller.c; uses W/H/L and its loaded-export resolver. */
typedef int (*BTMODULEGETTER)(void);
static BTMODULEGETTER bt_module_getter;
static int bt_module_status=-1;
static BTMODULEGETTER bt_music_getter;
static int bt_music_status=-1;
typedef H (*BTFINDWINDOW)(const W*,const W*);
typedef int (*BTSENDMESSAGE)(H,U32,U32,U32);
typedef struct{U32 identifier,size;const void *data;} BTCOPYDATA;
static BTFINDWINDOW bt_findwindow;
static BTSENDMESSAGE bt_sendmessage;
static const W *bt_connection_status=L("Bluetooth: connection status unavailable");
static const W *bt_track_status=L("Bluetooth song information: not available yet");
static const W *bt_request_status=L("Select Phone music in Hyundai before Bluetooth controls.");
static void bluetooth_init(void){
#ifndef AZERA_STANDALONE
 H core=GetModuleHandleW(L("coredll.dll"));
 bt_module_getter=(BTMODULEGETTER)oemexport(GetModuleHandleW(L("LibSystem.dll")),L("lSystemGetBTModlStatus"));
 bt_music_getter=(BTMODULEGETTER)oemexport(GetModuleHandleW(L("LibTMU.dll")),L("lTMUBTStatus"));
 bt_findwindow=(BTFINDWINDOW)oemexport(core,L("FindWindowW"));
 bt_sendmessage=(BTSENDMESSAGE)oemexport(core,L("SendMessageW"));
#else
 bt_connection_status=L("Bluetooth: open Homebrew from Hyundai");
#endif
}
static void bluetooth_poll(void){
 /* Raw cached MCU module status only. Do not turn a 1 into 'Connected'. */
 bt_module_status=bt_module_getter?bt_module_getter():-1;
 bt_music_status=bt_music_getter?bt_music_getter():-1;
#ifndef AZERA_STANDALONE
 bt_connection_status=bt_music_status==1?L("Bluetooth music connected"):
  bt_music_status==2?L("Bluetooth music disconnected"):
  L("Bluetooth: connection status unavailable");
#endif
}
static int bluetooth_connected(void){
 /* OEM-confirmed music state only; phone pairing alone is insufficient for
  * transport. Unknown is unavailable. btNeo retains its D14/D17 and AVRCP
  * capability gates when a request arrives. */
 return bt_music_status==1;
}
static const W *bluetooth_connection_text(void){return bt_connection_status;}
static const W *bluetooth_song_text(void){return bt_track_status;}
static const W *bluetooth_request_text(void){return bt_request_status;}
static void bluetooth_transport(int next){
 /* C9 is the Bluetooth device, 2 is function+payload byte count, 52 is
  * the OEM previous/next request; 0/1 mirrors music UI control 0/1.
  * PComh copies and forwards these bytes; btNeoP validates connection and
  * AVRCP state. A dispatched request is never a music/connection success. */
 unsigned char packet[4]={0xc9,2,0x52,0};
 BTCOPYDATA copy;H target;
 bluetooth_poll();
 if(!bluetooth_connected()){
  bt_request_status=L("Bluetooth connection unconfirmed; request not sent.");return;
 }
 if(!bt_findwindow||!bt_sendmessage||(target=bt_findwindow(L("PComh"),0))==0){
  bt_request_status=L("Bluetooth controller unavailable; request not sent.");return;
 }
 packet[3]=next?1:0;copy.identifier=0;copy.size=4;copy.data=packet;
 bt_sendmessage(target,0x4a,0,(U32)&copy);
 bt_request_status=next?L("Bluetooth next requested; check Hyundai / phone."):L("Bluetooth previous requested; check Hyundai / phone.");
}
static void bluetooth_previous(void){bluetooth_transport(0);}
static void bluetooth_next(void){bluetooth_transport(1);}

/* Helper runs separately so driver enumeration cannot block the media UI. */
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern U32 GetFileAttributesW(const W*);
static void wifi_launch(void){
 U32 pi[4]={0,0,0,0};const W *path=L("\\DiskB\\AzeraSkyMenu-v7\\AzeraWifiCheck.exe");
 if(GetFileAttributesW(path)==0xffffffffu){controller_status=L("Wi-Fi helper missing: keep v5 folder on USB.");return;}
 if(!CreateProcessW(path,0,0,0,0,0,0,0,0,pi)){controller_status=L("Wi-Fi helper could not start; check USB.");return;}
 if(pi[0])CloseHandle((H)pi[0]);if(pi[1])CloseHandle((H)pi[1]);
 controller_status=L("Wi-Fi check opened; its result window reports USB save.");
}

static U32 started;
static U32 frame;static int selected=1;
static U32 notice_until,control_lit_until[4],status_polled;
static void light_control(int i){if(i>=0&&i<4)control_lit_until[i]=GetTickCount()+400;}
static int gaze_x,gaze_y,gaze_target_x,gaze_target_y;static U32 gaze_started,gaze_clock,tap_started;static int tap_x,tap_y,tap_active;
static int bounded(int v,int limit){return v < -limit ? -limit : v>limit?limit:v;}
static void look_at(int x,int y){gaze_target_x=bounded((x-512)/3,142);gaze_target_y=bounded((y-276)/3,100);gaze_started=GetTickCount();gaze_clock=gaze_started;}
static void gaze_update(void){U32 now=GetTickCount(),dt=now-gaze_clock;int x,y;gaze_clock=now;if(dt>80)dt=80;
 x=(now-gaze_started<520)?gaze_target_x:0;y=(now-gaze_started<520)?gaze_target_y:0;
 gaze_x+=(x-gaze_x)*(int)dt/(130+(int)dt);gaze_y+=(y-gaze_y)*(int)dt/(130+(int)dt);
 if(now-gaze_started>=520){if(gaze_x>-5&&gaze_x<5)gaze_x=0;if(gaze_y>-5&&gaze_y<5)gaze_y=0;}
 if(tap_active&&now-tap_started>=480)tap_active=0;
}
static void tap_feedback(int x,int y){tap_x=x;tap_y=y;tap_started=GetTickCount();tap_active=1;}
static H surface,bitmap,oldbitmap;static U32 timer;
static const int wave[32]={0,6,12,18,23,27,30,31,32,31,30,27,23,18,12,6,0,-6,-12,-18,-23,-27,-30,-31,-32,-31,-30,-27,-23,-18,-12,-6};
static int wobble(U32 phase,int amplitude){return wave[phase&31]*amplitude/32;}
static U32 rgb(int r,int g,int b){return (U32)(r|(g<<8)|(b<<16));}
static void shape(H dc,int kind,int x,int y,int w,int h,int radius,U32 color,U32 outline,int width){
 if(kind==0){RECT r={x,y,x+w,y+h};H b=CreateSolidBrush(color);if(b){FillRect(dc,&r,b);DeleteObject(b);}return;}
 H brush=CreateSolidBrush(color),pen=CreatePen(0,width,outline),ob,op;
 if(!brush||!pen){if(brush)DeleteObject(brush);if(pen)DeleteObject(pen);return;}
 ob=SelectObject(dc,brush);op=SelectObject(dc,pen);
 if(kind==0)Rectangle(dc,x,y,x+w,y+h);else if(kind==1)RoundRect(dc,x,y,x+w,y+h,radius,radius);else Ellipse(dc,x,y,x+w,y+h);
 SelectObject(dc,op);SelectObject(dc,ob);DeleteObject(pen);DeleteObject(brush);
}
static H font(int height,int weight){FONT f={0};U32 i;const W *name=L("Comic Sans MS");f.height=-height;f.weight=weight;f.quality=4;for(i=0;name[i]&&i<31;i++)f.face[i]=name[i];return CreateFontIndirectW(&f);}
static void label(H dc,const W *text,int x,int y,int w,int h,int size,U32 color,int bold){H f=font(size,bold?700:400),old;RECT r={x,y,x+w,y+h};if(!f)return;old=SelectObject(dc,f);SetBkMode(dc,1);SetTextColor(dc,color);DrawTextW(dc,text,-1,&r,0x25);SelectObject(dc,old);DeleteObject(f);}
static void cloud(H dc,int x,int y,int size,U32 color){
 shape(dc,2,x,y+size/3,size*3,size,0,color,color,1);
 shape(dc,2,x+size/3,y,size*3/2,size*3/2,0,color,color,1);
 shape(dc,2,x+size*4/3,y+size/5,size*3/2,size*4/3,0,color,color,1);
}
static void sparkle(H dc,int x,int y,int radius,U32 color){POINT p[8]={{x,y-radius},{x+2,y-2},{x+radius,y},{x+2,y+2},{x,y+radius},{x-2,y+2},{x-radius,y},{x-2,y-2}};H b=CreateSolidBrush(color),pen=CreatePen(0,1,color),ob,op;if(!b||!pen){if(b)DeleteObject(b);if(pen)DeleteObject(pen);return;}ob=SelectObject(dc,b);op=SelectObject(dc,pen);Polygon(dc,p,8);SelectObject(dc,op);SelectObject(dc,ob);DeleteObject(b);DeleteObject(pen);}

/* Integer-only native 3-D renderer. 16 pre-rendered 240x220 poses cost
 * 1.61 MiB at 16 bpp; no textures, floating point or graphics drivers needed.
 * Geometry is generated/projected here, rather than loading a flat GIF. */
typedef struct{int x,y,z;} V3;
typedef struct{POINT p[3];int depth,color;} TRI;
typedef struct{H dc,bm,old;} CACHE;
static CACHE backdrop,glyph[15],pose[16],cloudstrip;
static H meshbrush[16],meshpen[16];static TRI triangles[512];static int nt;
static int cached_selection=-2,head_part,head_sway;static U32 rendered_poses;static CACHE gaze_pose;
static const unsigned char colors[16][3]={{251,247,229},{226,223,210},{195,197,186},{161,166,157},{41,36,34},{21,21,23},{241,190,94},{203,135,52},{143,82,35},{94,50,27},{254,224,151},{177,204,207},{248,241,224},{119,86,58},{230,226,210},{210,226,226}};
static int cache_create(CACHE*c,H dc,int w,int h){c->dc=CreateCompatibleDC(dc);if(!c->dc)return 0;c->bm=CreateCompatibleBitmap(dc,w,h);if(!c->bm){DeleteDC(c->dc);c->dc=0;return 0;}c->old=SelectObject(c->dc,c->bm);return 1;}
static void cache_free(CACHE*c){if(c->dc){SelectObject(c->dc,c->old);DeleteObject(c->bm);DeleteDC(c->dc);}c->dc=c->bm=c->old=0;}
static V3 vert(int x,int y,int z){V3 v={x,y,z};return v;}
static void triangle(V3 a,V3 b,V3 c,int color,int turn){
 TRI*t;V3 v[3];int i,co=256,si=turn;if(nt>=512)return;t=&triangles[nt++];v[0]=a;v[1]=b;v[2]=c;t->depth=0;t->color=color;
 for(i=0;i<3;i++){int x,z,d;
 if(head_part){int hx=v[i].x-head_sway,hy=v[i].y+36,hz=v[i].z-3,yaw=gaze_x-turn,pitch=-gaze_y;
  int cy=256-yaw*yaw/512,cp=256-pitch*pitch/512,xx=(hx*cy+hz*yaw)/256,zz=(hz*cy-hx*yaw)/256;
  v[i].x=head_sway+xx;v[i].y=-36+(hy*cp-zz*pitch)/256;v[i].z=3+(zz*cp+hy*pitch)/256;
 }
 x=(v[i].x*co+v[i].z*si)/256;z=(v[i].z*co-v[i].x*si)/256;d=420-z;t->p[i].x=120+x*620/d;t->p[i].y=115+(v[i].y*620-z*90)/d;t->depth+=z;}
}
/* Six-sided ellipsoid: 24 triangles, flat-shaded with three palette tones. */
static void solid(int x,int y,int z,int rx,int ry,int rz,int color,int turn){
 if(rx<11&&ry<=rx*2){V3 v[6];static const int faces[8][3]={{0,2,4},{0,4,3},{0,3,5},{0,5,2},{1,4,2},{1,3,4},{1,5,3},{1,2,5}};int q;
 v[0]=vert(x,y-ry,z);v[1]=vert(x,y+ry,z);v[2]=vert(x-rx,y,z);v[3]=vert(x+rx,y,z);v[4]=vert(x,y,z+rz);v[5]=vert(x,y,z-rz);
 for(q=0;q<8;q++)triangle(v[faces[q][0]],v[faces[q][1]],v[faces[q][2]],color==0?(q&1):color,turn);return;}
 static const int cs[6]={256,128,-128,-256,-128,128},sn[6]={0,222,222,0,-222,-222};V3 upper[6],lower[6],top=vert(x,y-ry,z),bottom=vert(x,y+ry,z);int i,j;
 for(i=0;i<6;i++){upper[i]=vert(x+rx*cs[i]*4/1280,y-ry/2,z+rz*sn[i]*4/1280);if(rx>=25&&color==0)upper[i].y=y-ry;lower[i]=vert(upper[i].x,y+ry/2,upper[i].z);}
 for(i=0;i<6;i++){int tone=color;if(color==0)tone=(i==0||i==5)?0:(i==1||i==4)?1:2;j=(i+1)%6;triangle(top,upper[i],upper[j],tone,turn);triangle(upper[i],lower[i],lower[j],tone,turn);triangle(upper[i],lower[j],upper[j],tone,turn);triangle(lower[i],bottom,lower[j],tone,turn);}
}
static void quad(V3 a,V3 b,V3 c,V3 d,int color,int turn){triangle(a,b,c,color,turn);triangle(a,c,d,color,turn);}
static void kk_mesh(H dc,int phase){
 int i,j,sway=wobble(phase*2,2),strum=wobble(phase*4,5),turn=34+wobble(phase*2,10);H op,ob;nt=0;
 /* Stool, legs, torso, broad head and drooping ears. */
 solid(0,27,-10,20,4,15,13,turn);solid(-14,35,-8,3,11,3,9,turn);solid(14,35,-8,3,11,3,9,turn);
 solid(-9,28,5,6,17,7,0,turn);solid(9,28,5,6,17,7,0,turn);solid(-9,43,13,12,6,15,0,turn);solid(9,43,13,12,6,15,0,turn);
 solid(sway,1,0,18,26,14,0,turn);head_part=1;head_sway=sway;solid(sway,-36,3,27,25,23,0,turn);
 solid(-25+sway,-34,7,7,17,7,0,turn);solid(25+sway,-34,7,7,17,7,0,turn);
 /* Small facial planes sit in front of the head; no texture memory. */
 solid(-10+sway,-33,24,4,5,2,5,turn);solid(10+sway,-33,24,4,5,2,5,turn);
 quad(vert(-18+sway,-44,24),vert(-6+sway,-40,26),vert(-4+sway,-36,26),vert(-18+sway,-38,24),4,turn);
 quad(vert(18+sway,-44,24),vert(6+sway,-40,26),vert(4+sway,-36,26),vert(18+sway,-38,24),4,turn);
 solid(sway,-23,26,13,8,6,0,turn);solid(sway,-25,32,5,4,3,5,turn);
 quad(vert(sway,-22,33),vert(1+sway,-22,33),vert(1+sway,-16,31),vert(sway,-16,31),4,turn);
 head_part=0;
 /* Guitar lower/upper bouts, sound hole, angled neck, frets and pegs. */
 solid(-4,13,24,24,16,5,7,turn);solid(8,6,25,16,12,5,6,turn);
 solid(-4,11,30,21,14,1,6,turn);solid(-1,9,32,5,5,1,9,turn);
 quad(vert(5,3,30),vert(37,-9,30),vert(40,-3,30),vert(8,10,30),9,turn);
 quad(vert(35,-10,30),vert(46,-13,30),vert(48,-5,30),vert(39,-2,30),8,turn);
 for(i=0;i<4;i++)quad(vert(8+i*6,3-i*2,32),vert(9+i*6,3-i*2,32),vert(12+i*6,8-i*2,32),vert(11+i*6,8-i*2,32),10,turn);
 for(i=0;i<3;i++)quad(vert(-12,13-i,33),vert(43,-8-i,33),vert(43,-7-i,33),vert(-12,14-i,33),10,turn);
 /* Strumming arm and picking hand animate; left hand rocks on the neck. */
 solid(-20,0,21,6,12,6,0,turn);solid(-12,4+strum,33,10,5,4,0,turn);solid(-6,7+strum,37,5,5,3,0,turn);
 solid(22,-2,24,6,12,6,0,turn);solid(28,-4+sway,33,6,5,4,0,turn);
 /* Painter sort only at pose-generation time. No depth buffer allocation. */
 for(i=1;i<nt;i++){TRI t=triangles[i];j=i;while(j>0&&triangles[j-1].depth>t.depth){triangles[j]=triangles[j-1];j--;}triangles[j]=t;}
 ob=SelectObject(dc,meshbrush[0]);op=SelectObject(dc,meshpen[0]);
 for(i=0;i<nt;i++){SelectObject(dc,meshbrush[triangles[i].color]);SelectObject(dc,meshpen[triangles[i].color]);Polygon(dc,triangles[i].p,3);}
 SelectObject(dc,op);SelectObject(dc,ob);
}
static void glyph_init(H dc){int i,k,j;static const int dx[4]={-3,3,0,0},dy[4]={0,0,-3,3};
 for(i=0;i<5;i++)for(k=0;k<3;k++){CACHE*c=&glyph[i*3+k];W letter[2]={L("RADIO")[i],0};if(!cache_create(c,dc,92,128))continue;
 shape(c->dc,0,0,0,92,128,0,rgb(160,212,234),0,0);label(c->dc,letter,3,4,86,120,92+k*3,rgb(99,164,192),1);
 for(j=0;j<4;j++)label(c->dc,letter,dx[j],dy[j],86,120,92+k*3,rgb(23,111,183),1);
 label(c->dc,letter,0,0,86,120,92+k*3,rgb(255,254,239),1);}
}
static void scenery(H dc){
 int i,y;U32 sky;const W *names[5]={L("AM"),L("FM"),L("SAT"),L("MEDIA"),L("OEM settings")};
 /* Solid GDI bands form a gradient that works on CE without alpha blending. */
 for(y=0;y<480;y+=8){sky=y<240?rgb(160,212,234):rgb(160+(y-240)*62/240,212+(y-240)*19/240,234+(y-240)*4/240);shape(dc,0,0,y,800,8,0,sky,sky,1);}
 sparkle(dc,291,98,7+wobble(frame/2,2),rgb(235,253,255));sparkle(dc,698,320,6+wobble(frame/2+8,2),rgb(255,255,250));
 for(i=0;i<5;i++){
  int x=36,yy=40+i*82,active=(selected==i),lift=0;
  yy+=lift;
  if(active){shape(dc,1,x-9,yy-8,180,80,76,rgb(179,251,250),rgb(179,251,250),1);shape(dc,1,x-4,yy-4,170,72,68,rgb(227,255,251),rgb(227,255,251),1);}
  shape(dc,1,x+1,yy+6,160,64,64,rgb(110,160,197),rgb(110,160,197),1);
  shape(dc,1,x,yy,160,64,64,active?rgb(193,246,246):rgb(182,213,240),active?rgb(237,255,252):rgb(72,117,171),2);
  shape(dc,1,x+5,yy+5,150,28,30,active?rgb(219,255,253):rgb(216,236,250),active?rgb(219,255,253):rgb(216,236,250),1);
  label(dc,names[i],x,yy-1,160,64,i<3?30:i==4?18:27,rgb(29,61,99),0);
 }
 shape(dc,1,610,418,180,34,26,rgb(216,243,249),rgb(72,117,171),1);
#ifdef AZERA_STANDALONE
 label(dc,L("Close"),610,418,180,34,20,rgb(29,61,99),0);
#else
 label(dc,L("Return to Hyundai"),610,418,180,34,18,rgb(29,61,99),0);
#endif
}

/* Original short selection earcons: mono 8-bit PCM, 8 kHz, 120 ms each.
 * 5.0 KiB embedded; async playback only on input, no per-frame synthesis. */
static const unsigned char selection_audio[5][1004]={
{82,73,70,70,228,3,0,0,87,65,86,69,102,109,116,32,16,0,0,0,1,0,1,0,64,31,0,0,64,31,0,0,1,0,8,0,100,97,116,97,192,3,0,0,128,129,131,132,134,136,137,127,127,127,127,127,127,127,126,126,126,126,126,126,125,125,125,125,125,153,153,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,148,147,146,145,144,143,118,119,120,120,121,122,123,123,124,125,126,126,127,128,128,128,129,131,132,134,128,128,127,127,127,127,127,127,127,126,126,126,126,126,147,148,149,150,112,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,112,112,113,160,158,157,155,126,126,126,127,127,127,127,127,127,127,128,128,128,128,130,129,128,128,129,131,132,128,128,128,127,127,127,127,127,127,141,142,143,117,116,115,115,114,113,112,112,111,167,167,167,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,112,112,113,160,158,157,126,126,126,126,127,127,127,127,127,136,135,134,125,126,126,127,128,128,128,129,131,128,128,128,128,127,127,127,138,139,120,119,118,117,117,116,115,158,160,125,125,125,125,125,125,125,153,153,111,111,111,111,111,111,111,167,167,125,125,125,125,125,125,125,153,153,111,111,111,111,111,111,111,167,167,125,125,125,125,125,125,125,153,153,111,111,111,111,111,111,111,167,167,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,167,167,125,125,125,125,125,125,125,153,153,111,111,111,111,111,111,111,167,167,125,125,125,125,125,125,125,153,153,111,111,111,111,111,111,111,167,167,125,125,125,125,125,125,125,153,153,111,111,111,111,111,111,111,167,167,125,125,125,125,125,125,125,153,153,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,153,153,111,111,111,111,112,112,113,160,158,126,126,126,126,126,127,127,139,138,122,123,123,124,125,126,126,131,129,128},
{82,73,70,70,228,3,0,0,87,65,86,69,102,109,116,32,16,0,0,0,1,0,1,0,64,31,0,0,64,31,0,0,1,0,8,0,100,97,116,97,192,3,0,0,128,129,131,132,128,128,128,127,127,127,127,127,127,127,126,126,144,145,146,147,114,113,112,112,111,111,111,111,111,111,111,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,167,165,163,125,125,126,126,126,126,126,126,127,127,127,127,137,136,135,134,125,126,126,127,128,128,128,129,131,132,128,128,128,127,127,127,127,127,127,141,142,143,117,116,115,115,114,113,112,112,111,167,167,167,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,125,153,153,153,153,111,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,112,112,113,160,158,157,126,126,126,126,127,127,127,127,127,136,135,134,125,126,126,127,128,128,128,129,131,128,128,128,128,127,127,127,127,139,140,119,118,117,117,116,115,115,114,162,163,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,153,153,111,111,111,111,111,111,111,111,167,167,125,125,125,125,125,125,125,125,153,153,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,167,167,125,125,125,125,125,125,125,125,153,153,111,111,111,111,111,111,111,111,167,167,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,153,153,111,111,111,111,111,111,111,111,167,167,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,167,167,125,125,125,125,125,125,125,125,153,151,112,113,114,115,115,116,117,117,150,149,147,127,127,127,127,127,128,128,132,131,130,128,128,128,129,128,128,128,128,128,127,136,137,121,120,120,119,118,117,154,155,126,126,125,125,125,151,153,111,111,111,111,111,111,167,167,125,125,125,125,125,125,153,153,111,111,111,111,111,167,167,125,125,125,125,125,125,153,153,111,111,111,111,111,111,167,167,125,125,125,125,125,153,153,111,111,111,111,111,111,167,167,125,125,125,125,125,125,153,111,111,111,111,111,111,167,167,125,125,125,125,125,125,153,153,111,111,111,111,111,167,167,125,125,125,125,125,125,153,153,111,111,111,111,111,111,167,167,125,125,125,125,125,153,153,111,111,111,111,111,111,167,167,125,125,125,125,125,125,153,153,111,111,111,111,111,167,167,125,125,125,125,125,125,153,153,111,111,111,111,111,111,167,167,125,125,125,125,125,153,153,111,111,111,111,111,111,167,167,125,125,125,125,125,125,153,111,111,111,111,111,111,167,167,125,125,125,125,125,125,153,153,111,111,111,111,111,167,167,125,125,125,125,126,126,145,144,117,118,119,120,120,121,142,141,127,128,128,128,128,130,129,128},
{82,73,70,70,228,3,0,0,87,65,86,69,102,109,116,32,16,0,0,0,1,0,1,0,64,31,0,0,64,31,0,0,1,0,8,0,100,97,116,97,192,3,0,0,128,129,128,128,128,128,128,127,136,137,121,120,120,119,118,117,154,155,126,126,125,125,125,151,153,111,111,111,111,111,111,167,167,125,125,125,125,125,125,153,153,111,111,111,111,111,167,167,125,125,125,125,125,125,153,153,111,111,111,111,111,111,167,167,125,125,125,125,125,153,153,111,111,111,111,111,111,167,167,125,125,125,125,125,125,153,111,111,111,111,111,111,167,167,125,125,125,125,125,125,153,153,111,111,111,111,111,167,167,125,125,125,125,125,125,153,153,111,111,111,111,111,111,167,167,125,125,125,125,125,153,153,111,111,111,111,111,111,167,167,125,125,125,125,125,125,153,153,111,111,111,111,111,167,167,125,125,125,125,125,125,153,153,111,111,111,111,111,111,167,167,125,125,125,125,125,153,153,111,111,111,111,111,111,167,167,125,125,125,125,125,125,153,111,111,111,111,111,111,167,167,125,125,125,125,125,125,153,153,111,111,111,111,111,167,167,125,125,125,125,126,126,145,144,117,118,119,120,120,121,142,141,127,128,128,128,128,130,129,128,128,129,131,128,128,128,128,127,127,127,127,139,140,119,118,117,117,116,115,115,114,162,163,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,153,153,111,111,111,111,111,111,111,111,167,167,125,125,125,125,125,125,125,125,153,153,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,167,167,125,125,125,125,125,125,125,125,153,153,111,111,111,111,111,111,111,111,167,167,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,153,153,111,111,111,111,111,111,111,111,167,167,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,167,167,125,125,125,125,125,125,125,125,153,151,112,113,114,115,115,116,117,117,150,149,147,127,127,127,127,127,128,128,132,131,130,128,128,128,129,131,132,128,128,128,127,127,127,127,127,127,141,142,143,144,116,115,115,114,113,112,112,111,111,167,167,167,125,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,111,167,167,167,167,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,125,153,153,153,153,111,111,111,111,111,111,111,111,111,167,167,167,167,125,125,125,125,125,125,125,125,125,148,147,146,116,117,117,118,119,120,120,121,122,123,139,137,136,128,128,128,128,128,128,129,131,132,128,128,128,127,127,127,127,127,127,127,126,126,144,145,146,147,114,113,112,112,111,111,111,111,111,111,111,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,167,165,163,125,125,126,126,126,126,126,126,127,127,127,127,137,136,135,134,125,126,126,127,128,128},
{82,73,70,70,228,3,0,0,87,65,86,69,102,109,116,32,16,0,0,0,1,0,1,0,64,31,0,0,64,31,0,0,1,0,8,0,100,97,116,97,192,3,0,0,128,129,131,132,134,136,128,127,127,127,127,127,127,127,126,126,126,126,126,126,125,149,150,151,153,153,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,167,125,125,125,125,125,125,125,125,125,125,126,126,126,126,126,142,141,140,139,138,122,123,123,124,125,126,126,127,128,128,128,129,131,128,128,128,128,127,127,127,127,139,140,119,118,117,117,116,115,115,114,162,163,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,153,153,111,111,111,111,111,111,111,111,167,167,125,125,125,125,125,125,125,125,153,153,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,167,167,125,125,125,125,125,125,125,125,153,153,111,111,111,111,111,111,111,111,167,167,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,153,153,111,111,111,111,111,111,111,111,167,167,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,167,167,125,125,125,125,125,125,125,125,153,151,112,113,114,115,115,116,117,117,150,149,147,127,127,127,127,127,128,128,132,131,130,128,128,128,129,131,132,128,128,128,127,127,127,127,127,127,127,142,143,144,145,115,115,114,113,112,112,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,125,125,153,153,153,153,111,111,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,111,111,167,167,167,167,125,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,125,125,153,153,153,153,111,111,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,125,125,153,153,153,153,111,111,111,111,111,111,111,111,111,111,167,167,167,125,125,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,111,111,167,167,167,167,125,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,112,112,113,160,158,157,126,126,126,126,127,127,127,127,127,127,135,134,133,132,126,127,128,128,128,129,128,128,128,128,128,135,136,122,121,120,120,119,150,152,126,126,126,126,125,149,150,112,111,111,111,111,167,125,125,125,125,125,125,153,111,111,111,111,111,167,167,125,125,125,125,125,153,153,111,111,111,111,111,167,167,125,125,125,125,125,153,111,111,111,111,111,111,167,125,125,125,125,125,153,153,111,111,111,111,111,167,167,125,125,125,125,125,153,153,111,111,111,111,111,167,167,125,125,125,125,125,153,111,111,111,111,111,167,167,125,125,125,125,125,153,153,111,111,111,111,111,167,167,125,125,125,125,125,153,153,111,111,111,111,111,167,125,125,125,125,125,153,153,111,111,111,111,111,167,167,125,125,125,125,125,153,153,111,111,111,111,111,167,167,125,125,125,125,125,153,111,111,111,111,111,111,167,125,125,125,125,125,153,153,111,111,111,111,111,167,167,125,125,125,125,125,153,153,111,111,111,111,111,167,125,125,125,125,125,125,153,111,111,111,112,112,162,160,126,126,126,126,126,142,141,120,120,121,122,123,139,137,128,128,128,128,128,128},
{82,73,70,70,228,3,0,0,87,65,86,69,102,109,116,32,16,0,0,0,1,0,1,0,64,31,0,0,64,31,0,0,1,0,8,0,100,97,116,97,192,3,0,0,128,129,131,132,134,136,137,139,127,127,127,127,127,127,126,126,126,126,126,126,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,153,153,151,150,149,148,147,146,116,117,117,118,119,120,120,121,122,123,123,124,125,126,126,127,128,128,128,129,131,132,134,136,137,127,127,127,127,127,127,127,126,126,126,126,126,126,125,125,125,125,125,153,153,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,148,147,146,145,144,143,118,119,120,120,121,122,123,123,124,125,126,126,127,128,128,128,129,131,132,134,136,128,127,127,127,127,127,127,127,126,126,126,126,126,126,125,149,150,151,153,153,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,167,125,125,125,125,125,125,125,125,125,125,126,126,126,126,126,142,141,140,139,138,122,123,123,124,125,126,126,127,128,128,128,129,131,132,128,128,128,127,127,127,127,127,127,127,126,126,144,145,146,147,114,113,112,112,111,111,111,111,111,111,111,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,167,167,167,167,125,125,125,125,125,125,125,125,125,125,125,153,153,153,153,111,111,111,111,111,111,111,111,111,111,111,111,167,165,163,125,125,126,126,126,126,126,126,127,127,127,127,137,136,135,134,125,126,126,127,128,128},
};
static void selection_sound(int index){static const W*submitted[5]={L("PCM selection submitted: AM."),L("PCM selection submitted: FM."),L("PCM selection submitted: SAT."),L("PCM selection submitted: MEDIA."),L("PCM selection submitted: SETUP.")};if(index>=0&&index<5){int played=PlaySoundW((const W*)selection_audio[index],0,7);logline(played?submitted[index]:L("Selection sound unavailable; highlight remains functional."));}}
static void icon_poly(H dc,POINT*p,int n,U32 color){H b=CreateSolidBrush(color),pen=CreatePen(0,1,color),ob,op;if(!b||!pen){if(b)DeleteObject(b);if(pen)DeleteObject(pen);return;}ob=SelectObject(dc,b);op=SelectObject(dc,pen);Polygon(dc,p,n);SelectObject(dc,op);SelectObject(dc,ob);DeleteObject(b);DeleteObject(pen);}
static void control_icon(H dc,int x,int y,int kind,int bt){int cx=x+82,cy=y+27;U32 ink=rgb(29,61,99);POINT p[6];int lit=control_lit_until[kind]&&(int)(control_lit_until[kind]-GetTickCount())>0;
 if(lit)shape(dc,1,x-5,y-4,174,64,40,rgb(179,251,250),rgb(179,251,250),1);
 shape(dc,1,x+1,y+5,164,56,36,rgb(110,160,197),rgb(110,160,197),1);
 shape(dc,1,x,y,164,56,36,lit?rgb(227,255,251):rgb(193,246,246),lit?rgb(23,142,183):rgb(72,117,171),lit?3:2);shape(dc,1,x+5,y+4,154,24,24,rgb(227,255,251),rgb(227,255,251),1);
 if(kind<2){int dir=kind?1:-1,k;
  for(k=0;k<2;k++){int xx=cx-8*dir+k*18*dir;p[0]=(POINT){xx+9*dir,cy};p[1]=(POINT){xx-7*dir,cy-12};p[2]=(POINT){xx-7*dir,cy+12};icon_poly(dc,p,3,ink);}
  if(bt)shape(dc,0,cx+26*dir-2,cy-13,4,26,0,ink,ink,1);
 }else{
  p[0]=(POINT){cx-29,cy-6};p[1]=(POINT){cx-20,cy-6};p[2]=(POINT){cx-10,cy-14};p[3]=(POINT){cx-10,cy+14};p[4]=(POINT){cx-20,cy+6};p[5]=(POINT){cx-29,cy+6};icon_poly(dc,p,6,ink);
  shape(dc,0,cx+4,cy-2,22,4,0,ink,ink,1);if(kind==3)shape(dc,0,cx+13,cy-11,4,22,0,ink,ink,1);
 }

}
static void ripple(H dc){U32 age;int r,i,thick;POINT p[4];H brush,pen,ob,op;if(!tap_active)return;age=GetTickCount()-tap_started;if(age>=480)return;
 r=8+(int)age*31/480;thick=3-(int)age*2/480;brush=CreateSolidBrush(rgb(190-(int)age*30/480,249-(int)age*37/480,248-(int)age*14/480));pen=CreatePen(0,1,rgb(190-(int)age*30/480,249-(int)age*37/480,248-(int)age*14/480));if(!brush||!pen){if(brush)DeleteObject(brush);if(pen)DeleteObject(pen);return;}ob=SelectObject(dc,brush);op=SelectObject(dc,pen);
 for(i=0;i<32;i++){int j=(i+1)&31;p[0]=(POINT){tap_x+wave[(i+8)&31]*r/32,tap_y+wave[i]*r/32};p[1]=(POINT){tap_x+wave[(j+8)&31]*r/32,tap_y+wave[j]*r/32};p[2]=(POINT){tap_x+wave[(j+8)&31]*(r-thick)/32,tap_y+wave[j]*(r-thick)/32};p[3]=(POINT){tap_x+wave[(i+8)&31]*(r-thick)/32,tap_y+wave[i]*(r-thick)/32};Polygon(dc,p,4);}
 SelectObject(dc,op);SelectObject(dc,ob);DeleteObject(brush);DeleteObject(pen);
}
static void scene(H dc){int i,phase=(frame/3)&15;
 if(!backdrop.dc&&cache_create(&backdrop,dc,800,480)){glyph_init(dc);for(i=0;i<16;i++){meshbrush[i]=CreateSolidBrush(rgb(colors[i][0],colors[i][1],colors[i][2]));meshpen[i]=CreatePen(0,1,rgb(colors[i][0],colors[i][1],colors[i][2]));}}
 if(backdrop.dc){if(cached_selection!=selected){scenery(backdrop.dc);cached_selection=selected;}BitBlt(dc,0,0,800,480,backdrop.dc,0,0,0x00cc0020);}else scenery(dc);
 if(!cloudstrip.dc&&backdrop.dc&&cache_create(&cloudstrip,dc,240,100)){BitBlt(cloudstrip.dc,0,0,240,100,backdrop.dc,300,338,0x00cc0020);cloud(cloudstrip.dc,5,15,46,rgb(239,248,246));}
 if(cloudstrip.dc){BitBlt(dc,640+wobble(frame/8,4),338,240,100,cloudstrip.dc,0,0,0x00cc0020);BitBlt(dc,198+wobble(frame/8,8),338,200,100,cloudstrip.dc,0,0,0x00cc0020);}
 for(i=0;i<5;i++){int k=wave[(frame+i*3)&31]<-10?0:wave[(frame+i*3)&31]>10?2:1,x=250+i*91,y=91+wobble(frame+i*3,5);CACHE*c=&glyph[i*3+k];if(c->dc)BitBlt(dc,x,y,92,128,c->dc,0,0,0x00cc0020);}
 /* Cache only the 240x220 character viewport, restoring its original sky.
  * Warm each of 16 poses once; steady state does no Polygon or DrawText. */
 if(!(rendered_poses&(1u<<phase))&&meshbrush[0]&&cache_create(&pose[phase],dc,240,220)){
  BitBlt(pose[phase].dc,0,0,240,220,backdrop.dc,392,218,0x00cc0020);
  {int gx=gaze_x,gy=gaze_y;gaze_x=gaze_y=0;
  shape(pose[phase].dc,2,72,184,105,13,0,rgb(159,191,193),rgb(159,191,193),1);kk_mesh(pose[phase].dc,phase);rendered_poses|=1u<<phase;gaze_x=gx;gaze_y=gy;}
 }
 if(gaze_x||gaze_y){
  if((gaze_pose.dc||cache_create(&gaze_pose,dc,240,220))&&backdrop.dc){
   BitBlt(gaze_pose.dc,0,0,240,220,backdrop.dc,392,218,0x00cc0020);
   shape(gaze_pose.dc,2,72,184,105,13,0,rgb(159,191,193),rgb(159,191,193),1);kk_mesh(gaze_pose.dc,phase);
   BitBlt(dc,392,218,240,220,gaze_pose.dc,0,0,0x00cc0020);
  }else if(pose[phase].dc)BitBlt(dc,392,218,240,220,pose[phase].dc,0,0,0x00cc0020);
 }else if(pose[phase].dc)BitBlt(dc,392,218,240,220,pose[phase].dc,0,0,0x00cc0020);
 shape(dc,1,218,18,380,28,20,rgb(227,255,251),rgb(72,117,171),1);label(dc,bluetooth_connection_text(),225,18,366,28,14,rgb(29,61,99),0);
 shape(dc,1,610,18,186,28,20,rgb(216,243,249),rgb(72,117,171),1);label(dc,L("Wi-Fi check"),610,18,186,28,18,rgb(29,61,99),0);
 shape(dc,1,218,50,578,28,20,rgb(227,255,251),rgb(72,117,171),1);label(dc,(notice_until&&(int)(notice_until-GetTickCount())>0)?controller_status:controller_source_text(),225,50,564,28,18,rgb(29,61,99),0);
 shape(dc,1,218,204,578,36,20,rgb(227,255,251),rgb(72,117,171),1);label(dc,controller_frequency_text(),225,205,564,34,20,rgb(29,61,99),0);
 control_icon(dc,218,286,0,bluetooth_connected());control_icon(dc,632,286,1,bluetooth_connected());
 control_icon(dc,218,372,2,0);control_icon(dc,632,372,3,0);
 label(dc,controller_volume_text(),384,424,224,28,16,rgb(29,61,99),0);
 shape(dc,1,610,418,180,34,26,rgb(216,243,249),rgb(72,117,171),1);
#ifdef AZERA_STANDALONE
 label(dc,L("Close"),610,418,180,34,20,rgb(29,61,99),0);
#else
 label(dc,L("Return to Hyundai"),610,418,180,34,18,rgb(29,61,99),0);
#endif
 ripple(dc);
}
static void release_cache(void){int i;PlaySoundW(0,0,0);cache_free(&gaze_pose);cache_free(&cloudstrip);cache_free(&backdrop);for(i=0;i<15;i++)cache_free(&glyph[i]);for(i=0;i<16;i++){cache_free(&pose[i]);if(meshbrush[i])DeleteObject(meshbrush[i]);if(meshpen[i])DeleteObject(meshpen[i]);meshbrush[i]=meshpen[i]=0;}rendered_poses=0;cached_selection=-2;}
static void release_surface(void){release_cache();if(surface){SelectObject(surface,oldbitmap);if(bitmap)DeleteObject(bitmap);DeleteDC(surface);}surface=0;bitmap=0;oldbitmap=0;}
static int appproc(H h,U32 m,U32 w,U32 l){
 if(m==0x14)return 1;
 if(m==0x113&&w==7){gaze_update();if(GetTickCount()-status_polled>=240){status_polled=GetTickCount();int oldsource=controller_active_source,oldvolume=controller_volume,oldfreq=controller_frequency;
 controller_poll();bluetooth_poll();
 if(controller_seek_active&&!bluetooth_connected()){light_control(0);light_control(1);}
#ifndef AZERA_STANDALONE
 selected=controller_active_source;
#endif
 if(oldsource>=0&&controller_active_source>=0&&oldsource!=controller_active_source)look_at(116,72+controller_active_source*82);
 else if(oldvolume>=0&&controller_volume>=0&&oldvolume!=controller_volume){light_control(controller_volume<oldvolume?2:3);look_at(controller_volume<oldvolume?300:714,400);}
 else if(oldfreq>0&&controller_frequency>0&&oldfreq!=controller_frequency){light_control(controller_frequency<oldfreq?0:1);look_at(controller_frequency<oldfreq?300:714,318);}
 }frame=(GetTickCount()-started)/40;InvalidateRect(h,0,0);return 0;}
 if(m==0x202){int x=(int)(l&65535),y=(int)(l>>16),i;tap_feedback(x,y);
 if(x>=610&&x<790&&y>=418&&y<452){DestroyWindow(h);return 0;}
 if(x>=610&&x<796&&y>=18&&y<46){notice_until=GetTickCount()+1800;look_at(x,y);selection_sound(4);wifi_launch();InvalidateRect(h,0,0);return 0;}
 if((x>=218&&x<382)||(x>=632&&x<796)){
  if(y>=286&&y<350){light_control(x>=632?1:0);notice_until=GetTickCount()+1800;look_at(x,y);selection_sound(x>=632?3:2);bluetooth_poll();if(bluetooth_connected()){if(x>=632)bluetooth_next();else bluetooth_previous();controller_status=bluetooth_request_text();}else controller_action(x>=632?3:2);InvalidateRect(h,0,0);return 0;}
  if(y>=372&&y<414){light_control(x>=632?3:2);notice_until=GetTickCount()+1800;look_at(x,y);selection_sound(x>=632?1:0);controller_action(x>=632?7:6);InvalidateRect(h,0,0);return 0;}
 }
 if(x>=36&&x<196){for(i=0;i<5;i++)if(y>=40+i*82&&y<104+i*82){
#ifdef AZERA_STANDALONE
 selected=i;
#endif
 notice_until=GetTickCount()+1800;look_at(x,y);selection_sound(i);controller_source(i);break;}}
 InvalidateRect(h,0,0);return 0;}
 if(m==0x100){notice_until=GetTickCount()+1800;if(w==38||w==40){selected=(selected+(w==38?4:1)+5)%5;look_at(116,72+selected*82);selection_sound(selected);}
 else if(w==13||w==32){if(selected>=0){look_at(116,72+selected*82);selection_sound(selected);controller_source(selected);}}
 else if(w==37||w==39){light_control(w==37?0:1);look_at(w==37?300:714,318);selection_sound(w==37?2:3);bluetooth_poll();if(bluetooth_connected()){if(w==37)bluetooth_previous();else bluetooth_next();controller_status=bluetooth_request_text();}else controller_action(w==37?2:3);}
 else if(w==27){DestroyWindow(h);return 0;}InvalidateRect(h,0,0);return 0;}
 if(m==0xf){unsigned char ps[64] __attribute__((aligned(8)))={0};H dc=BeginPaint(h,ps);if(dc){if(!surface){surface=CreateCompatibleDC(dc);if(surface){bitmap=CreateCompatibleBitmap(dc,800,480);if(bitmap)oldbitmap=SelectObject(surface,bitmap);else release_surface();}}
  scene(surface?surface:dc);if(surface)BitBlt(dc,0,0,800,480,surface,0,0,0x00cc0020);EndPaint(h,ps);if(frame<3)logline(L("Azera native sky paint complete."));}return 0;}
 if(m==0x10){DestroyWindow(h);return 0;}
 if(m==2){if(timer)KillTimer(h,timer);timer=0;release_surface();app=0;
#ifndef AZERA_STANDALONE
  if(button&&IsWindow(button))ShowWindow(button,5);
#endif
  return 0;}
 return DefWindowProcW(h,m,w,l);
}
static void openapp(void){H owner=parent;if(app&&IsWindow(app)){SetWindowPos(app,(H)0,0,0,0,0,0x43);return;}
 controller_init();controller_default_started=0;controller_poll();bluetooth_init();bluetooth_poll();frame=0;notice_until=0;control_lit_until[0]=control_lit_until[1]=control_lit_until[2]=control_lit_until[3]=0;gaze_x=gaze_y=0;tap_active=0;gaze_clock=GetTickCount();status_polled=gaze_clock;started=GetTickCount();selected=controller_band==0x71?0:1;
#ifndef AZERA_STANDALONE
 selected=controller_active_source;
#endif
#ifndef AZERA_STANDALONE
 /* Keep the overlay under Media's own window tree as OEM source shots change.
    Never attach to Desktop or a different process, and do not become topmost. */
 {U32 pid=0,other=0,n;H next;RECT r;GetWindowThreadProcessId(parent,&pid);
  for(n=0;pid&&n<16;n++){next=GetParent(owner);if(!next)break;other=0;GetWindowThreadProcessId(next,&other);if(other!=pid||!GetClientRect(next,&r)||r.right-r.left<800||r.bottom-r.top<480)break;owner=next;}
 }
#endif
 app=CreateWindowExW(0,L("AzeraMenuAppWindow"),L("Azera Homebrew Radio v7"),0x50000000,0,0,800,480,owner,0,instance,0);if(!app)return;
#ifndef AZERA_STANDALONE
 if(button&&IsWindow(button))ShowWindow(button,0);
#endif
 controller_start_default();
 timer=SetTimer(app,7,40,0);logline(L("Homebrew radio v7 opened. OEM requests report submission, not playback."));if(!timer)logline(L("ERROR creating animation timer; static UI remains."));InvalidateRect(app,0,0);
}

static int buttonproc(H h,U32 m,U32 w,U32 l){
 if(m==0x202){openapp();return 0;}
 if(m==0x100&&(w==13||w==32)){openapp();return 0;}
 if(m==0xf){unsigned char ps[64] __attribute__((aligned(8)))={0};RECT r;H dc=BeginPaint(h,ps);if(dc){GetClientRect(h,&r);
  shape(dc,1,0,0,r.right,r.bottom,10,rgb(1,13,27),rgb(0,175,246),2);
  shape(dc,1,3,3,r.right-6,r.bottom-6,8,rgb(1,13,27),rgb(24,72,109),1);
  {FONT f={0};H face,old;const W*name=L("HDBa1");int i;f.height=-26;f.weight=400;f.quality=4;for(i=0;name[i]&&i<31;i++)f.face[i]=name[i];face=CreateFontIndirectW(&f);old=face?SelectObject(dc,face):0;SetBkMode(dc,1);SetTextColor(dc,rgb(229,229,244));DrawTextW(dc,L("Homebrew"),-1,&r,0x25);if(face){SelectObject(dc,old);DeleteObject(face);}}
  EndPaint(h,ps);}return 0;}
 if(m==2){button=0;return 0;}return DefWindowProcW(h,m,w,l);
}
__attribute__((used)) U32 DllEntry(H h,U32 why,void*reserved){(void)reserved;if(why==1)instance=h;if(why==0&&logh!=(H)0xffffffffu){CloseHandle(logh);logh=(H)0xffffffffu;}return 1;}
__attribute__((used)) int MatM_WndProc(const MSG *message){RECT r;WC c={0};
 if(!message||disabled||creating||(app&&IsWindow(app)))return 0;
 if(!triedlog){triedlog=1;startlog();}
 {H candidate=menuframe(message,&r);if(!candidate)return 0;
  if(button&&IsWindow(button)&&candidate==parent)return 0;
  if(button&&IsWindow(button))DestroyWindow(button);button=0;parent=candidate;}
 creating=1;
 logline(L("OEM main frame exists and has sufficient size."));
 if(!registered){c.instance=instance;c.brush=(H)16;c.name=L("AzeraMenuAppButton");c.proc=(void*)buttonproc;
  if(!RegisterClassW(&c)){logline(L("ERROR registering menu button class."));disabled=1;creating=0;return 0;}
  c.brush=(H)6;c.name=L("AzeraMenuAppWindow");c.proc=(void*)appproc;
  if(!RegisterClassW(&c)){logline(L("ERROR registering app class."));disabled=1;creating=0;return 0;}registered=1;}
 button=CreateWindowExW(0,L("AzeraMenuAppButton"),L("Homebrew"),0x50810000,r.right-248,12,148,48,parent,0,instance,0);
 if(!button){disabled=1;logline(L("ERROR creating Homebrew button."));}else logline(L("BUTTON child window created on OEM main frame."));creating=0;return 0;
}
