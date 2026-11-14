#define AZERA_STANDALONE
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
extern U32 GetFileAttributesW(const W*);
typedef struct{U32 style;void*proc;int cls,win;H instance,icon,cursor,brush;const W*menu,*name;} WC;
typedef struct{int left,top,right,bottom;} RECT;
typedef struct{H hwnd;U32 msg,wp,lp,time;int x,y;} MSG;
static H instance,button,app,parent;static U32 creating,registered,disabled;
static U32 triedlog;
extern U32 GetTickCount(void);
#include "runtime-log.c"
volatile U32 menu_app_version=10;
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
static H ce_button;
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
extern int PostMessageW(H,U32,U32,U32);
extern H FindWindowW(const W*,const W*);
typedef void (*COMMAND)(void);
typedef int (*GETTER)(void);
typedef void (*BANDCOMMAND)(int);
static COMMAND seekup,seekdown,tuneup,tunedown,audioon,audiooff,mutetoggle,volup,voldown;
typedef const unsigned char *(*RADIOSTATUS)(void);
static GETTER getband,getvolume,getmute,getauthority,getbasic;
static RADIOSTATUS getradiostatus;
static COMMAND xmstart,usbstart,soundstatusrequest;
static BANDCOMMAND setband;
static int controller_ready,controller_band=-1,controller_volume=-1,controller_mute=-1;
static int controller_active_source=-1,controller_frequency=-1,controller_authority=-1,controller_default_started;
static int controller_seek_active,controller_seek_direction=-1;
static int controller_basic_received,controller_state_logged;
static void controller_log_state(void);
static W controller_freq_label[40],controller_vol_label[40];
static const W *controller_status=L("Open Homebrew from Hyundai Radio or Sound.");
static void *oemexport(H module,const W *name){return module?GetProcAddressW(module,name):0;}
static void controller_observer_init(void);
static void controller_observer_apply(void);
static void controller_init(void){controller_observer_init();
 controller_default_started=0;controller_state_logged=0;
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
 soundstatusrequest=(COMMAND)oemexport(sound,L("lSoundRequestBasicStatus"));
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
 int oldsource=controller_authority,oldband=controller_band,oldfrequency=controller_frequency,oldvolume=controller_volume,oldmute=controller_mute,oldbasic=controller_basic_received,oldseek=controller_seek_active;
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
 else if(controller_authority==0x0a||controller_authority==0x20||(controller_authority>=0x13&&controller_authority<=0x16))controller_active_source=3;
 controller_volume=-1;controller_mute=-1;
 controller_basic_received=getbasic?getbasic():0;
 if(controller_basic_received){
  v=getvolume?getvolume():-1;if(v>=0&&v<=63)controller_volume=v;
  controller_mute=getmute?getmute():-1;
 }
 controller_observer_apply();
 if(!controller_state_logged||oldsource!=controller_authority||oldband!=controller_band||oldfrequency!=controller_frequency||oldvolume!=controller_volume||oldmute!=controller_mute||oldbasic!=controller_basic_received||oldseek!=controller_seek_active){controller_state_logged=1;controller_log_state();}
}
static W *controller_copy(W *out,const W *in){while(*in)*out++=*in++;*out=0;return out;}
static W *controller_number(W *out,int v){W tmp[12];int n=0;do{tmp[n++]=(W)('0'+v%10);v/=10;}while(v);while(n)*out++=tmp[--n];*out=0;return out;}
static W *controller_signed_number(W *out,int v){if(v<0){*out++='-';v=-v;}return controller_number(out,v);}
static void controller_log_state(void){
 W text[180],*out=text;
 out=controller_copy(out,L("OEM audio state: authority="));out=controller_signed_number(out,controller_authority);
 out=controller_copy(out,L(" band="));out=controller_signed_number(out,controller_band);
 out=controller_copy(out,L(" frequency="));out=controller_signed_number(out,controller_frequency);
 out=controller_copy(out,L(" volume="));out=controller_signed_number(out,controller_volume);
 out=controller_copy(out,L(" mute="));out=controller_signed_number(out,controller_mute);
 out=controller_copy(out,L(" basic="));out=controller_signed_number(out,controller_basic_received);
 out=controller_copy(out,L(" seeking="));controller_signed_number(out,controller_seek_active);logline(text);
}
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
 if(controller_authority==0x20)return L("Bluetooth");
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
/* Explicit user preference: opening requests enabled/unmuted audio once.
 * Do not infer success from a void queued export, toggle an unknown state,
 * change volume, or repeatedly override the physical controls during polling. */
static void controller_start_default(void){
 if(controller_default_started)return;controller_default_started=1;controller_poll();
 if(!controller_basic_received){logline(L("Opening audio: status unknown; no blind audio/toggle request."));if(soundstatusrequest&&controller_transport())soundstatusrequest();return;}
 if(controller_mute==-1){logline(L("Opening audio: already unmuted; preserving audio/source."));return;}
 if((controller_mute==-2||controller_mute==-3||controller_mute==1)&&mutetoggle&&controller_transport()){
  mutetoggle();logline(L("Opening audio: known muted state; one unmute toggle requested."));if(soundstatusrequest)soundstatusrequest();
 }else logline(L("Opening audio: unsupported status or transport; no blind request."));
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
 if(index==0||index==1){int muted=controller_mute==-2||controller_mute==-3||controller_mute==1;
  if(!controller_basic_received||(controller_mute!=-1&&!muted)){controller_status=L("Audio state unknown; request not sent.");logline(controller_status);return;}
  if(muted==(index==1)){controller_status=index?L("Audio already muted."):L("Audio already unmuted.");logline(controller_status);return;}
  command=mutetoggle;
 }
 if(index>=2&&index<=5&&(!getauthority||getauthority()!=1)){controller_status=L("Select AM or FM; wait for Hyundai source change.");logline(controller_status);return;}
 if(index>=2&&index<=5&&controller_band!=0x71&&controller_band!=0x81&&controller_band!=0x82){controller_status=L("Select AM or FM; wait for Hyundai radio status.");logline(controller_status);return;}
 controller_send(command,submitted[index]);controller_poll();
}

static void status_update_schedule(void);
/* Read-only observer of original Media's queued protocol ring notifications.
 * Include after controller helpers. Never calls any OEM receive/decoder/send.
 * LibComm owns 80 slots (constructor10197C) of259 bytes; GetProtocol validates
 * slot and returns its pointer. Copy selected scalar fields during callback. */
typedef const unsigned char *(*OBSERVERGET)(int);
static OBSERVERGET observer_get;
static int observer_radio_valid,observer_volume_valid,observer_mute_valid,observer_basic;
static int observer_band,observer_frequency,observer_seeking,observer_volume,observer_mute;
static U32 observer_radio_at,observer_sound_at,observer_packets;
static int observer_logged,observer_logged_band,observer_logged_frequency,observer_logged_seek,observer_logged_volume,observer_logged_mute,observer_logged_basic;
static void observer_log(U32 op,U32 slot,U32 now){
 W text[180],*out;
 if(observer_logged&&observer_logged_band==observer_band&&observer_logged_frequency==observer_frequency&&observer_logged_seek==observer_seeking&&observer_logged_volume==observer_volume&&observer_logged_mute==observer_mute&&observer_logged_basic==observer_basic)return;
 observer_logged=1;observer_logged_band=observer_band;observer_logged_frequency=observer_frequency;observer_logged_seek=observer_seeking;observer_logged_volume=observer_volume;observer_logged_mute=observer_mute;observer_logged_basic=observer_basic;
 out=controller_copy(text,L("Status observer: read-only OEM B003 op="));out=controller_number(out,op);
 out=controller_copy(out,L(" slot="));out=controller_number(out,slot);
 out=controller_copy(out,L(" at="));out=controller_number(out,now);
 out=controller_copy(out,L(" band="));out=controller_signed_number(out,observer_radio_valid?observer_band:-1);
 out=controller_copy(out,L(" frequency="));out=controller_signed_number(out,observer_radio_valid?observer_frequency:-1);
 out=controller_copy(out,L(" seeking="));out=controller_signed_number(out,observer_radio_valid?observer_seeking:-1);
 out=controller_copy(out,L(" volume="));out=controller_signed_number(out,observer_volume_valid?observer_volume:-1);
 out=controller_copy(out,L(" mute="));controller_signed_number(out,observer_mute_valid?observer_mute:-1);logline(text);
}
static void controller_observer_init(void){
 observer_radio_valid=observer_volume_valid=observer_mute_valid=observer_basic=0;
 observer_radio_at=observer_sound_at=observer_packets=0;observer_logged=0;
 observer_band=observer_frequency=observer_seeking=observer_volume=observer_mute=-1;
}
static int observer_mute_decode(unsigned int raw,int *out){
 if(raw==1)*out=-1;else if(raw==0||raw==2)*out=-2;
 else if(raw==0x99)*out=-3;else return 0;return 1;
}
static void controller_observe(U32 message,U32 event){
 const unsigned char *p;unsigned int device,length,op,band,channel,half,freq;
 int decoded;U32 now;
 if(message!=0xb003||event>0xffffu||((event>>8)&255)>=80)return;
 device=event&255;
 if(!((device>=0x70&&device<=0x83)||device==0xd0))return;
 if(!observer_get)observer_get=(OBSERVERGET)oemexport(GetModuleHandleW(L("LibComm.dll")),L("lCommGetProtocol"));
 if(!observer_get)return;
 p=observer_get((int)((event>>8)&255));if(!p||p[0]!=device)return;
 length=p[1];if(length<1)return;op=p[2];now=GetTickCount();
 if(device!=0xd0){
  /* Native basic59 reads payload0..14. Reject truncated records, unsupported
     band families rather than invent state. Outer device may be a radio
     family address; native decoder selects the record by payload band. */
  if(op!=0x59||length<16)return;band=p[3];
  if(!(band==0x71||band==0x81||band==0x82))return;
  channel=p[4];half=(p[6]>>1)&1;
  freq=band==0x71?(53+channel)*10:(1750+channel*4+half)*5;
  if((band==0x71&&(freq<100||freq>3000))||(band!=0x71&&(freq<6500||freq>12000)))return;
  observer_band=(int)band;observer_frequency=(int)freq;
  observer_seeking=(p[5]>>4)==4||(p[5]>>4)==5;
  observer_radio_valid=1;observer_radio_at=now;
 }else if(op==0xb1&&length>=2){
  observer_volume=p[3]&63;observer_volume_valid=1;observer_sound_at=now;
  /* Native B1 also clears ordinary mute; only after an observed mute enum
     has established the prior state. Recognition mute-3 remains intact. */
  if(observer_mute_valid&&observer_mute>-3)observer_mute=-1;
 }else if(op==0xb2&&length>=2){
  if(!observer_mute_decode(p[3],&decoded))return;
  observer_mute=decoded;observer_mute_valid=1;observer_sound_at=now;
 }else if(op==0x59&&length>=13){
  if(p[3]<=63){observer_volume=p[3];observer_volume_valid=1;}
  if(observer_mute_decode(p[4],&decoded)){observer_mute=decoded;observer_mute_valid=1;}
  observer_basic=1;observer_sound_at=now;
 }else return;
 observer_packets++;observer_log(op,(event>>8)&255,now);
}
static void controller_observer_apply(void){
 /* Active source authority remains the original OEM getter. Old radio
    records may arrive while another source is active; never select radio
    from those records or retain a previous radio session on reentry. */
 if(controller_authority==1&&observer_radio_valid){
  controller_band=observer_band;controller_frequency=observer_frequency;
  controller_active_source=observer_band==0x71?0:1;
  controller_seek_active=observer_seeking;controller_seek_direction=-1;
 }else if(controller_authority!=1)observer_radio_valid=0;
 if(observer_volume_valid)controller_volume=observer_volume;
 if(observer_mute_valid)controller_mute=observer_mute;
 if(observer_basic)controller_basic_received=1;
}

static int bluetooth_route_idle(void);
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
static BTMODULEGETTER bt_authority_getter,bt_basic_getter;
static int bt_sound_authority=-1,bt_sound_known;
typedef H (*BTFINDWINDOW)(const W*,const W*);
typedef int (*BTSENDMESSAGE)(H,U32,U32,U32);
typedef struct{U32 identifier,size;const void *data;} BTCOPYDATA;
static BTFINDWINDOW bt_findwindow;
static BTSENDMESSAGE bt_sendmessage;
static const W *bt_connection_status=L("Bluetooth: connection status unavailable");
static const W *bt_track_status=L("Bluetooth song information: not available yet");
static const W *bt_request_status=L("Select Phone music in Hyundai before Bluetooth controls.");
static void bluetooth_init_cache(void){
#ifndef AZERA_STANDALONE
 H core=GetModuleHandleW(L("coredll.dll"));
 bt_module_getter=(BTMODULEGETTER)oemexport(GetModuleHandleW(L("LibSystem.dll")),L("lSystemGetBTModlStatus"));
 bt_music_getter=(BTMODULEGETTER)oemexport(GetModuleHandleW(L("LibTMU.dll")),L("lTMUBTStatus"));
 H sound=GetModuleHandleW(L("LibSound.dll"));
 bt_authority_getter=(BTMODULEGETTER)oemexport(sound,L("lSoundGetSoundAuthority"));
 bt_basic_getter=(BTMODULEGETTER)oemexport(sound,L("lSoundGetBasicStatusReceived"));
 bt_findwindow=(BTFINDWINDOW)oemexport(core,L("FindWindowW"));
 bt_sendmessage=(BTSENDMESSAGE)oemexport(core,L("SendMessageW"));
#else
 bt_connection_status=L("Bluetooth: open Homebrew from Hyundai");
#endif
}
static void bluetooth_poll_cache(void){
 /* Raw cached MCU module status only. Do not turn a 1 into 'Connected'. */
 bt_module_status=bt_module_getter?bt_module_getter():-1;
 bt_music_status=bt_music_getter?bt_music_getter():-1;
 bt_sound_known=bt_basic_getter&&bt_basic_getter();
 bt_sound_authority=bt_authority_getter?bt_authority_getter():-1;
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
static int bluetooth_source_active(void){
 /* HGAMedia's DEVID_BT notification sets authority32. USB/CD authority
  * values cannot highlight the Bluetooth button. Require a real sound cache
  * and the OEM music connection; never mark active merely after a click. */
 return bluetooth_connected()&&bt_sound_known&&bt_sound_authority==0x20;
}
static void bluetooth_select_source_legacy(void){
 bluetooth_poll_cache();
 if(!bluetooth_connected()){
  bt_request_status=bt_music_status==2?
   L("Bluetooth music disconnected; connect your phone in Hyundai."):
   L("Bluetooth connection unconfirmed; open from Hyundai and connect your phone.");return;
 }
 bt_request_status=bluetooth_source_active()?L("Bluetooth music is the active Hyundai source."):
  L("Select Phone music in Hyundai.");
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
 BTCOPYDATA copy;H target;int delivered;U32 sent_at,pid=0;
 logline(next?L("BTDIAG next user request C9 02 52 01"):L("BTDIAG previous user request C9 02 52 00"));bluetooth_poll_cache();
 if(!bluetooth_connected()){
  bt_request_status=L("Bluetooth connection unconfirmed; request not sent.");logline(bt_request_status);return;
 }
 if(!bt_findwindow||!bt_sendmessage||(target=bt_findwindow(L("PComh"),0))==0){
  bt_request_status=L("Bluetooth controller unavailable; request not sent.");logline(bt_request_status);return;
 }
 if(!bluetooth_source_active()){bt_request_status=L("Select Bluetooth music first.");logline(bt_request_status);return;}
 if(!bluetooth_route_idle()){bt_request_status=L("Bluetooth controls unavailable during voice/call.");logline(bt_request_status);return;}
 packet[3]=next?1:0;copy.identifier=0;copy.size=4;copy.data=packet;
 GetWindowThreadProcessId(target,&pid);sent_at=GetTickCount();delivered=bt_sendmessage(target,0x4a,0,(U32)&copy);
 {W text[180],*out=controller_copy(text,L("BT skip delivery: target_pid="));out=controller_number(out,pid);out=controller_copy(out,L(" send_return="));out=controller_signed_number(out,delivered);out=controller_copy(out,L(" elapsed_ms="));out=controller_number(out,GetTickCount()-sent_at);controller_copy(out,L("; song change unacknowledged."));logline(text);}
 bt_request_status=next?L("Next track requested."):L("Previous track requested.");logline(bt_request_status);
}
static void bluetooth_previous(void){bluetooth_transport(0);}
static void bluetooth_next(void){bluetooth_transport(1);}

/* Helper runs separately so driver enumeration cannot block the media UI. */
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern U32 GetFileAttributesW(const W*);
/* Factory btNeo 77EB8 constructs C9/01 with no payload. PComh forwards
 * it through UComH to MICOM. Source confirmation is OEM state, never a
 * local setter. Physical module/amplifier operation still needs car proof. */
static BTMODULEGETTER bt_route_voice,bt_route_call;
static U32 bt_route_started,bt_route_source_events;
static int bt_route_pending,bt_route_origin,bt_route_changed,bt_route_music_seen;
static int bt_route_logged,bt_route_last_module,bt_route_last_music,bt_route_last_authority,bt_route_last_basic;
static int bluetooth_route_available(void){
 /* Car logs show the factory music getter reporting connected (1) while
  * the separate module cache stays0. Either affirmative original getter
  * permits a source request; neither proves the audio route succeeded. */
 return bt_module_status==1||bt_music_status==1;
}
static int bluetooth_route_idle(void){
 /* lTMUGetReceiveBasicStatus is a call-type enum, not a received flag.
  * Use the actual call/voice getters and leave final arbitration to OEM. */
 return bt_basic_getter&&bt_basic_getter()==1&&
  bt_route_voice&&bt_route_voice()==0&&bt_route_call&&bt_route_call()==0;
}
static void bluetooth_init(void){
 bluetooth_init_cache();bt_route_pending=bt_route_changed=bt_route_logged=0;bt_request_status=L("Choose Use Bluetooth to request phone music.");
#ifndef AZERA_STANDALONE
 H sound=GetModuleHandleW(L("LibSound.dll")),tmu=GetModuleHandleW(L("LibTMU.dll"));
 bt_route_voice=(BTMODULEGETTER)oemexport(sound,L("lSoundGetVUIStatus"));
 bt_route_call=(BTMODULEGETTER)oemexport(tmu,L("ITMUGetIsBTCall"));
#endif
}
static void bluetooth_poll(void){
 bluetooth_poll_cache();
 if(!bt_route_logged||bt_route_last_module!=bt_module_status||bt_route_last_music!=bt_music_status||bt_route_last_authority!=bt_sound_authority||bt_route_last_basic!=bt_sound_known){
  W text[180],*out;bt_route_logged=1;bt_route_last_module=bt_module_status;bt_route_last_music=bt_music_status;bt_route_last_authority=bt_sound_authority;bt_route_last_basic=bt_sound_known;
  out=controller_copy(text,L("BT state: module="));out=controller_signed_number(out,bt_module_status);
  out=controller_copy(out,L(" music="));out=controller_signed_number(out,bt_music_status);
  out=controller_copy(out,L(" authority="));out=controller_signed_number(out,bt_sound_authority);
  out=controller_copy(out,L(" basic="));controller_signed_number(out,bt_sound_known);logline(text);
 }
 if(!bt_route_pending)return;
 if(!bluetooth_route_idle()){
  bt_route_pending=0;bt_route_changed=1;bt_request_status=L("Bluetooth unavailable during voice/call.");logline(bt_request_status);return;
 }
 if(bluetooth_source_active()){
  bt_route_pending=0;bt_route_changed=1;bt_request_status=L("Bluetooth music active.");logline(bt_request_status);
  logline(bt_route_source_events?L("Bluetooth source notification observed; OEM cache confirms selection."):L("Bluetooth selection confirmed by changed OEM authority/cache; source packet not observed."));return;
 }
 if(bt_music_status==1)bt_route_music_seen=1;
 if(bt_music_status==2&&bt_route_music_seen){
  bt_route_pending=0;bt_route_changed=1;bt_request_status=L("Bluetooth disconnected while selecting music.");logline(bt_request_status);return;
 }
 if(GetTickCount()-bt_route_started>=6000u){
  W text[180],*out;bt_route_pending=0;bt_route_changed=1;bt_request_status=L("Bluetooth could not start. Try Phone Music in Hyundai.");logline(bt_request_status);
  out=controller_copy(text,L("BT route timeout: origin="));out=controller_signed_number(out,bt_route_origin);
  out=controller_copy(out,L(" authority="));out=controller_signed_number(out,bt_sound_authority);
  out=controller_copy(out,L(" music="));out=controller_signed_number(out,bt_music_status);
  out=controller_copy(out,L(" basic="));controller_signed_number(out,bt_sound_known);logline(text);
 }
}
static void bluetooth_select_source(void){
 unsigned char packet[3]={0xc9,1,1};BTCOPYDATA copy;H target;
 bluetooth_poll();
 if(bt_route_pending){bt_request_status=L("Connecting Bluetooth music...");return;}
 if(bluetooth_source_active()){bt_request_status=L("Bluetooth music active.");logline(bt_request_status);return;}
 /* Selecting the OEM source establishes the stream; requiring music==1
  * here would prevent that very connection. Module presence is eligibility,
  * never a claim that a phone is paired or music has connected. */
 if(!bluetooth_route_available()){bt_request_status=L("Bluetooth module/music unavailable; request not sent.");logline(bt_request_status);return;}
 if(!bluetooth_route_idle()){bt_request_status=L("Bluetooth selection held: voice/call status busy or unavailable.");logline(bt_request_status);return;}
 if(!controller_transport()||!bt_findwindow||!bt_sendmessage||(target=bt_findwindow(L("PComh"),0))==0){
  bt_request_status=L("Bluetooth controller unavailable; request not sent.");logline(bt_request_status);return;
 }
 bt_route_origin=bt_sound_authority;bt_route_started=GetTickCount();bt_route_source_events=0;bt_route_music_seen=bluetooth_connected();bt_route_pending=1;
 copy.identifier=0;copy.size=3;copy.data=packet;
 logline(L("BT source request: C9 01 01 via existing PComh; waiting for OEM authority32/music1. No local source mutation."));
 bt_sendmessage(target,0x4a,0,(U32)&copy);
 bt_request_status=L("Connecting Bluetooth music...");
}
static void bluetooth_route_observe(U32 message,U32 param){
 const BTCOPYDATA *copy;const unsigned char *p;W text[120],*out;
 if(message!=0x4a||!param)return;copy=(const BTCOPYDATA*)param;
 if(copy->identifier||copy->size<3||copy->size>256||!copy->data)return;
 p=copy->data;if((U32)p[1]+2!=copy->size)return;
 if(p[0]==0xc9&&!(copy->size==7&&p[2]==7)){
  out=controller_copy(text,L("BTDIAG queued C9 header function="));out=controller_number(out,p[2]);out=controller_copy(out,L(" bytes="));controller_number(out,copy->size);logline(text);return;
 }
 if(!((copy->size==4&&p[0]==0xe0&&(p[2]==0x14||p[2]==0x15||p[2]==0x1b))||(copy->size==7&&p[0]==0xc9&&p[2]==7)))return;
 if(bt_route_pending&&p[0]==0xe0&&p[2]==0x14&&p[3]==0xc9)bt_route_source_events++;
 out=controller_copy(text,L("OEM BT/source observation: device="));out=controller_number(out,p[0]);
 out=controller_copy(out,L(" function="));out=controller_number(out,p[2]);
 out=controller_copy(out,L(" value="));controller_number(out,p[3]);logline(text);
 /* Observe only. Do not consume, register a receiver, ACK or set a cache. */
}
static void bluetooth_route_close(void){
 if(bt_route_pending)logline(L("Homebrew closed while waiting for Bluetooth source; no source reset sent."));
 bt_route_pending=0;
}

static void wifi_launch(void){
 U32 pi[4]={0,0,0,0};const W *path=L("\\DiskB\\AzeraSafeMenu-v1\\AzeraWifiCheck.exe");
 if(GetFileAttributesW(path)==0xffffffffu){controller_status=L("Wi-Fi helper missing: keep the safe menu folder on USB.");return;}
 if(!CreateProcessW(path,0,0,0,0,0,0,0,0,pi)){controller_status=L("Wi-Fi helper could not start; check USB.");return;}
 if(pi[0])CloseHandle((H)pi[0]);if(pi[1])CloseHandle((H)pi[1]);
 controller_status=L("Wi-Fi check opened; its result window reports USB save.");
}

/* Read-only multimedia capability queries. Never opens capture/playback streams
 * or changes OEM audio ownership. Device counts do not prove working routing. */
extern U32 waveOutGetNumDevs(void);
extern U32 waveInGetNumDevs(void);
extern U32 waveOutGetDevCaps(U32,void*,U32);
extern U32 waveInGetDevCaps(U32,void*,U32);
static U32 audio_word(const unsigned char *p){return p[0]|((U32)p[1]<<8)|((U32)p[2]<<16)|((U32)p[3]<<24);}
static void audio_probe(void){U32 count[2],kind,i,result;unsigned char caps[84] __attribute__((aligned(8)));W text[180],*out;int j;
 count[0]=waveOutGetNumDevs();count[1]=waveInGetNumDevs();
 out=controller_copy(text,L("PCM device counts: output="));out=controller_number(out,count[0]);out=controller_copy(out,L(" input="));controller_number(out,count[1]);logline(text);
 for(kind=0;kind<2;kind++)for(i=0;i<count[kind]&&i<8;i++){
  for(j=0;j<84;j++)caps[j]=0;
  result=kind?waveInGetDevCaps(i,caps,80):waveOutGetDevCaps(i,caps,84);
  out=controller_copy(text,kind?L("PCM input device="):L("PCM output device="));out=controller_number(out,i);out=controller_copy(out,L(" capsResult="));out=controller_number(out,result);
  if(!result){out=controller_copy(out,L(" formatMask="));out=controller_number(out,audio_word(caps+72));out=controller_copy(out,L(" channels="));out=controller_number(out,caps[76]|((U32)caps[77]<<8));out=controller_copy(out,L(" name="));for(j=0;j<32;j++){W c=(W)(caps[8+j*2]|((U32)caps[9+j*2]<<8));if(!c)break;*out++=c;}*out=0;}
  logline(text);
 }
 logline(L("PCM capability query only. No microphone capture or audio-route change."));
}

/* Experimental OEM TTS route with explicit device1, PCMmono16/22000Hz.
 * No registrations replaced and no messages consumed. Unknown navigation
 * ownership suppresses sounds until a real END notification is observed.
 * ACKs have no request ID: simultaneous external requests remain ambiguous. */
typedef U32 (*EARCONCOUNT)(void);
typedef U32 (*EARCONCAPS)(U32,void*,U32);
typedef U32 (*EARCONOPEN)(H*,U32,const void*,U32,U32,U32);
typedef U32 (*EARCONHEADER)(H,void*,U32);
typedef U32 (*EARCONHANDLE)(H);
typedef void (*EARCONSEND)(U32,U32,U32,const void*);
typedef struct{unsigned short tag,channels;U32 rate,bytes;unsigned short align,bits,extra;} EARCONFMT;
typedef struct{void *data;U32 length,recorded,user;volatile U32 flags;U32 loops;void *next;U32 reserved;} EARCONHDR;
typedef struct{U32 identifier,size;const unsigned char *data;} EARCONCOPY;
static EARCONCOUNT ear_count;
static EARCONCAPS ear_caps;
static EARCONOPEN ear_open;
static EARCONHEADER ear_prepare,ear_unprepare,ear_write;
static EARCONHANDLE ear_reset,ear_close_wave;
static EARCONSEND ear_send;
static GETTER ear_voice,ear_call,ear_sound_known,ear_call_known;
static EARCONFMT ear_format={1,1,22000,44000,2,16,0};
static EARCONHDR ear_header;
static short ear_pcm[22000];
static H ear_wave;
/* 0idle,1start ACK pending,2playing,3end ACK pending */
static int ear_state,ear_ready,ear_nav_known,ear_nav_busy,ear_owned,ear_closing;
static U32 ear_deadline,ear_frames;
static int earcon_due(U32 now){return (int)(now-ear_deadline)>=0;}
static int earcon_guard(void){
 return ear_sound_known&&ear_sound_known()==1&&ear_call_known&&ear_call_known()==1&&ear_voice&&ear_voice()==0&&ear_call&&ear_call()==0;
}
static void earcon_cleanup_wave(void){
 if(!ear_wave)return;
 ear_reset(ear_wave);ear_unprepare(ear_wave,&ear_header,sizeof(ear_header));
 if(ear_close_wave(ear_wave)){ear_ready=0;logline(L("Earcon PCM close failed; future PCM requests disabled."));return;}
 ear_wave=0;ear_header.flags=0;
}
static void earcon_send_end(U32 now){
 unsigned char end=3;
 earcon_cleanup_wave();
 if(ear_owned&&ear_send){ear_send(0xd0,0xfd,1,&end);ear_state=3;ear_deadline=now+3000;logline(L("Earcon route END submitted; waiting for ACK."));}
 else{ear_state=0;ear_nav_known=0;ear_nav_busy=1;}
}
static void earcon_init(void){
#ifndef AZERA_STANDALONE
 H core=GetModuleHandleW(L("coredll.dll")),sound=GetModuleHandleW(L("LibSound.dll")),tmu=GetModuleHandleW(L("LibTMU.dll"));
 unsigned char caps[84]={0};H query=0;
 ear_count=(EARCONCOUNT)oemexport(core,L("waveOutGetNumDevs"));ear_caps=(EARCONCAPS)oemexport(core,L("waveOutGetDevCaps"));
 ear_open=(EARCONOPEN)oemexport(core,L("waveOutOpen"));ear_prepare=(EARCONHEADER)oemexport(core,L("waveOutPrepareHeader"));
 ear_unprepare=(EARCONHEADER)oemexport(core,L("waveOutUnprepareHeader"));ear_write=(EARCONHEADER)oemexport(core,L("waveOutWrite"));
 ear_reset=(EARCONHANDLE)oemexport(core,L("waveOutReset"));ear_close_wave=(EARCONHANDLE)oemexport(core,L("waveOutClose"));
 ear_send=(EARCONSEND)oemexport(GetModuleHandleW(L("LibComm.dll")),L("lCommSendData"));
 ear_voice=(GETTER)oemexport(sound,L("lSoundGetVUIStatus"));ear_sound_known=(GETTER)oemexport(sound,L("lSoundGetBasicStatusReceived"));
 ear_call=(GETTER)oemexport(tmu,L("ITMUGetIsBTCall"));ear_call_known=(GETTER)oemexport(tmu,L("lTMUGetReceiveBasicStatus"));
 ear_ready=ear_count&&ear_caps&&ear_open&&ear_prepare&&ear_unprepare&&ear_write&&ear_reset&&ear_close_wave&&ear_send;
 if(ear_ready)ear_ready=!ear_wave&&ear_count()>1&&ear_caps(1,caps,sizeof(caps))==0&&ear_open(&query,1,&ear_format,0,0,1)==0;
 logline(ear_ready?L("Earcon device1 PCM query passed; route idle must be observed."):L("Earcon device1 PCM unavailable; sound suppressed."));
#endif
 /* Do not force navigation idle on every opening. Preserve observer history. */
 if(!ear_state)ear_closing=0;
}
static void earcon_request(const short *pcm,U32 frames){
 U32 i;unsigned char start=2;
 if(!ear_ready){logline(L("Earcon suppressed: device1 PCM/API unavailable."));return;}
 if(!pcm||!frames||frames>22000){logline(L("Earcon suppressed: invalid PCM buffer."));return;}
 if(ear_state){logline(L("Earcon suppressed: earlier route request still active."));return;}
 if(!ear_nav_known){logline(L("Earcon suppressed: navigation route unknown until OEM END."));return;}
 if(ear_nav_busy){logline(L("Earcon suppressed: OEM navigation audio busy."));return;}
 if(!earcon_guard()){logline(L("Earcon suppressed: voice/call status unknown or busy."));return;}
 if(!controller_transport()){logline(L("Earcon suppressed: OEM controller unavailable."));return;}
 for(i=0;i<frames;i++)ear_pcm[i]=pcm[i];
 ear_frames=frames;ear_closing=0;ear_owned=0;ear_state=1;ear_deadline=GetTickCount()+3000;
 ear_send(0xd0,0xfd,1,&start);logline(L("Earcon route START submitted; waiting for ACK."));
}
static void earcon_play(U32 now){
 U32 result;
 ear_owned=1;ear_nav_known=1;ear_nav_busy=1;
 if(ear_closing||!earcon_guard()){earcon_send_end(now);return;}
 ear_header.data=ear_pcm;ear_header.length=ear_frames*2;ear_header.recorded=0;ear_header.user=0;ear_header.flags=0;ear_header.loops=0;ear_header.next=0;ear_header.reserved=0;
 result=ear_open(&ear_wave,1,&ear_format,0,0,0);
 if(!result)result=ear_prepare(ear_wave,&ear_header,sizeof(ear_header));
 if(!result)result=ear_write(ear_wave,&ear_header,sizeof(ear_header));
 if(result){logline(L("Earcon device1 PCM submission failed."));earcon_send_end(now);return;}
 ear_state=2;ear_deadline=now+ear_frames*1000/22000+1500;
 logline(L("Earcon device1 PCM submitted after route ACK; audibility unverified."));
}
static void earcon_observe(U32 message,U32 lParam){
 const EARCONCOPY *copy;const unsigned char *p;U32 now;
 if(message!=0x4a||!lParam)return;
 copy=(const EARCONCOPY*)lParam;
 if(copy->identifier||copy->size<3||copy->size>256||!copy->data)return;
 p=copy->data;if(p[0]!=0xd0||p[1]+2!=copy->size||(p[2]!=0x12&&p[2]!=0x13))return;
 now=GetTickCount();
 if(p[2]==0x12){
  if(ear_state==1&&!earcon_due(now))earcon_play(now);
  else if(!ear_owned){ear_nav_known=1;ear_nav_busy=1;logline(L("OEM TTS START observed; earcons held."));}
 }else{
  ear_nav_known=1;ear_nav_busy=0;
  if(ear_state){earcon_cleanup_wave();ear_state=0;ear_owned=0;ear_closing=0;}
  logline(L("OEM TTS END observed; route idle is now known."));
 }
}
static void earcon_update(U32 now){
 if(ear_state==2){
  if(!earcon_guard()||ear_closing||(ear_header.flags&1)||earcon_due(now))earcon_send_end(now);
 }else if((ear_state==1||ear_state==3)&&earcon_due(now)){
  logline(L("Earcon route ACK timeout; ownership unavailable, no foreign END sent."));
  earcon_cleanup_wave();ear_state=0;ear_owned=0;ear_nav_known=0;ear_nav_busy=1;
 }
}
static void earcon_close(void){
 ear_closing=1;
 if(ear_owned&&ear_state!=3)earcon_send_end(GetTickCount());
 else if(ear_state==1)logline(L("Earcon closing with START pending; late ACK will release route."));
 else earcon_cleanup_wave();
}

#include "voice-bridge.c"
/* Ambient microphone energy/onset estimate, not direct song PCM or tempo.
 * Included after controller.c. All capture APIs are resolved from coredll.
 * Unknown OEM voice/call readiness prevents capture; no audio-route writes.
 * CALLBACK_NULL polling keeps driver-owned pointers in four static buffers.
 * Reset/stop/unprepare/close are applied only to our returned waveIn handle. */
typedef struct __attribute__((packed)){
 unsigned short tag,channels;U32 samples_per_sec,bytes_per_sec;
 unsigned short alignment,bits,extra;
} BEATFORMAT;
typedef struct BEATHDR{
 char *data;U32 size,recorded,user;volatile U32 flags;U32 loops;
 struct BEATHDR *next;U32 reserved;
} BEATHDR;
typedef U32 (*BEATOPEN)(H*,U32,const BEATFORMAT*,U32,U32,U32);
typedef U32 (*BEATHANDLE)(H);
typedef U32 (*BEATBUFFER)(H,BEATHDR*,U32);
typedef int (*BEATGET)(void);
static BEATOPEN beat_open_api;
static BEATHANDLE beat_start_api,beat_stop_api,beat_reset_api,beat_close_api;
static BEATBUFFER beat_prepare_api,beat_unprepare_api,beat_add_api;
static BEATGET beat_sound_ready,beat_voice,beat_tmu_ready,beat_call;
static H beat_handle;
static short beat_samples[4][512];
static BEATHDR beat_headers[4];
static unsigned char beat_prepared[4];
static int beat_started,beat_suspended,beat_attempted,beat_impulse;
static U32 beat_last_attempt,beat_last_update,beat_last_onset,beat_log_window;
static int beat_previous_energy,beat_noise=128,beat_onset_seen,beat_log_count;
static U32 beat_summary_at,beat_buffer_count,beat_sample_count,beat_peak,beat_onset_count;
static U32 beat_pcm_at;static int beat_stalled,beat_gate_logged;
static int beat_gate_values[4];
static W *beat_copy(W *out,const W *in){while(*in)*out++=*in++;*out=0;return out;}
static W *beat_number(W *out,int value){W tmp[12];U32 v;int n=0;
 if(value<0){*out++='-';v=0u-(U32)value;}else v=(U32)value;
 do{tmp[n++]=(W)('0'+v%10);v/=10;}while(v);while(n)*out++=tmp[--n];*out=0;return out;}
static void beat_api_result(const W *operation,U32 result,int index){
 W text[160],*out=beat_copy(text,L("Mic API: operation="));out=beat_copy(out,operation);
 out=beat_copy(out,L(" result="));out=beat_number(out,(int)result);
 out=beat_copy(out,L(" buffer="));beat_number(out,index);logline(text);
}
static void beat_summary(U32 now){W text[200],*out;
 if((U32)(now-beat_summary_at)<10000)return;beat_summary_at=now;
 out=beat_copy(text,L("Mic 10s summary: buffers="));out=beat_number(out,(int)beat_buffer_count);
 out=beat_copy(out,L(" samples="));out=beat_number(out,(int)beat_sample_count);
 out=beat_copy(out,L(" peak_energy="));out=beat_number(out,(int)beat_peak);
 out=beat_copy(out,L(" onsets="));beat_number(out,(int)beat_onset_count);logline(text);
 beat_buffer_count=beat_sample_count=beat_peak=beat_onset_count=0;
}
static const W *beat_status=L("Ambient beat estimate: microphone unavailable");
static void beat_set_status(const W *status){
 if(beat_status!=status){beat_status=status;logline(status);}
}
static int beat_idle(void){
 int values[4],i,changed=!beat_gate_logged;W text[200],*out;
 values[0]=beat_sound_ready?beat_sound_ready():-1;values[1]=beat_tmu_ready?beat_tmu_ready():-1;
 values[2]=beat_voice?beat_voice():-1;values[3]=beat_call?beat_call():-1;
 for(i=0;i<4;i++)if(values[i]!=beat_gate_values[i])changed=1;
 if(changed){for(i=0;i<4;i++)beat_gate_values[i]=values[i];beat_gate_logged=1;
  out=beat_copy(text,L("Mic readiness: sound_basic="));out=beat_number(out,values[0]);
  out=beat_copy(out,L(" tmu_basic="));out=beat_number(out,values[1]);
  out=beat_copy(out,L(" voice="));out=beat_number(out,values[2]);
  out=beat_copy(out,L(" call="));beat_number(out,values[3]);logline(text);
 }
 return values[0]==1&&values[1]==1&&values[2]==0&&values[3]==0;
}
static int beat_available(void){return beat_handle&&beat_started&&!beat_suspended;}
static int beat_level(void){return beat_impulse>>6;} /* 0..16, about 256ms decay */
static const W *beat_status_text(void){return beat_status;}
static void beat_close(void){
 int i;U32 result;H own=beat_handle;
 beat_last_attempt=beat_last_update;
 beat_started=0;beat_suspended=1;beat_impulse=0;
 beat_previous_energy=0;beat_noise=128;beat_onset_seen=0;
 if(!own)return;
 result=beat_stop_api(own);if(result)beat_api_result(L("stop"),result,-1);
 result=beat_reset_api(own);if(result)beat_api_result(L("reset"),result,-1);
 for(i=0;i<4;i++)if(beat_prepared[i]){
  result=beat_unprepare_api(own,&beat_headers[i],sizeof(BEATHDR));
  if(result==0)beat_prepared[i]=0;else beat_api_result(L("unprepare"),result,i);
 }
 result=beat_close_api(own);beat_api_result(L("close"),result,-1);
 if(result==0){
  U32 j;beat_handle=0;
  for(i=0;i<4;i++){
   beat_prepared[i]=0;beat_headers[i].recorded=0;
   for(j=0;j<512;j++)beat_samples[i][j]=0;
  }
 }else beat_set_status(L("Ambient beat estimate: microphone release pending"));
 /* A failed release retains only our handle/buffers for a later retry.
  * Never open another stream while that handle is still owned. */
}
static void beat_cleanup(U32 now){
 /* Called by the OEM message observer only after the menu is closed.
  * Retained driver buffers must outlive failed release. This path releases
  * only our stopped stream; it never queries, opens, starts or requeues. */
 if(beat_handle&&!beat_started&&(U32)(now-beat_last_attempt)>=5000){
  beat_close();beat_last_attempt=now;
 }
}
static void beat_init(void){
 H core=GetModuleHandleW(L("coredll.dll"));
 H sound=GetModuleHandleW(L("LibSound.dll")),tmu=GetModuleHandleW(L("LibTMU.dll"));
 logline(L("Microphone rhythm enabled by default; capture requires idle OEM voice / call."));
 beat_open_api=(BEATOPEN)oemexport(core,L("waveInOpen"));
 beat_start_api=(BEATHANDLE)oemexport(core,L("waveInStart"));
 beat_stop_api=(BEATHANDLE)oemexport(core,L("waveInStop"));
 beat_reset_api=(BEATHANDLE)oemexport(core,L("waveInReset"));
 beat_close_api=(BEATHANDLE)oemexport(core,L("waveInClose"));
 beat_prepare_api=(BEATBUFFER)oemexport(core,L("waveInPrepareHeader"));
 beat_unprepare_api=(BEATBUFFER)oemexport(core,L("waveInUnprepareHeader"));
 beat_add_api=(BEATBUFFER)oemexport(core,L("waveInAddBuffer"));
 beat_sound_ready=(BEATGET)oemexport(sound,L("lSoundGetBasicStatusReceived"));
 beat_voice=(BEATGET)oemexport(sound,L("lSoundGetVUIStatus"));
 beat_tmu_ready=(BEATGET)oemexport(tmu,L("lTMUGetReceiveBasicStatus"));
 beat_call=(BEATGET)oemexport(tmu,L("ITMUGetIsBTCall"));
 beat_attempted=0;beat_last_update=0;beat_impulse=0;
 beat_previous_energy=0;beat_noise=128;beat_onset_seen=0;
 beat_log_count=0;beat_log_window=0;
 beat_summary_at=beat_last_update;beat_buffer_count=beat_sample_count=beat_peak=beat_onset_count=0;
 beat_pcm_at=0;beat_stalled=beat_gate_logged=0;
 logline(L("Mic capture format: PCM mono 16000Hz 16-bit; no samples saved; summaries every 10s."));
 if(!beat_open_api||!beat_start_api||!beat_stop_api||!beat_reset_api||
    !beat_close_api||!beat_prepare_api||!beat_unprepare_api||!beat_add_api)
  beat_set_status(L("Ambient beat estimate: capture API unavailable"));
 else if(!beat_idle())beat_set_status(L("Ambient beat estimate: waiting for idle voice / call"));
 else beat_set_status(L("Ambient beat estimate: microphone pending"));
}
static int beat_open_capture(U32 now){
 static const BEATFORMAT format __attribute__((aligned(4)))={1,1,16000,32000,2,16,0};
 H queried=0;int i;U32 result;
 beat_attempted=1;beat_last_attempt=now;
 if(!beat_open_api||!beat_start_api||!beat_stop_api||!beat_reset_api||
    !beat_close_api||!beat_prepare_api||!beat_unprepare_api||!beat_add_api)return 0;
 /* WAVE_FORMAT_QUERY=1, WAVE_MAPPER=-1. Query does not start capture. */
 result=beat_open_api(&queried,0xffffffffu,&format,0,0,1);
 beat_api_result(L("format_query"),result,-1);
 if(result){beat_set_status(result==4?
  L("Ambient beat estimate: microphone owned by another app"):
  L("Ambient beat estimate: microphone format unavailable"));return 0;}
 result=beat_open_api(&beat_handle,0xffffffffu,&format,0,0,0);
 beat_api_result(L("open"),result,-1);
 if(result||!beat_handle){
  beat_handle=0;beat_set_status(result==4?
   L("Ambient beat estimate: microphone owned by another app"):
   L("Ambient beat estimate: microphone unavailable"));return 0;
 }
 beat_suspended=0;
 for(i=0;i<4;i++){
  BEATHDR *h=&beat_headers[i];
  h->data=(char*)beat_samples[i];h->size=sizeof(beat_samples[i]);h->recorded=0;
  h->user=0;h->flags=0;h->loops=0;h->next=0;h->reserved=0;
  result=beat_prepare_api(beat_handle,h,sizeof(BEATHDR));
  if(result){beat_api_result(L("prepare"),result,i);beat_close();goto failure;}
  beat_prepared[i]=1;
  result=beat_add_api(beat_handle,h,sizeof(BEATHDR));
  if(result){beat_api_result(L("initial_add"),result,i);beat_close();goto failure;}
 }
 result=beat_start_api(beat_handle);beat_api_result(L("start"),result,-1);
 if(result){beat_close();goto failure;}
 beat_pcm_at=now;beat_stalled=0;
 beat_started=1;beat_set_status(L("Ambient microphone beat estimate (not direct music PCM)"));return 1;
failure:
 if(!beat_handle)beat_set_status(L("Ambient beat estimate: capture start failed"));return 0;
}
static void beat_analyze(const short *samples,U32 count,U32 now){
 U32 i,sum=0;int average=0,energy;
 if(!count||count>512)return;
 for(i=0;i<count;i++)average+=samples[i];average/=(int)count;
 for(i=0;i<count;i++){int sample=(int)samples[i]-average;sum+=(U32)(sample<0?-sample:sample);}
 energy=(int)(sum/count);
 beat_buffer_count++;beat_sample_count+=count;if((U32)energy>beat_peak)beat_peak=(U32)energy;
 if(energy>500&&energy>beat_noise+beat_noise/2+200&&
    energy>beat_previous_energy+beat_previous_energy/4+100&&
    (!beat_onset_seen||(U32)(now-beat_last_onset)>=180)){
  beat_impulse=1024;beat_last_onset=now;beat_onset_seen=1;
  beat_onset_count++;
  if((U32)(now-beat_log_window)>=10000){beat_log_window=now;beat_log_count=0;}
  if(beat_log_count<4){logline(L("Ambient beat estimate: energy onset detected"));beat_log_count++;}
 }
 beat_noise+=(energy-beat_noise)/16;beat_previous_energy=energy;
}
static void beat_update(U32 now){
 U32 elapsed=now-beat_last_update,result;int i;
 beat_last_update=now;
 if(!beat_summary_at)beat_summary_at=now;beat_summary(now);
 if(elapsed>256)beat_impulse=0;
 else if(beat_impulse>(int)(elapsed*4))beat_impulse-=(int)(elapsed*4);
 else beat_impulse=0;
 if(!beat_idle()){
  if(beat_handle&&(beat_started||(U32)(now-beat_last_attempt)>=5000)){
   beat_last_attempt=now;beat_close();
  }
  beat_set_status(L("Ambient beat estimate: waiting for idle voice / call"));return;
 }
 if(beat_handle&&!beat_started){
  if((U32)(now-beat_last_attempt)>=5000){beat_last_attempt=now;beat_close();}
  return;
 }
 if(!beat_handle){
  if(beat_attempted&&(U32)(now-beat_last_attempt)<5000)return;
  beat_open_capture(now);return;
 }
 for(i=0;i<4;i++){
  BEATHDR *h=&beat_headers[i];
  if(!(h->flags&1))continue; /* WHDR_DONE */
  if(h->recorded>h->size||(h->recorded&1)){
   beat_close();beat_set_status(L("Ambient beat estimate: invalid capture buffer"));return;
  }
  if(h->recorded){beat_pcm_at=now;beat_stalled=0;}
  voice_push(beat_samples[i],h->recorded/2);beat_analyze(beat_samples[i],h->recorded/2,now);
  h->recorded=0;
  result=beat_add_api(beat_handle,h,sizeof(BEATHDR));if(result){
   beat_api_result(L("requeue"),result,i);
   beat_close();beat_set_status(L("Ambient beat estimate: capture buffer unavailable"));return;
  }
 }
 if(!beat_stalled&&(U32)(now-beat_pcm_at)>=3000){
  beat_stalled=1;logline(L("Mic capture stalled: no nonempty PCM buffer for at least 3s."));
 }
}

static U32 started;
static void fuel_debug(void){
 logline(L("Fuel diagnostics: source=none value=unknown; no native tank-level getter or linked OBD adapter."));
 logline(L("Fuel diagnostics: PID 2F support=untested request=not_sent; no vehicle polling configured."));
}

static U32 frame;static int selected=1;
static U32 notice_until,control_lit_until[4],status_polled;
static void light_control(int i){if(i>=0&&i<4)control_lit_until[i]=GetTickCount()+400;}
static int gaze_x,gaze_y,gaze_target_x,gaze_target_y;static U32 gaze_started,gaze_clock,tap_started;static int tap_x,tap_y,tap_active;
static int bounded(int v,int limit){return v < -limit ? -limit : v>limit?limit:v;}
static void look_at(int x,int y){gaze_target_x=bounded((x-512)/3,142);gaze_target_y=bounded((y-276)/3,100);gaze_started=GetTickCount();gaze_clock=gaze_started;}
static void gaze_update(void){U32 now=GetTickCount(),dt=now-gaze_clock;int x,y;gaze_clock=now;if(dt>80)dt=80;
 x=(now-gaze_started<1600)?gaze_target_x:0;y=(now-gaze_started<1600)?gaze_target_y:0;
 gaze_x+=(x-gaze_x)*(int)dt/(130+(int)dt);gaze_y+=(y-gaze_y)*(int)dt/(130+(int)dt);
 if(now-gaze_started>=1600){if(gaze_x>-5&&gaze_x<5)gaze_x=0;if(gaze_y>-5&&gaze_y<5)gaze_y=0;}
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
static CACHE backdrop,glyph[32],pose[16],cloudstrip;
static H meshbrush[16],meshpen[16];static TRI triangles[512];static int nt;
static int cached_selection=-2,head_part,head_sway,beat_bob;static U32 rendered_poses;static CACHE gaze_pose;
static U32 reply_started;static int reply_active;
static int reply_listening;static U32 reply_variant;static const W*reply_text=L("Yes?");
static const W*replies[5]={L("Yes?"),L("How can I help you?"),L("My name's not Jarvis, but.. okay.."),L("You rang?"),L("I'm listening.")};
static void kk_wake_reply(int listening){reply_started=GetTickCount();reply_active=1;reply_listening=listening;reply_text=replies[reply_variant++%5];gaze_target_x=gaze_target_y=0;gaze_started=reply_started;}
static void kk_command_reply(void){reply_started=GetTickCount();reply_active=1;reply_listening=0;reply_text=L("Okay. Request sent!");}
static int reply_accepts_tap(void){U32 age=GetTickCount()-reply_started;return reply_active&&reply_listening&&age>=180&&age<10000;}

static const unsigned char colors[16][3]={{251,247,229},{226,223,210},{195,197,186},{161,166,157},{41,36,34},{21,21,23},{241,190,94},{203,135,52},{143,82,35},{94,50,27},{254,224,151},{177,204,207},{248,241,224},{119,86,58},{230,226,210},{210,226,226}};
static int cache_create(CACHE*c,H dc,int w,int h){c->dc=CreateCompatibleDC(dc);if(!c->dc)return 0;c->bm=CreateCompatibleBitmap(dc,w,h);if(!c->bm){DeleteDC(c->dc);c->dc=0;return 0;}c->old=SelectObject(c->dc,c->bm);return 1;}
static void cache_free(CACHE*c){if(c->dc){SelectObject(c->dc,c->old);DeleteObject(c->bm);DeleteDC(c->dc);}c->dc=c->bm=c->old=0;}
static V3 vert(int x,int y,int z){V3 v={x,y,z};return v;}
static void triangle(V3 a,V3 b,V3 c,int color,int turn){
 TRI*t;V3 v[3];int i,co=256,si=turn;if(nt>=512)return;t=&triangles[nt++];v[0]=a;v[1]=b;v[2]=c;t->depth=0;t->color=color;
 for(i=0;i<3;i++){int x,z,d;
 if(head_part){int hx=v[i].x-head_sway,hy=v[i].y+36,hz=v[i].z-3,yaw=gaze_x-turn,pitch=-gaze_y+beat_bob*3;
  int cy=256-yaw*yaw/512,cp=256-pitch*pitch/512,xx=(hx*cy+hz*yaw)/256,zz=(hz*cy-hx*yaw)/256;
  v[i].x=head_sway+xx;v[i].y=-36+(hy*cp-zz*pitch)/256;v[i].z=3+(zz*cp+hy*pitch)/256;
 }
 v[i].y-=beat_bob;x=(v[i].x*co+v[i].z*si)/256;z=(v[i].z*co-v[i].x*si)/256;d=420-z;t->p[i].x=120+x*620/d;t->p[i].y=115+(v[i].y*620-z*90)/d;t->depth+=z;}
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
static W glyph_title[64];static int glyph_count,glyph_width;
static void glyph_init(H dc){int i,j,n=0;W title[64],*out;const W*text;static const int dx[4]={-3,3,0,0},dy[4]={0,0,-3,3};
 out=controller_copy(title,controller_source_text());
 if((controller_active_source==0||controller_active_source==1)&&controller_frequency>0){out=controller_copy(out,L(" "));controller_copy(out,controller_frequency_text());}
 if(same(title,glyph_title))return;
 for(i=0;i<32;i++)cache_free(&glyph[i]);controller_copy(glyph_title,title);
 while(title[n]&&n<31)n++;glyph_count=n;glyph_width=n?578/n:86;if(glyph_width>86)glyph_width=86;
 for(i=0;i<n;i++){CACHE*c=&glyph[i];W letter[2]={title[i],0};int size=glyph_width*3/2;if(size>92)size=92;
  if(!cache_create(c,dc,glyph_width,128))continue;
  shape(c->dc,0,0,0,glyph_width,128,0,rgb(160,212,234),0,0);label(c->dc,letter,3,4,glyph_width,120,size,rgb(99,164,192),1);
  for(j=0;j<4;j++)label(c->dc,letter,dx[j],dy[j],glyph_width,120,size,rgb(23,111,183),1);
  label(c->dc,letter,0,0,glyph_width,120,size,rgb(255,254,239),1);
 }
}
static void scenery(H dc){
 int i,y;U32 sky;const W *names[4]={L("AM"),L("FM"),L("SAT"),L("Bluetooth")};
 /* Solid GDI bands form a gradient that works on CE without alpha blending. */
 for(y=0;y<480;y+=8){sky=y<240?rgb(160,212,234):rgb(160+(y-240)*62/240,212+(y-240)*19/240,234+(y-240)*4/240);shape(dc,0,0,y,800,8,0,sky,sky,1);}
 sparkle(dc,291,98,7+wobble(frame/2,2),rgb(235,253,255));sparkle(dc,698,320,6+wobble(frame/2+8,2),rgb(255,255,250));
 for(i=0;i<4;i++){
  int x=36,yy=40+i*82,active=(selected==i),lift=0;
  yy+=lift;
  if(active){shape(dc,1,x-9,yy-8,180,80,76,rgb(179,251,250),rgb(179,251,250),1);shape(dc,1,x-4,yy-4,170,72,68,rgb(227,255,251),rgb(227,255,251),1);}
  shape(dc,1,x+1,yy+6,160,64,64,rgb(110,160,197),rgb(110,160,197),1);
  shape(dc,1,x,yy,160,64,64,active?rgb(193,246,246):rgb(182,213,240),active?rgb(237,255,252):rgb(72,117,171),2);
  shape(dc,1,x+5,yy+5,150,28,30,active?rgb(219,255,253):rgb(216,236,250),active?rgb(219,255,253):rgb(216,236,250),1);
  label(dc,names[i],x,yy-1,160,64,i<3?30:22,rgb(29,61,99),0);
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
static void selection_sound(int index){if(index<0||index>=5)return;
#ifdef AZERA_STANDALONE
 int played=PlaySoundW((const W*)selection_audio[index],0,7);logline(played?L("Windows PCM accepted; amplifier unverified."):L("Selection sound unavailable; highlight remains functional."));
#else
 static short pcm[2640];int i;for(i=0;i<2640;i++){int pos=i*4/11,fraction=i*4%11,a=(int)selection_audio[index][44+pos]-128,b=(int)selection_audio[index][44+(pos<959?pos+1:959)]-128;pcm[i]=(short)((a*11+(b-a)*fraction)*256/11);}earcon_request(pcm,2640);
#endif
}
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
static void reply_bubble(H dc){U32 age=GetTickCount()-reply_started;int count,i,y,n=0;W text[96];POINT tail[3];
 static const W*commands[6]={L("Stop music"),L("Resume music"),L("Volume up"),L("Volume down"),L("Next"),L("Previous")};
 if(!reply_active)return;if(age>=(reply_listening?10000u:3800u)){reply_active=reply_listening=0;return;}
 y=83+(age<180?(int)(180-age)*(int)(180-age)/1800:0);
 shape(dc,1,222,y+5,574,154,30,rgb(110,160,197),rgb(110,160,197),1);
 tail[0]=(POINT){498,y+150};tail[1]=(POINT){530,y+150};tail[2]=(POINT){516,y+178};icon_poly(dc,tail,3,rgb(72,117,171));
 shape(dc,1,218,y,574,154,30,rgb(255,253,230),rgb(72,117,171),3);
 tail[0]=(POINT){504,y+150};tail[1]=(POINT){524,y+150};tail[2]=(POINT){516,y+170};icon_poly(dc,tail,3,rgb(255,253,230));
 while(reply_text[n]&&n<95)n++;count=age<120?0:1+(int)(age-120)/45;if(count>n)count=n;
 for(i=0;i<count;i++)text[i]=reply_text[i];text[count]=0;
 label(dc,text,233,y+6,544,57,22,rgb(29,61,99),0);
 if(reply_listening){label(dc,L("Listening... say or tap a command"),231,y+60,547,20,14,rgb(72,117,171),0);
  for(i=0;i<6;i++){int x=230+(i%3)*185,yy=y+84+(i/3)*31;
   shape(dc,1,x,yy,176,28,18,rgb(216,243,249),rgb(72,117,171),1);label(dc,commands[i],x,yy,176,28,16,rgb(29,61,99),0);}
 }else label(dc,L("K.K."),231,y+112,547,24,16,rgb(72,117,171),0);
}
/* Read-only Bluetooth test session. Started by manually opening Homebrew;
 * invisible timer window survives Return without keeping mic/voice active. */
static H bt_diag_window,bt_diag_thread;static U32 bt_diag_started,bt_diag_heartbeat,bt_diag_mark;
static int bt_diag_registered,bt_diag_enabled,bt_diag_seen;
static H bt_diag_front;static int bt_diag_values[7];
static int(*bt_diag_threadcode)(H,U32*);
typedef struct{U32 bytes,error,crc,start,size;int status;} BTDIAGFILE;
static BTDIAGFILE bt_diag_files[3];static U32 bt_diag_job_tick,bt_diag_job_mark;
static const W*bt_diag_sources[3]={L("\\DiskA3\\Bluetooth\\bt_backup.dat"),L("\\DiskA3\\Bluetooth\\bt_logo_file.dat"),L("\\DocFolder\\application\\bt_logo_file.dat")};
static const W*bt_diag_labels[3]={L("paired.bin"),L("pcom.log"),L("btneo.log")};
static W*bt_diag_hex(W*out,U32 n){int i;for(i=7;i>=0;i--)*out++=L("0123456789ABCDEF")[(n>>(i*4))&15];*out=0;return out;}
static void bt_diag_path(W*path,int i){W*out=controller_copy(path,L("\\DiskB\\Azera-bt-"));out=bt_diag_hex(out,bt_diag_job_tick);*out++='-';out=bt_diag_hex(out,bt_diag_job_mark);*out++='-';controller_copy(out,bt_diag_labels[i]);}
static U32 bt_diag_copy(void*arg){
 H core=GetModuleHandleW(L("coredll.dll"));int(*readfn)(H,void*,U32,U32*,void*)=(void*)oemexport(core,L("ReadFile"));
 U32(*sizefn)(H,U32*)=(void*)oemexport(core,L("GetFileSize"));U32(*seekfn)(H,int,void*,U32)=(void*)oemexport(core,L("SetFilePointer"));
 unsigned char data[512] __attribute__((aligned(8)));W path[100];int i,k;U32 got,wrote,high,j,left;
 (void)arg;
 for(i=0;i<3;i++){BTDIAGFILE*r=&bt_diag_files[i];H in,out;U32 crc=0xffffffffu;
  r->bytes=r->error=r->start=r->size=r->crc=0;r->status=1;
  if(!readfn||!sizefn||!seekfn){r->status=2;continue;}
  in=CreateFileW(bt_diag_sources[i],0x80000000u,3,0,3,0x80,0);
  if(in==(H)0xffffffffu){r->error=GetLastError();r->status=3;continue;}
  high=0;r->size=sizefn(in,&high);
  if(high||r->size==0xffffffffu||(i==0&&r->size!=760)){r->error=GetLastError();r->status=4;CloseHandle(in);continue;}
  left=r->size;if(left>65536u){r->start=left-65536u;left=65536u;}
  if(seekfn(in,(int)r->start,0,0)!=r->start){r->error=GetLastError();r->status=5;CloseHandle(in);continue;}
  bt_diag_path(path,i);out=CreateFileW(path,0x40000000u,1,0,1,0x80,0);
  if(out==(H)0xffffffffu){r->error=GetLastError();r->status=6;CloseHandle(in);continue;}
  r->status=0;
  while(left){got=0;wrote=0;j=left>512?512:left;
   if(!readfn(in,data,j,&got,0)||got!=j){r->error=GetLastError();r->status=7;break;}
   if(!WriteFile(out,data,got,&wrote,0)||wrote!=got){r->error=GetLastError();r->status=8;break;}
   for(j=0;j<got;j++){crc^=data[j];for(k=0;k<8;k++)crc=(crc>>1)^((0u-(crc&1u))&0xedb88320u);}
   r->bytes+=got;left-=got;
  }
  r->crc=~crc;
  if(!FlushFileBuffers(out)){r->error=GetLastError();r->status=9;}
  if(!CloseHandle(out)){r->error=GetLastError();r->status=10;}
  if(!CloseHandle(in)){r->error=GetLastError();r->status=11;}
 }
 return 0;
}
static void bt_diag_collect_done(void){U32 code=259;int i;W text[240],*out;
 if(!bt_diag_thread||!bt_diag_threadcode||!bt_diag_threadcode(bt_diag_thread,&code)||code==259)return;
 CloseHandle(bt_diag_thread);bt_diag_thread=0;
 for(i=0;i<3;i++){BTDIAGFILE*r=&bt_diag_files[i];W path[100];bt_diag_path(path,i);
  out=controller_copy(text,L("BTDIAG snapshot "));out=controller_copy(out,path);out=controller_copy(out,L(" status="));out=controller_number(out,r->status);
  out=controller_copy(out,L(" error="));out=controller_number(out,r->error);out=controller_copy(out,L(" size="));out=controller_number(out,r->size);
  out=controller_copy(out,L(" start="));out=controller_number(out,r->start);out=controller_copy(out,L(" bytes="));out=controller_number(out,r->bytes);
  out=controller_copy(out,L(" crc="));bt_diag_hex(out,r->crc);logline(text);
 }
}
static void bt_diag_mark_report(void){H core=GetModuleHandleW(L("coredll.dll"));W text[100],*out;
 H(*create)(void*,U32,U32(*)(void*),void*,U32,U32*)=(void*)oemexport(core,L("CreateThread"));
 bt_diag_collect_done();out=controller_copy(text,L("BTDIAG user test mark="));controller_number(out,++bt_diag_mark);logline(text);
 if(bt_diag_thread){logline(L("BTDIAG snapshot still running; mark recorded, no duplicate worker."));return;}
 bt_diag_threadcode=(void*)oemexport(core,L("GetExitCodeThread"));
 if(!create||!bt_diag_threadcode){logline(L("BTDIAG snapshot worker API unavailable; timeline remains active."));return;}
 bt_diag_job_tick=GetTickCount();bt_diag_job_mark=bt_diag_mark;
 bt_diag_thread=create(0,0,bt_diag_copy,0,0,0);
 if(!bt_diag_thread)logline(L("BTDIAG snapshot worker launch failed; no synchronous copy attempted."));
}
static void bt_diag_poll(void){W text[220],*out;int values[7],i,changed=0;H front;U32 pid=0;
 if(!bt_diag_enabled)return;bt_diag_collect_done();bluetooth_poll_cache();
 values[0]=bt_module_status;values[1]=bt_music_status;values[2]=bt_sound_authority;values[3]=bt_sound_known;
 values[4]=bt_route_voice?bt_route_voice():-1;values[5]=bt_route_call?bt_route_call():-1;values[6]=getmute?getmute():0x7fffffff;
 for(i=0;i<7;i++)if(!bt_diag_seen||values[i]!=bt_diag_values[i])changed=1;
 if(changed||GetTickCount()-bt_diag_heartbeat>=15000u){
  static const W*keys[7]={L(" module="),L(" music="),L(" authority="),L(" basic="),L(" voice="),L(" call="),L(" mute=")};
  out=controller_copy(text,L("BTDIAG state"));for(i=0;i<7;i++){bt_diag_values[i]=values[i];out=controller_copy(out,keys[i]);out=controller_signed_number(out,values[i]);}
  logline(text);bt_diag_heartbeat=GetTickCount();bt_diag_seen=1;
 }
 front=GetForegroundWindow();if(front!=bt_diag_front){W cls[60]={0};int(*getclass)(H,W*,int)=(void*)oemexport(GetModuleHandleW(L("coredll.dll")),L("GetClassNameW"));
  bt_diag_front=front;GetWindowThreadProcessId(front,&pid);if(getclass)getclass(front,cls,60);cls[59]=0;
  out=controller_copy(text,L("BTDIAG foreground hwnd="));out=bt_diag_hex(out,(U32)front);out=controller_copy(out,L(" pid="));out=controller_number(out,pid);
  out=controller_copy(out,L(" class="));controller_copy(out,cls);logline(text);
 }
 if(GetTickCount()-bt_diag_started>=1800000u){bt_diag_enabled=0;KillTimer(bt_diag_window,91);logline(L("BTDIAG 30-minute session ended; reopen Homebrew to resume."));}
}
static int bt_diag_proc(H h,U32 m,U32 w,U32 l){if(m==0x113&&w==91){bt_diag_poll();return 0;}return DefWindowProcW(h,m,w,l);}
static void bt_diag_start(void){WC c={0};
 if(bt_diag_enabled){bt_diag_poll();return;}
 if(!bt_diag_registered){c.instance=instance;c.name=L("AzeraBluetoothDiagnostics");c.proc=(void*)bt_diag_proc;if(!RegisterClassW(&c)){logline(L("BTDIAG window registration failed."));return;}bt_diag_registered=1;}
 if(!bt_diag_window)bt_diag_window=CreateWindowExW(0,L("AzeraBluetoothDiagnostics"),L(""),0,0,0,0,0,0,0,instance,0);
 if(!bt_diag_window||!SetTimer(bt_diag_window,91,1000,0)){logline(L("BTDIAG passive timer unavailable; app-only logs remain."));return;}
 bt_diag_started=GetTickCount();bt_diag_seen=0;bt_diag_enabled=1;
 logline(L("Build bluetooth-responsive-status-20261007. BTDIAG passive read-only session starts; survives Return for 30 minutes."));
 logline(L("BTDIAG coverage: cached state/foreground/available files only. No COM4 capture, OEM logger enabling or replaced Media receiver. Queued observations are not all synchronous traffic."));
 bt_diag_poll();bt_diag_mark_report();
}

/* Optional verified owner endpoint. Keep requests on a dedicated worker;
 * the normal factory owner has no endpoint and remains fully supported. */
#include "bluetooth-owner-protocol.h"
extern AB_H FindWindowW(const AB_W*,const AB_W*);
extern AB_U32 GetTickCount(void);
extern AB_U32 GetLastError(void);
extern int SendMessageTimeout(AB_H,AB_U32,AB_U32,AB_U32,AB_U32,AB_U32,AB_U32*);
static AB_U32 bt_owner_sequence,bt_owner_operation,bt_owner_started,bt_owner_checked;
static U32 bt_owner_argument,bt_owner_snapshot_at;
static int bt_owner_count,bt_owner_selected,bt_owner_connection,bt_owner_pairing,bt_owner_snapshot_ready;
static U32 bt_owner_id[5];static W bt_owner_names[5][64];
static U32 bt_owner_pin;static int bt_owner_has_pin;
static int bluetooth_saved_name(W*,const unsigned char*);
#define BT_OWNER_PHONES 1000u
static H bt_owner_thread;
static int bt_owner_available,bt_owner_slow;
static int (*bt_owner_exit)(H,U32*);
static U32 bluetooth_owner_send(AB_H window,U32 operation,U32 argument){AB_REQUEST request;AB_COPY copy;AB_U32 result=0,now;
 now=GetTickCount();if(now<=bt_owner_sequence)now=bt_owner_sequence+1;if(!now)now=1;bt_owner_sequence=now;
 request.magic=AB_MAGIC;request.version=AB_VERSION;request.bytes=sizeof(request);
 request.sequence=now;request.operation=operation;request.argument=argument;
 copy.tag=AB_COPYDATA;copy.bytes=sizeof(request);copy.data=&request;
 if(!SendMessageTimeout(window,0x4a,0,(U32)&copy,0,250,&result))return 0x80000000u;
 return result;
}
static int bluetooth_owner_read(AB_H window,U32 field,U32*out){U32 result=bluetooth_owner_send(window,AB_STATE,field);
 if((result&0xff000000u)!=AB_VALUE)return 0;*out=result&0xffffffu;return 1;
}
static AB_U32 bluetooth_owner_worker(void *unused){AB_H window;U32 count,selected,connection,pairing,pending,identity,check,chunk,word,i,j;unsigned char name[33];
 (void)unused;window=FindWindowW(AB_CLASS,AB_CLASS);if(!window)return 0;
 if(bt_owner_operation!=BT_OWNER_PHONES)return bluetooth_owner_send(window,bt_owner_operation,bt_owner_argument);
 bt_owner_count=0;
 if(!bluetooth_owner_read(window,8,&count)||count>5||!bluetooth_owner_read(window,7,&selected)||
    !bluetooth_owner_read(window,1,&connection)||!bluetooth_owner_read(window,9,&pairing)||!bluetooth_owner_read(window,16,&pending))return AB_NOT_READY;
 for(i=0;i<count;i++){
  if(!bluetooth_owner_read(window,10+i,&identity))return AB_NOT_READY;
  for(chunk=0;chunk<11;chunk++){
   if(!bluetooth_owner_read(window,100+i*16+chunk,&word))return AB_NOT_READY;
   for(j=0;j<3;j++)name[chunk*3+j]=(unsigned char)(word>>(j*8));
  }
  if(!bluetooth_owner_read(window,10+i,&check)||check!=identity||!bluetooth_saved_name(bt_owner_names[i],name))return AB_NOT_READY;
  bt_owner_id[i]=identity;
 }
 if(!bluetooth_owner_read(window,8,&check)||check!=count)return AB_NOT_READY;
 /* Publish only after all rows remain identity-consistent. */
 bt_owner_count=(int)count;bt_owner_selected=(int)selected;bt_owner_connection=(int)connection;bt_owner_pairing=(int)(pairing||pending);
 bt_owner_has_pin=bluetooth_owner_read(window,18,&bt_owner_pin);
 return AB_OK;
}
static void bluetooth_owner_start(U32 operation){H core;H(*create)(void*,U32,U32(*)(void*),void*,U32,U32*);
 if(bt_owner_thread)return;
 core=GetModuleHandleW(L("coredll.dll"));create=(void*)oemexport(core,L("CreateThread"));
 bt_owner_exit=(void*)oemexport(core,L("GetExitCodeThread"));
 if(!create||!bt_owner_exit){bt_owner_available=0;return;}
 bt_owner_operation=operation;bt_owner_started=GetTickCount();bt_owner_checked=bt_owner_started;bt_owner_slow=0;
 bt_owner_thread=create(0,0,bluetooth_owner_worker,0,0,0);
 if(!bt_owner_thread)bt_owner_available=0;
}
static void bluetooth_owner_poll(void){U32 result=259;
 if(!bt_owner_thread||!bt_owner_exit)return;
 if(!bt_owner_exit(bt_owner_thread,&result)||result==259){
  if(!bt_owner_slow&&GetTickCount()-bt_owner_started>=1000u){bt_owner_slow=1;
   logline(L("BT owner worker still pending; no UI wait, retry or thread termination."));}
  return;
 }
 CloseHandle(bt_owner_thread);bt_owner_thread=0;
 if(bt_owner_operation==AB_PING){bt_owner_available=result==(AB_VALUE|AB_VERSION);return;}
 if(bt_owner_operation==BT_OWNER_PHONES){bt_owner_snapshot_ready=result==AB_OK;bt_owner_snapshot_at=GetTickCount();return;}
 if(result==AB_OK)bt_request_status=L("Factory request accepted; phone response unconfirmed.");
 else if(result==AB_BUSY)bt_request_status=L("Factory Bluetooth is busy with a call or voice.");
 else if(result==AB_DISCONNECTED)bt_request_status=L("Factory phone service is disconnected.");
 else if(result==0x80000000u)bt_request_status=L("Factory request timed out; result unknown. No retry sent.");
 else bt_request_status=L("Factory request unavailable or rejected.");
 if(result==0||result==AB_NOT_READY)bt_owner_available=0;
 logline(bt_request_status);
}
static void bluetooth_owner_probe(void){bluetooth_owner_poll();
 if(!bt_owner_thread&&GetTickCount()-bt_owner_checked>=3000u)bluetooth_owner_start(AB_PING);
}
static void bluetooth_owner_play(int pause){
 if(!bt_owner_available||bt_owner_thread){bt_request_status=L("Factory playback adapter unavailable or busy.");return;}
 if(!bluetooth_source_active()||!bluetooth_route_idle()){
  bt_request_status=L("Select Bluetooth and end call/voice activity first.");return;
 }
 bt_request_status=pause?L("Requesting factory pause..."):L("Requesting factory play...");
 bt_owner_argument=0;bluetooth_owner_start(pause?AB_PAUSE:AB_PLAY);logline(bt_request_status);
}
static void bluetooth_owner_phones_refresh(void){if(!bt_owner_available||bt_owner_thread)return;
 bt_owner_snapshot_ready=0;bt_owner_argument=0;bluetooth_owner_start(BT_OWNER_PHONES);
}
static void bluetooth_owner_manage(U32 operation,U32 argument){
 if(!bt_owner_available||bt_owner_thread||!bluetooth_route_idle()){bt_request_status=L("Phone controls unavailable or busy.");return;}
 if(operation==AB_CONNECT_SAVED&&(!bt_owner_snapshot_ready||GetTickCount()-bt_owner_snapshot_at>4000u)){bt_request_status=L("Refresh phones before connecting.");return;}
 bt_owner_snapshot_ready=0;bt_owner_argument=argument;bt_request_status=L("Requesting factory phone operation...");bluetooth_owner_start(operation);
}

/* Homebrew Bluetooth pages. State comes from the original OEM getters;
 * sending a command never changes connection/source/playback state locally. */
static int bt_menu_open,bt_menu_page;
static W bt_saved_names[5][64];static int bt_saved_count;
static const W*bt_saved_status=L("Saved phones have not been read.");
static H bt_saved_thread;static U32 bt_saved_started;
static int bt_saved_result_count,bt_saved_slow;
static int(*bt_saved_exitcode)(H,U32*);
static int bluetooth_saved_name(W*out,const unsigned char*src){
 /* UTF-8, bounded to the original 33-byte friendly-name field. Never scan
  * adjacent fields for a missing terminator. Reject overlong/surrogate text. */
 int i=0,n=0;while(i<33&&src[i]){U32 cp=src[i++],min=0;int k=0;
  if(cp>=0xc2&&cp<=0xdf){cp&=31;k=1;min=0x80;}
  else if(cp>=0xe0&&cp<=0xef){cp&=15;k=2;min=0x800;}
  else if(cp>=0xf0&&cp<=0xf4){cp&=7;k=3;min=0x10000;}
  else if(cp>=0x80)return 0;
  while(k--){if(i>=33||(src[i]&0xc0)!=0x80)return 0;cp=(cp<<6)|(src[i++]&63);}
  if(cp<min||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff)||cp<32||cp==127)return 0;
  if(cp>0xffff){cp-=0x10000;out[n++]=(W)(0xd800+(cp>>10));out[n++]=(W)(0xdc00+(cp&1023));}
  else out[n++]=(W)cp;
 }if(i>=33||!n)return 0;out[n]=0;return 1;
}
static U32 bluetooth_saved_worker(void*unused){
 unsigned char data[760] __attribute__((aligned(8))),extra[8] __attribute__((aligned(8)));
 H core=GetModuleHandleW(L("coredll.dll")),h;U32 got=0,tail=0;int ok,i,count;
 int(*readfile)(H,void*,U32,U32*,void*)=(void*)oemexport(core,L("ReadFile"));
 (void)unused;bt_saved_result_count=0;
 if(!readfile)return 1;
 h=CreateFileW(L("\\DiskA3\\Bluetooth\\bt_backup.dat"),0x80000000u,3,0,3,0x80,0);
 if(h==(H)0xffffffffu)return 2;
 ok=readfile(h,data,760,&got,0)&&got==760;
 if(ok)ok=readfile(h,extra,1,&tail,0)&&tail==0;
 if(!CloseHandle(h))ok=0;
 if(!ok)return 3;
 count=data[0x2f4];if(count>5)return 4;
 for(i=0;i<count;i++)if(!bluetooth_saved_name(bt_saved_names[i],data+i*92+0x17)){
  return 5;
 }
 bt_saved_result_count=count;return 0;
}
static void bluetooth_menu_poll(void){U32 result=259;
 bluetooth_owner_poll();
 if(bt_menu_open){bluetooth_owner_probe();if(bt_menu_page==1&&!bt_owner_thread&&bt_owner_available&&GetTickCount()-bt_owner_snapshot_at>=2000u)bluetooth_owner_phones_refresh();}
 if(!bt_saved_thread||!bt_saved_exitcode)return;
 /* A completed thread is the publication boundary for the parsed rows.
  * Never wait or terminate a thread blocked in a filesystem driver. */
 if(!bt_saved_exitcode(bt_saved_thread,&result)||result==259){
  if(!bt_saved_slow&&GetTickCount()-bt_saved_started>=2500u){
   bt_saved_slow=1;bt_saved_status=L("Phone list read is slow; other controls remain available.");
   logline(L("BT saved phones: background read still pending; no UI wait or duplicate worker."));
  }return;
 }
 CloseHandle(bt_saved_thread);bt_saved_thread=0;
 if(result==0){bt_saved_count=bt_saved_result_count;bt_saved_status=bt_saved_count?L("Saved pairing history; current connection is separate."):L("No saved phones in the factory backup.");}
 else bt_saved_status=result==2?L("Saved phone list missing or busy."):result==4?L("Saved phone count invalid."):result==5?L("Saved phone names malformed."):L("Saved phone file unreadable or wrong size.");
 logline(result?L("BT saved phones: background read failed; file left untouched."):L("BT saved phones: read-only list refreshed; no connection inferred or file write."));
}
static void bluetooth_saved_refresh(void){H core;H(*create)(void*,U32,U32(*)(void*),void*,U32,U32*);
 bluetooth_menu_poll();if(bt_saved_thread)return;
 bt_saved_count=0;bt_saved_result_count=0;bt_saved_slow=0;
 core=GetModuleHandleW(L("coredll.dll"));create=(void*)oemexport(core,L("CreateThread"));
 bt_saved_exitcode=(void*)oemexport(core,L("GetExitCodeThread"));
 if(!create||!bt_saved_exitcode){bt_saved_status=L("Saved phone background reader unavailable.");logline(L("BT saved phones: thread APIs unavailable; no synchronous read attempted."));return;}
 bt_saved_status=L("Reading saved phones...");bt_saved_started=GetTickCount();
 bt_saved_thread=create(0,0,bluetooth_saved_worker,0,0,0);
 if(!bt_saved_thread){bt_saved_status=L("Saved phone background reader could not start.");logline(L("BT saved phones: worker launch failed; no synchronous read attempted."));}
}
static void bluetooth_menu_button(H dc,const W*text,int x,int y,int width,int enabled){
 shape(dc,1,x,y,width,38,22,enabled?rgb(216,243,249):rgb(225,231,225),rgb(72,117,171),2);
 label(dc,text,x+3,y+1,width-6,36,18,enabled?rgb(29,61,99):rgb(105,121,131),0);
}
static void bluetooth_menu_show(void){
 bt_menu_open=1;bt_menu_page=0;selected=3;bluetooth_poll();
 if(!bt_owner_thread)bluetooth_owner_start(AB_PING);
 logline(L("Homebrew Bluetooth music menu opened; OEM connection/source state only."));
}
static void bluetooth_menu_draw(H dc){W text[180],*out;int idle;
 if(!bt_menu_open)return;idle=bluetooth_route_idle();
 shape(dc,1,214,82,582,331,30,rgb(110,160,197),rgb(110,160,197),1);
 shape(dc,1,218,78,574,331,30,rgb(255,253,230),rgb(72,117,171),3);
 label(dc,L("Bluetooth"),232,83,425,29,24,rgb(29,61,99),0);
 bluetooth_menu_button(dc,L("Back"),696,84,84,1);
 bluetooth_menu_button(dc,L("Music"),232,124,170,bt_menu_page!=0);
 bluetooth_menu_button(dc,L("Phones"),417,124,170,bt_menu_page!=1);
 bluetooth_menu_button(dc,L("Details"),602,124,178,bt_menu_page!=2);
 if(bt_menu_page==0){
  label(dc,bluetooth_connection_text(),231,170,548,28,20,rgb(29,61,99),0);
  label(dc,bluetooth_source_active()?L("Audio source: Bluetooth"):bt_route_pending?L("Audio source: waiting for Hyundai"):L("Audio source: Bluetooth not active"),231,201,548,24,17,rgb(72,117,171),0);
  label(dc,bluetooth_song_text(),231,231,548,25,16,rgb(72,117,171),0);
  bluetooth_menu_button(dc,L("Previous"),232,266,170,bluetooth_source_active()&&idle);
  bluetooth_menu_button(dc,L("Next"),417,266,170,bluetooth_source_active()&&idle);
  bluetooth_menu_button(dc,L("Use Bluetooth"),602,266,178,bluetooth_route_available()&&idle&&!bt_route_pending);
  bluetooth_menu_button(dc,L("Play"),232,310,170,bt_owner_available&&!bt_owner_thread&&idle&&bluetooth_source_active());
  bluetooth_menu_button(dc,L("Pause"),417,310,170,bt_owner_available&&!bt_owner_thread&&idle&&bluetooth_source_active());
  if(bt_owner_available)bluetooth_menu_button(dc,L("Stop"),602,310,178,!bt_owner_thread&&idle&&bluetooth_source_active());
  else label(dc,L("Adapter unavailable"),602,313,178,34,15,rgb(72,117,171),0);
  label(dc,bluetooth_request_text(),231,354,548,43,16,rgb(29,61,99),0);
 }else if(bt_menu_page==1){int i;
  if(bt_owner_available){
   bluetooth_menu_button(dc,L("Add phone"),232,168,170,!bt_owner_thread&&idle&&bt_owner_connection!=1&&bt_owner_count<5);
   bluetooth_menu_button(dc,L("Cancel pairing"),417,168,170,!bt_owner_thread&&idle&&bt_owner_pairing);
   bluetooth_menu_button(dc,L("Refresh"),658,168,122,!bt_owner_thread);
   if(bt_owner_snapshot_ready)for(i=0;i<bt_owner_count;i++){
    shape(dc,1,234,211+i*25,542,24,12,rgb(227,255,251),rgb(72,117,171),1);
    label(dc,bt_owner_names[i],242,211+i*25,400,24,17,rgb(29,61,99),0);
    label(dc,bt_owner_connection==1&&bt_owner_selected==i?L("Connected"):L("Connect"),653,211+i*25,120,24,16,rgb(29,61,99),0);
   }
   label(dc,bt_owner_thread?L("Reading / requesting phone state..."):!bt_owner_snapshot_ready?L("Live phone list unavailable; tap Refresh."):bt_owner_pairing?L("Pairing requested: select AZERA when it appears."):bt_owner_connection==1?L("Factory reports a connected phone."):L("Choose a saved phone, or Add phone."),231,339,548,27,15,rgb(72,117,171),0);
   if(bt_owner_snapshot_ready&&bt_owner_pairing&&bt_owner_has_pin){
    U32 pin=bt_owner_pin;out=controller_copy(text,L("Pairing PIN: "));out[0]=(W)('0'+pin/1000);out[1]=(W)('0'+pin/100%10);out[2]=(W)('0'+pin/10%10);out[3]=(W)('0'+pin%10);out[4]=0;
    label(dc,text,231,370,548,30,17,rgb(29,61,99),0);
   }else label(dc,bluetooth_request_text(),231,370,548,30,15,rgb(29,61,99),0);
  }else{
  label(dc,L("Saved phones"),231,169,408,30,21,rgb(29,61,99),0);
  bluetooth_menu_button(dc,L("Refresh"),658,168,122,1);
  for(i=0;i<bt_saved_count;i++){shape(dc,1,234,211+i*25,542,24,12,rgb(227,255,251),rgb(72,117,171),1);label(dc,bt_saved_names[i],242,211+i*25,526,24,17,rgb(29,61,99),0);}
  label(dc,bt_saved_status,231,339,548,27,15,rgb(72,117,171),0);
  label(dc,L("Pairing / choosing a phone still require Hyundai."),231,374,548,25,17,rgb(29,61,99),0);
  }
 }else{
  out=controller_copy(text,L("Module: "));controller_copy(out,bt_module_status==1?L("available"):bt_music_status==1?L("music connected; module flag not reported"):bt_module_status==0?L("not reported"):L("unknown"));
  label(dc,text,231,171,548,25,18,rgb(29,61,99),0);
  out=controller_copy(text,L("OEM music state: "));out=controller_signed_number(out,bt_music_status);out=controller_copy(out,L("    Audio authority: "));controller_signed_number(out,bt_sound_authority);
  label(dc,text,231,207,548,25,18,rgb(29,61,99),0);
  label(dc,idle?L("Factory call / voice state: idle"):L("Factory call / voice state: busy or unknown"),231,243,548,25,18,rgb(29,61,99),0);
  label(dc,L("Song title / artist and play state: unavailable"),231,279,548,25,17,rgb(72,117,171),0);
  bluetooth_menu_button(dc,L("Save BT report"),232,313,240,1);
  label(dc,L("Logs continue after Return"),480,315,300,32,16,rgb(72,117,171),0);
  label(dc,L("Car audio confirmation is still required."),231,355,548,30,17,rgb(72,117,171),0);
 }
}
static int bluetooth_menu_tap(int x,int y){
 if(!bt_menu_open)return 0;
 if(x<218||x>=792||y<78||y>=409)return 0;
 if(x>=696&&y>=84&&y<122){bt_menu_open=0;logline(L("Bluetooth menu Back; audio routing preserved."));return 1;}
 if(y>=124&&y<162){if(x>=232&&x<402)bt_menu_page=0;else if(x>=417&&x<587){bt_menu_page=1;if(bt_owner_available)bluetooth_owner_phones_refresh();else bluetooth_saved_refresh();}else if(x>=602&&x<780)bt_menu_page=2;return 1;}
 if(bt_menu_page==1&&bt_owner_available){
  if(y>=168&&y<206){if(x>=658&&x<780)bluetooth_owner_phones_refresh();else if(x>=232&&x<402&&bt_owner_snapshot_ready&&bt_owner_connection!=1&&bt_owner_count<5&&!bt_owner_pairing)bluetooth_owner_manage(AB_DISCOVERABLE,0);else if(x>=417&&x<587&&bt_owner_snapshot_ready&&bt_owner_pairing)bluetooth_owner_manage(AB_CANCEL_DISCOVERABLE,0);return 1;}
  if(x>=650&&x<780&&y>=211&&y<336){int i=(y-211)/25;
   if(bt_owner_snapshot_ready&&i<bt_owner_count)bluetooth_owner_manage(AB_CONNECT_SAVED,(bt_owner_id[i]<<3)|(U32)i);
   return 1;
  }
 }
 if(bt_menu_page==1&&x>=658&&x<780&&y>=168&&y<206){bluetooth_saved_refresh();return 1;}
 if(bt_menu_page==2&&x>=232&&x<472&&y>=313&&y<351){bt_diag_mark_report();return 1;}
 if(bt_menu_page==0&&y>=310&&y<348){
  bluetooth_poll();
  if(x>=232&&x<402)bluetooth_owner_play(0);
  else if(x>=417&&x<587)bluetooth_owner_play(1);
  else if(x>=602&&x<780&&bt_owner_available&&!bt_owner_thread&&bluetooth_source_active()&&bluetooth_route_idle()){bt_owner_argument=0;bluetooth_owner_start(AB_STOP);}
  controller_status=bluetooth_request_text();notice_until=GetTickCount()+3800;return 1;
 }
 if(bt_menu_page==0&&y>=266&&y<304){
  bluetooth_poll();
  if(x>=602&&x<780)bluetooth_select_source();
  else if((x>=232&&x<402)||(x>=417&&x<587)){
   if(bluetooth_route_idle()){if(x<402)bluetooth_previous();else bluetooth_next();}
   else bt_request_status=L("Bluetooth control held: voice/call status busy or unavailable.");
  }
  controller_status=bluetooth_request_text();notice_until=GetTickCount()+3800;logline(controller_status);
 }
 return 1;
}

static void scene(H dc){int i,phase=(frame/3)&15;
 if(reply_active&&(U32)(GetTickCount()-reply_started)>=(reply_listening?10000u:3800u))reply_active=reply_listening=0;
 if(!backdrop.dc&&cache_create(&backdrop,dc,800,480)){glyph_init(dc);for(i=0;i<16;i++){meshbrush[i]=CreateSolidBrush(rgb(colors[i][0],colors[i][1],colors[i][2]));meshpen[i]=CreatePen(0,1,rgb(colors[i][0],colors[i][1],colors[i][2]));}}
 if(backdrop.dc){if(cached_selection!=selected){scenery(backdrop.dc);cached_selection=selected;}BitBlt(dc,0,0,800,480,backdrop.dc,0,0,0x00cc0020);}else scenery(dc);
 if(!cloudstrip.dc&&backdrop.dc&&cache_create(&cloudstrip,dc,240,100)){BitBlt(cloudstrip.dc,0,0,240,100,backdrop.dc,300,338,0x00cc0020);cloud(cloudstrip.dc,5,15,46,rgb(239,248,246));}
 if(cloudstrip.dc){BitBlt(dc,640+wobble(frame/8,4),338,240,100,cloudstrip.dc,0,0,0x00cc0020);BitBlt(dc,198+wobble(frame/8,8),338,200,100,cloudstrip.dc,0,0,0x00cc0020);}
 glyph_init(dc);if(!reply_active)for(i=0;i<glyph_count;i++){int x=218+(578-glyph_count*glyph_width)/2+i*glyph_width,y=91+wobble(frame+i*3,5);CACHE*c=&glyph[i];if(c->dc)BitBlt(dc,x,y,glyph_width,128,c->dc,0,0,0x00cc0020);}
 /* Cache only the 240x220 character viewport, restoring its original sky.
  * Warm each of 16 poses once; steady state does no Polygon or DrawText. */
 if(!(rendered_poses&(1u<<phase))&&meshbrush[0]&&cache_create(&pose[phase],dc,240,220)){
  BitBlt(pose[phase].dc,0,0,240,220,backdrop.dc,392,218,0x00cc0020);
  {int gx=gaze_x,gy=gaze_y,bb=beat_bob;gaze_x=gaze_y=beat_bob=0;
  shape(pose[phase].dc,2,72,184,105,13,0,rgb(159,191,193),rgb(159,191,193),1);kk_mesh(pose[phase].dc,phase);rendered_poses|=1u<<phase;gaze_x=gx;gaze_y=gy;beat_bob=bb;}
 }
 if(gaze_x||gaze_y||beat_bob){
  if((gaze_pose.dc||cache_create(&gaze_pose,dc,240,220))&&backdrop.dc){
   BitBlt(gaze_pose.dc,0,0,240,220,backdrop.dc,392,218,0x00cc0020);
   shape(gaze_pose.dc,2,72,184,105,13,0,rgb(159,191,193),rgb(159,191,193),1);kk_mesh(gaze_pose.dc,phase);
   BitBlt(dc,392,218,240,220,gaze_pose.dc,0,0,0x00cc0020);
  }else if(pose[phase].dc)BitBlt(dc,392,218,240,220,pose[phase].dc,0,0,0x00cc0020);
 }else if(pose[phase].dc)BitBlt(dc,392,218,240,220,pose[phase].dc,0,0,0x00cc0020);
 shape(dc,1,218,18,380,28,20,rgb(227,255,251),rgb(72,117,171),1);label(dc,bluetooth_connection_text(),225,18,366,28,14,rgb(29,61,99),0);
 shape(dc,1,610,18,186,28,20,rgb(216,243,249),rgb(72,117,171),1);label(dc,L("Wi-Fi check"),610,18,186,28,18,rgb(29,61,99),0);
 shape(dc,1,218,50,578,28,20,rgb(227,255,251),rgb(72,117,171),1);label(dc,(notice_until&&(int)(notice_until-GetTickCount())>0)?controller_status:controller_source_text(),225,50,564,28,18,rgb(29,61,99),0);
 /* Station frequency is now the animated title above KK. */
 control_icon(dc,218,286,0,bluetooth_source_active());control_icon(dc,632,286,1,bluetooth_source_active());
 control_icon(dc,218,372,2,0);control_icon(dc,632,372,3,0);
 label(dc,controller_volume_text(),384,424,224,28,16,rgb(29,61,99),0);
 label(dc,beat_available()?L("Mic rhythm"):L("Mic rhythm: waiting"),30,388,174,28,14,rgb(29,61,99),0);
 label(dc,L("Fuel: no data"),30,416,174,24,14,rgb(29,61,99),0);
 shape(dc,1,610,418,180,34,26,rgb(216,243,249),rgb(72,117,171),1);
#ifdef AZERA_STANDALONE
 label(dc,L("Close"),610,418,180,34,20,rgb(29,61,99),0);
#else
 label(dc,L("Return to Hyundai"),610,418,180,34,18,rgb(29,61,99),0);
#endif
 if(!reply_active)bluetooth_menu_draw(dc);reply_bubble(dc);ripple(dc);
}
static void release_cache(void){int i;PlaySoundW(0,0,0);cache_free(&gaze_pose);cache_free(&cloudstrip);cache_free(&backdrop);for(i=0;i<32;i++)cache_free(&glyph[i]);glyph_title[0]=0;glyph_count=0;for(i=0;i<16;i++){cache_free(&pose[i]);if(meshbrush[i])DeleteObject(meshbrush[i]);if(meshpen[i])DeleteObject(meshpen[i]);meshbrush[i]=meshpen[i]=0;}rendered_poses=0;cached_selection=-2;}
static void release_surface(void){release_cache();if(surface){SelectObject(surface,oldbitmap);if(bitmap)DeleteObject(bitmap);DeleteDC(surface);}surface=0;bitmap=0;oldbitmap=0;}
#include "status-refresh.c"
static int appproc(H h,U32 m,U32 w,U32 l){
 if(m==0x14)return 1;
 if(m==0x8053){status_update();InvalidateRect(h,0,0);return 0;}
 if(m==0x113&&w==7){earcon_update(GetTickCount());beat_update(GetTickCount());voice_poll(GetTickCount(),beat_available());beat_bob=beat_available()?beat_level()/2:0;gaze_update();homebrew_foreground_sync();if(GetTickCount()-status_polled>=120)status_update();frame=(GetTickCount()-started)/40;InvalidateRect(h,0,0);return 0;}
 if(m==0x202){int x=(int)(l&65535),y=(int)(l>>16),i;W trace[100],*out=controller_copy(trace,L("BTDIAG tap x="));out=controller_number(out,x);out=controller_copy(out,L(" y="));out=controller_number(out,y);out=controller_copy(out,L(" menu="));out=controller_signed_number(out,bt_menu_open?bt_menu_page:-1);controller_copy(out,L(" (screen tap only)"));logline(trace);tap_feedback(x,y);
 if(x>=30&&x<204&&y>=416&&y<440){fuel_debug();InvalidateRect(h,0,0);return 0;}
 if(reply_accepts_tap()&&x>=230&&x<776&&y>=167&&y<226){int col=(x-230)/185,row=(y-167)/31;if(col<3&&row<2&&(x-230)%185<176&&(y-167)%31<28){voice_execute_command((U32)(row*3+col+1));InvalidateRect(h,0,0);return 0;}}
 if(!reply_active&&bluetooth_menu_tap(x,y)){look_at(x,y);selection_sound(bt_menu_page);InvalidateRect(h,0,0);return 0;}
 if(x>=218&&x<598&&y>=18&&y<46){bluetooth_menu_show();InvalidateRect(h,0,0);return 0;}
 if(x>=435&&x<588&&y>=228&&y<370){logline(L("KK reply: manual preview; not a recognized wake event."));kk_wake_reply(0);InvalidateRect(h,0,0);return 0;}
 if(x>=610&&x<790&&y>=418&&y<452){logline(L("Homebrew close: Return tapped."));DestroyWindow(h);return 0;}
 if(x>=610&&x<796&&y>=18&&y<46){notice_until=GetTickCount()+1800;look_at(x,y);selection_sound(4);wifi_launch();InvalidateRect(h,0,0);return 0;}
 if((x>=218&&x<382)||(x>=632&&x<796)){
  if(y>=286&&y<350){light_control(x>=632?1:0);notice_until=GetTickCount()+1800;look_at(x,y);selection_sound(x>=632?3:2);bluetooth_poll();if(bluetooth_source_active()){if(x>=632)bluetooth_next();else bluetooth_previous();controller_status=bluetooth_request_text();}else controller_action(x>=632?3:2);InvalidateRect(h,0,0);return 0;}
  if(y>=372&&y<414){light_control(x>=632?3:2);notice_until=GetTickCount()+1800;look_at(x,y);selection_sound(x>=632?1:0);controller_action(x>=632?7:6);InvalidateRect(h,0,0);return 0;}
 }
 if(x>=36&&x<196){for(i=0;i<4;i++)if(y>=40+i*82&&y<104+i*82){
#ifdef AZERA_STANDALONE
 selected=i;
#endif
 notice_until=GetTickCount()+1800;look_at(x,y);selection_sound(i);if(i==3){bluetooth_menu_show();bluetooth_select_source();controller_status=bluetooth_request_text();}else{bt_menu_open=0;controller_source(i);}break;}}
 InvalidateRect(h,0,0);return 0;}
 if(m==0x100){notice_until=GetTickCount()+1800;if(w==38||w==40){selected=(selected+(w==38?3:1)+4)%4;look_at(116,72+selected*82);selection_sound(selected);}
 else if(w==13||w==32){if(selected>=0){look_at(116,72+selected*82);selection_sound(selected);if(selected==3){bluetooth_menu_show();bluetooth_select_source();controller_status=bluetooth_request_text();}else{bt_menu_open=0;controller_source(selected);}}}
 else if(w==37||w==39){light_control(w==37?0:1);look_at(w==37?300:714,318);selection_sound(w==37?2:3);bluetooth_poll();if(bluetooth_source_active()){if(w==37)bluetooth_previous();else bluetooth_next();controller_status=bluetooth_request_text();}else controller_action(w==37?2:3);}
 else if(w==27){if(bt_menu_open){bt_menu_open=0;InvalidateRect(h,0,0);return 0;}logline(L("Homebrew close: Escape pressed."));DestroyWindow(h);return 0;}InvalidateRect(h,0,0);return 0;}
 if(m==0xf){unsigned char ps[64] __attribute__((aligned(8)))={0};H dc=BeginPaint(h,ps);if(dc){if(!surface){surface=CreateCompatibleDC(dc);if(surface){bitmap=CreateCompatibleBitmap(dc,800,480);if(bitmap)oldbitmap=SelectObject(surface,bitmap);else release_surface();}}
  scene(surface?surface:dc);if(surface)BitBlt(dc,0,0,800,480,surface,0,0,0x00cc0020);EndPaint(h,ps);if(frame<3)logline(L("Azera native sky paint complete."));}return 0;}
 if(m==0x10){logline(L("Homebrew close: WM_CLOSE from window system."));DestroyWindow(h);return 0;}
 if(m==6){logline(w?L("Homebrew window activated."):L("Homebrew window deactivated; OEM foreground changed."));}
 if(m==2){logline(L("Homebrew window destroyed; private voice/mic closing."));if(timer)KillTimer(h,timer);timer=0;bluetooth_route_close();voice_close();earcon_close();beat_close();release_surface();app=0;
#ifndef AZERA_STANDALONE
  if(button&&IsWindow(button))ShowWindow(button,5);
#endif
  return 0;}
 return DefWindowProcW(h,m,w,l);
}
static void openapp(void){H owner=parent;if(app&&IsWindow(app)){SetWindowPos(app,(H)0,0,0,0,0,0x43);return;}
 fuel_debug();logline(L("Voice detection enabled: private listener starts only with Homebrew; exact wake and armed commands only."));
 bt_menu_open=bt_menu_page=0;controller_init();controller_default_started=0;controller_poll();bluetooth_init();bluetooth_poll();bt_diag_start();frame=0;notice_until=0;control_lit_until[0]=control_lit_until[1]=control_lit_until[2]=control_lit_until[3]=0;gaze_x=gaze_y=beat_bob=0;tap_active=reply_active=0;gaze_clock=GetTickCount();status_polled=gaze_clock;status_queued=status_events=0;started=GetTickCount();selected=controller_band==0x71?0:1;
#ifndef AZERA_STANDALONE
 selected=bt_menu_open?3:controller_active_source;if(!bt_menu_open&&selected==3&&!bluetooth_source_active())selected=-1;
#endif
#ifndef AZERA_STANDALONE
 /* Keep the overlay under Media's own window tree as OEM source shots change.
    Never attach to Desktop or a different process, and do not become topmost. */
 {U32 pid=0,other=0,n;H next;RECT r;GetWindowThreadProcessId(parent,&pid);
  for(n=0;pid&&n<16;n++){next=GetParent(owner);if(!next)break;other=0;GetWindowThreadProcessId(next,&other);if(other!=pid||!GetClientRect(next,&r)||r.right-r.left<800||r.bottom-r.top<480)break;owner=next;}
 }
#endif
#ifndef AZERA_STANDALONE
 {H core=GetModuleHandleW(L("osapi.dll"));H(*getframe)(void);RECT r;U32 pid=0;GetWindowThreadProcessId(parent,&pid);
  if(core){getframe=(void*)GetProcAddressW(core,L("osGetMainFrameWnd"));if(getframe){H main=getframe();if(usable(main,&r,pid)&&r.right-r.left>=800&&r.bottom-r.top>=480){owner=main;logline(L("Homebrew popup uses verified media main-frame owner."));}}}
 }
#endif
 app=CreateWindowExW(0,L("AzeraMenuAppWindow"),L("Azera Homebrew Radio v8"),0x90000000,0,0,800,480,0,0,instance,0);if(!app)return;
#ifndef AZERA_STANDALONE
 if(button&&IsWindow(button))ShowWindow(button,0);
#endif
 controller_start_default();audio_probe();earcon_init();
#ifndef AZERA_STANDALONE
 beat_init();voice_open();
#endif
 timer=SetTimer(app,7,40,0);logline(L("Homebrew radio v10 opened. OEM requests report submission, not playback."));if(!timer)logline(L("ERROR creating animation timer; static UI remains."));InvalidateRect(app,0,0);
}

/* Optional separately installed CE desktop launcher. OEM MatMessage has one
 * callback slot, so this button coexists inside our homebrew bridge; the
 * launcher and its installer remain independent in DiskA3/CeAccess. */
static int buttonproc(H,U32,U32,U32);
static const W *ce_path=L("\\DiskA3\\CeAccess\\AzeraDesktop.exe");
static H ce_process;
static U32 ce_checked;
typedef U32 (*CEWAIT)(H,U32);
static W *ce_number(W *out,U32 value){W tmp[10];U32 n=0;
 do{tmp[n++]=(W)('0'+value%10);value/=10;}while(value);
 while(n)*out++=tmp[--n];*out=0;return out;}
static void ce_close_process(void){if(ce_process){CloseHandle(ce_process);ce_process=0;}}
static void ce_launch(void){
 U32 pid=0,pi[4]={0,0,0,0};W args[32],*out;CEWAIT wait;
 if(!parent||!IsWindow(parent)||!GetWindowThreadProcessId(parent,&pid)||!pid){
  logline(L("CE Desktop: invalid OEM owner; not launched."));return;
 }
 wait=(CEWAIT)oemexport(GetModuleHandleW(L("coredll.dll")),L("WaitForSingleObject"));
 if(ce_process){
  if(!wait||wait(ce_process,0)!=0){logline(L("CE Desktop: launcher already running; use its Return to Hyundai button."));return;}
  ce_close_process();
 }
 if(GetFileAttributesW(ce_path)==0xffffffffu){logline(L("CE Desktop: separate launcher is not installed."));return;}
 out=controller_copy(args,L("--owner "));out=ce_number(out,(U32)parent);*out++=' ';
 ce_number(out,pid);
 if(!CreateProcessW(ce_path,args,0,0,0,0,0,0,0,pi)){
  logline(L("CE Desktop: CreateProcess failed; OEM window unchanged by this button."));return;
 }
 ce_process=(H)pi[0];if(pi[1])CloseHandle((H)pi[1]);
 logline(L("CE Desktop: launcher submitted with validated OEM owner HWND/PID; desktop visibility not yet confirmed."));
}
static void ce_sync(int width){
 U32 now=GetTickCount();int installed;
 if(ce_checked&&(U32)(now-ce_checked)<2000)return;ce_checked=now;
 installed=GetFileAttributesW(ce_path)!=0xffffffffu;
 if(!installed){if(ce_button&&IsWindow(ce_button))DestroyWindow(ce_button);ce_button=0;return;}
 if(ce_button&&IsWindow(ce_button))return;
 ce_button=CreateWindowExW(0,L("AzeraMenuAppButton"),L("CE Desktop"),0x50810000,
  width-388,12,128,48,parent,0,instance,0);
 logline(ce_button?L("CE Desktop: optional header button created."):L("CE Desktop: header button creation failed."));
}

static int buttonproc(H h,U32 m,U32 w,U32 l){
 if(m==0x202){if(h==ce_button)ce_launch();else openapp();return 0;}
 if(m==0x100&&(w==13||w==32)){if(h==ce_button)ce_launch();else openapp();return 0;}
 if(m==0xf){unsigned char ps[64] __attribute__((aligned(8)))={0};RECT r;H dc=BeginPaint(h,ps);if(dc){GetClientRect(h,&r);
  shape(dc,1,0,0,r.right,r.bottom,10,rgb(1,13,27),rgb(0,175,246),2);
  shape(dc,1,3,3,r.right-6,r.bottom-6,8,rgb(1,13,27),rgb(24,72,109),1);
  {FONT f={0};H face,old;const W*name=L("HDBa1");int i;f.height=h==ce_button?-20:-26;f.weight=400;f.quality=4;for(i=0;name[i]&&i<31;i++)f.face[i]=name[i];face=CreateFontIndirectW(&f);old=face?SelectObject(dc,face):0;SetBkMode(dc,1);SetTextColor(dc,rgb(229,229,244));DrawTextW(dc,h==ce_button?L("CE Desktop"):L("Homebrew"),-1,&r,0x25);if(face){SelectObject(dc,old);DeleteObject(face);}}
  EndPaint(h,ps);}return 0;}
 if(m==2){if(h==ce_button)ce_button=0;else button=0;return 0;}return DefWindowProcW(h,m,w,l);
}
__attribute__((used)) U32 DllEntry(H h,U32 why,void*reserved){(void)reserved;if(why==1)instance=h;if(why==0){voice_close();ce_close_process();earcon_close();beat_close();}if(why==0)runtime_log_detach();return 1;}
__attribute__((used)) int MatM_WndProc(const MSG *message){RECT r;WC c={0};
 if(message){U32 now=GetTickCount();controller_observe(message->msg,message->lp);if(message->msg==0xb003||message->msg==0x4a)status_update_schedule();bluetooth_route_observe(message->msg,message->lp);earcon_observe(message->msg,message->lp);earcon_update(now);if(!app)beat_cleanup(now);}if(app&&IsWindow(app)&&message){H front=GetForegroundWindow();U32 pid=0,other=0;RECT r;GetWindowThreadProcessId(app,&pid);GetWindowThreadProcessId(front,&other);
  if(front!=app&&pid&&other==pid&&entryshot(front,&r,pid)){logline(L("OEM radio/sound/clock shot foreground: restoring open Homebrew popup."));SetWindowPos(app,(H)0,0,0,0,0,0x43);}
 }if(!message||disabled||creating||(app&&IsWindow(app)))return 0;
 if(!triedlog){triedlog=1;startlog();}
 {H candidate=menuframe(message,&r);if(!candidate)return 0;
  if(button&&IsWindow(button)&&candidate==parent){ce_sync(r.right);return 0;}
  if(ce_button&&IsWindow(ce_button))DestroyWindow(ce_button);ce_button=0;if(button&&IsWindow(button))DestroyWindow(button);button=0;parent=candidate;}
 creating=1;
 logline(L("OEM main frame exists and has sufficient size."));
 if(!registered){c.instance=instance;c.brush=(H)16;c.name=L("AzeraMenuAppButton");c.proc=(void*)buttonproc;
  if(!RegisterClassW(&c)){logline(L("ERROR registering menu button class."));disabled=1;creating=0;return 0;}
  c.brush=(H)6;c.name=L("AzeraMenuAppWindow");c.proc=(void*)appproc;
  if(!RegisterClassW(&c)){logline(L("ERROR registering app class."));disabled=1;creating=0;return 0;}registered=1;}
 button=CreateWindowExW(0,L("AzeraMenuAppButton"),L("Homebrew"),0x50810000,r.right-248,12,148,48,parent,0,instance,0);
 if(!button){disabled=1;logline(L("ERROR creating Homebrew button."));}else logline(L("BUTTON child window created on OEM main frame."));ce_sync(r.right);creating=0;return 0;
}

extern int GetMessageW(MSG*,H,U32,U32);
extern int TranslateMessage(const MSG*);
extern int DispatchMessageW(const MSG*);
extern void PostQuitMessage(int);
extern void ExitThread(U32);
extern U32 GetModuleFileNameW(H,W*,U32);
extern int PostMessageW(H,U32,U32,U32);
static U32 selftest,step,testfailed;
static int standaloneproc(H h,U32 m,U32 w,U32 l){
 if(selftest&&m==0x113&&w==99){
  if(step){
   if(selected!=(int)step-1){testfailed=1;logline(L("Azera native CE selftest FAIL highlight."));}
   else logline(L("Azera native CE selftest PASS highlight."));
  }
  if(step<5){PostMessageW(h,0x202,0,116|((72+step*82)<<16));step++;}
  else {
   KillTimer(h,99);
   if(!frame){testfailed=1;logline(L("Azera native CE selftest FAIL animation."));}
   else logline(L("Azera native CE selftest PASS animation."));
   PostMessageW(h,0x202,0,700|(450<<16));
  }
  return 0;
 }
 int result=appproc(h,m,w,l);
 if(m==2){
  if(selftest){KillTimer(h,99);if(timer||surface||bitmap||app){testfailed=1;logline(L("Azera native CE selftest FAIL cleanup."));}
   else logline(L("Azera native CE selftest PASS close and GDI cleanup."));}
  PostQuitMessage(0);
 }
 return result;
}
__attribute__((used)) void CollectorEntry(void){
 WC c={0};MSG m;int code;W path[260]={0};U32 n,i;
 n=GetModuleFileNameW(0,path,260);
 if(n>=20&&n<260){const W*suffix=L("AzeraSkyMenuTest.exe");U32 size=20;selftest=1;
  for(i=0;i<size;i++)if(path[n-size+i]!=suffix[i])selftest=0;}
 instance=GetModuleHandleW(0);c.instance=instance;c.brush=(H)6;
 c.name=L("AzeraMenuAppWindow");c.proc=(void*)standaloneproc;
 if(!RegisterClassW(&c)){ExitThread(1);return;}
 openapp();if(!app){ExitThread(1);return;}
 if(selftest){logline(L("Azera native CE selftest start."));if(!SetTimer(app,99,800,0))testfailed=1;}
 while((code=GetMessageW(&m,0,0,0))>0){TranslateMessage(&m);DispatchMessageW(&m);}
 if(app)DestroyWindow(app);
 if(selftest)logline(testfailed?L("Azera native CE selftest RESULT FAIL."):L("Azera native CE selftest RESULT PASS."));
 ExitThread(code<0||testfailed?1:0);
}
