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
extern int SetForegroundWindow(H);
extern H SetCapture(H);
extern H GetCapture(void);
extern int ReleaseCapture(void);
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
extern int SetViewportOrgEx(H,int,int,POINT*);
extern U32 GetTickCount(void);
extern int PlaySoundW(const W*,H,U32);
/* Verified exported C wrappers in the recovered OEM DLLs. Use existing
 * process state, never LoadLibrary or initialize duplicate controllers. */
extern int PostMessageW(H,U32,U32,U32);
static H gm_ui_findwindow(const W*a,const W*b){(void)a;(void)b;return 0;}
#define FindWindowW gm_ui_findwindow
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
#include "ui-sounds.c"
static void controller_observer_init(void);
static void controller_observer_apply(void);
#include "controller-client.c"

/* These getters read OEM caches maintained by the normal MICOM handlers.
 * A local source request does not change the reported source/frequency. */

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
/* ui/usb-music.c (included later via pages.c): the home SM / Radio / Decades sources. */
static int gm_usb_on(void);static int gm_usb_is_radio(void);static int gm_usb_is_decades(void);
static int gm_usb_is_scripted(void);static int gm_usb_scripted_playing(void);
static void gm_usb_play_pause(void);static void gm_decades_home_tap(void);
static const W*gm_usb_decades_home_freq(void);static U32 gm_usb_decades_logo_idx(void);
static int gm_decades_draw_logo_idx(H dc,U32 idx,int x,int y,int size);
static const W*gm_fm_home_title(void);static U32 gm_fm_home_logo_idx(void);
static int gm_fm_draw_icon(H dc,int idx,int x,int y,int size);
static const W *controller_source_text(void){
 if(gm_usb_is_decades())return gm_usb_decades_home_freq();
 if(gm_usb_is_radio())return L("Radio");   /* 2.0.17: internet radio on the home page */
 if(gm_usb_on())return L("SM");            /* Scripted Music on the home page */
 if(controller_active_source==0)return L("AM");
 if(controller_active_source==1){const W*fm_t=gm_fm_home_title();return fm_t?fm_t:L("FM");}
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

static void controller_send(COMMAND command,const W *submitted){
 if(command&&controller_transport()){command();controller_status=submitted;}else controller_status=L("Controller unavailable; request not sent.");logline(controller_status);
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
#ifdef AZERA_STANDALONE
static int bluetooth_standalone_connected(void);
static int bluetooth_standalone_idle(void);
static int bluetooth_standalone_available(void);
static void bluetooth_owner_transport(int);
/* The managed backend is the Bluetooth bridge GMarketBoot starts in place of the
 * factory btNeoP (install/bt-bridge.h). Its AzeraBtOwnerBridge1 endpoint exists
 * only in that bridge (the factory btNeoP has no ABH.dll), so a PING answered
 * with ABI v1 is the capability. Everything else still checks live owner state. */
static int bt_owner_available;
static int gm_ui_bt_control_ready(void){return bt_owner_available;}
#else
static int gm_ui_bt_control_ready(void){return 1;}
#endif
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
 bt_connection_status=L("Bluetooth adapter unavailable");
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
#ifdef AZERA_STANDALONE
 return bluetooth_standalone_connected();
#else
 /* OEM-confirmed music state only; phone pairing alone is insufficient for
  * transport. Unknown is unavailable. btNeo retains its D14/D17 and AVRCP
  * capability gates when a request arrives. */
 return bt_music_status==1;
#endif
}
static int bluetooth_source_active(void){
#ifdef AZERA_STANDALONE
 return bluetooth_connected()&&(gm_ui_snapshot.valid&GM_VALID_SOURCE)&&gm_ui_snapshot.source==GM_BT&&
  (U32)(GetTickCount()-gm_ui_snapshot.source_at)<=3000u;
#else
 /* HGAMedia's DEVID_BT notification sets authority32. USB/CD authority
  * values cannot highlight the Bluetooth button. Require a real sound cache
  * and the OEM music connection; never mark active merely after a click. */
 return bluetooth_connected()&&bt_sound_known&&bt_sound_authority==0x20;
#endif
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
#ifdef AZERA_STANDALONE
 bluetooth_owner_transport(next);return;
#else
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
#endif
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
#ifdef AZERA_STANDALONE
 return gm_ui_bt_control_ready()&&bluetooth_standalone_available();
#else
 /* Car logs show the factory music getter reporting connected (1) while
  * the separate module cache stays0. Either affirmative original getter
  * permits a source request; neither proves the audio route succeeded. */
 return bt_module_status==1||bt_music_status==1;
#endif
}
static int bluetooth_route_idle(void){
#ifdef AZERA_STANDALONE
 return bluetooth_standalone_idle();
#else
 /* lTMUGetReceiveBasicStatus is a call-type enum, not a received flag.
  * Use the actual call/voice getters and leave final arbitration to OEM. */
 return bt_basic_getter&&bt_basic_getter()==1&&
  bt_route_voice&&bt_route_voice()==0&&bt_route_call&&bt_route_call()==0;
#endif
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
#ifdef AZERA_STANDALONE
 /* Source arbitration is not supplied by the optional phone IPC endpoint. */
 bt_request_status=L("Bluetooth service not initialized; request not sent.");return;
#else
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
#endif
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
 U32 pi[4]={0,0,0,0};const W *path=L("\\DiskA3\\GMarket-v2\\AzeraWifiCheck.exe");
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
 logline(L("Microphone is for voice commands only; music sync requires internal playback PCM."));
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
 beat_started=1;beat_set_status(L("Voice microphone active; spectrum reads decoder PCM separately"));return 1;
failure:
 if(!beat_handle)beat_set_status(L("Ambient beat estimate: capture start failed"));return 0;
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
  voice_push(beat_samples[i],h->recorded/2); /* Voice input only; never music analysis. */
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

extern H OpenProcess(U32,int,U32);
extern int ReadProcessMemory(H,const void*,void*,U32,U32*);
#include "music-spectrum.c"
static U32 started;
static void fuel_debug(void){
 logline(L("Fuel diagnostics: source=none value=unknown; no native tank-level getter or linked OBD adapter."));
 logline(L("Fuel diagnostics: PID 2F support=untested request=not_sent; no vehicle polling configured."));
}

static U32 frame;static int selected=1;
static void gm_home_sync_selected(void){if(gm_usb_is_decades())selected=2;else if(gm_usb_is_scripted())selected=4;}
#define GM_SRC_PILL_X    36
#define GM_SRC_PILL_W    160
#define GM_SRC_PILL_Y0   22
#define GM_SRC_PILL_H    52
#define GM_SRC_PILL_STEP 60
static U32 notice_until,control_lit_until[4],status_polled;
static void light_control(int i){if(i>=0&&i<4)control_lit_until[i]=GetTickCount()+400;}
static int gaze_x,gaze_y,gaze_target_x,gaze_target_y;static U32 gaze_started,gaze_clock,tap_started;static int tap_x,tap_y,tap_active;
static int bounded(int v,int limit){return v < -limit ? -limit : v>limit?limit:v;}
#define GM_KK_POSES 48 /* cached head-nod poses per 1.8 s cycle (~37 ms apart) */
#define GM_CLOCK_X 646   /* home clock box (top right, over the sky) */
#define GM_CLOCK_Y 10
#define GM_CLOCK_W 144
#define GM_CLOCK_H 40
#define GM_KK_X 280 /* K.K. viewport left edge; his center is GM_KK_X+120 (screen center) */
static void look_at(int x,int y){gaze_target_x=bounded((x-(GM_KK_X+120))/3,142);gaze_target_y=bounded((y-276)/3,100);gaze_started=GetTickCount();gaze_clock=gaze_started;}
static void gaze_update(void){U32 now=GetTickCount(),dt=now-gaze_clock;int x,y;gaze_clock=now;if(dt>80)dt=80;
 x=(now-gaze_started<1600)?gaze_target_x:0;y=(now-gaze_started<1600)?gaze_target_y:0;
 gaze_x+=(x-gaze_x)*(int)dt/(130+(int)dt);gaze_y+=(y-gaze_y)*(int)dt/(130+(int)dt);
 if(now-gaze_started>=1600){if(gaze_x>-5&&gaze_x<5)gaze_x=0;if(gaze_y>-5&&gaze_y<5)gaze_y=0;}
 if(tap_active&&now-tap_started>=480)tap_active=0;
}
static void tap_feedback(int x,int y){tap_x=x;tap_y=y;tap_started=GetTickCount();tap_active=1;gm_ui_sound(GM_SFX_TICK);}
static H surface,bitmap,oldbitmap;static U32 timer;
static const int wave[32]={0,6,12,18,23,27,30,31,32,31,30,27,23,18,12,6,0,-6,-12,-18,-23,-27,-30,-31,-32,-31,-30,-27,-23,-18,-12,-6};
static int wobble(U32 phase,int amplitude){return wave[phase&31]*amplitude/32;}
/* Time-based wave with linear interpolation between table entries, so motion
 * stays smooth at any paint rate (no 40 ms or 320 ms steps). */
static int wobble_ms(U32 ms,U32 period,int amplitude){U32 pos=(ms%period)*8192u/period,i=pos>>8,f=pos&255;
 int v=wave[i&31]*(int)(256-f)+wave[(i+1)&31]*(int)f;return v*amplitude/8192;}
static U32 rgb(int r,int g,int b){return (U32)(r|(g<<8)|(b<<16));}
/* Brushes and pens are created once per colour (and pen width) and reused: on CE every
 * Create/DeleteObject pair is a GWES round trip, and shape() runs hundreds of times a frame. */
#define GM_GDI_CACHE 96
static H gm_cached_gdi(int pen,U32 color,int width){static H obj[2][GM_GDI_CACHE];static U32 key[2][GM_GDI_CACHE];static int used[2];U32 k=(color&0xffffffu)|((U32)(width&0x7f)<<24)|1u<<31;int i;
 for(i=0;i<used[pen];i++)if(key[pen][i]==k)return obj[pen][i];
 if(used[pen]<GM_GDI_CACHE){H o=pen?CreatePen(0,width,color):CreateSolidBrush(color);if(o){obj[pen][used[pen]]=o;key[pen][used[pen]]=k;used[pen]++;}return o;}
 return 0;}
static void shape(H dc,int kind,int x,int y,int w,int h,int radius,U32 color,U32 outline,int width){
 if(kind==0){RECT r={x,y,x+w,y+h};H b=gm_cached_gdi(0,color,0),t=0;if(!b)b=t=CreateSolidBrush(color);if(b){FillRect(dc,&r,b);if(t)DeleteObject(t);}return;}
 {H brush=gm_cached_gdi(0,color,0),pen=gm_cached_gdi(1,outline,width),tb=0,tp=0,ob,op;
  if(!brush)brush=tb=CreateSolidBrush(color);if(!pen)pen=tp=CreatePen(0,width,outline);   /* cache full: temporary objects */
  if(!brush||!pen){if(tb)DeleteObject(tb);if(tp)DeleteObject(tp);return;}
  ob=SelectObject(dc,brush);op=SelectObject(dc,pen);
  if(kind==1)RoundRect(dc,x,y,x+w,y+h,radius,radius);else Ellipse(dc,x,y,x+w,y+h);
  SelectObject(dc,op);SelectObject(dc,ob);if(tp)DeleteObject(tp);if(tb)DeleteObject(tb);}
}
static H font_face(int height,int weight,int hangul){FONT f={0};U32 i;const W *name=hangul?L("HDR"):L("Comic Sans MS");f.height=-height;f.weight=weight;f.quality=4;for(i=0;name[i]&&i<31;i++)f.face[i]=name[i];return CreateFontIndirectW(&f);}
static H font(int height,int weight){return font_face(height,weight,0);}
/* 2.0.16: Korean. Text with Hangul (jamo, compatibility jamo, syllables) is drawn
 * in the head unit's own HDR font (\Windows\hdr.ttf: all 11172 syllables plus
 * Latin), never left to the font mapper's choice for "Comic Sans MS". */
static int gm_text_hangul(const W*t,int n){int i;if(!t)return 0;
 for(i=0;(n<0||i<n)&&t[i];i++){W c=t[i];if((c>=0x1100&&c<0x1200)||(c>=0x3130&&c<0x3190)||(c>=0xac00&&c<=0xd7a3))return 1;}return 0;}
/* Fonts are created once per (size, weight, face) and kept: CreateFontIndirect + TrueType
 * setup on every label was the most expensive GDI pattern in the UI. */
static H font_cached_face(int height,int weight,int hangul){static H cache[40];static int key[40];static int used;int k=height|(weight<<8)|(hangul?1<<20:0),i;
 for(i=0;i<used;i++)if(key[i]==k)return cache[i];
 if(used<40){H f=font_face(height,weight,hangul);if(f){cache[used]=f;key[used]=k;used++;}return f;}
 return 0;}
static H font_cached(int height,int weight){return font_cached_face(height,weight,0);}
static H font_for(const W*text,int n,int height,int weight){return font_cached_face(height,weight,gm_text_hangul(text,n));}
static void label(H dc,const W *text,int x,int y,int w,int h,int size,U32 color,int bold){int hangul=gm_text_hangul(text,-1);H f=font_cached_face(size,bold?700:400,hangul),old;RECT r={x,y,x+w,y+h};int temp=0;
 if(!f){f=font_face(size,bold?700:400,hangul);temp=1;}if(!f)return;old=SelectObject(dc,f);SetBkMode(dc,1);SetTextColor(dc,color);DrawTextW(dc,text,-1,&r,0x25);SelectObject(dc,old);if(temp)DeleteObject(f);}
static int gm_action_caption(H,const W*,int,int,int,int,int);
static void gm_status_label(H,const W*,int,int,int,int,int,U32,int);
static void cloud(H dc,int x,int y,int size,U32 color){
 shape(dc,2,x,y+size/3,size*3,size,0,color,color,1);
 shape(dc,2,x+size/3,y,size*3/2,size*3/2,0,color,color,1);
 shape(dc,2,x+size*4/3,y+size/5,size*3/2,size*4/3,0,color,color,1);
}
static void sparkle(H dc,int x,int y,int radius,U32 color);
#include "kk-listen.c"
#include "kk-fx.c"
static void sparkle(H dc,int x,int y,int radius,U32 color){POINT p[8]={{x,y-radius},{x+2,y-2},{x+radius,y},{x+2,y+2},{x,y+radius},{x-2,y+2},{x-radius,y},{x-2,y-2}};H b=CreateSolidBrush(color),pen=CreatePen(0,1,color),ob,op;if(!b||!pen){if(b)DeleteObject(b);if(pen)DeleteObject(pen);return;}ob=SelectObject(dc,b);op=SelectObject(dc,pen);Polygon(dc,p,8);SelectObject(dc,op);SelectObject(dc,ob);DeleteObject(b);DeleteObject(pen);}

/* Integer-only native 3-D renderer. 16 pre-rendered 240x220 poses cost
 * 1.61 MiB at 16 bpp; no textures, floating point or graphics drivers needed.
 * Geometry is generated/projected here, rather than loading a flat GIF. */
typedef struct{int x,y,z;} V3;
typedef struct{POINT p[3];int depth,color;} TRI;
typedef struct{H dc,bm,old;} CACHE;
static CACHE backdrop,glyph[32],pose[GM_KK_POSES],cloudstrip;
static H meshbrush[16],meshpen[16];static TRI triangles[512];static int nt;
static int cached_selection=-2,head_part,head_sway,beat_bob,head_nod;static unsigned long long rendered_poses;static CACHE gaze_pose;
static U32 reply_started;static int reply_active;
static int reply_listening;static U32 reply_variant;static const W*reply_text=L("Yes?");
static const W*replies[5]={L("Yes?"),L("How can I help you?"),L("My name's not Jarvis, but.. okay.."),L("You rang?"),L("I'm listening.")};
/* The home bubble now shows song lyrics only; voice replies no longer open it. */
static void kk_wake_reply(int listening){(void)listening;reply_variant++;gaze_target_x=gaze_target_y=0;gaze_started=GetTickCount();}
static void kk_command_reply(void){}
static int reply_accepts_tap(void){U32 age=GetTickCount()-reply_started;return reply_active&&reply_listening&&age>=180&&age<10000;}

static const unsigned char colors[16][3]={{251,247,229},{226,223,210},{195,197,186},{161,166,157},{41,36,34},{21,21,23},{241,190,94},{203,135,52},{143,82,35},{94,50,27},{254,224,151},{177,204,207},{248,241,224},{119,86,58},{230,226,210},{210,226,226}};
static int cache_create(CACHE*c,H dc,int w,int h){c->dc=CreateCompatibleDC(dc);if(!c->dc)return 0;c->bm=CreateCompatibleBitmap(dc,w,h);if(!c->bm){DeleteDC(c->dc);c->dc=0;return 0;}c->old=SelectObject(c->dc,c->bm);return 1;}
static void cache_free(CACHE*c){if(c->dc){SelectObject(c->dc,c->old);DeleteObject(c->bm);DeleteDC(c->dc);}c->dc=c->bm=c->old=0;}
extern int TransparentImage(H,int,int,int,int,H,int,int,int,int,U32);
/* Note sprites for kk-fx.c: kind (2) x colour (5) x size (3), drawn once on a magenta
 * key and then stamped with one TransparentImage per note. */
#define KK_SPRITE 48
/* Low-poly 3-D note, the same flat-shaded facet look as K.K.'s mesh: an extruded
 * back face (colour mixed into the app navy), then a domed head of 8 facets lit
 * from the upper left, a two-tone stem and a flag or beam. Only used to build the
 * cached sprites, so it costs nothing per frame. Coordinates are full size
 * (k=16) and scaled about the sprite's lower-left anchor. */
static U32 kk_mix(U32 a,U32 b,int t){U32 r=0;int i;for(i=0;i<24;i+=8){int x=(int)(a>>i)&255,y=(int)(b>>i)&255;r|=(U32)((x+(y-x)*t/256)&255)<<i;}return r;}
typedef struct{H b[5],p[5];int k,ox,oy,back;} KK_INK;   /* tones: 0 shine,1 light,2 base,3 shade,4 back */
static void kk_ink_poly(H dc,KK_INK*ink,const int*xy,int n,int tone){POINT p[10];int i;H ob,op;if(ink->back)tone=4;if(!ink->b[tone]||!ink->p[tone])return;
 for(i=0;i<n;i++){p[i].x=2+(xy[2*i]-2)*ink->k/16+ink->ox;p[i].y=46+(xy[2*i+1]-46)*ink->k/16+ink->oy;}
 ob=SelectObject(dc,ink->b[tone]);op=SelectObject(dc,ink->p[tone]);Polygon(dc,p,n);SelectObject(dc,op);SelectObject(dc,ob);}
static void kk_ink_head(H dc,KK_INK*ink,int cx,int cy){static const int ca[8]={256,181,0,-181,-256,-181,0,181},sa[8]={0,181,256,181,0,-181,-256,-181};int px[8],py[8],i,xy[16];
 for(i=0;i<8;i++){int ex=9*ca[i],ey=7*sa[i];px[i]=cx+(ex*240+ey*88)/65536;py[i]=cy+(ey*240-ex*88)/65536;xy[2*i]=px[i];xy[2*i+1]=py[i];}   /* ellipse tilted -20 deg */
 if(ink->back){kk_ink_poly(dc,ink,xy,8,4);return;}
 for(i=0;i<8;i++){int j=(i+1)&7,lit=-((px[i]+px[j])/2-cx+(py[i]+py[j])/2-cy),t[6];
  t[0]=cx-2;t[1]=cy-2;t[2]=px[i];t[3]=py[i];t[4]=px[j];t[5]=py[j];kk_ink_poly(dc,ink,t,3,lit>5?1:lit<-5?3:2);}
 {int s[8]={cx-6,cy-2,cx-4,cy-5,cx,cy-5,cx-3,cy-2};kk_ink_poly(dc,ink,s,4,0);}}
static void kk_ink_stem(H dc,KK_INK*ink,int x,int top,int bottom){int s[8]={x,top,x+3,top,x+3,bottom,x,bottom},e[8]={x,top,x+1,top,x+1,bottom,x,bottom};
 kk_ink_poly(dc,ink,s,4,3);kk_ink_poly(dc,ink,e,4,1);}
static void kk_ink_note(H dc,KK_INK*ink,int kind){
 if(!kind){static const int flag[16]={21,5,27,9,31,15,30,24,27,28,28,20,25,14,21,13},fold[14]={21,13,25,14,28,20,27,28,26,21,23,16,21,16};
  kk_ink_stem(dc,ink,18,5,37);kk_ink_poly(dc,ink,flag,8,2);kk_ink_poly(dc,ink,fold,7,3);kk_ink_head(dc,ink,12,38);return;}
 {static const int beam[8]={16,7,43,1,43,8,16,14},top[8]={16,7,43,1,43,3,16,9},under[8]={16,12,43,6,43,8,16,14};
  kk_ink_stem(dc,ink,16,7,37);kk_ink_stem(dc,ink,40,1,32);kk_ink_poly(dc,ink,beam,4,2);kk_ink_poly(dc,ink,top,4,1);kk_ink_poly(dc,ink,under,4,3);
  kk_ink_head(dc,ink,10,38);kk_ink_head(dc,ink,34,33);}}
static void kk_note_3d(H dc,int kind,U32 color,int k){KK_INK ink;U32 navy=rgb(29,61,99),white=rgb(255,255,255),tone[5];int i,d=k>=12?2:1;
 tone[0]=kk_mix(color,white,200);tone[1]=kk_mix(color,white,90);tone[2]=color;tone[3]=kk_mix(color,navy,96);tone[4]=kk_mix(color,navy,176);
 for(i=0;i<5;i++){ink.b[i]=CreateSolidBrush(tone[i]);ink.p[i]=CreatePen(0,1,tone[i]);}
 ink.k=k;ink.ox=d;ink.oy=d;ink.back=1;kk_ink_note(dc,&ink,kind);   /* extrusion */
 ink.ox=ink.oy=0;ink.back=0;kk_ink_note(dc,&ink,kind);
 for(i=0;i<5;i++){if(ink.b[i])DeleteObject(ink.b[i]);if(ink.p[i])DeleteObject(ink.p[i]);}}
static int kk_note_blit(H dc,int x,int y,int kind,U32 color,int scale){static CACHE spr[2][5][3];static unsigned char ready[2][5][3];int c,s;
 for(c=0;c<5;c++)if(kk_note_colors[c]==color)break;if(c==5||kind<0||kind>1)return 0;
 s=scale<=4?0:scale<=6?1:2;
 if(!ready[kind][c][s]){CACHE*k=&spr[kind][c][s];if(!cache_create(k,dc,KK_SPRITE,KK_SPRITE))return 0;
  shape(k->dc,0,0,0,KK_SPRITE,KK_SPRITE,0,rgb(255,0,255),0,0);kk_note_3d(k->dc,kind,color,s==0?8:s==1?12:16);ready[kind][c][s]=1;}
 return TransparentImage(dc,x-2,y-36,KK_SPRITE,KK_SPRITE,spr[kind][c][s].dc,0,0,KK_SPRITE,KK_SPRITE,rgb(255,0,255));}
static V3 vert(int x,int y,int z){V3 v={x,y,z};return v;}
static void triangle(V3 a,V3 b,V3 c,int color,int turn){
 TRI*t;V3 v[3];int i,co=256,si=turn;if(nt>=512)return;t=&triangles[nt++];v[0]=a;v[1]=b;v[2]=c;t->depth=0;t->color=color;
 for(i=0;i<3;i++){int x,z,d;
 if(head_part){int hx=v[i].x-head_sway,hy=v[i].y+14,hz=v[i].z-3,yaw=gaze_x-turn,pitch=-gaze_y+head_nod;
  int cy=256-yaw*yaw/512,cp=256-pitch*pitch/512,xx=(hx*cy+hz*yaw)/256,zz=(hz*cy-hx*yaw)/256;
  v[i].x=head_sway+xx;v[i].y=-14+(hy*cp-zz*pitch)/256;v[i].z=3+(zz*cp+hy*pitch)/256;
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
/* Jointed forearm: a fixed elbow and a wrist following an eased arc. */
__attribute__((used,noinline)) static void kk_forearm(V3 a,V3 b,int radius,int turn){V3 p[4],q[4];int i;
 int dx=b.x-a.x,dy=b.y-a.y,ax=dx<0?-dx:dx,ay=dy<0?-dy:dy;
 int length=(ax>ay?ax+ay/2:ay+ax/2);if(!length)length=1;
 int nx=-dy*radius/length,ny=dx*radius/length;
 p[0]=vert(a.x+nx,a.y+ny,a.z);p[1]=vert(a.x,a.y,a.z+radius);
 p[2]=vert(a.x-nx,a.y-ny,a.z);p[3]=vert(a.x,a.y,a.z-radius);
 q[0]=vert(b.x+nx,b.y+ny,b.z);q[1]=vert(b.x,b.y,b.z+radius);
 q[2]=vert(b.x-nx,b.y-ny,b.z);q[3]=vert(b.x,b.y,b.z-radius);
 for(i=0;i<4;i++)quad(p[i],p[(i+1)&3],q[(i+1)&3],q[i],i&1,turn);
 triangle(p[0],p[2],p[1],0,turn);triangle(p[0],p[3],p[2],1,turn);
 triangle(q[0],q[1],q[2],0,turn);triangle(q[0],q[2],q[3],1,turn);
}
/* kk_layer: 0 = everything; 1 = body only (no forearm, picking hand or mouth: cached
 * once per head-nod pose while the music plays); 2 = only those moving parts, drawn
 * live over the cached body (~30 triangles instead of ~200 per frame). */
static int kk_layer;
/* Software triangles for the live layer: when kk_soft_px is set, kk_mesh() fills its
 * triangles straight into this 240x220 RGB565 DIB instead of calling GDI Polygon
 * (one GDI call each, the main per-frame cost). Fixed-point scanline fill, clipped. */
static unsigned short*kk_soft_px;static unsigned short kk_soft_565[16],kk_shadow_565;
static U32*kk_soft_px32;static U32 kk_soft_888[16],kk_shadow_888;   /* same, for a 32-bit display */
static int kk_soft_x0,kk_soft_x1=239,kk_soft_y1=219;
extern int GetDeviceCaps(H,int);
/* 32-bit aligned horizontal span writer for RGB565 (paired 32-bit writes) and RGB888. */
static void kk_soft_span(int y,int xl,int xr,unsigned short c16,U32 c32){int x;
 if(y<0||y>kk_soft_y1)return;
 if(xl>xr){x=xl;xl=xr;xr=x;}
 if(xl<kk_soft_x0)xl=kk_soft_x0;
 if(xr>kk_soft_x1)xr=kk_soft_x1;
 if(xl>xr)return;
 if(kk_soft_px32){U32*row=kk_soft_px32+y*240;for(x=xl;x<=xr;x++)row[x]=c32;}
 else{unsigned short*row=kk_soft_px+y*240+xl;int n=xr-xl+1;
  if(n>0&&(xl&1)){*row++=c16;n--;}
  if(n>=2){U32 pair=(U32)c16|((U32)c16<<16);U32*p32=(U32*)row;int pairs=n>>1;
   while(pairs--)*p32++=pair;row=(unsigned short*)p32;n&=1;}
  if(n)*row=c16;}}
/* Fast 32-bit Q16 fixed-point scanline triangle rasterizer (ZERO 64-bit divisions!). */
static void kk_soft_tri(const POINT*p,int color){
 POINT a=p[0],b=p[1],d=p[2],t;unsigned short c16=kk_soft_565[color];U32 c32=kk_soft_888[color];
 int dy_ad,step_ad,x_ad0;
 if(a.y>b.y){t=a;a=b;b=t;}if(b.y>d.y){t=b;b=d;d=t;}if(a.y>b.y){t=a;a=b;b=t;}
 dy_ad=d.y-a.y;
 if(dy_ad<=0||d.y<0||a.y>kk_soft_y1)return;
 if(a.x<-4000||a.x>4000||b.x<-4000||b.x>4000||d.x<-4000||d.x>4000)return;
 step_ad=((d.x-a.x)*65536)/dy_ad;
 x_ad0=(a.x+4096)*65536+32768;
 if(b.y>a.y&&b.y>=0&&a.y<=kk_soft_y1){
  int dy_ab=b.y-a.y,step_ab=((b.x-a.x)*65536)/dy_ab;
  int y_end=(d.y==b.y)?b.y:(b.y-1),y0=a.y<0?0:a.y,y1=y_end>kk_soft_y1?kk_soft_y1:y_end,y;
  int x0=x_ad0+step_ad*(y0-a.y),x1=(a.x+4096)*65536+32768+step_ab*(y0-a.y);
  for(y=y0;y<=y1;y++){kk_soft_span(y,(int)((U32)x0>>16)-4096,(int)((U32)x1>>16)-4096,c16,c32);x0+=step_ad;x1+=step_ab;}}
 if(d.y>b.y&&d.y>=0&&b.y<=kk_soft_y1){
  int dy_bd=d.y-b.y,step_bd=((d.x-b.x)*65536)/dy_bd;
  int y0=b.y<0?0:b.y,y1=d.y>kk_soft_y1?kk_soft_y1:d.y,y;
  int x0=x_ad0+step_ad*(y0-a.y),x1=(b.x+4096)*65536+32768+step_bd*(y0-b.y);
  for(y=y0;y<=y1;y++){kk_soft_span(y,(int)((U32)x0>>16)-4096,(int)((U32)x1>>16)-4096,c16,c32);x0+=step_ad;x1+=step_bd;}}}
/* Soft software-rasterized ground shadow ellipse directly into DIB (zero GDI overhead). */
static void kk_soft_shadow(int cx,int cy,int rx,int ry,unsigned short c16,U32 c32){
 static const int hw[9]={256,254,248,237,222,200,170,128,68};int dy;
 if(rx<2||ry<1)return;
 for(dy=-ry;dy<=ry;dy++){int ay=dy<0?-dy:dy,idx=ay*8/ry,w;if(idx>8)idx=8;w=rx*hw[idx]/256;
  kk_soft_span(cy+dy,cx-w,cx+w,c16,c32);}}
/* Knuth-gap Shell sort (O(N^1.2) depth sort, zero recursion). */
static void kk_sort_tris(void){
 static const int gaps[5]={121,40,13,4,1};int g,i,j;
 for(g=0;g<5;g++){int gap=gaps[g];if(gap>=nt)continue;
  for(i=gap;i<nt;i++){TRI t=triangles[i];
   for(j=i;j>=gap&&triangles[j-gap].depth>t.depth;j-=gap)triangles[j]=triangles[j-gap];
   triangles[j]=t;}}}
static void kk_flush_mesh(H dc){int i,last=-1;H ob,op;
 if(nt<=0)return;
 kk_sort_tris();
 if(kk_soft_px||kk_soft_px32){for(i=0;i<nt;i++)kk_soft_tri(triangles[i].p,triangles[i].color);return;}
 if(!dc||!meshbrush[0])return;
 ob=SelectObject(dc,meshbrush[0]);op=SelectObject(dc,meshpen[0]);
 for(i=0;i<nt;i++){if(triangles[i].color!=last){last=triangles[i].color;SelectObject(dc,meshbrush[last]);SelectObject(dc,meshpen[last]);}
  Polygon(dc,triangles[i].p,3);}
 SelectObject(dc,op);SelectObject(dc,ob);}
static void kk_mesh(H dc,int phase){
 int i,sway=0,strum=music_available?music_strum:0,turn=34;(void)phase;nt=0;
 if(kk_layer==2){head_part=1;head_sway=sway;goto moving;}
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
 moving:
 /* Singing mouth under the muzzle (kk-fx.c viseme): wide E, round O/U, open A. */
 if(kk_layer!=1&&music_available&&kk_mouth_open>0){int o=kk_mouth_open,rx=kk_viseme==KK_V_E?10:kk_viseme==KK_V_O?6:kk_viseme==KK_V_U?4:8,ry=2+o*7/256;
  if(kk_viseme==KK_V_O||kk_viseme==KK_V_U)ry+=2;
  /* In front of the muzzle's lower edge (muzzle front is z=32) so the painter sort keeps it visible. */
  solid(sway,-14+ry/2,34,rx,ry,2,5,turn);if(ry>4)solid(sway,-13+ry,35,rx*2/3,ry/3+1,1,8,turn);}
 head_part=0;
 if(kk_layer==2)goto arm;
 /* Guitar lower/upper bouts, sound hole, angled neck, frets and pegs. */
 solid(-4,13,24,24,16,5,7,turn);solid(8,6,25,16,12,5,6,turn);
 solid(-4,11,30,21,14,1,6,turn);solid(-1,9,32,5,5,1,9,turn);
 quad(vert(5,3,30),vert(37,-9,30),vert(40,-3,30),vert(8,10,30),9,turn);
 quad(vert(35,-10,30),vert(46,-13,30),vert(48,-5,30),vert(39,-2,30),8,turn);
 for(i=0;i<4;i++)quad(vert(8+i*6,3-i*2,32),vert(9+i*6,3-i*2,32),vert(12+i*6,8-i*2,32),vert(11+i*6,8-i*2,32),10,turn);
 for(i=0;i<3;i++)quad(vert(-12,13-i,33),vert(43,-8-i,33),vert(43,-7-i,33),vert(-12,14-i,33),10,turn);
 /* Strumming arm and picking hand animate; left hand rocks on the neck. */
 solid(-20,0,21,6,12,6,0,turn);
 solid(22,-2,24,6,12,6,0,turn);solid(28,-4+sway,33,6,5,4,0,turn);
 arm:
 if(kk_layer!=1){int angle=strum-128,theta=angle<0?-angle:angle;
  int wx=-20+16*music_cos[theta]/32768,wy=7+(angle<0?-1:1)*16*music_sin[theta]/32768;
  kk_forearm(vert(-20,7,27),vert(wx,wy,35),4,turn);
  solid(wx+4,wy+2+2*strum/256,37,5,4,3,0,turn);}
 kk_flush_mesh(dc);
}
/* ---- Dramatic Audio-Reactive Standing/Singing/Dancing K.K. 3D Renderer (Scripted Music) ----
 * Backface-culled closed solids + two-sided planar quads + precomputed trig + Q16 software
 * rasterizer straight into the 240x220 DIB (~175 live tris, ~3-5 ms/frame on 600 MHz ARMv4T). */
static int kkp_co=256,kkp_si=34,kkp_scale=620,kkp_cy=115;
static int kkp_hon,kkp_hox,kkp_hoy,kkp_hoz,kkp_hcy,kkp_hsy,kkp_hcp,kkp_hsp,kkp_hcr,kkp_hsr;
static int kkp_gon,kkp_gox,kkp_goy,kkp_gc,kkp_gs;
static void kk_ptri(V3 a,V3 b,V3 c,int color,int cull){
 TRI tmp;V3 v[3];int i,cross;if(nt>=512)return;
 v[0]=a;v[1]=b;v[2]=c;tmp.depth=0;tmp.color=color;
 for(i=0;i<3;i++){int x=v[i].x,y=v[i].y,z=v[i].z,rx,rz,d;
  if(kkp_hon){int hx=x-kkp_hox,hy=y-kkp_hoy,hz=z-kkp_hoz;
   int r1x=(hx*kkp_hcr-hy*kkp_hsr)/256,r1y=(hx*kkp_hsr+hy*kkp_hcr)/256;
   int p1y=(r1y*kkp_hcp-hz*kkp_hsp)/256,p1z=(r1y*kkp_hsp+hz*kkp_hcp)/256;
   int y1x=(r1x*kkp_hcy+p1z*kkp_hsy)/256,y1z=(p1z*kkp_hcy-r1x*kkp_hsy)/256;
   x=kkp_hox+y1x;y=kkp_hoy+p1y;z=kkp_hoz+y1z;}
  if(kkp_gon){int gx=x-kkp_gox,gy=y-kkp_goy;
   x=kkp_gox+(gx*kkp_gc+gy*kkp_gs)/256;
   y=kkp_goy+(-gx*kkp_gs+gy*kkp_gc)/256;}
  rx=(x*kkp_co+z*kkp_si)/256;rz=(z*kkp_co-x*kkp_si)/256;d=420-rz;if(d<80)d=80;
  tmp.p[i].x=120+rx*kkp_scale/d;tmp.p[i].y=kkp_cy+(y*kkp_scale-rz*90)/d;tmp.depth+=rz;}
 if(cull){cross=(tmp.p[1].x-tmp.p[0].x)*(tmp.p[2].y-tmp.p[0].y)-(tmp.p[1].y-tmp.p[0].y)*(tmp.p[2].x-tmp.p[0].x);
  if(cross<=0)return;}
 triangles[nt++]=tmp;}
static void kk_pquad(V3 a,V3 b,V3 c,V3 d,int color,int cull){kk_ptri(a,b,c,color,cull);kk_ptri(a,c,d,color,cull);}
/* Outward CW-wound ellipsoid/octahedron matching Page 1 solid() proportions for backface culling. */
static void kk_psolid(int x,int y,int z,int rx,int ry,int rz,int color){
 if(rx<11&&ry<=rx*2){V3 v[6];static const int f[8][3]={{0,4,2},{0,3,4},{0,5,3},{0,2,5},{1,2,4},{1,4,3},{1,3,5},{1,5,2}};int q;
  v[0]=vert(x,y-ry,z);v[1]=vert(x,y+ry,z);v[2]=vert(x-rx,y,z);v[3]=vert(x+rx,y,z);v[4]=vert(x,y,z+rz);v[5]=vert(x,y,z-rz);
  for(q=0;q<8;q++)kk_ptri(v[f[q][0]],v[f[q][1]],v[f[q][2]],color==0?(q&1):color,1);return;}
 {static const int cs[6]={256,128,-128,-256,-128,128},sn[6]={0,222,222,0,-222,-222};V3 up[6],lo[6],top=vert(x,y-ry,z),bot=vert(x,y+ry,z);int i,j;
  for(i=0;i<6;i++){up[i]=vert(x+rx*cs[i]*4/1280,y-ry/2,z+rz*sn[i]*4/1280);if(rx>=25&&color==0)up[i].y=y-ry;lo[i]=vert(up[i].x,y+ry/2,up[i].z);}
  for(i=0;i<6;i++){int tone=color;if(color==0)tone=(i==0||i==5)?0:(i==1||i==4)?1:2;j=(i+1)%6;
   kk_ptri(top,up[i],up[j],tone,1);kk_ptri(up[i],lo[i],lo[j],tone,1);kk_ptri(up[i],lo[j],up[j],tone,1);kk_ptri(lo[i],bot,lo[j],tone,1);}}}
/* Articulated 4-sided 3D limb segment (thighs, calves, arms, forearm) with outward CW winding. */
static void kk_plimb(V3 a,V3 b,int radius){V3 p[4],q[4];int i;
 int dx=b.x-a.x,dy=b.y-a.y,ax=dx<0?-dx:dx,ay=dy<0?-dy:dy;
 int len=(ax>ay?ax+ay/2:ay+ax/2);if(!len)len=1;
 int nx=-dy*radius/len,ny=dx*radius/len;
 p[0]=vert(a.x+nx,a.y+ny,a.z);p[1]=vert(a.x,a.y,a.z+radius);p[2]=vert(a.x-nx,a.y-ny,a.z);p[3]=vert(a.x,a.y,a.z-radius);
 q[0]=vert(b.x+nx,b.y+ny,b.z);q[1]=vert(b.x,b.y,b.z+radius);q[2]=vert(b.x-nx,b.y-ny,b.z);q[3]=vert(b.x,b.y,b.z-radius);
 for(i=0;i<4;i++)kk_pquad(p[i],p[(i+1)&3],q[(i+1)&3],q[i],i&1,1);
 kk_ptri(p[0],p[2],p[1],0,1);kk_ptri(p[0],p[3],p[2],1,1);
 kk_ptri(q[0],q[1],q[2],0,1);kk_ptri(q[0],q[2],q[3],1,1);}
/* Empty wooden stool left behind at center stage while K.K. stands and dances across the stage! */
static void kk_mesh_stool(H dc){
 kkp_co=256;kkp_si=34;kkp_scale=620;kkp_cy=115;kkp_hon=0;kkp_gon=0;nt=0;
 if(kk_soft_px||kk_soft_px32)kk_soft_shadow(120,188,34,5,kk_shadow_565,kk_shadow_888);
 else if(dc)shape(dc,2,86,183,68,10,0,rgb(159,191,193),rgb(159,191,193),1);
 kk_psolid(0,27,-10,20,4,15,13);
 kk_psolid(-14,35,-8,3,11,3,9);kk_psolid(14,35,-8,3,11,3,9);kk_psolid(0,35,-16,3,11,3,9);
 kk_flush_mesh(dc);}
/* Live full-body standing/singing/moving/dancing K.K. mesh (smoothly blended by kk_stand_t 0..256). */
static void kk_mesh_perform(H dc){
 int s=kk_stand_t,inv_s=256-s,i,strum=music_available?music_strum:0;
 int tang=kk_body_turn*163/256;
 int stand_lift=s*9/256,jump_3d=kk_jump_y*180/256,knee_3d=kk_knee_bend*2/3;
 int pelvis_dy=-stand_lift-jump_3d+knee_3d;
 int sway_x=kk_torso_sway*3/4,lean_z=kk_body_lean/2;
 int tx=sway_x,ty=1+pelvis_dy,tz=lean_z/2;
 int hip_y=ty+18,stance=10+kk_perf_energy/64,st=kk_leg_stride;
 int l_lift=(st>2?(st-2)/3:0)+(jump_3d>0?jump_3d/4:0);
 int r_lift=(st<-2?(-st-2)/3:0)+(jump_3d>0?jump_3d/4:0);
 V3 h_l=vert(tx-8,hip_y,tz+1),h_r=vert(tx+8,hip_y,tz+1);
 V3 p_l=vert(-9+(-stance+9)*s/256+st*s/1024,43+(1-jump_3d-l_lift)*s/256,13+(-9+st*3/4)*s/256);
 V3 p_r=vert(9+(stance-9)*s/256-st*s/1024,43+(1-jump_3d-r_lift)*s/256,13+(-9-st*3/4)*s/256);
 V3 k_l=vert((h_l.x+p_l.x)/2,(h_l.y+p_l.y)/2,(h_l.z+p_l.z)/2+3+knee_3d*2/3);
 V3 k_r=vert((h_r.x+p_r.x)/2,(h_r.y+p_r.y)/2,(h_r.z+p_r.z)/2+3+knee_3d*2/3);
 int sh_rx=52-s*10/256-kk_jump_y*7/10,sh_ry=6-kk_jump_y/10;
 int hyaw,hpitch,hroll,brow_lift,eye_ry,ear_out;
 int gx=tx-2,gy=ty+10,gz=tz+24,lift_ang=kk_neck_lift*3;
 if(sh_rx<22)sh_rx=22;if(sh_ry<3)sh_ry=3;
 kkp_co=kk_cos256(tang);kkp_si=kk_sin256(tang);
 kkp_scale=620-s*48/256;kkp_cy=115+s*10/256;kkp_hon=0;kkp_gon=0;nt=0;
 /* Ground shadow on the stage floor (shrinks subtly while jumping). */
 if(kk_soft_px||kk_soft_px32)kk_soft_shadow(120+sway_x/3,190,sh_rx,sh_ry,kk_shadow_565,kk_shadow_888);
 else if(dc)shape(dc,2,120+sway_x/3-sh_rx,190-sh_ry,sh_rx*2,sh_ry*2,0,rgb(159,191,193),rgb(159,191,193),1);
 /* Articulated standing legs & paws (smoothly straighten from seated to bouncy strut). */
 kk_plimb(h_l,k_l,6);kk_plimb(k_l,p_l,5);
 kk_plimb(h_r,k_r,6);kk_plimb(k_r,p_r,5);
 kk_psolid(p_l.x,p_l.y,p_l.z+3,11,5,13,0);
 kk_psolid(p_r.x,p_r.y,p_r.z+3,11,5,13,0);
 /* Dynamic torso. */
 kk_psolid(tx,ty,tz,18,25,14,0);
 /* Expressive head, floppy ears, animated eyebrows & singing mouth. */
 kkp_hon=1;kkp_hox=tx+sway_x/4;kkp_hoy=-14+pelvis_dy;kkp_hoz=3+lean_z;
 hyaw=kk_clamp(gaze_x+kk_perf_head_yaw-(kk_body_turn-34)/2,-90,90)*163/256;
 hpitch=kk_clamp(-gaze_y+(head_nod*inv_s/256)-kk_perf_head_pitch,-95,95)*163/256;
 hroll=kk_clamp(kk_torso_sway*2,-36,36)*163/256;
 kkp_hcy=kk_cos256(hyaw);kkp_hsy=kk_sin256(hyaw);
 kkp_hcp=kk_cos256(hpitch);kkp_hsp=kk_sin256(hpitch);
 kkp_hcr=kk_cos256(hroll);kkp_hsr=kk_sin256(hroll);
 kk_psolid(kkp_hox,kkp_hoy-22,kkp_hoz,27,25,23,0);
 ear_out=kk_ear_flop>0?kk_ear_flop/2:-kk_ear_flop/4;
 kk_psolid(kkp_hox-25-ear_out,kkp_hoy-20-kk_ear_flop*2/3,kkp_hoz+4,7,17,7,0);
 kk_psolid(kkp_hox+25+ear_out,kkp_hoy-20-kk_ear_flop*2/3,kkp_hoz+4,7,17,7,0);
 eye_ry=kk_vocal_belt>160?3:5;
 kk_psolid(kkp_hox-10,kkp_hoy-19,kkp_hoz+21,4,eye_ry,2,5);
 kk_psolid(kkp_hox+10,kkp_hoy-19,kkp_hoz+21,4,eye_ry,2,5);
 brow_lift=kk_vocal_belt*5/256+kk_bass_pulse*2/256;
 kk_pquad(vert(kkp_hox-18,kkp_hoy-30-brow_lift,kkp_hoz+21),vert(kkp_hox-6,kkp_hoy-26-brow_lift,kkp_hoz+23),
  vert(kkp_hox-4,kkp_hoy-22-brow_lift,kkp_hoz+23),vert(kkp_hox-18,kkp_hoy-24-brow_lift,kkp_hoz+21),4,0);
 kk_pquad(vert(kkp_hox+18,kkp_hoy-30-brow_lift,kkp_hoz+21),vert(kkp_hox+6,kkp_hoy-26-brow_lift,kkp_hoz+23),
  vert(kkp_hox+4,kkp_hoy-22-brow_lift,kkp_hoz+23),vert(kkp_hox+18,kkp_hoy-24-brow_lift,kkp_hoz+21),4,0);
 kk_psolid(kkp_hox,kkp_hoy-9,kkp_hoz+23,13,8,6,0);
 kk_psolid(kkp_hox,kkp_hoy-11,kkp_hoz+29,5,4,3,5);
 kk_pquad(vert(kkp_hox,kkp_hoy-8,kkp_hoz+30),vert(kkp_hox+1,kkp_hoy-8,kkp_hoz+30),
  vert(kkp_hox+1,kkp_hoy-2,kkp_hoz+28),vert(kkp_hox,kkp_hoy-2,kkp_hoz+28),4,0);
 if(music_available&&kk_mouth_open>0){
  int o=kk_mouth_open+kk_vocal_belt/5,rx,ry;if(o>256)o=256;
  rx=kk_viseme==KK_V_E?11:kk_viseme==KK_V_O?7:kk_viseme==KK_V_U?5:9;
  ry=2+o*8/256;if(kk_viseme==KK_V_O||kk_viseme==KK_V_U)ry+=2;
  kk_psolid(kkp_hox,kkp_hoy+ry/2,kkp_hoz+31,rx,ry,2,5);
  if(ry>4)kk_psolid(kkp_hox,kkp_hoy+1+ry,kkp_hoz+32,rx*2/3,ry/3+1,1,8);}
 kkp_hon=0;
 /* Dynamic tilted acoustic guitar & fretting/strumming arms. */
 kkp_gon=1;kkp_gox=gx;kkp_goy=gy;kkp_gc=kk_cos256(lift_ang);kkp_gs=kk_sin256(lift_ang);
 kk_psolid(gx-2,gy+2,gz,24,16,5,7);kk_psolid(gx+10,gy-5,gz+1,16,12,5,6);
 kk_psolid(gx-2,gy,gz+6,21,14,1,6);kk_psolid(gx+1,gy-2,gz+8,5,5,1,9);
 kk_pquad(vert(gx+7,gy-8,gz+6),vert(gx+39,gy-20,gz+6),vert(gx+42,gy-14,gz+6),vert(gx+10,gy-1,gz+6),9,0);
 kk_pquad(vert(gx+37,gy-21,gz+6),vert(gx+48,gy-24,gz+6),vert(gx+50,gy-16,gz+6),vert(gx+41,gy-13,gz+6),8,0);
 for(i=0;i<4;i++)kk_pquad(vert(gx+10+i*6,gy-8-i*2,gz+8),vert(gx+11+i*6,gy-8-i*2,gz+8),vert(gx+14+i*6,gy-3-i*2,gz+8),vert(gx+13+i*6,gy-3-i*2,gz+8),10,0);
 for(i=0;i<3;i++)kk_pquad(vert(gx-10,gy+2-i,gz+9),vert(gx+45,gy-19-i,gz+9),vert(gx+45,gy-18-i,gz+9),vert(gx-10,gy+3-i,gz+9),10,0);
 /* Left fretting paw slides gently along the raised neck. */
 {int slide=kk_sin256(kk_groove_phase)*3/256;
  int lx=gx+30+slide,ly=gy-15-slide/2,lz=gz+9;
  int flx=gx+((lx-gx)*kkp_gc+(ly-gy)*kkp_gs)/256,fly=gy+(-(lx-gx)*kkp_gs+(ly-gy)*kkp_gc)/256;
  kkp_gon=0;
  kk_plimb(vert(tx+18,ty-4,tz+12),vert(tx+23,ty-2,tz+20),5);
  kk_plimb(vert(tx+23,ty-2,tz+20),vert(flx,fly,lz),4);
  kk_psolid(flx,fly,lz+1,6,5,4,0);}
 /* Right strumming arm & wide energetic rockstar pick stroke! */
 {int amp=16+s*6/256,angle=strum-128,theta=angle<0?-angle:angle;
  int ex=tx-20,ey=ty+6,ez=tz+25;
  int wx=ex+amp*music_cos[theta]/32768,wy=ey+(angle<0?-1:1)*amp*music_sin[theta]/32768-kk_neck_lift/4;
  kk_psolid(tx-20,ty-1,tz+19,6,11,6,0);
  kk_plimb(vert(ex,ey,ez),vert(wx,wy,gz+11),4);
  kk_psolid(wx+4,wy+2+2*strum/256,gz+13,5,4,3,0);}
 kk_flush_mesh(dc);}
static W glyph_title[64];static int glyph_count,glyph_width,glyph_has_logo;
static void glyph_init(H dc){int i,j,n=0,has_logo=(gm_usb_decades_logo_idx()!=0)||(gm_fm_home_logo_idx()!=0),max_w;W title[64],*out;const W*text;static const int dx[4]={-3,3,0,0},dy[4]={0,0,-3,3};
 out=controller_copy(title,controller_source_text());
 if(!gm_usb_on()&&(controller_active_source==0||(controller_active_source==1&&!gm_fm_home_title()))&&controller_frequency>0){out=controller_copy(out,L(" "));controller_copy(out,controller_frequency_text());}
 if(same(title,glyph_title)&&has_logo==glyph_has_logo)return;
 for(i=0;i<32;i++)cache_free(&glyph[i]);controller_copy(glyph_title,title);glyph_has_logo=has_logo;
 while(title[n]&&n<31)n++;glyph_count=n;
 max_w=has_logo?490:578;
 glyph_width=n?max_w/n:86;if(glyph_width>(has_logo?72:86))glyph_width=has_logo?72:86;
 for(i=0;i<n;i++){CACHE*c=&glyph[i];W letter[2]={title[i],0};int size=glyph_width*3/2;if(size>92)size=92;
  if(!cache_create(c,dc,glyph_width,128))continue;
  shape(c->dc,0,0,0,glyph_width,128,0,rgb(160,212,234),0,0);label(c->dc,letter,3,4,glyph_width,120,size,rgb(99,164,192),1);
  for(j=0;j<4;j++)label(c->dc,letter,dx[j],dy[j],glyph_width,120,size,rgb(23,111,183),1);
  label(c->dc,letter,0,0,glyph_width,120,size,rgb(255,254,239),1);
 }
}
static void scenery(H dc){
 int i,y;U32 sky;const W *names[5]={L("AM"),L("FM"),L("FM-T"),L("Bluetooth"),L("SM")};
 /* Solid GDI bands form a gradient that works on CE without alpha blending. */
 for(y=0;y<480;y+=8){sky=y<240?rgb(160,212,234):rgb(160+(y-240)*62/240,212+(y-240)*19/240,234+(y-240)*4/240);shape(dc,0,0,y,800,8,0,sky,sky,1);}
 sparkle(dc,291,98,7+wobble(frame/2,2),rgb(235,253,255));sparkle(dc,698,320,6+wobble(frame/2+8,2),rgb(255,255,250));
 for(i=1;i<5;i++){
  int x=GM_SRC_PILL_X,yy=GM_SRC_PILL_Y0+(i-1)*GM_SRC_PILL_STEP,active=(selected==i);
  if(active){
   shape(dc,1,x-6,yy-5,GM_SRC_PILL_W+12,GM_SRC_PILL_H+10,60,rgb(179,251,250),rgb(179,251,250),1);
   shape(dc,1,x-3,yy-2,GM_SRC_PILL_W+6,GM_SRC_PILL_H+4,54,rgb(227,255,251),rgb(227,255,251),1);
  }
  shape(dc,1,x+1,yy+5,GM_SRC_PILL_W,GM_SRC_PILL_H,50,rgb(110,160,197),rgb(110,160,197),1);
  shape(dc,1,x,yy,GM_SRC_PILL_W,GM_SRC_PILL_H,50,active?rgb(193,246,246):rgb(182,213,240),active?rgb(237,255,252):rgb(72,117,171),2);
  shape(dc,1,x+5,yy+4,GM_SRC_PILL_W-10,22,24,active?rgb(219,255,253):rgb(216,236,250),active?rgb(219,255,253):rgb(216,236,250),1);
  label(dc,names[i],x,yy-1,GM_SRC_PILL_W,GM_SRC_PILL_H,i==3?21:26,rgb(29,61,99),0);
 }
 /* Home top bar (phone shortcut + Close) removed 2026-11-15. */
#ifndef AZERA_STANDALONE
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
 gm_ui_sound(GM_SFX_SELECT); /* synthesized UI sound through the prompt-audio route (ui-sounds.c) */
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
static void bt_diag_path(W*path,int i){W*out=controller_copy(path,L("\\DiskA3\\GMarket-v2\\Logs\\Azera-bt-"));out=bt_diag_hex(out,bt_diag_job_tick);*out++='-';out=bt_diag_hex(out,bt_diag_job_mark);*out++='-';controller_copy(out,bt_diag_labels[i]);}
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
static void bt_diag_mark_report(void){if(!gm_logging||!gm_usb_present())return;H core=GetModuleHandleW(L("coredll.dll"));W text[100],*out;
 H(*create)(void*,U32,U32(*)(void*),void*,U32,U32*)=(void*)oemexport(core,L("CreateThread"));
 bt_diag_collect_done();out=controller_copy(text,L("BTDIAG user test mark="));controller_number(out,++bt_diag_mark);logline(text);
 if(bt_diag_thread){logline(L("BTDIAG snapshot still running; mark recorded, no duplicate worker."));return;}
 bt_diag_threadcode=(void*)oemexport(core,L("GetExitCodeThread"));
 if(!create||!bt_diag_threadcode){logline(L("BTDIAG snapshot worker API unavailable; timeline remains active."));return;}
 bt_diag_job_tick=GetTickCount();bt_diag_job_mark=bt_diag_mark;
 bt_diag_thread=create(0,0,bt_diag_copy,0,0,0);
 if(!bt_diag_thread)logline(L("BTDIAG snapshot worker launch failed; no synchronous copy attempted."));
}
static void bt_diag_poll(void){if(!gm_logging||!gm_usb_present()){bt_diag_enabled=0;if(bt_diag_window)KillTimer(bt_diag_window,91);return;}W text[220],*out;int values[7],i,changed=0;H front;U32 pid=0;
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
static void bt_diag_start(void){WC c={0};if(!gm_logging||!gm_usb_present())return;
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
static int bt_link_row;   /* devices page: row being connected / disconnected, -1 none (defined below) */
static U32 bt_remove_id;  /* devices page: phone being removed (defined below) */
extern AB_H FindWindowW(const AB_W*,const AB_W*);
extern AB_U32 GetTickCount(void);
extern AB_U32 GetLastError(void);
extern int SendMessageTimeout(AB_H,AB_U32,AB_U32,AB_U32,AB_U32,AB_U32,AB_U32*);
extern U32 WaitForSingleObject(H,U32);
static AB_U32 bt_owner_sequence,bt_owner_operation,bt_owner_started,bt_owner_checked,bt_owner_result;
static U32 bt_owner_argument,bt_owner_snapshot_at;
static int bt_owner_count,bt_owner_selected,bt_owner_connection,bt_owner_pairing,bt_owner_snapshot_ready;
static U32 bt_owner_id[5];static W bt_owner_names[5][64];
static U32 bt_owner_pin;static int bt_owner_has_pin;
/* Pairing session, tracked here: the factory Add-phone path (bridge
 * PairingOperation 3) sets no owner flag the bridge can report as "pairing". */
#define BT_PAIR_MS 180000u
enum{BT_PAIR_NONE,BT_PAIR_DONE,BT_PAIR_TIMEOUT,BT_PAIR_REFUSED,BT_PAIR_CANCELLED};
static int bt_pair_active,bt_pair_count0,bt_pair_result;static U32 bt_pair_at,bt_pair_refused_code;
static int bluetooth_saved_name(W*,const unsigned char*);
#define BT_OWNER_PHONES 1000u
#define BT_OWNER_CALL_STATE 1001u
#define BT_OWNER_CONTACTS 1002u
#define BT_OWNER_ROUTE_STATE 1003u
static unsigned char bt_dial_number[40];static W bt_dial_display[40];static U32 bt_dial_identity;
static U32 bt_dial_contact_identity;
static U32 bt_call_state=255,bt_call_mic,bt_call_audio,bt_call_count,bt_call_at;
static int bt_call_ready,bt_contacts_ready,bt_contacts_count,bt_contacts_more,bt_contacts_requested;
static U32 bt_contacts_page,bt_contacts_identity;
static W bt_contacts_names[4][53],bt_contacts_numbers[4][3][34];
static U32 bluetooth_contacts_worker(AB_H);
static H bt_owner_thread;
static int bt_owner_available,bt_owner_slow;
static int (*bt_owner_exit)(H,U32*);
static int bt_owner_stopping,bt_owner_close_error,bt_saved_close_error;
static U32 bt_route_state_at,bt_route_module,bt_route_connection,bt_route_call_state,bt_route_s3,bt_route_s5;
static int bt_route_state_ready;
#ifdef AZERA_STANDALONE
static int bluetooth_standalone_voice_idle(void){return !bt_owner_stopping&&
 (gm_ui_voice.phase==GM_VC_EMPTY||gm_ui_voice.phase==GM_VC_IDLE||gm_ui_voice.phase==GM_VC_QUIESCED);}
static int gm_media_reverse_clear(void);   /* ui/rear-camera.c: -1 not Media mode, 1 not reversing, 0 reversing */
static int bluetooth_standalone_local_idle(void){int media=gm_media_reverse_clear();
 /* 1.9.8: in Media mode reverse comes from the UComH endpoint (as for the camera);
  * the direct-link snapshot below is never refreshed there, so it went stale after
  * 3 s and kept Connect / Disconnect / Remove grayed out. */
 return !bt_owner_stopping&&gm_transport_view==GM_TRANSPORT_ATTACHED&&
  (media>=0?media==1:((gm_ui_snapshot.valid&GM_VALID_REVERSE)&&gm_ui_snapshot.reverse==0&&
  (U32)(GetTickCount()-gm_ui_snapshot.system_at)<=3000u))&&
  bluetooth_standalone_voice_idle();
}
static int bluetooth_standalone_available(void){return bt_owner_available&&bt_route_state_ready&&
 (U32)(GetTickCount()-bt_route_state_at)<=3000u&&bt_route_module==1;}
static int bluetooth_standalone_connected(void){return bluetooth_standalone_available()&&bt_route_connection==1&&(bt_route_s3==1||bt_route_s5==1);}
static int bluetooth_standalone_idle(void){return gm_ui_bt_control_ready()&&bluetooth_standalone_local_idle()&&bluetooth_standalone_available()&&bt_route_call_state==255;}
#endif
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
static int bluetooth_owner_read_route(AB_H window){U32 slot,count;
 if(!bluetooth_owner_read(window,0,&bt_route_module)||!bluetooth_owner_read(window,1,&bt_route_connection)||
    !bluetooth_owner_read(window,2,&bt_route_call_state)||!bluetooth_owner_read(window,7,&slot)||
    !bluetooth_owner_read(window,8,&count)||count>5||(slot>=count&&slot!=255&&!(count==0&&slot==0)))return 0;
 bt_route_s3=bt_route_s5=0;
 if(slot<count&&(!bluetooth_owner_read(window,5,&bt_route_s3)||!bluetooth_owner_read(window,6,&bt_route_s5)))return 0;
 return 1;
}
/* One request for everything the UI polls (bridge op 16, AB_SNAPSHOT, into the
 * bridge's shared block); 0 = older bridge or not ready: per-field reads below. */
extern H CreateFileMappingW(H,void*,U32,U32,U32,const W*);
extern void*MapViewOfFile(H,U32,U32,U32,U32);
static AB_SNAP bt_snap;static volatile AB_SNAP*bt_snap_view;static int bt_snap_unsupported;
static U32 bt_snap_init_done=1u,bt_snap_auto_busy;
static int bt_snap_got_phones,bt_snap_got_call;
static AB_H bt_owner_window_cache;
static H(*bt_owner_create_fn)(void*,U32,U32(*)(void*),void*,U32,U32*);
static AB_H(*bt_owner_find_fn)(const AB_W*,const AB_W*);
/* 1-slot queued user request: if the driver taps Connect / Switch / Disconnect
 * while a background snapshot poll is running, dispatch it the instant the poll finishes. */
static U32 bt_pending_op,bt_pending_arg;static int bt_pending_row=-1,bt_pending_disc;
static int bt_auto_in_flight;static U32 bt_auto_started,bt_auto_done,bt_auto_logged,bt_auto_tries,bt_auto_next_at;
/* Contacts PBDB.dat snapshot cache: avoid re-copying up to 8 MB on every 4-row page turn. */
static int bt_c_cache_valid;static U32 bt_c_cache_slot,bt_c_cache_id,bt_c_cache_size,bt_c_cache_w0,bt_c_cache_w1;
static unsigned char bt_c_cache_addr[13];static H bt_c_sqlite_lib;
static void bluetooth_contacts_cache_clear(void){
 H core=GetModuleHandleW(L("coredll.dll"));
 int(*unload)(H)=core?(void*)oemexport(core,L("FreeLibrary")):0;
 int(*removefile)(const W*)=core?(void*)oemexport(core,L("DeleteFileW")):0;
 if(bt_c_sqlite_lib&&unload)unload(bt_c_sqlite_lib);bt_c_sqlite_lib=0;
 if(bt_c_cache_valid&&removefile)removefile(L("\\DiskA3\\GMarketRecovery\\HomebrewContacts.snapshot.dat"));
 bt_c_cache_valid=0;}
static int bluetooth_owner_snapshot(AB_H window){U32 result,seq,i,nbytes;const volatile U32*s;U32*d;
 if(bt_snap_unsupported)return 0;
 if(!bt_snap_view){H m=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(AB_SNAP),AB_SNAP_NAME);if(m)bt_snap_view=(volatile AB_SNAP*)MapViewOfFile(m,2,0,0,sizeof(AB_SNAP));if(!bt_snap_view)return 0;}
 result=bluetooth_owner_send(window,AB_SNAPSHOT,0);seq=bt_owner_sequence;
 if(result==AB_UNSUPPORTED){bt_snap_unsupported=1;return 0;}
 if(result!=(AB_VALUE|1u))return 0;
 nbytes=bt_snap_view->bytes;
 if(nbytes<sizeof(AB_SNAP)-140u||nbytes>sizeof(AB_SNAP)||(nbytes&3u))return 0;
 s=(const volatile U32*)bt_snap_view;d=(U32*)&bt_snap;
 for(i=0;i<nbytes/4;i++)d[i]=s[i];
 for(;i<sizeof(AB_SNAP)/4;i++)d[i]=0;
 if(nbytes<=sizeof(AB_SNAP)-140u){bt_snap.init_done=1u;bt_snap.auto_busy=0u;}
 return bt_snap.magic==AB_SNAP_MAGIC&&bt_snap.sequence==seq&&bt_snap.complete==1&&bt_snap.count<=5&&
  !(bt_snap.slot>=bt_snap.count&&bt_snap.slot!=255&&!(bt_snap.count==0&&bt_snap.slot==0));}
static void bluetooth_owner_route_from_snap(void){
 bt_route_module=bt_snap.module;bt_route_connection=bt_snap.connection;bt_route_call_state=bt_snap.call_state;
 bt_route_s3=bt_snap.slot<bt_snap.count?bt_snap.s3:0;bt_route_s5=bt_snap.slot<bt_snap.count?bt_snap.s5:0;
 bt_snap_init_done=bt_snap.init_done;bt_snap_auto_busy=bt_snap.auto_busy;}
/* Unpack all snapshot fields (route + phones + call state) in one pass, double-buffering
 * names so partial validation failures never blank or corrupt the displayed device list. */
static int bluetooth_owner_apply_snap(void){W tmp[5][64];U32 i,k;int ok=1;
 bluetooth_owner_route_from_snap();
 bt_snap_got_phones=0;bt_snap_got_call=0;
 for(i=0;i<bt_snap.count;i++)if(!bluetooth_saved_name(tmp[i],bt_snap.names[i])){ok=0;break;}
 if(ok){
  for(i=0;i<bt_snap.count;i++){for(k=0;k<64;k++)bt_owner_names[i][k]=tmp[i][k];bt_owner_id[i]=bt_snap.identity[i];}
  bt_owner_count=(int)bt_snap.count;bt_owner_selected=(int)bt_snap.slot;bt_owner_connection=(int)bt_snap.connection;
  bt_owner_pairing=(int)(bt_snap.discoverable||bt_snap.pending);
  bt_owner_has_pin=bt_snap.pin!=0xffffffffu;if(bt_owner_has_pin)bt_owner_pin=bt_snap.pin;
  bt_snap_got_phones=1;}
 if(bt_snap.slot<5&&bt_snap.slot<bt_snap.count&&bt_snap.connection==1){
  bt_call_state=bt_snap.call_state;bt_call_mic=bt_snap.mic;bt_call_audio=bt_snap.audio;bt_call_count=bt_snap.calls;
  bt_dial_identity=(bt_snap.identity[bt_snap.slot]<<3)|bt_snap.slot;bt_snap_got_call=1;}
 return ok;}
static AB_H bluetooth_owner_find(void){
 /* The standalone factory-window guard remains in force. Resolve only the
  * fixed typed endpoint; cache handle across polls until an IPC error invalidates it. */
 if(bt_owner_window_cache)return bt_owner_window_cache;
 if(!bt_owner_find_fn)bt_owner_find_fn=(void*)oemexport(GetModuleHandleW(L("coredll.dll")),L("FindWindowW"));
 bt_owner_window_cache=bt_owner_find_fn?bt_owner_find_fn(AB_CLASS,AB_CLASS):0;
 return bt_owner_window_cache;
}
static AB_U32 bluetooth_owner_worker(void *unused){AB_H window;U32 count,selected,connection,pairing,pending,identity,check,chunk,word,i,j,res;unsigned char name[33];
 (void)unused;bt_snap_got_phones=0;bt_snap_got_call=0;
 window=bluetooth_owner_find();if(!window)return 0;
 if(bt_owner_operation==BT_OWNER_ROUTE_STATE||bt_owner_operation==BT_OWNER_CALL_STATE||bt_owner_operation==BT_OWNER_PHONES){
  if(bluetooth_owner_snapshot(window)){int phones_ok=bluetooth_owner_apply_snap();
   if(bt_owner_operation==BT_OWNER_ROUTE_STATE)return AB_OK;
   if(bt_owner_operation==BT_OWNER_CALL_STATE)return bt_snap_got_call?AB_OK:AB_NOT_READY;
   return phones_ok?AB_OK:AB_NOT_READY;}}
 if(bt_owner_operation==BT_OWNER_ROUTE_STATE)return bluetooth_owner_read_route(window)?AB_OK:AB_NOT_READY;
 if(bt_owner_operation==BT_OWNER_CONTACTS)return bluetooth_contacts_worker(window);
 if(bt_owner_operation==BT_OWNER_CALL_STATE){
  if(!bluetooth_owner_read_route(window))return AB_NOT_READY;
  if(!bluetooth_owner_read(window,2,&bt_call_state)||!bluetooth_owner_read(window,19,&bt_call_mic)||!bluetooth_owner_read(window,20,&bt_call_audio)||!bluetooth_owner_read(window,21,&bt_call_count)||!bluetooth_owner_read(window,7,&selected)||selected>=5||!bluetooth_owner_read(window,10+selected,&identity)||!bluetooth_owner_read(window,1,&connection)||connection!=1)return AB_NOT_READY;
  bt_dial_identity=(identity<<3)|selected;return AB_OK;
 }
 if(bt_owner_operation==AB_DIAL){AB_DIAL_REQUEST request;AB_COPY copy;AB_U32 result=0;U32 now=GetTickCount();
  if(now<=bt_owner_sequence)now=bt_owner_sequence+1;if(!now)now=1;bt_owner_sequence=now;
  request.header.magic=AB_MAGIC;request.header.version=AB_VERSION;request.header.bytes=sizeof(request);request.header.sequence=now;request.header.operation=AB_DIAL;request.header.argument=bt_owner_argument;
  for(i=0;i<40;i++)request.number[i]=bt_dial_number[i];copy.tag=AB_DIAL_COPYDATA;copy.bytes=sizeof(request);copy.data=&request;
  if(!SendMessageTimeout(window,0x4a,0,(U32)&copy,0,250,&result)){bt_owner_window_cache=0;return 0x80000000u;}return result;
 }
 if(bt_owner_operation!=BT_OWNER_PHONES){res=bluetooth_owner_send(window,bt_owner_operation,bt_owner_argument);if(res==0x80000000u||res==0)bt_owner_window_cache=0;return res;}
 if(!bluetooth_owner_read_route(window))return AB_NOT_READY;
 {W tmp[5][64];U32 tmp_id[5];
  if(!bluetooth_owner_read(window,8,&count)||count>5||!bluetooth_owner_read(window,7,&selected)||
     !bluetooth_owner_read(window,1,&connection)||!bluetooth_owner_read(window,9,&pairing)||!bluetooth_owner_read(window,16,&pending))return AB_NOT_READY;
  for(i=0;i<count;i++){
   if(!bluetooth_owner_read(window,10+i,&identity))return AB_NOT_READY;
   for(chunk=0;chunk<11;chunk++){
    if(!bluetooth_owner_read(window,100+i*16+chunk,&word))return AB_NOT_READY;
    for(j=0;j<3;j++)name[chunk*3+j]=(unsigned char)(word>>(j*8));
   }
   if(!bluetooth_owner_read(window,10+i,&check)||check!=identity||!bluetooth_saved_name(tmp[i],name))return AB_NOT_READY;
   tmp_id[i]=identity;
  }
  if(!bluetooth_owner_read(window,8,&check)||check!=count)return AB_NOT_READY;
  /* Publish only after all rows remain identity-consistent. */
  for(i=0;i<count;i++){for(j=0;j<64;j++)bt_owner_names[i][j]=tmp[i][j];bt_owner_id[i]=tmp_id[i];}
  bt_owner_count=(int)count;bt_owner_selected=(int)selected;bt_owner_connection=(int)connection;bt_owner_pairing=(int)(pairing||pending);
  bt_owner_has_pin=bluetooth_owner_read(window,18,&bt_owner_pin);}
 return AB_OK;
}
/* EMULATOR-ONLY preview: BT-DEVICES-EMULATOR-ONLY.marker beside GMarket.exe
 * (staged only by run_isv_native.py --bt-taps; package_usb.py refuses it) fills
 * the devices page with two fake phones, the first connected, and answers every
 * request at once without touching the Bluetooth bridge. */
static int bt_fake=-1;static int gm_boot_sibling(W*out,const W*name);   /* boot-health.c */
static int bluetooth_fake_devices(U32 operation){static const unsigned char*nm[2]={(const unsigned char*)"Test iPhone",(const unsigned char*)"Work Phone"};static const char*ad[2]={"A4C3F0123456","00255B9ABCDE"};int i,k;
 if(bt_fake<0){W path[280];bt_fake=gm_boot_sibling(path,L("BT-DEVICES-EMULATOR-ONLY.marker"))&&GetFileAttributesW(path)!=0xffffffffu;}
 if(!bt_fake)return 0;
 if(operation==AB_CONNECT_SAVED){bt_owner_connection=1;bt_owner_selected=(int)(bt_owner_argument&7);}
 else if(operation==AB_DISCONNECT)bt_owner_connection=0;
 else if(operation==AB_REMOVE&&bt_owner_count>1){bt_owner_count=1;bt_owner_selected=0;}
 if(!bt_owner_snapshot_ready){bt_owner_count=2;bt_owner_connection=1;bt_owner_selected=0;}
 for(i=0;i<2;i++){for(k=0;nm[i][k];k++)bt_owner_names[i][k]=nm[i][k];bt_owner_names[i][k]=0;bt_owner_id[i]=0x100+i;for(k=0;k<12;k++)bt_snap.addresses[i][k]=(unsigned char)ad[i][k];}
 bt_owner_available=1;bt_owner_snapshot_ready=1;bt_owner_snapshot_at=GetTickCount();bt_owner_operation=operation;bt_owner_result=AB_OK;bt_route_state_ready=1;bt_route_call_state=255;
 return 1;}
static void bluetooth_owner_start(U32 operation){
 if(bt_owner_thread||bt_owner_stopping)return;
 if(bluetooth_fake_devices(operation))return;
#ifdef AZERA_STANDALONE
 if(operation>=AB_PLAY&&operation<=AB_DIAL&&operation!=AB_STATE&&!gm_ui_bt_control_ready()){
  bt_owner_result=AB_NOT_READY;bt_request_status=L("Bluetooth service not initialized; request not sent.");return;}
#endif
 if(!bt_owner_create_fn||!bt_owner_exit){H core=GetModuleHandleW(L("coredll.dll"));
  bt_owner_create_fn=core?(void*)oemexport(core,L("CreateThread")):0;
  bt_owner_exit=core?(void*)oemexport(core,L("GetExitCodeThread")):0;}
 if(!bt_owner_create_fn||!bt_owner_exit){bt_owner_available=0;return;}
 bt_owner_operation=operation;bt_owner_started=GetTickCount();bt_owner_checked=bt_owner_started;bt_owner_slow=0;
 bt_owner_thread=bt_owner_create_fn(0,0,bluetooth_owner_worker,0,0,0);
 if(!bt_owner_thread)bt_owner_available=0;
}
static void bluetooth_owner_manage(U32 operation,U32 argument);
static void bluetooth_owner_call(U32 operation,U32 argument);
static void bluetooth_owner_poll(void){U32 result=259,now;
 if(!bt_owner_thread||!bt_owner_exit)return;
 if(!bt_owner_exit(bt_owner_thread,&result)||result==259){
  if(!bt_owner_slow&&GetTickCount()-bt_owner_started>=1000u){bt_owner_slow=1;
   logline(L("BT owner worker still pending; no UI wait, retry or thread termination."));}
  return;
 }
 if(WaitForSingleObject(bt_owner_thread,0)!=0)return;
 if(!CloseHandle(bt_owner_thread)){bt_owner_close_error=GetLastError();return;}bt_owner_thread=0;bt_owner_close_error=0;
 bt_owner_result=result;now=GetTickCount();
 if(result==0||result==0x80000000u)bt_owner_window_cache=0;
 if(bt_owner_operation==AB_PING){bt_owner_available=result==(AB_VALUE|AB_VERSION);
  if(bt_owner_available)bluetooth_owner_start(BT_OWNER_ROUTE_STATE);return;}
 if(bt_owner_operation==BT_OWNER_ROUTE_STATE||bt_owner_operation==BT_OWNER_CALL_STATE||bt_owner_operation==BT_OWNER_PHONES){
  bt_route_state_ready=result==AB_OK;bt_route_state_at=now;
  if(result==AB_OK&&bt_snap_got_phones){bt_owner_snapshot_ready=1;bt_owner_snapshot_at=now;}
  if(result==AB_OK&&bt_snap_got_call){bt_call_ready=1;bt_call_at=now;}
  if(bt_owner_operation==BT_OWNER_PHONES){if(result!=AB_OK)bt_owner_snapshot_ready=0;bt_owner_snapshot_at=now;}
  if(bt_owner_operation==BT_OWNER_CALL_STATE){bt_call_ready=result==AB_OK;bt_call_at=now;}
  if(result==AB_OK&&(bt_owner_operation==BT_OWNER_PHONES||bt_snap_got_phones)){static int logged;
   if(!logged&&bt_snap.magic==AB_SNAP_MAGIC){W t[120],*o;U32 k;logged=1;   /* for pairing without a PIN: what the module is set to */
    o=controller_copy(t,L("Bluetooth module: pairing mode "));o=controller_number(o,(int)bt_snap.pin_mode);o=controller_copy(o,bt_snap.pin!=0xffffffffu?L(", PIN set"):L(", no PIN"));
    o=controller_copy(o,L(", firmware '"));for(k=0;k<23&&bt_snap.firmware[k]>=32&&bt_snap.firmware[k]<127;k++)*o++=(W)bt_snap.firmware[k];*o=0;controller_copy(o,L("'"));logline(t);}
   if(bt_pair_active){
    if(bt_owner_count>bt_pair_count0){bt_pair_active=0;bt_pair_result=BT_PAIR_DONE;bt_request_status=L("Phone paired.");logline(L("Bluetooth: new phone paired."));}
    else if(bt_owner_connection==1){bt_pair_active=0;bt_pair_result=BT_PAIR_DONE;bt_request_status=L("Phone connected.");}
    else if(now-bt_pair_at>=BT_PAIR_MS){bt_pair_active=0;bt_pair_result=BT_PAIR_TIMEOUT;bt_request_status=L("Pairing timed out. Tap Add new device to try again.");logline(L("Bluetooth: pairing timed out (3 min)."));bt_owner_argument=0;bluetooth_owner_start(AB_CANCEL_DISCOVERABLE);}}}
  /* Dispatch any queued user switch/connect/disconnect/call tap immediately after the poll. */
  if(bt_pending_op&&!bt_owner_thread&&!bt_owner_stopping){U32 pop=bt_pending_op,parg=bt_pending_arg;bt_pending_op=0;bt_pending_row=-1;
   if(pop>=AB_ANSWER&&pop<=AB_TRANSFER)bluetooth_owner_call(pop,parg);
   else bluetooth_owner_manage(pop,parg);}
  return;}
 if(bt_owner_operation==AB_DISCOVERABLE){
  if(result==AB_OK){bt_pair_active=1;bt_pair_at=now;bt_pair_count0=bt_owner_count;bt_pair_result=BT_PAIR_NONE;bt_request_status=L("AZERA is visible. Pair it from your phone.");logline(L("Bluetooth: pairing started (car discoverable)."));}
  else{bt_pair_result=BT_PAIR_REFUSED;bt_pair_refused_code=result;
   bt_request_status=result==AB_BUSY?(bt_owner_count>=5?L("5 phones saved: remove one first."):bt_owner_connection==1?L("Disconnect the connected phone first, then add the new one."):L("Bluetooth is busy with a call or voice. Try again shortly.")):
    result==AB_DISCONNECTED?L("The Bluetooth module is not ready yet. Try again in a few seconds."):result==0x80000000u?L("No answer from Bluetooth. Try again."):L("Pairing could not start.");
   logline(bt_request_status);}
  if(result==0||result==AB_NOT_READY)bt_owner_available=0;return;}
 if(bt_owner_operation==AB_CANCEL_DISCOVERABLE){if(bt_pair_active){bt_pair_active=0;bt_pair_result=BT_PAIR_CANCELLED;bt_request_status=L("Pairing cancelled.");}return;}
 if(bt_owner_operation==BT_OWNER_CONTACTS){bt_contacts_ready=result==AB_OK;bt_request_status=result==AB_OK?L("Contacts loaded from selected phone's saved phonebook."):L("Contacts unavailable or syncing; refresh later.");return;}
 if(bt_owner_operation==AB_CONNECT_SAVED||bt_owner_operation==AB_DISCONNECT||bt_owner_operation==AB_REMOVE){
  if(bt_auto_in_flight&&bt_owner_operation==AB_CONNECT_SAVED){
   bt_auto_in_flight=0;
   if(result==AB_OK){bt_auto_done=1;logline(L("Bluetooth: auto-reconnect accepted by bridge."));}
   else if(++bt_auto_tries>=3u){bt_auto_done=1;logline(L("Bluetooth: auto-reconnect deferred to factory cycle."));}
   else{bt_auto_next_at=now+6000u;logline(L("Bluetooth: bridge busy; will retry auto-reconnect in 6 s."));}
   bt_owner_snapshot_at=0;return;}
  if(result!=AB_OK){bt_link_row=-1;bt_remove_id=0;
   bt_request_status=result==AB_BUSY?L("Bluetooth is busy. Try again in a few seconds."):result==AB_DISCONNECTED?(bt_owner_operation==AB_DISCONNECT?L("That phone is not connected."):L("The Bluetooth module is not ready yet.")):
    result==0x80000000u?L("No answer from Bluetooth. Try again."):L("The car refused the request. Refresh and try again.");
   logline(bt_request_status);if(result==0||result==AB_NOT_READY)bt_owner_available=0;}
  else logline(bt_owner_operation==AB_REMOVE?L("Bluetooth: remove sent."):bt_owner_operation==AB_DISCONNECT?L("Bluetooth: disconnect sent."):L("Bluetooth: connect sent."));
  bt_owner_snapshot_at=0;return;}   /* refresh at once */
 if(result==AB_OK)bt_request_status=L("Factory request accepted; phone response unconfirmed.");
 else if(result==AB_BUSY)bt_request_status=L("Factory Bluetooth is busy with a call or voice.");
 else if(result==AB_DISCONNECTED)bt_request_status=L("Factory phone service is disconnected.");
 else if(result==0x80000000u)bt_request_status=L("Factory request timed out; result unknown. No retry sent.");
 else bt_request_status=L("Factory request unavailable or rejected.");
 if(result==0||result==AB_NOT_READY)bt_owner_available=0;
 logline(bt_request_status);
 if(bt_owner_operation>=AB_ANSWER){bt_call_ready=0;bt_call_at=0;}
}
static void bluetooth_owner_probe(void){U32 now=GetTickCount();bluetooth_owner_poll();
 if(!bt_owner_thread&&(!bt_owner_available?(now-bt_owner_checked>=2000u):(now-bt_route_state_at>=3000u&&now-bt_owner_checked>=3000u)))bluetooth_owner_start(AB_PING);
}
static void bluetooth_owner_play(int pause){
#ifdef AZERA_STANDALONE
 if(!gm_ui_bt_control_ready()){bt_owner_result=AB_NOT_READY;bt_request_status=L("Bluetooth service not initialized; request not sent.");return;}
#endif
 if(!bt_owner_available||bt_owner_thread){bt_request_status=L("Factory playback adapter unavailable or busy.");return;}
 if(!bluetooth_source_active()||!bluetooth_route_idle()){
  bt_request_status=L("Select Bluetooth and end call/voice activity first.");return;
 }
 bt_request_status=pause?L("Requesting factory pause..."):L("Requesting factory play...");
 bt_owner_argument=0;bluetooth_owner_start(pause?AB_PAUSE:AB_PLAY);logline(bt_request_status);
}
#ifdef AZERA_STANDALONE
static void bluetooth_owner_transport(int next){
 if(!gm_ui_bt_control_ready()){bt_owner_result=AB_NOT_READY;bt_request_status=L("Bluetooth service not initialized; request not sent.");return;}
 if(!bt_owner_available||bt_owner_thread||!bluetooth_source_active()||!bluetooth_route_idle()){
  bt_request_status=L("Bluetooth music state unavailable or busy; request not sent.");return;}
 bt_owner_argument=0;bt_request_status=L("Requesting track change...");bluetooth_owner_start(next?AB_NEXT:AB_PREVIOUS);
}
#endif
static void bluetooth_owner_phones_refresh(void){if(!bt_owner_available||bt_owner_thread)return;
 bt_owner_argument=0;bluetooth_owner_start(BT_OWNER_PHONES);
}
static void bluetooth_owner_manage(U32 operation,U32 argument){
#ifdef AZERA_STANDALONE
 if(!gm_ui_bt_control_ready()){bt_owner_result=AB_NOT_READY;bt_request_status=L("Bluetooth service not initialized; request not sent.");return;}
#endif
 if(!bt_owner_available||bt_owner_thread||!bluetooth_route_idle()){bt_request_status=L("Phone controls unavailable or busy.");bt_link_row=-1;return;}
 if((operation==AB_CONNECT_SAVED||operation==AB_DISCONNECT||operation==AB_REMOVE)&&(!bt_owner_snapshot_ready||GetTickCount()-bt_owner_snapshot_at>6000u)){bt_request_status=L("Refresh phones before connecting.");bt_link_row=-1;return;}
 bt_owner_argument=argument;bt_request_status=L("Requesting factory phone operation...");bluetooth_owner_start(operation);
}
static void bluetooth_owner_call(U32 operation,U32 argument){
#ifdef AZERA_STANDALONE
 if(!gm_ui_bt_control_ready()){bt_owner_result=AB_NOT_READY;bt_request_status=L("Bluetooth service not initialized; request not sent.");return;}
 if(!bluetooth_standalone_voice_idle()){bt_request_status=L("Phone controls held: voice busy or app closing.");return;}
#endif
 if(!bt_owner_available||bt_owner_thread||!bt_call_ready||GetTickCount()-bt_call_at>3000u){bt_request_status=L("Phone call state unavailable; refresh first.");return;}
 if(operation==AB_DIAL){int n=0;while(n<40&&bt_dial_number[n])n++;if(n<3||n>32){bt_request_status=L("Enter at least 3 digits; short codes are speed dial in Hyundai.");return;}if(bt_dial_contact_identity&&bt_dial_contact_identity!=bt_dial_identity){bt_request_status=L("Contact belongs to a different phone; refresh contacts.");return;}argument=bt_dial_identity;}
 bt_owner_argument=argument;bt_request_status=L("Requesting phone call operation...");bluetooth_owner_start(operation);
}
static U32 bluetooth_contacts_worker(AB_H window){
 const W*source=L("\\DiskA3\\Bluetooth\\PBDB.dat"),*snapshot=L("\\DiskA3\\GMarketRecovery\\HomebrewContacts.snapshot.dat");
 H core=GetModuleHandleW(L("coredll.dll")),file,fh;U32 slot,id,after,word,i,j,high=0,size,w0=0,w1=0;int rows=0,result=AB_NOT_READY,rc,used_snap=0,cache_hit=0;void*db=0,*statement=0;W query[256],*p;unsigned char address[13];
 int(*copyfile)(const W*,const W*,int)=(void*)oemexport(core,L("CopyFileW"));
 int(*removefile)(const W*)=(void*)oemexport(core,L("DeleteFileW"));
 U32(*filesize)(H,U32*)=(void*)oemexport(core,L("GetFileSize"));
 H(*load)(const W*)=(void*)oemexport(core,L("LoadLibraryW"));
 H(*findfirst)(const W*,void*)=(void*)oemexport(core,L("FindFirstFileW"));
 int(*findclose)(H)=(void*)oemexport(core,L("FindClose"));
 int(*open)(const W*,void**);int(*prepare)(void*,const W*,int,void**,const W**);int(*step)(void*);int(*finalize)(void*);int(*close)(void*);const W*(*column)(void*,int);int(*bytes)(void*,int);
 bt_contacts_count=0;bt_contacts_more=0;
 if(!copyfile||!removefile||!filesize||!load)return result;
 if(bluetooth_owner_snapshot(window)&&bt_snap.slot<5&&bt_snap.slot<bt_snap.count){
  slot=bt_snap.slot;id=bt_snap.identity[slot];
  for(i=0;i<12;i++){unsigned char ch=bt_snap.address[i];if(!((ch>='0'&&ch<='9')||(ch>='A'&&ch<='F')||(ch>='a'&&ch<='f')))return result;address[i]=ch;}
  address[12]=0;used_snap=1;
 }else{
  if(!bluetooth_owner_read(window,7,&slot)||slot>=5||!bluetooth_owner_read(window,10+slot,&id))return result;
  for(i=0;i<4;i++){if(!bluetooth_owner_read(window,200+i,&word))return result;for(j=0;j<3;j++){unsigned char ch=(unsigned char)(word>>(j*8));if(!((ch>='0'&&ch<='9')||(ch>='A'&&ch<='F')||(ch>='a'&&ch<='f')))return result;address[i*3+j]=ch;}}address[12]=0;}
 /* Do not copy a database with an active rollback journal. SQLite opens only
  * the disposable private snapshot; it never opens the factory database. */
 if(GetFileAttributesW(L("\\DiskA3\\Bluetooth\\PBDB.dat-journal"))!=0xffffffffu||GetFileAttributesW(L("\\DiskA3\\Bluetooth\\PBDB.dat-wal"))!=0xffffffffu)return result;
 {U32 fd[150];fh=(findfirst&&findclose)?findfirst(source,fd):(H)0xffffffffu;if(fh!=(H)0xffffffffu){w0=fd[5];w1=fd[6];high=fd[7];size=fd[8];findclose(fh);}
  else{file=CreateFileW(source,0x80000000u,3,0,3,0x80,0);if(file==(H)0xffffffffu)return result;size=filesize(file,&high);CloseHandle(file);}}
 if(high||size<512||size>8388608)return result;
 /* Reuse cached snapshot if phone identity + PBDB.dat size/timestamp are unchanged. */
 if(bt_c_cache_valid&&bt_c_cache_slot==slot&&bt_c_cache_id==id&&bt_c_cache_size==size&&bt_c_cache_w0==w0&&bt_c_cache_w1==w1&&GetFileAttributesW(snapshot)!=0xffffffffu){
  cache_hit=1;for(i=0;i<12;i++)if(bt_c_cache_addr[i]!=address[i])cache_hit=0;}
 if(!cache_hit){
  bt_c_cache_valid=0;
  if(!copyfile(source,snapshot,0))return result;
  if(GetFileAttributesW(L("\\DiskA3\\Bluetooth\\PBDB.dat-journal"))!=0xffffffffu||GetFileAttributesW(L("\\DiskA3\\Bluetooth\\PBDB.dat-wal"))!=0xffffffffu){removefile(snapshot);return result;}
  bt_c_cache_slot=slot;bt_c_cache_id=id;bt_c_cache_size=size;bt_c_cache_w0=w0;bt_c_cache_w1=w1;
  for(i=0;i<13;i++)bt_c_cache_addr[i]=address[i];bt_c_cache_valid=1;}
 if(!bt_c_sqlite_lib)bt_c_sqlite_lib=load(L("\\DiskA\\application\\BT\\sqlite.dll"));
 if(!bt_c_sqlite_lib)goto done;
 open=(void*)oemexport(bt_c_sqlite_lib,L("sqlite3_open16"));prepare=(void*)oemexport(bt_c_sqlite_lib,L("sqlite3_prepare16"));step=(void*)oemexport(bt_c_sqlite_lib,L("sqlite3_step"));finalize=(void*)oemexport(bt_c_sqlite_lib,L("sqlite3_finalize"));close=(void*)oemexport(bt_c_sqlite_lib,L("sqlite3_close"));column=(void*)oemexport(bt_c_sqlite_lib,L("sqlite3_column_text16"));bytes=(void*)oemexport(bt_c_sqlite_lib,L("sqlite3_column_bytes16"));
 if(!open||!prepare||!step||!finalize||!close||!column||!bytes)goto done;
 if(open(snapshot,&db)!=0){bt_c_cache_valid=0;removefile(snapshot);goto done;}
 p=controller_copy(query,L("SELECT DISPLAY_NAME,MOBILE_PHONE,HOME_PHONE,OFFICE_PHONE FROM PBTABLE_"));for(i=0;i<12;i++)*p++=address[i];p=controller_copy(p,L(" ORDER BY DISPLAY_NAME,ENTRY_ID LIMIT 5 OFFSET "));controller_signed_number(p,(int)(bt_contacts_page*4));
 if(bt_contacts_page>25000||prepare(db,query,-1,&statement,0)!=0)goto done;
 while((rc=step(statement))==100){if(rows==4){bt_contacts_more=1;break;}
  for(i=0;i<4;i++){const W*value=column(statement,(int)i);int length=bytes(statement,(int)i),limit=i?33:52,k;W*out=i?bt_contacts_numbers[rows][i-1]:bt_contacts_names[rows];
   if(!value||length<0||(length&1)||length/2>limit)goto done;
   for(k=0;k<length/2;k++){W ch=value[k];if(ch<32||ch==127||(ch>=0xd800&&ch<=0xdfff))goto done;if(i&&!((ch>='0'&&ch<='9')||(k==0&&ch=='+')||ch==' '||ch=='-'||ch=='('||ch==')'))goto done;out[k]=ch;}out[k]=0;
  }rows++;
 }
 if(rc!=101&&!(rc==100&&rows==4))goto done;
 if(used_snap){
  if(!bluetooth_owner_snapshot(window)||bt_snap.slot!=slot||bt_snap.slot>=bt_snap.count||bt_snap.identity[slot]!=id)goto done;
  for(i=0;i<12;i++)if(bt_snap.address[i]!=address[i])goto done;
 }else{
  if(!bluetooth_owner_read(window,7,&after)||after!=slot||!bluetooth_owner_read(window,10+slot,&after)||after!=id)goto done;
  for(i=0;i<4;i++){if(!bluetooth_owner_read(window,200+i,&word))goto done;for(j=0;j<3;j++)if((unsigned char)(word>>(j*8))!=address[i*3+j])goto done;}}
 bt_contacts_identity=(id<<3)|slot;bt_contacts_count=rows;result=AB_OK;
done:
 if(statement)finalize(statement);if(db&&close)close(db);return result;
}

/* Homebrew Bluetooth pages. State comes from the original OEM getters;
 * sending a command never changes connection/source/playback state locally. */
static int bt_menu_open,bt_menu_page;
static CACHE bt_modal_sky;
static void bluetooth_menu_background(H dc){int y;U32 sky;H target;
 if(!bt_modal_sky.dc&&cache_create(&bt_modal_sky,dc,800,480)){
  target=bt_modal_sky.dc;for(y=0;y<480;y+=8){sky=y<240?rgb(160,212,234):rgb(160+(y-240)*62/240,212+(y-240)*19/240,234+(y-240)*4/240);shape(target,0,0,y,800,8,0,sky,sky,1);}
 }
 if(bt_modal_sky.dc)BitBlt(dc,0,0,800,480,bt_modal_sky.dc,0,0,0x00cc0020);
 else for(y=0;y<480;y+=8){sky=y<240?rgb(160,212,234):rgb(160+(y-240)*62/240,212+(y-240)*19/240,234+(y-240)*4/240);shape(dc,0,0,y,800,8,0,sky,sky,1);}
}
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
/* Faster reconnect: during the first 3 minutes, with the Bluetooth menu closed,
 * find the bridge, wait for btNeoP init (+0x2F94) to complete and auto-connect
 * not already busy, then request the last-used saved phone (retrying up to 3x
 * if the bridge reports busy). */
#define BT_AUTO_WINDOW_MS 180000u
static void bluetooth_auto_connect(void){U32 now=GetTickCount(),slot;
 if(bt_auto_done||bt_menu_open||bt_owner_stopping||bt_auto_in_flight)return;
 if(!bt_auto_started)bt_auto_started=now|1u;
 if(now-bt_auto_started>=BT_AUTO_WINDOW_MS){bt_auto_done=1;return;}
 if(bt_owner_thread)return;
 if(!bt_owner_available){if(now-bt_owner_checked>=1500u)bluetooth_owner_start(AB_PING);return;}
 if(!bt_owner_snapshot_ready||now-bt_owner_snapshot_at>=1500u){bluetooth_owner_phones_refresh();return;}
 if(bt_route_module!=1||!bt_snap_init_done)return;              /* module or 31-cmd init still starting */
 if(bt_owner_connection==1){bt_auto_done=1;logline(L("Bluetooth: a phone is already connected; no reconnect request needed."));return;}
 if(bt_owner_count<=0){bt_auto_done=1;return;}
 if(bt_snap_auto_busy)return;                                   /* factory auto-connect already active */
 if(bt_auto_next_at&&(int)(now-bt_auto_next_at)<0)return;
 if(!bluetooth_route_idle()){if(!bt_auto_logged){bt_auto_logged=1;logline(L("Bluetooth: reconnect waits for the car link / reverse / call to be idle."));}return;}
 slot=bt_owner_selected>=0&&bt_owner_selected<bt_owner_count?(U32)bt_owner_selected:0u;
 bt_auto_in_flight=1;logline(L("Bluetooth: asking the bridge to reconnect the last phone."));
 bluetooth_owner_manage(AB_CONNECT_SAVED,(bt_owner_id[slot]<<3)|slot);
 if(!bt_owner_thread)bt_auto_in_flight=0;}
static int gm_call_cs_active(void);
static void gm_call_cs_start(int demo,U32 now);
static void gm_call_cs_poll(U32 now);
static void bluetooth_menu_poll(void){U32 result=259;
 bluetooth_owner_poll();
#ifdef AZERA_STANDALONE
 bluetooth_auto_connect();
 if(!bt_owner_stopping&&!bt_owner_thread&&bt_owner_available&&(gm_call_cs_active()||(!bt_menu_open&&bt_owner_connection==1))){
  U32 gap=gm_call_cs_active()?400u:1200u;
  if((U32)(GetTickCount()-bt_route_state_at)>=gap)bluetooth_owner_start(BT_OWNER_ROUTE_STATE);
 }
#endif
 gm_call_cs_poll(GetTickCount());
 if(bt_menu_open&&!bt_owner_stopping){bluetooth_owner_probe();
  if(bt_menu_page==1&&!bt_owner_thread&&bt_owner_available&&GetTickCount()-bt_owner_snapshot_at>=(bt_link_row>=0||bt_remove_id?500u:bt_pair_active?1000u:2000u))bluetooth_owner_phones_refresh();
  if(bt_menu_page==0&&!bt_owner_thread&&bt_owner_available&&(U32)(GetTickCount()-bt_route_state_at)>=1000u)bluetooth_owner_start(BT_OWNER_ROUTE_STATE);
  if(bt_menu_page==2&&!bt_owner_thread&&bt_owner_available&&GetTickCount()-bt_call_at>=1000u)bluetooth_owner_start(BT_OWNER_CALL_STATE);
  if(bt_menu_page==3&&bt_contacts_requested&&!bt_owner_thread&&bt_owner_available){bt_contacts_requested=0;bluetooth_owner_start(BT_OWNER_CONTACTS);}
 }
 if(!bt_saved_thread||!bt_saved_exitcode)return;
 /* A completed thread is the publication boundary for the parsed rows.
  * Never wait or terminate a thread blocked in a filesystem driver. */
 if(!bt_saved_exitcode(bt_saved_thread,&result)||result==259){
  if(!bt_saved_slow&&GetTickCount()-bt_saved_started>=2500u){
   bt_saved_slow=1;bt_saved_status=L("Phone list read is slow; other controls remain available.");
   logline(L("BT saved phones: background read still pending; no UI wait or duplicate worker."));
  }return;
 }
 if(WaitForSingleObject(bt_saved_thread,0)!=0)return;
 if(!CloseHandle(bt_saved_thread)){bt_saved_close_error=GetLastError();return;}bt_saved_thread=0;bt_saved_close_error=0;
 if(result==0){bt_saved_count=bt_saved_result_count;bt_saved_status=bt_saved_count?L("Saved pairing history; current connection is separate."):L("No saved phones in the factory backup.");}
 else bt_saved_status=result==2?L("Saved phone list missing or busy."):result==4?L("Saved phone count invalid."):result==5?L("Saved phone names malformed."):L("Saved phone file unreadable or wrong size.");
 logline(result?L("BT saved phones: background read failed; file left untouched."):L("BT saved phones: read-only list refreshed; no connection inferred or file write."));
}
static void bluetooth_workers_shutdown(void){
 bt_owner_stopping=1;bt_contacts_requested=0;bt_pending_op=0;bt_pending_row=-1;
 bluetooth_contacts_cache_clear();
 /* Retain handles and inline payloads until the actual jobs terminate. */
 bt_request_status=L("Finishing phone work before closing...");
}
static int bluetooth_workers_drained(void){return !bt_owner_thread&&!bt_saved_thread&&!bt_owner_close_error&&!bt_saved_close_error;}
static void bluetooth_saved_refresh(void){H core;H(*create)(void*,U32,U32(*)(void*),void*,U32,U32*);
 bluetooth_menu_poll();if(bt_saved_thread||bt_owner_stopping)return;
 bt_saved_count=0;bt_saved_result_count=0;bt_saved_slow=0;
 core=GetModuleHandleW(L("coredll.dll"));create=(void*)oemexport(core,L("CreateThread"));
 bt_saved_exitcode=(void*)oemexport(core,L("GetExitCodeThread"));
 if(!create||!bt_saved_exitcode){bt_saved_status=L("Saved phone background reader unavailable.");logline(L("BT saved phones: thread APIs unavailable; no synchronous read attempted."));return;}
 bt_saved_status=L("Reading saved phones...");bt_saved_started=GetTickCount();
 bt_saved_thread=create(0,0,bluetooth_saved_worker,0,0,0);
 if(!bt_saved_thread){bt_saved_status=L("Saved phone background reader could not start.");logline(L("BT saved phones: worker launch failed; no synchronous read attempted."));}
}
static void bluetooth_menu_button(H dc,const W*text,int x,int y,int width,int enabled){
 shape(dc,1,x,y,width,38,22,enabled?rgb(227,255,251):rgb(225,231,225),rgb(72,117,171),2);
 if(!gm_action_caption(dc,text,x,y,width,38,enabled))label(dc,text,x+3,y+1,width-6,36,18,enabled?rgb(29,61,99):rgb(105,121,131),0);
}
static void bluetooth_menu_show(void){
 bt_menu_open=1;bt_menu_page=0;selected=3;bt_auto_done=1;bluetooth_poll();
 if(!bt_owner_thread)bluetooth_owner_start(AB_PING);
 logline(L("Homebrew Bluetooth music menu opened; OEM connection/source state only."));
}
static void bluetooth_menu_open_page(int page){
 if(bt_owner_stopping)return;
 bluetooth_menu_show();bt_menu_page=page;
 if(page==1){if(bt_owner_available)bluetooth_owner_phones_refresh();else bluetooth_saved_refresh();}
 if(page==2){bt_call_ready=0;bt_call_at=0;bt_request_status=L("Phone call state unavailable; waiting for Bluetooth service.");}
 if(page==3){bt_contacts_page=0;bt_contacts_ready=0;bt_contacts_requested=1;bt_request_status=L("Saved contacts unavailable; waiting for Bluetooth service.");}
#ifdef AZERA_STANDALONE
 if(page==0||page==2)bt_request_status=L("Bluetooth service not initialized. Controls unavailable.");
#endif
}
static const W*bluetooth_call_text(void){if(!bt_call_ready)return L("Phone call state unavailable");
 if(bt_call_state==255)return L("Phone ready");if(bt_call_state==0)return L("Call connected");if(bt_call_state==1)return L("Call held; switching unsupported");if(bt_call_state==2||bt_call_state==3||bt_call_state==8)return L("Outgoing call");if(bt_call_state==4||bt_call_state==5)return L("Incoming / waiting call");return L("Phone call state unknown");}
static void bluetooth_dial_key(unsigned char ch){int n=0;if(bt_owner_thread)return;
 if(bt_call_ready&&bt_call_state==0){if(ch!=8&&ch!='+')bluetooth_owner_call(AB_DTMF,ch);return;}
 while(n<32&&bt_dial_number[n])n++;if(ch==8){if(n)n--;}else if(n<32&&(ch!='+'||n==0))bt_dial_number[n++]=ch;
 {int i;for(i=n;i<40;i++)bt_dial_number[i]=0;}bt_dial_contact_identity=0;for(n=0;n<40;n++)bt_dial_display[n]=bt_dial_number[n];
}
static void bluetooth_contact_choose(int row,int kind){int i,n=0;const W*number;
 if(bt_owner_thread||!bt_contacts_ready||row>=bt_contacts_count)return;number=bt_contacts_numbers[row][kind];
 for(i=0;number[i]&&i<34;i++){W ch=number[i];if((ch>='0'&&ch<='9')||(ch=='+'&&n==0)){if(n>=32)return;bt_dial_number[n++]=(unsigned char)ch;}else if(ch!=' '&&ch!='-'&&ch!='('&&ch!=')')return;}
 bt_dial_number[n]=0;for(i=n+1;i<40;i++)bt_dial_number[i]=0;for(i=0;i<40;i++)bt_dial_display[i]=bt_dial_number[i];
 bt_dial_contact_identity=bt_contacts_identity;bt_menu_page=2;bt_call_ready=0;bt_call_at=0;bt_request_status=L("Contact selected. Review number, then tap Call.");
}
static void bluetooth_menu_draw_inner(H dc){W text[180],*out;int idle;
 if(!bt_menu_open)return;idle=bluetooth_route_idle();
 shape(dc,1,214,82,582,331,30,rgb(110,160,197),rgb(110,160,197),1);
 shape(dc,1,218,78,574,331,30,rgb(255,253,230),rgb(72,117,171),3);
 label(dc,L("Bluetooth"),232,83,425,29,24,rgb(29,61,99),0);
 bluetooth_menu_button(dc,L("Close"),696,84,84,1); /* tabs removed: each page opens from its own tile */
 if(bt_menu_page==0){
  gm_status_label(dc,bluetooth_connection_text(),231,170,548,28,20,rgb(29,61,99),0);
  label(dc,bluetooth_source_active()?L("Audio source: Bluetooth"):bt_route_pending?L("Audio source: waiting for Hyundai"):L("Audio source: Bluetooth not active"),231,201,548,24,17,rgb(72,117,171),0);
  label(dc,bluetooth_song_text(),231,231,548,25,16,rgb(72,117,171),0);
  bluetooth_menu_button(dc,L("Previous"),232,266,170,bluetooth_connected()&&idle);
  bluetooth_menu_button(dc,L("Next"),417,266,170,bluetooth_connected()&&idle);
  bluetooth_menu_button(dc,L("Use Bluetooth"),602,266,178,bluetooth_route_available()&&idle&&!bt_route_pending);
  bluetooth_menu_button(dc,L("Play"),232,310,170,bt_owner_available&&!bt_owner_thread&&idle&&bluetooth_source_active());
  bluetooth_menu_button(dc,L("Pause"),417,310,170,bt_owner_available&&!bt_owner_thread&&idle&&bluetooth_source_active());
  if(bt_owner_available)bluetooth_menu_button(dc,L("Stop"),602,310,178,!bt_owner_thread&&idle&&bluetooth_source_active());
  else gm_status_label(dc,L("Service unavailable"),602,313,178,34,15,rgb(72,117,171),0);
  gm_status_label(dc,bluetooth_request_text(),231,354,548,43,16,rgb(29,61,99),0);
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
   }else gm_status_label(dc,bluetooth_request_text(),231,370,548,30,15,rgb(29,61,99),0);
  }else{
  bluetooth_menu_button(dc,L("Add phone"),232,168,170,0);
  bluetooth_menu_button(dc,L("Cancel pairing"),417,168,170,0);
  bluetooth_menu_button(dc,L("Refresh"),658,168,122,1);
  for(i=0;i<bt_saved_count;i++){shape(dc,1,234,211+i*25,542,24,12,rgb(227,255,251),rgb(72,117,171),1);label(dc,bt_saved_names[i],242,211+i*25,526,24,17,rgb(29,61,99),0);}
  gm_status_label(dc,bt_saved_status,231,339,548,27,15,rgb(72,117,171),0);
  label(dc,L("Bluetooth service unavailable. Pairing controls are not ready."),231,374,548,25,15,rgb(29,61,99),0);
  }
 }else if(bt_menu_page==2){
  label(dc,bt_dial_display[0]?bt_dial_display:L("Choose a contact to call"),232,166,548,28,20,rgb(29,61,99),0);
  gm_status_label(dc,bluetooth_call_text(),232,195,548,24,17,rgb(72,117,171),0);
  bluetooth_menu_button(dc,L("Call"),362,225,136,gm_ui_bt_control_ready()&&bt_call_ready&&bt_call_state==255&&!bt_owner_thread);
  bluetooth_menu_button(dc,L("Answer"),511,225,138,gm_ui_bt_control_ready()&&bt_call_ready&&(bt_call_state==4||bt_call_state==5)&&!bt_owner_thread);
  bluetooth_menu_button(dc,L("Hang up"),362,263,136,gm_ui_bt_control_ready()&&bt_call_ready&&bt_call_state!=255&&!bt_owner_thread);
  bluetooth_menu_button(dc,L("Contacts"),511,263,138,bt_owner_available&&!bt_owner_thread);
  bluetooth_menu_button(dc,bt_call_mic?L("Unmute"):L("Mute"),362,301,136,gm_ui_bt_control_ready()&&bt_call_ready&&bt_call_state==0&&!bt_owner_thread);
  bluetooth_menu_button(dc,L("Audio transfer"),511,301,138,gm_ui_bt_control_ready()&&bt_call_ready&&bt_call_state==0&&!bt_owner_thread);
  bluetooth_menu_button(dc,L("Test call"),426,340,158,!gm_call_cs_active());
  gm_status_label(dc,bluetooth_request_text(),231,378,548,25,14,rgb(29,61,99),0);
 }else if(bt_menu_page==3){int i;
  bluetooth_menu_button(dc,L("Previous"),232,166,150,!bt_owner_thread&&bt_contacts_page>0);
  bluetooth_menu_button(dc,L("Next"),392,166,130,!bt_owner_thread&&bt_contacts_ready&&bt_contacts_more);
  bluetooth_menu_button(dc,L("Refresh"),532,166,120,!bt_owner_thread);
  bluetooth_menu_button(dc,L("Dialer"),662,166,118,1);
  if(bt_contacts_ready)for(i=0;i<bt_contacts_count;i++){
   label(dc,bt_contacts_names[i],232,208+i*39,286,36,16,rgb(29,61,99),0);
   bluetooth_menu_button(dc,L("Mobile"),524,208+i*39,82,bt_contacts_numbers[i][0][0]&&!bt_owner_thread);
   bluetooth_menu_button(dc,L("Home"),611,208+i*39,82,bt_contacts_numbers[i][1][0]&&!bt_owner_thread);
   bluetooth_menu_button(dc,L("Work"),698,208+i*39,82,bt_contacts_numbers[i][2][0]&&!bt_owner_thread);
  }
  label(dc,bt_owner_thread?L("Reading selected phone contacts..."):bt_contacts_ready&&!bt_contacts_count?L("No saved contacts for this phone."):bluetooth_request_text(),231,377,548,27,14,rgb(29,61,99),0);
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
static int bluetooth_menu_tap_inner(int x,int y){
 if(!bt_menu_open)return 0;
 if(x<218||x>=792||y<78||y>=409)return 1;
 if(x>=696&&y>=84&&y<122){bt_menu_open=0;logline(L("Bluetooth menu Back; audio routing preserved."));return 1;}
 /* tab row removed */
 if(bt_menu_page==2){
  if(y>=225&&y<263){if(x>=362&&x<498)bluetooth_owner_call(AB_DIAL,0);else if(x>=511&&x<649)bluetooth_owner_call(AB_ANSWER,0);return 1;}
  if(y>=263&&y<301){if(x>=362&&x<498)bluetooth_owner_call(AB_HANGUP,0);else if(x>=511&&x<649&&!bt_owner_thread&&bt_owner_available){bt_menu_page=3;bt_contacts_page=0;bt_contacts_ready=0;bluetooth_owner_start(BT_OWNER_CONTACTS);}return 1;}
  if(y>=301&&y<339){if(x>=362&&x<498)bluetooth_owner_call(AB_MIC,!bt_call_mic);else if(x>=511&&x<649)bluetooth_owner_call(AB_TRANSFER,bt_call_audio==0?1:0);return 1;}
  if(y>=340&&y<378&&x>=426&&x<584){gm_call_cs_start(1,GetTickCount());return 1;}
 }
 if(bt_menu_page==3){
  if(y>=166&&y<204){if(x>=662){bt_menu_page=2;bt_call_at=0;}else if(!bt_owner_thread&&bt_owner_available){if(x>=232&&x<382&&bt_contacts_page)bt_contacts_page--;else if(x>=392&&x<522&&bt_contacts_more)bt_contacts_page++;else if(x<532||x>=652)return 1;bt_contacts_ready=0;bluetooth_owner_start(BT_OWNER_CONTACTS);}return 1;}
  if(y>=208&&y<364&&x>=524&&x<780){int row=(y-208)/39,kind=(x-524)/87;if(kind<3)bluetooth_contact_choose(row,kind);return 1;}
 }
 if(bt_menu_page==1&&bt_owner_available){
  if(y>=168&&y<206){if(x>=658&&x<780)bluetooth_owner_phones_refresh();else if(x>=232&&x<402&&bt_owner_snapshot_ready&&bt_owner_connection!=1&&bt_owner_count<5&&!bt_owner_pairing)bluetooth_owner_manage(AB_DISCOVERABLE,0);else if(x>=417&&x<587&&bt_owner_snapshot_ready&&bt_owner_pairing)bluetooth_owner_manage(AB_CANCEL_DISCOVERABLE,0);return 1;}
  if(x>=650&&x<780&&y>=211&&y<336){int i=(y-211)/25;
   if(bt_owner_snapshot_ready&&i<bt_owner_count)bluetooth_owner_manage(AB_CONNECT_SAVED,(bt_owner_id[i]<<3)|(U32)i);
   return 1;
  }
 }
 if(bt_menu_page==1&&x>=658&&x<780&&y>=168&&y<206){bluetooth_saved_refresh();return 1;}
 if(bt_menu_page==4&&x>=232&&x<472&&y>=313&&y<351){bt_diag_mark_report();return 1;}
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


static void bluetooth_menu_draw(H dc);static int bluetooth_menu_tap(int x,int y);
#include "pages.c"
#include "call-cutscene.c"
/* ---- Bluetooth devices (iPhone-style), centered. Opened from Phone > Pair phone. ---- */
#define GM_BT_SHIFT 105 /* legacy panel 214..796 drawn centered on the 800 px screen */
enum{GM_BT_L=100,GM_BT_W=600,GM_BT_ROW0=104,GM_BT_ROWH=46};
/* Bluetooth engine mode switcher (Fast Bridge <-> Standard Bridge <-> Factory BT).
 * Persisted as marker files next to GMarket.exe (\DiskA3\GMarket\bt-standard.txt
 * or bt-factory.txt) and read by GMarketBoot (install/bt-bridge.h) at startup. */
static int bt_engine_mode=-1;   /* 0=Fast, 1=Standard (stock timing), 2=Factory */
static int bluetooth_engine_mode_read(void){W p[280];
 if(bt_engine_mode>=0)return bt_engine_mode;
 bt_engine_mode=0;
 if(gm_boot_sibling(p,L("bt-factory.txt"))&&GetFileAttributesW(p)!=0xffffffffu)bt_engine_mode=2;
 else if(gm_boot_sibling(p,L("bt-standard.txt"))&&GetFileAttributesW(p)!=0xffffffffu)bt_engine_mode=1;
 return bt_engine_mode;}
static void bluetooth_engine_mode_cycle(void){W pf[280],ps[280];H f;U32 n=0;int next=(bluetooth_engine_mode_read()+1)%3;
 if(!gm_boot_sibling(pf,L("bt-factory.txt"))||!gm_boot_sibling(ps,L("bt-standard.txt"))){
  bt_request_status=L("BT mode switch requires installed G Market.");return;}
 DeleteFileW(pf);DeleteFileW(ps);
 if(next==1){f=CreateFileW(ps,0x40000000u,0,0,2,0x80,0);if(f!=(H)0xffffffffu){WriteFile(f,"std\r\n",5,&n,0);CloseHandle(f);}}
 else if(next==2){f=CreateFileW(pf,0x40000000u,0,0,2,0x80,0);if(f!=(H)0xffffffffu){WriteFile(f,"off\r\n",5,&n,0);CloseHandle(f);}}
 bt_engine_mode=next;
 bt_request_status=next==0?L("BT mode: Fast (applies next restart)."):next==1?L("BT mode: Standard timing (applies next restart)."):L("BT mode: Factory Bluetooth (applies next restart).");
 logline(bt_request_status);}
/* Connect / disconnect in flight: which row, since when (cleared when the
 * snapshot shows the result, or after BT_LINK_MS). */
#define BT_LINK_MS 25000u
static int bt_link_row=-1;static int bt_link_disconnect;static U32 bt_link_at;
static void bluetooth_link_track(void){int done;if(bt_link_row<0)return;
 done=bt_link_disconnect?!(bt_owner_connection==1&&bt_owner_selected==bt_link_row):(bt_owner_connection==1&&bt_owner_selected==bt_link_row);
 if(bt_owner_snapshot_ready&&done){bt_request_status=bt_link_disconnect?L("Disconnected."):L("Connected.");logline(bt_link_disconnect?L("Bluetooth: phone disconnected."):L("Bluetooth: phone connected."));bt_link_row=-1;return;}
 if(GetTickCount()-bt_link_at>=BT_LINK_MS){bt_request_status=bt_link_disconnect?L("The phone did not disconnect. Try again."):L("Could not connect. Check that Bluetooth is on and the phone is nearby.");logline(bt_request_status);bt_link_row=-1;}}
static void bluetooth_link_request(int i,int disconnect){U32 op,arg;
 if(!bt_owner_available||!bt_owner_snapshot_ready||i<0||i>=bt_owner_count)return;
 if(!bluetooth_route_idle()){bt_request_status=L("Bluetooth is busy (call or voice). Try again shortly.");return;}
 op=disconnect?AB_DISCONNECT:AB_CONNECT_SAVED;arg=(bt_owner_id[i]<<3)|(U32)i;
 bt_link_row=i;bt_link_disconnect=disconnect;bt_link_at=GetTickCount();
 bt_request_status=disconnect?L("Disconnecting..."):bt_owner_connection==1?L("Switching phones..."):L("Connecting...");
 if(bt_owner_thread){   /* background refresh in flight: queue so the tap is never dropped */
  bt_pending_op=op;bt_pending_arg=arg;bt_pending_row=i;bt_pending_disc=disconnect;return;}
 bt_pending_op=0;bt_pending_row=-1;
 bluetooth_owner_manage(op,arg);
 if(bt_link_row==i)bt_request_status=disconnect?L("Disconnecting..."):bt_owner_connection==1?L("Switching phones..."):L("Connecting...");}
/* Bluetooth devices, iPhone style. Every saved phone is a row with its own
 * Connect / Switch / Disconnect button; tapping the phone itself opens its info
 * (status, address) with Connect/Disconnect and Remove device. "Add new device"
 * makes the car visible for pairing. Header pill switches BT Fast / Std / Factory. */
static int bt_info_row=-1;static U32 bt_info_id,bt_remove_armed_at,bt_remove_at;
static int gm_bt_return=-1;   /* page to go back to when the devices page closes */
#define BT_BTN_W 130
static void bluetooth_devices_close(void){bt_menu_open=0;bt_info_row=-1;bt_pending_op=0;bt_pending_row=-1;if(gm_bt_return>=0){gm_page=gm_bt_return;gm_bt_return=-1;}}
static void gm_bt_devices_open(int from){gm_cs_open(GM_MODE_LOCAL);gm_bt_return=from;gm_page=2;bt_info_row=-1;bluetooth_menu_open_page(1);}
static void bluetooth_remove_track(void){int i,found=0;if(!bt_remove_id)return;
 if(bt_owner_snapshot_ready){for(i=0;i<bt_owner_count;i++)if(bt_owner_id[i]==bt_remove_id)found=1;
  if(!found){bt_remove_id=0;bt_request_status=L("Device removed.");logline(L("Bluetooth: phone removed."));return;}}
 if(GetTickCount()-bt_remove_at>=BT_LINK_MS){bt_remove_id=0;bt_request_status=L("The device was not removed. Try again.");logline(bt_request_status);}}
static void bluetooth_remove_request(int i){
 if(!bt_owner_available||!bt_owner_snapshot_ready||i<0||i>=bt_owner_count)return;
 if(!bluetooth_route_idle()){bt_request_status=L("Bluetooth is busy (call or voice). Try again shortly.");return;}
 bt_remove_id=bt_owner_id[i];bt_remove_at=GetTickCount();bt_info_row=-1;
 if(bt_owner_thread){bt_pending_op=AB_REMOVE;bt_pending_arg=(bt_owner_id[i]<<3)|(U32)i;bt_request_status=L("Removing device...");return;}
 bluetooth_owner_manage(AB_REMOVE,(bt_owner_id[i]<<3)|(U32)i);bt_request_status=L("Removing device...");}
/* "12:34:56:78:9A:BC" from the 12 hex digits the module reports */
static void bluetooth_address_text(W*out,int i){int k,o=0;const unsigned char*a=bt_snap.addresses[i];
 for(k=0;k<12;k++){unsigned char c=a[k];if(!((c>='0'&&c<='9')||(c>='A'&&c<='F')||(c>='a'&&c<='f'))){out[0]=0;return;}
  if(k&&!(k&1))out[o++]=':';out[o++]=(W)(c>='a'?c-32:c);}out[o]=0;}
static int bluetooth_row_connected(int i){return bt_owner_available&&bt_owner_connection==1&&bt_owner_selected==i;}
static void bluetooth_link_button(H dc,int i,int x,int y,int w,int h,int size,int can){int connected=bluetooth_row_connected(i),other=!connected&&bt_owner_connection==1;
 if(bt_link_row==i){label(dc,bt_link_disconnect?L("Disconnecting..."):other?L("Switching..."):L("Connecting..."),x-10,y,w+20,h,size-2,rgb(72,117,171),1);return;}
 shape(dc,1,x,y,w,h,h/2,!can?rgb(232,236,238):connected?rgb(255,236,232):rgb(227,255,251),connected?rgb(190,90,70):rgb(72,117,171),2);
 label(dc,connected?L("Disconnect"):other?L("Switch"):L("Connect"),x,y,w,h,size,!can?rgb(130,145,155):connected?rgb(170,60,40):rgb(29,61,99),1);}
static void bluetooth_devices_draw(H dc){int i,n,y,idle=bluetooth_route_idle(),ready=bt_owner_available&&bt_owner_snapshot_ready,can;W text[60],*out;
 bluetooth_link_track();bluetooth_remove_track();
 if(bt_info_row>=0&&(!ready||bt_info_row>=bt_owner_count||bt_owner_id[bt_info_row]!=bt_info_id))bt_info_row=-1;   /* the list changed under us */
 can=ready&&idle&&bt_link_row<0&&!bt_remove_id;
 shape(dc,1,GM_BT_L-4,24,GM_BT_W+8,392,30,rgb(110,160,197),rgb(110,160,197),1);
 shape(dc,1,GM_BT_L,20,GM_BT_W,392,30,rgb(255,253,230),rgb(72,117,171),3);
 gm_symbol(dc,GM_ICON_CANCEL,GM_BT_L+GM_BT_W-48,28,32,1);           /* close, top-right */
 if(bt_info_row>=0){int connected;i=bt_info_row;connected=bluetooth_row_connected(i);
  gm_symbol(dc,GM_ICON_PREVIOUS,GM_BT_L+16,28,32,1);                 /* back to the list */
  label(dc,bt_owner_names[i],GM_BT_L+60,26,GM_BT_W-120,36,24,rgb(29,61,99),1);
  gm_aero_icon(dc,GM_AERO_PHONE,GM_BT_L+GM_BT_W/2-32,74,64);
  label(dc,L("Status"),GM_BT_L+60,148,160,30,17,rgb(100,134,155),0);
  label(dc,bt_link_row==i?(bt_link_disconnect?L("Disconnecting..."):L("Connecting...")):connected?L("Connected"):L("Not connected"),GM_BT_L+230,148,320,30,17,connected?rgb(40,150,90):rgb(29,61,99),1);
  label(dc,L("Address"),GM_BT_L+60,180,160,30,17,rgb(100,134,155),0);
  bluetooth_address_text(text,i);label(dc,text[0]?text:L("Unknown"),GM_BT_L+230,180,320,30,17,rgb(29,61,99),0);
  label(dc,L("Saved phone"),GM_BT_L+60,212,160,30,17,rgb(100,134,155),0);
  out=controller_number(text,i+1);out=controller_copy(out,L(" of "));controller_number(out,bt_owner_count);label(dc,text,GM_BT_L+230,212,320,30,17,rgb(29,61,99),0);
  bluetooth_link_button(dc,i,GM_BT_L+GM_BT_W/2-130,256,260,46,18,can);
  { int armed=bt_remove_armed_at&&GetTickCount()-bt_remove_armed_at<4000u;
    shape(dc,1,GM_BT_L+GM_BT_W/2-130,314,260,46,23,can?(armed?rgb(240,120,100):rgb(255,236,232)):rgb(232,236,238),rgb(190,90,70),2);
    label(dc,armed?L("Tap again to remove"):L("Remove device"),GM_BT_L+GM_BT_W/2-130,314,260,46,18,can?(armed?rgb(255,255,255):rgb(170,60,40)):rgb(130,145,155),1);}
  label(dc,bt_request_status&&(bt_link_row>=0||bt_owner_result!=AB_OK)?bt_request_status:L("Removing it also deletes its saved contacts in the car."),GM_BT_L+24,370,GM_BT_W-48,28,14,rgb(72,117,171),0);
  return;}
 label(dc,L("Bluetooth"),GM_BT_L+60,26,GM_BT_W-256,36,26,rgb(29,61,99),1);
 gm_symbol(dc,GM_ICON_REFRESH,GM_BT_L+16,28,32,!bt_owner_thread);   /* refresh, top-left */
 {int bm=bluetooth_engine_mode_read();
  shape(dc,1,GM_BT_L+GM_BT_W-190,28,130,32,16,bm==0?rgb(227,255,251):bm==1?rgb(241,251,255):rgb(255,238,190),rgb(72,117,171),1);
  label(dc,bm==0?L("BT: Fast"):bm==1?L("BT: Std"):L("BT: Factory"),GM_BT_L+GM_BT_W-190,28,130,32,14,rgb(29,61,99),1);}
 label(dc,L("MY DEVICES"),GM_BT_L+24,74,300,24,14,rgb(100,134,155),1);
 n=bt_owner_available?(ready?bt_owner_count:0):bt_saved_count;
 for(i=0;i<n&&i<5;i++){int connected=bluetooth_row_connected(i);y=GM_BT_ROW0+i*GM_BT_ROWH;
  shape(dc,1,GM_BT_L+16,y,GM_BT_W-32,GM_BT_ROWH-6,14,rgb(241,251,255),rgb(72,117,171),1);
  gm_aero_icon(dc,GM_AERO_PHONE,GM_BT_L+24,y+4,32);
  label(dc,bt_owner_available?bt_owner_names[i]:bt_saved_names[i],GM_BT_L+66,y,250,GM_BT_ROWH-6,18,rgb(29,61,99),0);
  if(connected&&bt_link_row!=i)label(dc,L("Connected"),GM_BT_L+316,y,110,GM_BT_ROWH-6,14,rgb(40,150,90),1);
  if(bt_owner_available)bluetooth_link_button(dc,i,GM_BT_L+GM_BT_W-28-BT_BTN_W,y+4,BT_BTN_W,GM_BT_ROWH-14,15,can);
 }
 y=GM_BT_ROW0+(n<5?n:5)*GM_BT_ROWH;
 if(bt_owner_available&&ready&&(bt_pair_active||bt_owner_pairing)){U32 left=bt_pair_active&&GetTickCount()-bt_pair_at<BT_PAIR_MS?(BT_PAIR_MS-(GetTickCount()-bt_pair_at))/1000u:0;
  shape(dc,1,GM_BT_L+16,y,GM_BT_W-32,GM_BT_ROWH-6,14,rgb(227,255,251),rgb(72,117,171),2);
  /* step 1: find AZERA on the phone; step 2: the PIN, only if the phone asks */
  out=controller_copy(text,L("On your phone: Bluetooth > AZERA"));
  if(bt_owner_has_pin){U32 pin=bt_owner_pin;out=controller_copy(out,L("   PIN "));out[0]=(W)('0'+pin/1000);out[1]=(W)('0'+pin/100%10);out[2]=(W)('0'+pin/10%10);out[3]=(W)('0'+pin%10);out[4]=0;}
  label(dc,text,GM_BT_L+30,y,GM_BT_W-170,GM_BT_ROWH-6,bt_owner_has_pin?17:16,rgb(29,61,99),0);
  label(dc,L("Cancel"),GM_BT_L+GM_BT_W-130,y,100,GM_BT_ROWH-6,16,rgb(72,117,171),1);
  if(left){out=controller_copy(text,L("Visible for "));out=controller_number(out,(int)(left/60));*out++=':';*out++=(W)('0'+left%60/10);*out++=(W)('0'+left%10);*out=0;
   label(dc,text,GM_BT_L+GM_BT_W-300,y,160,GM_BT_ROWH-6,13,rgb(100,134,155),0);}
 }else if(n<5){int add=can&&bt_owner_connection!=1;
  shape(dc,1,GM_BT_L+16,y,GM_BT_W-32,GM_BT_ROWH-6,14,add?rgb(241,251,255):rgb(232,236,238),rgb(72,117,171),1);
  gm_symbol(dc,GM_ICON_PLUS,GM_BT_L+26,y+4,30,add);
  label(dc,L("Add new device"),GM_BT_L+66,y,330,GM_BT_ROWH-6,18,add?rgb(29,61,99):rgb(130,145,155),0);
 }
 label(dc,!bt_owner_available?L("Bluetooth service unavailable; showing saved phones only."):
  (bt_pair_active||bt_pair_result)&&bt_request_status?bt_request_status:     /* pairing step / result / why it could not start */
  bt_link_row>=0||bt_remove_id||bt_request_status?bt_request_status:
  bt_owner_thread&&!ready?L("Updating..."):!ready?L("Tap refresh to load your devices."):
  n?L("Tap Switch to change phones, or tap a phone for details."):L("No devices yet. Tap Add new device."),GM_BT_L+24,370,GM_BT_W-48,28,15,rgb(72,117,171),0);
}
static int bluetooth_devices_tap(int x,int y){int i,n,ready=bt_owner_available&&bt_owner_snapshot_ready,can=ready&&bt_link_row<0&&!bt_remove_id;
 if(x<GM_BT_L||x>=GM_BT_L+GM_BT_W||y<20||y>=412)return 1;
 if(y<64&&x>=GM_BT_L+GM_BT_W-60){bluetooth_devices_close();return 1;}
 if(bt_info_row>=0){i=bt_info_row;
  if(y<64&&x<GM_BT_L+60){bt_info_row=-1;bt_remove_armed_at=0;return 1;}
  if(x>=GM_BT_L+GM_BT_W/2-130&&x<GM_BT_L+GM_BT_W/2+130){
   if(y>=256&&y<302&&can)bluetooth_link_request(i,bluetooth_row_connected(i));
   else if(y>=314&&y<360&&can){if(bt_remove_armed_at&&GetTickCount()-bt_remove_armed_at<4000u){bt_remove_armed_at=0;bluetooth_remove_request(i);}else bt_remove_armed_at=GetTickCount()|1u;}}
  return 1;}
 if(y<64&&x<GM_BT_L+60){if(bt_owner_available)bluetooth_owner_phones_refresh();else bluetooth_saved_refresh();return 1;}
 if(y<64&&x>=GM_BT_L+GM_BT_W-194&&x<GM_BT_L+GM_BT_W-60){bluetooth_engine_mode_cycle();return 1;}
 n=bt_owner_available?(ready?bt_owner_count:0):bt_saved_count;if(n>5)n=5;
 if(y>=GM_BT_ROW0&&y<GM_BT_ROW0+n*GM_BT_ROWH){i=(y-GM_BT_ROW0)/GM_BT_ROWH;if(!ready)return 1;
  if(x>=GM_BT_L+GM_BT_W-38-BT_BTN_W){if(can)bluetooth_link_request(i,bluetooth_row_connected(i));}   /* the row's Connect / Switch / Disconnect button */
  else{bt_info_row=i;bt_info_id=bt_owner_id[i];bt_remove_armed_at=0;}                                /* the phone itself: its info */
  return 1;}
 if(y>=GM_BT_ROW0+n*GM_BT_ROWH&&y<GM_BT_ROW0+(n+1)*GM_BT_ROWH&&ready){
  if(bt_pair_active||bt_owner_pairing){if(x>=GM_BT_L+GM_BT_W-140){if(bt_owner_thread){bt_pending_op=AB_CANCEL_DISCOVERABLE;bt_pending_arg=0;}else bluetooth_owner_manage(AB_CANCEL_DISCOVERABLE,0);}}
  else if(n<5){bt_pair_result=BT_PAIR_NONE;
   if(bluetooth_route_idle()&&bt_owner_connection!=1){if(bt_owner_thread){bt_pending_op=AB_DISCOVERABLE;bt_pending_arg=0;bt_request_status=L("Starting pairing...");}else bluetooth_owner_manage(AB_DISCOVERABLE,0);}
   else{bt_pair_result=BT_PAIR_REFUSED;bt_request_status=bt_owner_connection==1?L("Disconnect the connected phone first, then add the new one."):L("Bluetooth is busy (call, voice or reversing). Try again shortly.");}}
  return 1;}
 return 1;
}
static void bluetooth_menu_draw(H dc){POINT old;if(!bt_menu_open)return;
 if(bt_menu_page==1){bluetooth_devices_draw(dc);return;}
 SetViewportOrgEx(dc,-GM_BT_SHIFT,0,&old);bluetooth_menu_draw_inner(dc);SetViewportOrgEx(dc,old.x,old.y,0);}
static int bluetooth_menu_tap(int x,int y){if(!bt_menu_open)return 0;
 if(bt_menu_page==1)return bluetooth_devices_tap(x,y);
 return bluetooth_menu_tap_inner(x+GM_BT_SHIFT,y);}
/* Home speech bubble: the current synchronized lyric line (and the next one)
 * while a song with a matching .lrc is playing; hidden otherwise. */
static void gm_usb_bubble_draw(H dc,int x,int y,int width,int height);   /* ui/usb-music.c */
static void lyrics_bubble(H dc){const W*line;U32 units,next;int y=83;POINT tail[3];W usb_now[200],usb_next[200];int usb=gm_usb_bubble_line();
 if(!usb&&(!gm_lyrics_clock.valid||gm_lyrics_clock.paused||!gm_lyrics_ready||gm_lyrics_cue==0xffffffffu))return;
 shape(dc,1,222,y+5,574,120,30,rgb(110,160,197),rgb(110,160,197),1);
 tail[0]=(POINT){GM_KK_X+106,y+116};tail[1]=(POINT){GM_KK_X+138,y+116};tail[2]=(POINT){GM_KK_X+124,y+144};icon_poly(dc,tail,3,rgb(72,117,171));
 shape(dc,1,218,y,574,120,30,rgb(255,253,230),rgb(72,117,171),3);
 tail[0]=(POINT){GM_KK_X+112,y+116};tail[1]=(POINT){GM_KK_X+132,y+116};tail[2]=(POINT){GM_KK_X+124,y+136};icon_poly(dc,tail,3,rgb(255,253,230));
 if(usb){(void)usb_now;(void)usb_next;gm_usb_bubble_draw(dc,233,y+6,544,108);return;}   /* 1.9.9: wrapped, words coloured as sung */
 line=gm_lrc_text(&gm_lyrics_job.cues,gm_lyrics_cue,&units);label(dc,line,233,y+10,544,60,24,rgb(29,61,99),1);
 next=gm_lyrics_cue+1;if(next<gm_lyrics_job.cues.count){line=gm_lrc_text(&gm_lyrics_job.cues,next,&units);label(dc,line,233,y+70,544,40,17,rgb(100,134,155),0);}
}
/* ---- Home layers (shared by the full redraw and the partial update) ---- */
static void home_clouds(H dc){if(cloudstrip.dc){U32 now=GetTickCount()-started;
 /* clipped at the nav bar (y 424) so nothing animated sits behind its cache */
 BitBlt(dc,640+wobble_ms(now,10240,4),338,160,86,cloudstrip.dc,0,0,0x00cc0020);BitBlt(dc,198+wobble_ms(now,10240,8),338,200,86,cloudstrip.dc,0,0,0x00cc0020);}}
static void home_title(H dc){int i;glyph_init(dc);if(!reply_active){const W*title=controller_source_text();
  if(gm_status_contains(title,L("unavailable"))||gm_status_contains(title,L("disconnect")))gm_status_badge(dc,GM_ICON_UNAVAILABLE,title,GM_KK_X+120-40,112,80);
  else{U32 dec_logo=gm_usb_decades_logo_idx(),fm_logo=dec_logo?0u:gm_fm_home_logo_idx();
   int has_logo=(dec_logo||fm_logo)?1:0,logo_pad=has_logo?74:0,text_w=glyph_count*glyph_width,total=logo_pad+text_w;
   int left=GM_KK_X+120-total/2;if(left+total>796)left=796-total;if(left<205)left=205;
   if(has_logo){int ly=118+wobble_ms(GetTickCount()-started,1280,5);
    if(dec_logo)gm_decades_draw_logo_idx(dc,dec_logo-1u,left,ly,62);
    else gm_fm_draw_icon(dc,(int)(fm_logo-1u),left,ly,62);}
   for(i=0;i<glyph_count;i++){int x=left+logo_pad+i*glyph_width,y=91+wobble_ms(GetTickCount()-started+(U32)(i+has_logo)*120u,1280,5);CACHE*c=&glyph[i];if(c->dc)BitBlt(dc,x,y,glyph_width,128,c->dc,0,0,0x00cc0020);}}
 }
}
static void home_kk(H dc,int phase,int height){
 /* Cache only the 240x220 character viewport, restoring its original sky.
  * Warm each of GM_KK_POSES nod poses once; steady state does no Polygon or DrawText. */
 if(!(rendered_poses&(1ull<<phase))&&meshbrush[0]&&cache_create(&pose[phase],dc,240,220)){
  BitBlt(pose[phase].dc,0,0,240,220,backdrop.dc,GM_KK_X,218,0x00cc0020);
  {int gx=gaze_x,gy=gaze_y,bb=beat_bob,ma=music_available,hn=head_nod;U32 nl=(U32)phase*1024u/GM_KK_POSES;gaze_x=gaze_y=beat_bob=0;music_available=0;
   /* Bake this phase's head nod into the cache, so idle animation is a BitBlt. */
   head_nod=(nl<512?music_sin[nl]:-music_sin[nl-512])*28/32768;
  shape(pose[phase].dc,2,72,184,105,13,0,rgb(159,191,193),rgb(159,191,193),1);kk_mesh(pose[phase].dc,phase);rendered_poses|=1ull<<phase;gaze_x=gx;gaze_y=gy;beat_bob=bb;music_available=ma;head_nod=hn;}
 }
 static H dib_dc,dib;static void*px;static int dib_failed,deep;
 if(!dib_dc&&!dib_failed&&(kk_stand_t>0||music_available)){
  /* DIB in the display's own depth: 565 on the car's panel, 32-bit elsewhere (no colour shift). */
  struct{U32 size;int w,h;unsigned short planes,bits;U32 comp,image,xppm,yppm,used,important,mask[3];} bi={40,240,-220,1,16,3,0,0,0,0,0,{0xf800,0x07e0,0x001f}};int k;
  deep=GetDeviceCaps(dc,12)>16;if(deep){bi.bits=32;bi.comp=0;}
  dib=CreateDIBSection(dc,&bi,0,&px,0,0);dib_dc=dib?CreateCompatibleDC(dc):0;
  if(!dib||!dib_dc||!px){if(dib)DeleteObject(dib);if(dib_dc)DeleteDC(dib_dc);dib=dib_dc=0;dib_failed=1;}
  else{SelectObject(dib_dc,dib);for(k=0;k<16;k++){kk_soft_565[k]=(unsigned short)(((colors[k][0]>>3)<<11)|((colors[k][1]>>2)<<5)|(colors[k][2]>>3));
    kk_soft_888[k]=(U32)colors[k][2]|((U32)colors[k][1]<<8)|((U32)colors[k][0]<<16);}
   kk_shadow_565=(unsigned short)(((159>>3)<<11)|((191>>2)<<5)|(193>>3));
   kk_shadow_888=(U32)193u|((U32)191u<<8)|((U32)159u<<16);}}
 /* Dramatic live standing/singing/dancing K.K. performance mode (Scripted Music):
  * 1) Plant the empty wooden stool at center stage (GM_KK_X) behind K.K.
  * 2) Copy the live sky+clouds+empty-stool slice into dib_dc, software-rasterize
  *    K.K.'s articulated 3D performance mesh straight into dib_px, and BitBlt back!
  * ZERO TransparentImage overhead and ZERO cached dance bitmaps. */
 if(kk_stand_t>0&&backdrop.dc&&meshbrush[0]){
  int bx=GM_KK_X+kk_dance_dx,sx=bx<KK_FX_L?KK_FX_L-bx:0,rx=bx+240>KK_FX_R?KK_FX_R-bx:240,cw=rx-sx;
  int stool_h=height>136?(height-136>68?68:height-136):0;POINT old;
  if(dib_dc){
   if(stool_h>0){
    BitBlt(dib_dc,60,136,120,stool_h,dc,GM_KK_X+60,218+136,0x00cc0020);
    if(deep)kk_soft_px32=(U32*)px;else kk_soft_px=(unsigned short*)px;
    kk_soft_x0=60;kk_soft_x1=179;kk_soft_y1=136+stool_h-1;
    kk_mesh_stool(0);
    kk_soft_px=0;kk_soft_px32=0;kk_soft_x0=0;kk_soft_x1=239;kk_soft_y1=219;
    BitBlt(dc,GM_KK_X+60,218+136,120,stool_h,dib_dc,60,136,0x00cc0020);}
   if(cw>0){
    BitBlt(dib_dc,sx,0,cw,height,dc,bx+sx,218,0x00cc0020);
    if(deep)kk_soft_px32=(U32*)px;else kk_soft_px=(unsigned short*)px;
    kk_soft_x0=sx;kk_soft_x1=rx-1;kk_soft_y1=height-1;
    kk_mesh_perform(0);
    kk_soft_px=0;kk_soft_px32=0;kk_soft_x0=0;kk_soft_x1=239;kk_soft_y1=219;
    BitBlt(dc,bx+sx,218,cw,height,dib_dc,sx,0,0x00cc0020);}
  }else{
   SetViewportOrgEx(dc,GM_KK_X,218,&old);kk_mesh_stool(dc);SetViewportOrgEx(dc,old.x,old.y,0);
   SetViewportOrgEx(dc,bx,218,&old);kk_mesh_perform(dc);SetViewportOrgEx(dc,old.x,old.y,0);}
  return;}
 if(music_available&&!gaze_x&&!gaze_y&&!beat_bob)if(backdrop.dc&&meshbrush[0]){
  /* Seated music: cached body for this nod pose (every other of the 48), then only
   * the strumming forearm, picking hand and mouth drawn live in software on top. */
  static CACHE body[GM_KK_POSES/2];static U32 body_ready;int b=phase/2,hn=head_nod;POINT old;
  {U32 nl=(U32)(b*2)*1024u/GM_KK_POSES;head_nod=(nl<512?music_sin[nl]:-music_sin[nl-512])*28/32768;}
  if(!(body_ready&(1u<<b))&&cache_create(&body[b],dc,240,220)){
   BitBlt(body[b].dc,0,0,240,220,backdrop.dc,GM_KK_X,218,0x00cc0020);
   shape(body[b].dc,2,72,184,105,13,0,rgb(159,191,193),rgb(159,191,193),1);
   kk_layer=1;kk_mesh(body[b].dc,b*2);kk_layer=0;body_ready|=1u<<b;}
  if(body_ready&(1u<<b)){
   if(dib_dc){   /* body -> DIB, moving parts filled in software, one blit to the frame */
    BitBlt(dib_dc,0,0,240,220,body[b].dc,0,0,0x00cc0020);
    if(deep)kk_soft_px32=(U32*)px;else kk_soft_px=(unsigned short*)px;kk_layer=2;kk_mesh(0,b*2);kk_layer=0;kk_soft_px=0;kk_soft_px32=0;
    BitBlt(dc,GM_KK_X,218,240,height,dib_dc,0,0,0x00cc0020);}
   else{BitBlt(dc,GM_KK_X,218,240,height,body[b].dc,0,0,0x00cc0020);
    SetViewportOrgEx(dc,GM_KK_X,218,&old);kk_layer=2;kk_mesh(dc,b*2);kk_layer=0;SetViewportOrgEx(dc,old.x,old.y,0);}
   head_nod=hn;return;}
  head_nod=hn;}
 if(gaze_x||gaze_y||beat_bob||music_available){
  if((gaze_pose.dc||cache_create(&gaze_pose,dc,240,220))&&backdrop.dc){
   BitBlt(gaze_pose.dc,0,0,240,220,backdrop.dc,GM_KK_X,218,0x00cc0020);
   shape(gaze_pose.dc,2,72,184,105,13,0,rgb(159,191,193),rgb(159,191,193),1);kk_mesh(gaze_pose.dc,phase);
   BitBlt(dc,GM_KK_X,218,240,height,gaze_pose.dc,0,0,0x00cc0020);
  }else if(pose[phase].dc)BitBlt(dc,GM_KK_X,218,240,height,pose[phase].dc,0,0,0x00cc0020);
 }else if(pose[phase].dc)BitBlt(dc,GM_KK_X,218,240,height,pose[phase].dc,0,0,0x00cc0020);
}
/* Previous / play-pause / next under the 4 source pills while SM / Radio / FM-T is the source,
 * plus a Random jump button below when FM-T (Decades) is playing. */
#define GM_USB_CTL_Y 266
#define GM_DEC_RND_X 36
#define GM_DEC_RND_Y 326
#define GM_DEC_RND_W 152
#define GM_DEC_RND_H 34
static void home_usb_controls(H dc){int i;static const int kinds[3]={GM_ICON_PREVIOUS,GM_ICON_PLAY,GM_ICON_NEXT};
 if(!gm_usb_on())return;
 for(i=0;i<3;i++){int x=36+i*55,k=kinds[i];if(i==1&&gm_usb_playing())k=GM_ICON_PAUSE;gm_puffy_button(dc,x,GM_USB_CTL_Y,50,50,1,0);gm_action_icon(dc,k,x,GM_USB_CTL_Y,50,50,1);}
 if(gm_usb_is_decades()){
  gm_puffy_button(dc,GM_DEC_RND_X,GM_DEC_RND_Y,GM_DEC_RND_W,GM_DEC_RND_H,1,0);
  gm_symbol(dc,GM_ICON_REFRESH,GM_DEC_RND_X+10,GM_DEC_RND_Y+7,20,1);
  label(dc,L("Random jump"),GM_DEC_RND_X+34,GM_DEC_RND_Y,GM_DEC_RND_W-40,GM_DEC_RND_H,14,rgb(29,61,99),1);}}
static void home_bars(H dc){
 /* No source strip at the top: the animated title above K.K. already shows the
  * source. A tap's notice (controller_status) appears as a toast instead. */
 {static const W*shown;if(notice_until&&(int)(notice_until-GetTickCount())>0&&controller_status&&controller_status!=shown){shown=controller_status;gm_toast_show(GM_TOAST_TEXT,controller_status,0);}
  else if(!notice_until||(int)(notice_until-GetTickCount())<=0)shown=0;}
 gm_status_label(dc,controller_volume_text(),30,376,166,28,14,rgb(29,61,99),0);
}
/* 1.9.4: the time, top right of the home page (24-hour unless Clock format says 12). */
static int gm_home_clock_key=-1;
static void home_clock(H dc){GM_CLOCK_TIME t;W s[16],*o=s;int hour;
 GetLocalTime(&t);if(!gm_clock_valid(&t)){gm_home_clock_key=-2;return;}gm_home_clock_key=t.hour*60+t.minute;
 hour=gm_clock_format24?t.hour:gm_clock_display_hour(t.hour);
 if(gm_clock_format24&&hour<10)*o++='0';o=controller_number(o,hour);*o++=':';if(t.minute<10)*o++='0';o=controller_number(o,t.minute);
 if(!gm_clock_format24){*o++=' ';o=controller_copy(o,gm_clock_period(t.hour));}*o=0;
 label(dc,s,GM_CLOCK_X+2,GM_CLOCK_Y+2,GM_CLOCK_W,GM_CLOCK_H,30,rgb(255,255,255),1);
 label(dc,s,GM_CLOCK_X,GM_CLOCK_Y,GM_CLOCK_W,GM_CLOCK_H,30,rgb(29,61,99),1);}
static void scene(H dc){gm_status_present=0;if(gm_page){gm_draw_page(dc);return;}int i,phase=(int)(((GetTickCount()-started)%1800u)*GM_KK_POSES/1800u);if(bt_menu_open){bluetooth_menu_background(dc);bluetooth_menu_draw(dc);ripple(dc);gm_status_modal_draw(dc);return;}
 {U32 loop=((GetTickCount()-started)%1800u)*1024u/1800u;head_nod=(loop<512?music_sin[loop]:-music_sin[loop-512])*28/32768;}
 if(reply_active&&(U32)(GetTickCount()-reply_started)>=(reply_listening?10000u:3800u))reply_active=reply_listening=0;
 if(!backdrop.dc&&cache_create(&backdrop,dc,800,480)){glyph_init(dc);for(i=0;i<16;i++){meshbrush[i]=CreateSolidBrush(rgb(colors[i][0],colors[i][1],colors[i][2]));meshpen[i]=CreatePen(0,1,rgb(colors[i][0],colors[i][1],colors[i][2]));}}
 gm_home_sync_selected();
 if(backdrop.dc){if(cached_selection!=selected){scenery(backdrop.dc);cached_selection=selected;}BitBlt(dc,0,0,800,480,backdrop.dc,0,0,0x00cc0020);}else scenery(dc);

 if(!cloudstrip.dc&&backdrop.dc&&cache_create(&cloudstrip,dc,240,100)){BitBlt(cloudstrip.dc,0,0,240,100,backdrop.dc,300,338,0x00cc0020);cloud(cloudstrip.dc,5,15,46,rgb(239,248,246));}
 {int lyrics=(gm_lyrics_clock.valid&&!gm_lyrics_clock.paused&&gm_lyrics_ready&&gm_lyrics_cue!=0xffffffffu)||gm_usb_bubble_line();
  int stt_card=gm_stt_enabled&&!lyrics&&!reply_active;
  gm_stt_last_home_card=stt_card;
  home_clouds(dc);
  if(!stt_card)home_title(dc);

  home_kk(dc,phase,220);kk_fx_draw(dc,GetTickCount());
  home_bars(dc);home_usb_controls(dc);home_clock(dc);home_weather(dc);gm_home_weather_key=gm_wx_key(GetTickCount());
  gm_stt_draw_home_pill(dc);
#ifndef AZERA_STANDALONE
  label(dc,L("Return to Hyundai"),610,418,180,34,18,rgb(29,61,99),0);
#endif
  lyrics_bubble(dc);if(stt_card)gm_stt_draw_home_card(dc);ripple(dc);gm_draw_navigation(dc);}
}
static void release_cache(void){int i;gm_call_cs_release();gm_aero_release();gm_decades_release_art();gm_fm_release_art();gm_map_art_release();gm_aerial_release();gm_cam_release_art();cache_free(&gm_nav_cache);gm_nav_key=-1;cache_free(&bt_modal_sky);PlaySoundW(0,0,0);cache_free(&gaze_pose);cache_free(&cloudstrip);cache_free(&backdrop);for(i=0;i<32;i++)cache_free(&glyph[i]);glyph_title[0]=0;glyph_count=0;for(i=0;i<GM_KK_POSES;i++)cache_free(&pose[i]);for(i=0;i<16;i++){if(meshbrush[i])DeleteObject(meshbrush[i]);if(meshpen[i])DeleteObject(meshpen[i]);meshbrush[i]=meshpen[i]=0;}rendered_poses=0;cached_selection=-2;}
static void release_surface(void){release_cache();if(surface){SelectObject(surface,oldbitmap);if(bitmap)DeleteObject(bitmap);DeleteDC(surface);}surface=0;bitmap=0;oldbitmap=0;}
/* Standalone owns the whole 800x480 panel: origin 0, topmost over the CE taskbar.
 * The legacy HGAMedia popup keeps its original -16 offset. */
#ifdef AZERA_STANDALONE
#define GM_APP_X 0
#define GM_APP_EXSTYLE 8u
#define GM_APP_Z ((H)-1)
#else
#define GM_APP_X -16
#define GM_APP_EXSTYLE 0u
#define GM_APP_Z ((H)0)
#endif
#include "status-refresh.c"
#include "redraw-policy.h"
#include "pen-policy.h"
static GM_PEN_POLICY gm_pen;
static int gm_pen_mode(void){return gm_page*256+gm_status_modal*128+bt_menu_open*64+bt_menu_page*2+(reply_active?1:0)+(gm_call_cs_active()?16384:0);}
static void gm_pen_drop(H h){gm_pen_cancel(&gm_pen);if(GetCapture()==h)ReleaseCapture();}
static int gm_pen_ready(H h){return IsWindowVisible(h)&&GetForegroundWindow()==h&&GetCapture()==h;}
static GM_REDRAW_POLICY gm_redraw;
static int gm_redraw_mode(void){return gm_page*2+(bt_menu_open?1:0)+(gm_call_cs_active()?1024:0);}
/* ---- Home partial update: only the regions that animate ----
 * The last full frame stays in `surface`. On an animation tick with nothing else
 * changed, restore just the moving regions from the cached backdrop, redraw those
 * layers, and copy only those rectangles to the screen (instead of two full
 * 800x480 copies per frame). Taps, page changes and forced redraws stay full. */
extern H GetDC(H);extern int ReleaseDC(H,H);
static int gm_home_full_valid,gm_home_bubble_dirty;static U32 gm_home_pulse=0xffffffffu;
static int gm_home_partial_ok(void){
 return !gm_call_cs_active()&&!gm_page&&!bt_menu_open&&!gm_status_modal&&!reply_active&&!gm_key_focus.visible&&surface&&backdrop.dc&&gm_home_full_valid&&
  !(tap_active&&(U32)(GetTickCount()-tap_started)<600);}
static int ks_sing_partial_ok(void){
 return !gm_call_cs_active()&&gm_page==27&&ks_ready&&surface&&ks_sing_full_valid&&!gm_status_modal&&!gm_key_focus.visible&&
  !(tap_active&&(U32)(GetTickCount()-tap_started)<600);}
/* Partial Karaoke Sing update: redraws only the lyric band + progress bar at 25 fps,
 * skipping GDI completely when syllable highlight and progress bar have not moved. */
static void ks_sing_partial(H h){U32 now=GetTickCount(),t,dur,key,st;int cur,bar,sung=0;KS_LINE_CACHE*c;H wdc;RECT d[2];int n=0,i;
 if((U32)(now-ks_sing_last_draw)<40u)return;
 st=gm_music?gm_music->state:0xffffffffu;
 if(gm_music_failed||st!=ks_sing_last_state){ks_sing_full_valid=0;InvalidateRect(h,0,0);return;}
 t=ks_time(now);cur=kl_line_at(&ks_song,t);
 dur=gm_music&&gm_music->duration_ms?gm_music->duration_ms:ks_song.duration_ms;
 bar=dur?(int)((unsigned long long)(t>dur?dur:t)*676/dur):0;
 if(cur>=0){c=ks_line_prepare(surface,0,cur,38,1);if(c)sung=ks_line_sung(c,cur,t);}
 key=((U32)(cur+2)<<20)^((U32)(sung>>1)<<10)^(U32)bar;
 if(key==ks_sing_last_key)return;
 ks_sing_last_draw=now;ks_sing_last_key=key;
 shape(surface,0,26,144,748,152,0,rgb(46,84,140),rgb(46,84,140),0);
 if(cur<0)label(surface,L("Get ready..."),40,170,720,50,26,rgb(255,255,255),1);
 else{ks_draw_line(surface,cur,t,150,38,1);ks_draw_line(surface,cur+1,t,236,24,0);}
 d[n++]=(RECT){26,144,774,296};
 if(bar!=ks_sing_last_bar){ks_sing_last_bar=bar;
  shape(surface,1,60,328,680,12,6,rgb(29,61,99),rgb(29,61,99),1);
  if(bar>4)shape(surface,1,62,330,bar,8,4,rgb(255,214,92),rgb(255,214,92),1);
  d[n++]=(RECT){58,326,742,342};}
 wdc=GetDC(h);if(wdc){for(i=0;i<n;i++)BitBlt(wdc,d[i].left,d[i].top,d[i].right-d[i].left,d[i].bottom-d[i].top,surface,d[i].left,d[i].top,0x00cc0020);ReleaseDC(h,wdc);}}
static U32 gm_home_kk_key=0xffffffffu,gm_home_cloud_key=0xffffffffu,gm_home_title_key=0xffffffffu,gm_home_dance_at;
/* Work only when something visibly changed: in the emulator each GDI call costs
 * ~5-10 ms regardless of size, so fewer calls matter more than fewer pixels. */
static void gm_home_partial(H h){U32 tick=GetTickCount(),now=tick-started,key;RECT d[12];int n=0,i,saved=gm_status_present,phase=(int)((now%1800u)*GM_KK_POSES/1800u),kk_dirty=0;
 const W*title=controller_source_text();H wdc;int badge=gm_status_contains(title,L("unavailable"))||gm_status_contains(title,L("disconnect"));
 int lyrics=(gm_lyrics_clock.valid&&!gm_lyrics_clock.paused&&gm_lyrics_ready&&gm_lyrics_cue!=0xffffffffu)||gm_usb_bubble_line();
 int stt_card=gm_stt_enabled&&!lyrics;
 gm_home_sync_selected();
 if(stt_card!=gm_stt_last_home_card||cached_selection!=selected){gm_home_full_valid=0;InvalidateRect(h,0,0);return;}
 {U32 loop=(now%1800u)*1024u/1800u;head_nod=(loop<512?music_sin[loop]:-music_sin[loop-512])*28/32768;}
 /* Clouds: they drift ~1 px every few hundred ms. One band restore + both clouds. */
 key=(U32)(wobble_ms(now,10240,4)+16)|((U32)(wobble_ms(now,10240,8)+16)<<8);
 if(key!=gm_home_cloud_key){gm_home_cloud_key=key;BitBlt(surface,190,338,610,86,backdrop.dc,190,338,0x00cc0020);home_clouds(surface);gm_stt_draw_home_pill(surface);gm_stt_pill_dirty=0;d[n++]=(RECT){190,338,800,424};kk_dirty=1;}
 /* Title: glyph wobble step, or the status badge pulse (every 160 ms). */
 key=badge?(tick/160):(lyrics||stt_card)?0:(now/40);
 if(!lyrics&&!stt_card&&key!=gm_home_title_key){gm_home_title_key=key;
  if(badge){BitBlt(surface,GM_KK_X+78,104,86,92,backdrop.dc,GM_KK_X+78,104,0x00cc0020);d[n++]=(RECT){GM_KK_X+78,104,GM_KK_X+164,196};}
  else{BitBlt(surface,205,84,591,134,backdrop.dc,205,84,0x00cc0020);d[n++]=(RECT){205,84,796,218};}
  home_title(surface);}
 /* K.K.: new nod pose every ~56 ms; always while following a tap or the beat.
  * Performance dance mode is paced smoothly at ~30-33 FPS (30 ms) unless clouds forced a redraw. */
 key=(gaze_x||gaze_y||beat_bob||music_available)?0xfffffffeu:(U32)phase;
 if(kk_fx_active()||kk_fx_was_active||kk_dance){
  if(!kk_dance||kk_dirty||(U32)(tick-gm_home_dance_at)>=30u){
   if(kk_dance)gm_home_dance_at=tick;
   kk_fx_was_active=kk_fx_active()||kk_dance;BitBlt(surface,KK_FX_L,KK_FX_T,KK_FX_R-KK_FX_L,338-KK_FX_T,backdrop.dc,KK_FX_L,KK_FX_T,0x00cc0020);
   if(!kk_dirty){BitBlt(surface,190,338,610,86,backdrop.dc,190,338,0x00cc0020);home_clouds(surface);gm_stt_draw_home_pill(surface);gm_stt_pill_dirty=0;d[n++]=(RECT){190,338,800,424};}
   gm_home_kk_key=key;home_kk(surface,phase,206);kk_fx_draw(surface,tick);d[n++]=(RECT){KK_FX_L,KK_FX_T,KK_FX_R,kk_dance?424:338};
   if(lyrics)gm_home_bubble_dirty=1;}}
 else if(key!=gm_home_kk_key||key==0xfffffffeu||kk_dirty){gm_home_kk_key=key;home_kk(surface,phase,206);d[n++]=(RECT){GM_KK_X,218,GM_KK_X+240,424};}
 /* Partial lyric bubble repaint: avoids full 800x480 WM_PAINT on every word colour tick. */
 if(gm_home_bubble_dirty&&lyrics){gm_home_bubble_dirty=0;
  BitBlt(surface,218,83,578,146,backdrop.dc,218,83,0x00cc0020);
  lyrics_bubble(surface);d[n++]=(RECT){218,83,796,229};}
 else gm_home_bubble_dirty=0;
 /* Partial Live Caption card & CC pill status repaint. */
 if(gm_stt_bubble_dirty&&stt_card){gm_stt_bubble_dirty=0;
  BitBlt(surface,GM_STT_CARD_X,GM_STT_CARD_Y,GM_STT_CARD_W,GM_STT_CARD_H,backdrop.dc,GM_STT_CARD_X,GM_STT_CARD_Y,0x00cc0020);
  gm_stt_draw_home_card(surface);d[n++]=(RECT){GM_STT_CARD_X,GM_STT_CARD_Y,GM_STT_CARD_X+GM_STT_CARD_W,GM_STT_CARD_Y+GM_STT_CARD_H};}
 else gm_stt_bubble_dirty=0;
 if(gm_stt_pill_dirty){gm_stt_pill_dirty=0;
  BitBlt(surface,636,338,164,86,backdrop.dc,636,338,0x00cc0020);
  if(cloudstrip.dc)BitBlt(surface,640+wobble_ms(now,10240,4),338,160,86,cloudstrip.dc,0,0,0x00cc0020);
  gm_stt_draw_home_pill(surface);d[n++]=(RECT){636,338,800,424};}
 /* Status bar and volume icons pulse every 160 ms. */
 if(GetTickCount()/160!=gm_home_pulse){gm_home_pulse=GetTickCount()/160;
  BitBlt(surface,30,376,166,28,backdrop.dc,30,376,0x00cc0020);home_bars(surface);d[n++]=(RECT){218,18,796,46};d[n++]=(RECT){30,376,196,404};}
 /* Clock: only when the minute changes. */
 {GM_CLOCK_TIME t;GetLocalTime(&t);if((gm_clock_valid(&t)?t.hour*60+t.minute:-2)!=gm_home_clock_key){
  BitBlt(surface,GM_CLOCK_X,GM_CLOCK_Y,GM_CLOCK_W+2,GM_CLOCK_H+2,backdrop.dc,GM_CLOCK_X,GM_CLOCK_Y,0x00cc0020);home_clock(surface);
  d[n++]=(RECT){GM_CLOCK_X,GM_CLOCK_Y,GM_CLOCK_X+GM_CLOCK_W+2,GM_CLOCK_Y+GM_CLOCK_H+2};}}
 /* Weather (ui/cloud-weather.c): only when a new reading arrives or it goes stale. */
 if(gm_wx_partial(surface,backdrop.dc,GetTickCount(),&d[n]))n++;
 gm_status_present=saved; /* keep the tap targets registered by the last full frame */
 if(!n)return;
 wdc=GetDC(h);if(wdc){for(i=0;i<n;i++)BitBlt(wdc,d[i].left,d[i].top,d[i].right-d[i].left,d[i].bottom-d[i].top,surface,d[i].left,d[i].top,0x00cc0020);ReleaseDC(h,wdc);}

}
extern U32 SetFilePointer(H,int,int*,U32);
/* Frame timing: full paints (0) and home partial updates (1); logged every 10 s. */
static U32 gm_perf_n[2],gm_perf_sum[2],gm_perf_max[2],gm_perf_since;
static void gm_perf_add(int kind,U32 ms){U32 now=GetTickCount();gm_perf_n[kind]++;gm_perf_sum[kind]+=ms;if(ms>gm_perf_max[kind])gm_perf_max[kind]=ms;
 if(!gm_perf_since)gm_perf_since=now;
 if((U32)(now-gm_perf_since)>=10000u){W t[160],*o=controller_copy(t,L("Perf: full "));int k;
  for(k=0;k<2;k++){if(k)o=controller_copy(o,L(" | home partial "));o=controller_number(o,(int)gm_perf_n[k]);o=controller_copy(o,L(" frames avg "));
   o=controller_number(o,gm_perf_n[k]?(int)(gm_perf_sum[k]/gm_perf_n[k]):0);o=controller_copy(o,L(" ms max "));o=controller_number(o,(int)gm_perf_max[k]);o=controller_copy(o,L(" ms"));
   gm_perf_n[k]=gm_perf_sum[k]=gm_perf_max[k]=0;}
  o=controller_copy(o,L(" page "));controller_number(o,gm_page);logline(t);gm_perf_since=now;
  { /* GM-PERF.marker next to GMarket.exe: also append to GMarketPerf.log (works without a USB stick) */
   static int on=-1;W p[280];if(on<0)on=gm_boot_sibling(p,L("GM-PERF.marker"))&&GetFileAttributesW(p)!=0xffffffffu;
   if(on&&gm_boot_sibling(p,L("GMarketPerf.log"))){H f=CreateFileW(p,0x40000000u,1,0,4,0x80,0);if(f!=(H)0xffffffffu){char a[170];U32 i,w=0;
    for(i=0;t[i]&&i<160;i++)a[i]=(char)t[i];a[i++]='\r';a[i++]='\n';SetFilePointer(f,0,0,2);WriteFile(f,a,i,&w,0);CloseHandle(f);}}}}}
static void gm_redraw_request(H h,int force){
 if(gm_cam.showing)return;   /* 1.9.7: reverse - any paint (home partial frames went through GetDC) tore the camera overlay */
 H fg=GetForegroundWindow();
 int visible=IsWindowVisible(h)&&(fg==h||!fg||!IsWindowVisible(fg));
 int animated=gm_call_cs_needs_anim()||(tap_active&&(U32)(GetTickCount()-tap_started)<480)||(!gm_page&&!bt_menu_open)||(gm_page==21&&gm_lyrics_thread)||(gm_page==19&&gm_microphone_thread&&!gm_microphone_closing)||(gm_page==22&&gm_iphone_armed&&gm_iphone_needs_paint())||(gm_page==20&&gm_carplay_video_thread)||(gm_page==27&&ks_sing_active())||(gm_page==29&&gm_globe_dragging())||(gm_page==30&&gm_chat_state==GM_CHAT_REC);
 if(gm_redraw_due(&gm_redraw,GetTickCount(),gm_redraw_mode(),visible,animated,force)){
  if(!force&&animated&&gm_home_partial_ok()){U32 t0=GetTickCount();gm_home_partial(h);gm_perf_add(1,GetTickCount()-t0);}
  else if(!force&&animated&&ks_sing_partial_ok()){U32 t0=GetTickCount();ks_sing_partial(h);gm_perf_add(1,GetTickCount()-t0);}
  else InvalidateRect(h,0,0);}
}
#ifdef AZERA_STANDALONE
/* Pre-initialize all media/car sources on startup so Sources (Decades, USB, Radio,
 * Storage, Bluetooth) are ready immediately instead of waiting for manual page taps. */
static void gm_sources_startup_init(U32 now){
 static int phase;static U32 ready_at;
 if(!phase){
  phase=1;
  /* 1. Immediately start scanning Decades & USB storage catalogs in background */
  if(gm_dec_scan_state==0u&&(GetFileAttributesW(L("\\DiskB\\Decades\\catalog.txt"))!=0xffffffffu||GetFileAttributesW(L("\\DiskA3\\Decades\\catalog.txt"))!=0xffffffffu))
   gm_decades_start_scan();
  gm_storage_open();
  bluetooth_poll();
 }
 if(phase==1&&gm_car_mode()&&gm_transport_view==GM_TRANSPORT_ATTACHED&&gm_core.boot.phase==GM_BOOT_HANDOFF&&gm_status_init.phase==GM_INIT_SUBMITTED){
  if(!ready_at)ready_at=now|1u;
  if((U32)(now-ready_at)>=900u){
   GM_U32 src=0,auth=0,wr=0;
   phase=2;
   if(gm_runtime_source(&src,&auth,&wr)&&src==0&&!gm_usb_on()){
    /* If car hasn't reported an active audio source yet, select USB (if Decades/Music present) or FM Radio */
    if(gm_dec_scan_state==1u||gm_dec_scan_state==2u||GetFileAttributesW(L("\\DiskB\\Music"))!=0xffffffffu)
     gm_runtime_source_request(GM_MODE_USB);
    else
     gm_runtime_source_request(GM_MODE_RADIO);
   }
  }
 }
}
#endif
#ifdef AZERA_STANDALONE
static U32 voice_close_pending;
static void gm_app_request_close(H h){GM_U32 e=gm_ui_voice_shutdown();gm_stt_close();gm_cloud_close();gm_dimmer_control_disable();gm_brightness_close();gm_storage_close();gm_decades_close();gm_lyrics_close();gm_files_close();gm_wifi_close();gm_carplay_close();gm_iphone_close();gm_music_close();gm_fx_close();gm_sfx_close();gm_microphone_shutdown();bluetooth_workers_shutdown();voice_close_pending=1;if(e==GM_OK&&gm_cloud_drained()&&gm_ui_voice_drained()&&gm_brightness_drained()&&gm_storage_drained()&&gm_decades_drained()&&gm_lyrics_drained()&&gm_files_drained()&&gm_wifi_drained()&&gm_carplay_drained()&&gm_iphone_drained()&&gm_fx_drained()&&gm_microphone_drained()&&bluetooth_workers_drained())DestroyWindow(h);}
#else
static void gm_app_request_close(H h){DestroyWindow(h);}
#endif
/* Home FM pill (1.9.7): ask the car for the radio source; Radio controls stay under Sources > FM / HD. */
static void gm_home_fm(void){int r;gm_decades_cancel_autostart();r=gm_runtime_source_request(GM_MODE_RADIO);
 controller_status=r==GM_ACCEPTED?L("FM radio"):r==GM_UNAVAILABLE?L("FM: waiting for the car's controller."):L("FM: the car didn't take the request.");logline(controller_status);}
static int appproc(H h,U32 m,U32 w,U32 l){gm_heartbeat_msg(m,w);
 if(gm_carplay_touch_event(h,m,w,l))return 0;
 if(m==0x14)return 1;
 if(gm_cam_intercept(h,m,l))return 0;   /* reverse camera up: split/full overlay + camera HUD buttons */
 if(m==0x101&&w==16){gm_key_focus.shift=0;return 0;}
 if(m==0x100){int x=0,y=0,action;gm_pen_drop(h);if(!IsWindowVisible(h)||GetForegroundWindow()!=h){gm_key_cancel();return 0;}action=gm_key_press((int)w,gm_pen_mode(),(l>>30)&1,&x,&y);
  if(action==2){U32 point=(U32)x|((U32)y<<16);appproc(h,0x201,1,point);appproc(h,0x202,0,point);gm_key_focus.visible=0;}
  if(action){InvalidateRect(h,0,0);return 0;}}
 if(m==0x201){int x=(short)(l&65535),y=(short)(l>>16);
  gm_key_focus.visible=0;
  if(!IsWindowVisible(h)||GetForegroundWindow()!=h){gm_pen_drop(h);return 0;}
#ifdef AZERA_STANDALONE
  if(!gm_call_cs_active()){
   if(!gm_page&&!bt_menu_open&&!gm_status_modal&&!reply_active&&gm_cv_in_area(x,y))gm_cv_press(x,y,GetTickCount());   /* hold K.K.: voice assistant */
   if(gm_page==29&&!gm_status_modal)gm_globe_press(x,y);   /* drag spins the radio globe */
   if(gm_page==31&&!gm_status_modal)gm_map_press(x,y);     /* 2.0.21: drag pans the map */
  }
#endif
  if(gm_pen_begin(&gm_pen,x,y,GetTickCount(),gm_pen_mode())){SetCapture(h);if(GetCapture()!=h)gm_pen_drop(h);}
  else gm_pen_drop(h);return 0;}
 if(m==0x200){
#ifdef AZERA_STANDALONE
  if(!gm_call_cs_active()){
   gm_cv_move((short)(l&65535),(short)(l>>16));
   if(gm_page==29&&gm_globe_move((short)(l&65535),(short)(l>>16)))InvalidateRect(h,0,0);
   if(gm_page==31&&gm_map_move((short)(l&65535),(short)(l>>16)))InvalidateRect(h,0,0);
  }
#endif
  if(gm_pen.active&&(!(w&1)||!gm_pen_ready(h)||!gm_pen_move(&gm_pen,(short)(l&65535),(short)(l>>16),GetTickCount(),gm_pen_mode())))gm_pen_drop(h);return 0;}
 if(m==0x1f||m==8||m==0x215||(m==6&&!(w&65535))||(m==0x18&&!w)){if(m==6&&!(w&65535))gm_call_cs_on_activate(0,GetTickCount());gm_pen_drop(h);gm_key_cancel();return DefWindowProcW(h,m,w,l);}
 if(m==0x100||m==0x10||m==2)gm_pen_drop(h);
 if(m==0x8053){status_update();gm_home_sync_selected();gm_redraw_request(h,1);return 0;}
 if(m==0x113&&w==7){if(gm_pen.active&&(!gm_pen_ready(h)||!gm_pen_current(&gm_pen,GetTickCount(),gm_pen_mode())))gm_pen_drop(h);gm_heartbeat_step_set(10);earcon_update(GetTickCount());gm_heartbeat_step_set(11);beat_update(GetTickCount());gm_heartbeat_step_set(12);voice_poll(GetTickCount(),beat_available());
#ifdef AZERA_STANDALONE
 gm_heartbeat_step_set(13);gm_brightness_poll();gm_heartbeat_step_set(14);gm_storage_poll();gm_heartbeat_step_set(15);gm_files_poll();gm_heartbeat_step_set(16);gm_wifi_poll();gm_heartbeat_step_set(17);gm_carplay_poll();gm_heartbeat_step_set(18);gm_iphone_poll();gm_heartbeat_step_set(19);gm_microphone_poll();gm_heartbeat_step_set(20);gm_fx_poll();gm_heartbeat_step_set(21);gm_music_poll(GetTickCount());gm_heartbeat_step_set(22);gm_events_poll(GetTickCount());gm_heartbeat_step_set(23);gm_sfx_poll(GetTickCount());
 gm_heartbeat_step_set(24);gm_runtime_snapshot();gm_heartbeat_step_set(25);gm_toast_poll(h,GetTickCount());gm_heartbeat_step_set(26);gm_dimmer_control_poll();gm_clock_keep_poll();gm_heartbeat_step_set(27);if(!gm_lyrics_started)gm_lyrics_open();gm_heartbeat_step_set(28);{int lp=gm_lyrics_poll(),up=gm_usb_poll(GetTickCount());if(lp||up==2)gm_redraw_request(h,1);else if(up==1){if(gm_home_partial_ok()){gm_home_bubble_dirty=1;gm_redraw_request(h,0);}else gm_redraw_request(h,1);}}
 /* Physical dash / steering-wheel SEEK (0xAD/0x52) & RANDOM / CAT-FOLDER / TUNE-FILE (0xAD/0x58,0x55,0x50) controls. */
 {static U32 seen_kn,seen_kp,seen_kr,keys_init,last_kr_at;GM_U32 kn=0,kp=0,kr=0;
  if(gm_runtime_usb_keys(&kn,&kp,&kr)){
   if(!keys_init){keys_init=1;seen_kn=kn;seen_kp=kp;seen_kr=kr;}
   else{
    if(kn!=seen_kn){seen_kn=kn;if(gm_usb_on()){gm_ui_sound(GM_SFX_TICK);gm_usb_seek(1);gm_redraw_request(h,1);}}
    if(kp!=seen_kp){seen_kp=kp;if(gm_usb_on()){gm_ui_sound(GM_SFX_TICK);gm_usb_seek(0);gm_redraw_request(h,1);}}
    if(kr!=seen_kr){U32 rnow=GetTickCount();seen_kr=kr;if(gm_usb_is_decades()&&(!last_kr_at||(U32)(rnow-last_kr_at)>=350u)){last_kr_at=rnow|1u;gm_ui_sound(GM_SFX_SELECT);gm_usb_decades_random();gm_redraw_request(h,1);}}}}}
 gm_heartbeat_step_set(29);bluetooth_menu_poll();
 gm_heartbeat_step_set(33);if(gm_cloud_poll(GetTickCount()))gm_redraw_request(h,1);   /* internet features (ui/cloud.c) */
 gm_sources_startup_init(GetTickCount());
 {int dp=gm_decades_poll(),da=gm_decades_autostart_poll(GetTickCount());if((dp&&gm_page==32)||da)gm_redraw_request(h,1);}   /* Decades USB catalog scan & startup auto-resume */
 if(gm_tuner_poll(GetTickCount()))gm_redraw_request(h,1);   /* FM page 17 live updates & safe auto-step tuning */
 if(gm_stt_poll(GetTickCount())){if(gm_page==0){if(gm_home_partial_ok())gm_redraw_request(h,0);else gm_redraw_request(h,1);}else if(gm_page==17||gm_page==32)gm_redraw_request(h,1);}   /* Live Captions (ui/live-captions.c) */
 gm_heartbeat_step_set(34);if(gm_gps_poll(GetTickCount())&&gm_page==6)gm_redraw_request(h,1);   /* 2.0.20: position (ui/gps-feed.c) */
 if(gm_page==31&&gm_map_poll())gm_redraw_request(h,1);   /* 2.0.21: the map follows the car */
 if(voice_close_pending&&gm_cloud_drained()&&gm_ui_voice_drained()&&gm_brightness_drained()&&gm_storage_drained()&&gm_decades_drained()&&gm_lyrics_drained()&&gm_files_drained()&&gm_wifi_drained()&&gm_carplay_drained()&&gm_iphone_drained()&&gm_fx_drained()&&gm_microphone_drained()&&bluetooth_workers_drained()){DestroyWindow(h);return 0;}
#endif
 /* Polling stays on every tick; only painting is paced on static pages. */gm_heartbeat_step_set(30);homebrew_foreground_sync();gm_heartbeat_step_set(31);if(GetTickCount()-status_polled>=120){status_update();gm_home_sync_selected();}beat_bob=0;gm_heartbeat_step_set(32);gaze_update();frame=(GetTickCount()-started)/40;gm_redraw_request(h,0);gm_heartbeat_step_set(0);return 0;}
 if(m==0x202){
#ifdef AZERA_STANDALONE
  if(gm_cv_release(GetTickCount())){gm_pen_drop(h);InvalidateRect(h,0,0);return 0;}   /* the hold was a voice question (or K.K. is busy answering) */
  if(gm_page==29&&gm_globe_release()){gm_pen_drop(h);InvalidateRect(h,0,0);return 0;}   /* the touch spun the globe: not a tap */
  if(gm_page==31&&gm_map_release()){gm_pen_drop(h);InvalidateRect(h,0,0);return 0;}       /* the touch panned the map: not a tap */
#endif
  {int x=gm_pen.x,y=gm_pen.y,i,accept=gm_pen_ready(h)&&gm_pen_end(&gm_pen,(short)(l&65535),(short)(l>>16),GetTickCount(),gm_pen_mode());W trace[100],*out;
 gm_pen_drop(h);if(!accept)return 0;
 if(gm_call_cs_active()){gm_call_cs_tap(x,y);InvalidateRect(h,0,0);return 0;}
 out=controller_copy(trace,L("BTDIAG tap x="));out=controller_number(out,x);out=controller_copy(out,L(" y="));out=controller_number(out,y);out=controller_copy(out,L(" menu="));out=controller_signed_number(out,bt_menu_open?bt_menu_page:-1);controller_copy(out,L(" (screen tap only)"));logline(trace);tap_feedback(x,y);gm_heartbeat_step_set(100u+(U32)gm_page);if(gm_page_tap(x,y)){gm_heartbeat_step_set(0);InvalidateRect(h,0,0);return 0;}gm_heartbeat_step_set(0);if(bt_menu_open){bluetooth_menu_tap(x,y);InvalidateRect(h,0,0);return 0;}
 if(reply_accepts_tap()&&x>=230&&x<776&&y>=167&&y<226){int col=(x-230)/185,row=(y-167)/31;if(col<3&&row<2&&(x-230)%185<176&&(y-167)%31<28){voice_execute_command((U32)(row*3+col+1));InvalidateRect(h,0,0);return 0;}}
 if(!reply_active&&bluetooth_menu_tap(x,y)){look_at(x,y);selection_sound(bt_menu_page);InvalidateRect(h,0,0);return 0;}
 if(x>=435&&x<588&&y>=228&&y<370){
#ifdef AZERA_STANDALONE
 GM_U32 e;kk_mic_close();kk_mic_wanted_at=0;kk_mic_failed_at=GetTickCount()|1u;e=gm_ui_voice_start();   /* voice gets the microphone; K.K. waits 30 s */controller_status=e==GM_UNAVAILABLE?L("Voice unavailable: initialization pending."):(e==GM_ACCEPTED?L("Voice request accepted."):L("Voice request could not start."));notice_until=GetTickCount()+3000;logline(controller_status);
#else
 logline(L("KK reply: manual preview; not a recognized wake event."));kk_wake_reply(0);
#endif
InvalidateRect(h,0,0);return 0;}
 if(!reply_active&&gm_stt_home_tap(x,y,GetTickCount())){InvalidateRect(h,0,0);return 0;}
 if(x>=36&&x<196&&y>=GM_USB_CTL_Y&&y<GM_USB_CTL_Y+50&&gm_usb_on()){int b=(x-36)/55;if((x-36)%55<50){look_at(x,y);selection_sound(b==1?1:b?3:2);notice_until=GetTickCount()+1800;
  if(b==1)gm_usb_play_pause();else gm_usb_seek(b==2);}InvalidateRect(h,0,0);return 0;}
 if(x>=GM_DEC_RND_X&&x<GM_DEC_RND_X+GM_DEC_RND_W&&y>=GM_DEC_RND_Y&&y<GM_DEC_RND_Y+GM_DEC_RND_H&&gm_usb_is_decades()){
  look_at(x,y);selection_sound(3);notice_until=GetTickCount()+1800;gm_usb_decades_random();InvalidateRect(h,0,0);return 0;}
 if(x>=GM_SRC_PILL_X-4&&x<GM_SRC_PILL_X+GM_SRC_PILL_W+4){for(i=1;i<5;i++){int yy=GM_SRC_PILL_Y0+(i-1)*GM_SRC_PILL_STEP;if(y>=yy-4&&y<yy+GM_SRC_PILL_H+4){
#ifdef AZERA_STANDALONE
 selected=i;
#endif
 notice_until=GetTickCount()+1800;look_at(x,y);selection_sound(i==4?1:i);bt_menu_open=0;
 if(i==4){gm_usb_tap();break;}   /* SM: Scripted Music folder playing on the home page */
 if(i==2){gm_decades_home_tap();break;}   /* FM-T: Decades vintage radio band */
 gm_usb_leave();gm_decades_cancel_autostart();if(i==3)gm_bt_devices_open(0);else gm_home_fm();break;}}}   /* Bluetooth: devices; FM: switches the source */
 InvalidateRect(h,0,0);return 0;}}
 if(m==0x100){if(bt_menu_open){if(w==27){bt_menu_open=0;InvalidateRect(h,0,0);}return 0;}notice_until=GetTickCount()+1800;
 if(w==38||w==40){if(selected<1||selected>4)selected=1;else selected=w==40?(selected==4?1:selected+1):(selected==1?4:selected-1);look_at(GM_SRC_PILL_X+GM_SRC_PILL_W/2,GM_SRC_PILL_Y0+(selected-1)*GM_SRC_PILL_STEP+GM_SRC_PILL_H/2);selection_sound(selected==4?1:selected);}
 else if(w==13||w==32){if(selected>=1&&selected<=4){look_at(GM_SRC_PILL_X+GM_SRC_PILL_W/2,GM_SRC_PILL_Y0+(selected-1)*GM_SRC_PILL_STEP+GM_SRC_PILL_H/2);selection_sound(selected==4?1:selected);bt_menu_open=0;if(selected==4)gm_usb_tap();else if(selected==2)gm_decades_home_tap();else{gm_usb_leave();gm_decades_cancel_autostart();if(selected==3)gm_bt_devices_open(0);else gm_home_fm();}}}
 else if(w==37||w==39){light_control(w==37?0:1);look_at(w==37?300:714,318);selection_sound(w==37?2:3);bluetooth_poll();if(gm_usb_on())gm_usb_seek(w==39);else if(bluetooth_source_active()){if(w==37)bluetooth_previous();else bluetooth_next();controller_status=bluetooth_request_text();}else controller_action(w==37?2:3);}
 else if(w==27){if(bt_menu_open){bt_menu_open=0;InvalidateRect(h,0,0);return 0;}logline(L("Homebrew close: Escape pressed."));gm_app_request_close(h);return 0;}InvalidateRect(h,0,0);return 0;}
 if(m==0xf){unsigned char ps[64] __attribute__((aligned(8)))={0};H dc=BeginPaint(h,ps);if(dc){if(!surface){surface=CreateCompatibleDC(dc);if(surface){bitmap=CreateCompatibleBitmap(dc,800,480);if(bitmap)oldbitmap=SelectObject(surface,bitmap);else release_surface();}}
  U32 perf_t0=GetTickCount();gm_heartbeat_step_set(50u+(U32)gm_page%50u);gm_key_begin(gm_pen_mode());
  if(!gm_call_cs_active()||cs_capture_needed)scene(surface?surface:dc);
  if(gm_call_cs_active())gm_call_cs_draw(surface?surface:dc);
  gm_key_end();gm_heartbeat_step_set(100u+99u);{int toast_drawn=gm_call_cs_active()?0:gm_toast_draw(surface?surface:dc);gm_heartbeat_step_set(0);
  if(!gm_call_cs_active()&&gm_key_focus.visible){GM_KEY_RECT r=gm_key_focus.chosen;H target=surface?surface:dc;U32 color=rgb(72,117,171);gm_icon_line(target,r.x+8,r.y+5,r.w-16,0,1,color);gm_icon_line(target,r.x+8,r.y+r.h-7,r.w-16,0,1,color);}
  gm_home_full_valid=surface&&!gm_call_cs_active()&&!gm_page&&!bt_menu_open&&!toast_drawn;gm_home_bubble_dirty=0;gm_stt_bubble_dirty=0;gm_stt_pill_dirty=0;
  ks_sing_full_valid=surface&&!gm_call_cs_active()&&gm_page==27&&ks_ready&&!toast_drawn;ks_sing_last_key=0xffffffffu;}gm_home_pulse=gm_home_kk_key=gm_home_cloud_key=gm_home_title_key=0xffffffffu;
  if(surface)BitBlt(dc,0,0,800,480,surface,0,0,0x00cc0020);gm_perf_add(0,GetTickCount()-perf_t0);EndPaint(h,ps);gm_redraw_mark(&gm_redraw,GetTickCount(),gm_redraw_mode());if(frame<3)logline(L("Azera native sky paint complete."));}return 0;}
 if(m==0x10){logline(L("Homebrew close: WM_CLOSE from window system."));gm_app_request_close(h);return 0;}
 if(m==6){gm_call_cs_on_activate(w!=0,GetTickCount());logline(w?L("Homebrew window activated."):L("Homebrew window deactivated; OEM foreground changed."));}
 if(m==2){bt_diag_enabled=0;if(bt_diag_window)KillTimer(bt_diag_window,91);logline(L("Homebrew window destroyed; private voice/mic closing."));if(timer)KillTimer(h,timer);timer=0;gm_stt_close();bluetooth_route_close();music_close();voice_close();earcon_close();beat_close();release_surface();app=0;PostQuitMessage(0);
#ifndef AZERA_STANDALONE
  if(button&&IsWindow(button))ShowWindow(button,5);
#endif
  return 0;}
 return DefWindowProcW(h,m,w,l);
}
static void openapp(void){H owner=parent;if(app&&IsWindow(app)){SetWindowPos(app,GM_APP_Z,GM_APP_X,0,0,0,0x41);return;}
#ifdef AZERA_STANDALONE
 if(!bluetooth_workers_drained())return;
 bt_owner_stopping=0;bt_owner_available=bt_route_state_ready=bt_owner_snapshot_ready=bt_call_ready=bt_contacts_ready=bt_contacts_requested=0;
 voice_close_pending=0;gm_storage_closing=0;gm_files_closing=0;voice_open();
#else
 logline(L("Voice detection enabled: private listener starts only with Homebrew; exact wake and armed commands only."));
#endif
 bt_menu_open=bt_menu_page=0;gm_redraw.valid=0;gm_pen_cancel(&gm_pen);controller_init();controller_default_started=0;controller_poll();bluetooth_init();bluetooth_poll();frame=0;notice_until=0;control_lit_until[0]=control_lit_until[1]=control_lit_until[2]=control_lit_until[3]=0;gaze_x=gaze_y=beat_bob=0;tap_active=reply_active=0;gaze_clock=GetTickCount();status_polled=gaze_clock;status_queued=status_events=0;started=GetTickCount();selected=controller_active_source;
#ifndef AZERA_STANDALONE
 selected=bt_menu_open?3:controller_active_source;if(!bt_menu_open&&selected==3&&!bluetooth_source_active())selected=-1;
#endif
 gm_home_sync_selected();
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
 app=CreateWindowExW(GM_APP_EXSTYLE,L("AzeraMenuAppWindow"),L("G Market standalone replacement candidate"),0x90000000,GM_APP_X,0,800,480,owner,0,instance,0);if(!app)return;
#ifndef AZERA_STANDALONE
 if(button&&IsWindow(button))ShowWindow(button,0);
#endif
 controller_start_default();
#ifndef AZERA_STANDALONE
 beat_init();voice_open();
#endif
 timer=SetTimer(app,7,20,0);logline(L("Homebrew radio v10 opened. OEM requests report submission, not playback."));if(!timer)logline(L("ERROR creating animation timer; static UI remains."));InvalidateRect(app,0,0);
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
__attribute__((used)) U32 DllEntry(H h,U32 why,void*reserved){(void)reserved;if(why==1)instance=h;if(why==0){gm_stt_close();music_close();voice_close();ce_close_process();earcon_close();beat_close();}if(why==0)runtime_log_detach();return 1;}
__attribute__((used)) int MatM_WndProc(const MSG *message){RECT r;WC c={0};
 if(message){U32 now=GetTickCount();controller_observe(message->msg,message->lp);if(message->msg==0xb003||message->msg==0x4a)status_update_schedule();bluetooth_route_observe(message->msg,message->lp);earcon_observe(message->msg,message->lp);earcon_update(now);if(!app)beat_cleanup(now);}if(app&&IsWindow(app)&&message){H front=GetForegroundWindow();U32 pid=0,other=0;RECT r;GetWindowThreadProcessId(app,&pid);GetWindowThreadProcessId(front,&other);
  if(front!=app&&pid&&other==pid&&entryshot(front,&r,pid)){logline(L("OEM radio/sound/clock shot foreground: restoring open Homebrew popup."));SetWindowPos(app,GM_APP_Z,GM_APP_X,0,0,0,0x41);}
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
