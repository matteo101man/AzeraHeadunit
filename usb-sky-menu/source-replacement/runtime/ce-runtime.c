/* Standalone CE runtime. Hardware ownership intentionally remains closed
 * until initialization, arbitration and takeover gates are implemented.
 * Media mode (start mode 2, PATH_Av seat): the original UComH keeps MIM1: and
 * every car packet goes through it as WM_COPYDATA; see UCOMH-MEDIA-NOTES.md. */
#include "core.c"
#include "mim.c"
#include "owners.c"
#include "status-init.c"
#include "vui-use.c"
#include "vui-route.c"
#include "speech-use.c"
#include "radio.c"
#include "sound.c"
#include "mode.c"
typedef unsigned short GM_W;
typedef void* GM_H;
#define GM_L(s) ((const GM_W*)L##s)
extern GM_H CreateMutexW(void*,int,const GM_W*);
extern GM_H CreateEventW(void*,int,int,const GM_W*);
extern GM_H CreateThread(void*,GM_U32,GM_U32(*)(void*),void*,GM_U32,GM_U32*);
extern GM_U32 WaitForSingleObject(GM_H,GM_U32);
extern int ReleaseMutex(GM_H);
extern int EventModify(GM_H,GM_U32);
static int gm_event_set(GM_H h){return EventModify(h,3);}
static int gm_event_reset(GM_H h){return EventModify(h,2);}
extern int CloseHandle(GM_H);
extern GM_U32 GetTickCount(void);
extern GM_U32 GetLastError(void);
extern void ExitThread(GM_U32);
static GM_CORE gm_core;
static GM_H gm_lock,gm_wake,gm_stop,gm_thread,gm_singleton,gm_media_event;
static GM_STATUS_INIT gm_status_init;
static GM_VUI_ROUTE gm_vui_route;
static GM_U32 gm_sequence;
static GM_SNAPSHOT gm_ui_snapshot;
/* Radio/mode coordination. Worker-owned; the UI reads only gm_radio_view. */
typedef struct { GM_U32 phase,capable,band,frequency,presets[6],result,operation,error,selected_source,revision,busy; } GM_RADIO_VIEW;
static GM_RADIO gm_radio;
static GM_MODE gm_mode;
static GM_RADIO_VIEW gm_radio_view;
static GM_U32 gm_transport_epoch,gm_mode_now,gm_notify_dropped;
static GM_U8 gm_notify_code[8],gm_notify_value[8];
static GM_U32 gm_notify_head,gm_notify_count;
static GM_U8 gm_radio_out[8];
static GM_U32 gm_radio_out_n,gm_radio_out_ticket;
/* One queued preset request: slot 1..6 | store<<8, consumed by the worker. */
static GM_U32 gm_preset_request,gm_preset_result;
static GM_U32 gm_radio_ui_queued;
static GM_SOUND gm_sound;
typedef struct {GM_U32 phase,capable,busy,volume,mute_code,revision,result,error,owner_ok;} GM_SOUND_VIEW;
static GM_SOUND_VIEW gm_sound_view;
static GM_U8 gm_sound_out[8];static GM_U32 gm_sound_out_n,gm_sound_out_ticket,gm_sound_ui_queued,gm_sound_refresh_request;
enum { GM_TRANSPORT_DISABLED,GM_TRANSPORT_STARTING,GM_TRANSPORT_ATTACHED,
       GM_TRANSPORT_FAILED,GM_TRANSPORT_UNKNOWN,GM_TRANSPORT_STOPPED };
/* Prompt-audio route lease (D0 02 FD 02/03, acknowledged by D0 12/13): the
 * factory's TTS route that makes wave device 1 audible. Used for UI sounds. */
static GM_SPEECH_USE gm_tone;
static GM_MIM gm_link;
static GM_U32 gm_transport_requested,gm_transport,gm_transport_error;
static GM_U32 gm_transport_view,gm_transport_view_error;
static int gm_lock_now(void){return gm_lock&&WaitForSingleObject(gm_lock,0)==0;}
/* Car link selection. Media mode never opens MIM1:; standalone never looks
 * for UComH. Worker-owned; the UI reads only the published views. */
static GM_U32 gm_media_mode,gm_native_mim_mode,gm_native_mim_pending,gm_link_error;
static GM_U32 gm_mim_wdt_pong,gm_mim_wdt_count,gm_mim_acc_pong;
static int gm_car_mode(void){return (gm_media_mode||gm_native_mim_mode)?1:0;}
static void gm_runtime_enable_native_mim(void){gm_native_mim_pending=1u;}
#include "ucomh-media-ce.c"
/* Native ROM supervisor passes /native-mim to grant direct MIM1: ownership. */
static int gm_runtime_native_mim_requested(void){const GM_OW*s,*c,*t=GM_L("/native-mim");GM_U32 i;
 if(!gm_umce_bind()||!(s=gm_umce.api.command_line()))return 0;
 for(c=s;*c;c++){
  if(c!=s&&c[-1]!=' '&&c[-1]!='\t'&&c[-1]!='"')continue;
  for(i=0;t[i];i++){GM_OW x=c[i];if(x>='A'&&x<='Z')x+=32;if(x!=t[i])break;}
  if(!t[i]&&(c[i]==0||c[i]==' '||c[i]=='\t'||c[i]=='"'))return 1;
 }
 return 0;
}
static GM_U32 gm_link_write(const GM_U8*p,GM_U32 n,GM_U32*actual){GM_U32 r;
 if(gm_media_mode){r=gm_umce_write(p,n,actual);gm_link_error=gm_umce.error;return r;}
 r=gm_mim_write(&gm_link,p,n,actual);gm_link_error=gm_link.error;return r;
}
static GM_U32 gm_media_view_phase;
/* Radio-owned sound only. Other sources and full call/camera arbitration are
 * unfinished. Normal startup still never opens the vehicle transport. */
static int gm_sound_owner_ok(void){GM_U32 voice=gm_vui_route.use.phase;
 return gm_mode.authority==GM_MODE_RADIO&&gm_radio.exclusive&&gm_transport_epoch&&
  (voice==GM_VUI_IDLE||voice==GM_VUI_RELEASED||voice==GM_VUI_DETACHED)&&
  !((gm_core.state.valid&GM_VALID_REVERSE)&&gm_core.state.reverse);
}
static void gm_sound_stop(GM_U32 error){gm_sound_revoke(&gm_sound,error);gm_sound_out_n=gm_sound_ui_queued=gm_sound_refresh_request=0;}
static void gm_sound_publish(GM_U32 now){GM_SOUND_VIEW*v=&gm_sound_view;v->phase=gm_sound.phase;
 v->owner_ok=gm_sound_owner_ok();v->capable=v->owner_ok&&gm_sound_capable(&gm_sound,now);v->busy=gm_sound_ui_queued||gm_sound_refresh_request||gm_sound.pending||gm_sound.inflight||gm_sound_out_n;
 v->volume=v->capable?gm_sound.volume:0xffffffffu;v->mute_code=v->capable?gm_sound.mute_code:0xffffffffu;v->revision=gm_sound.revision;v->result=gm_sound.result;v->error=gm_sound.error;
}
static GM_U32 gm_runtime_vui_write(void*unused,const GM_U8*p,GM_U32 n,GM_U32*actual,GM_U32*error){GM_U32 result;(void)unused;
 result=gm_link_write(p,n,actual);*error=gm_link_error;return result;
}
static GM_U32 gm_runtime_vui_clock(void*unused){(void)unused;return GetTickCount();}
/* Source requests recovered from the factory libraries (lCommSendData device,
 * function 1; framed device, length, function, payload):
 *   radio 8F 01 01 (LibRadio), CD A1 01 01 (LibCDP lCDPRequestModeStart),
 *   AUX C0 01 01 (LibAUX lAuxRequestModeStart), USB AD 02 01 00 (LibUSB),
 *   Bluetooth audio C9 01 01 (btNeoP 0x77EB8).
 * The car answers E0 14 <source>; gm_mode_source_on acknowledges E0 02 04 <source>. */
static GM_U8 gm_source_out[4];static GM_U32 gm_source_out_n,gm_source_requested,gm_source_requested_at,gm_source_written;
/* Dash multigauge clock sync (LibClock.dll lCSendTimeToMultigauge: device 0x34, func 0x41, 4 bytes). */
static GM_U8 gm_clock_out[8];static GM_U32 gm_clock_out_n;
static int gm_runtime_clock_send(int hour,int minute,int second,int format24){int ok=0;
 if(hour<0||hour>23||minute<0||minute>59||second<0||second>59)return 0;
 if(!gm_lock_now())return 0;
 if(WaitForSingleObject(gm_stop,0)!=0&&gm_transport_view==GM_TRANSPORT_ATTACHED&&gm_core.boot.phase==GM_BOOT_HANDOFF&&gm_status_init.phase==GM_INIT_SUBMITTED){
  gm_clock_out[0]=0x34;gm_clock_out[1]=5;gm_clock_out[2]=0x41;
  gm_clock_out[3]=format24?0x37u:0x27u; /* digital + on + base(0x04) + GPS(0x20) + 24h(0x10) */
  gm_clock_out[4]=(GM_U8)hour;gm_clock_out[5]=(GM_U8)minute;gm_clock_out[6]=(GM_U8)second;
  gm_clock_out_n=7;ok=1;
 }
 ReleaseMutex(gm_lock);if(ok)gm_event_set(gm_wake);return ok;
}
/* Mode port: called with gm_lock held from the receive path. Radio has its own
 * tuner subsystem; CD/AUX/USB are routed by the car itself once it reports the
 * source, so starting them records authority (audio comes from the car's
 * source, or from G Market's own player for USB). Notifications are queued
 * and written unlocked. */
static int gm_port_start(void*unused,GM_U32 mode,int argument){(void)unused;
 if(mode==GM_MODE_CD||mode==GM_MODE_AUX||mode==GM_MODE_USB){gm_mode.authority=mode;return (int)mode;}
 if(mode!=GM_MODE_RADIO||argument<0)return 0;
 if(gm_radio_begin(&gm_radio,&gm_core.boot,&gm_status_init,gm_transport_epoch,1,(GM_U32)argument,gm_mode_now)!=GM_ACCEPTED)return 0;
 gm_mode.authority=GM_MODE_RADIO;
 if(gm_sound_owner_ok()){gm_sound_begin(&gm_sound,&gm_core.boot,&gm_status_init,gm_transport_epoch,1,gm_mode_now);gm_sound.hold_values=gm_car_mode();}
 return GM_MODE_RADIO;
}
static void gm_port_end(void*unused,GM_U32 mode,GM_U32 handoff){(void)unused;
 if(mode==GM_MODE_CD||mode==GM_MODE_AUX||mode==GM_MODE_USB){if(!handoff)gm_mode.authority=0;return;}
 if(mode!=GM_MODE_RADIO)return;
 gm_radio_end(&gm_radio,0);gm_sound_stop(1167);if(!handoff)gm_mode.authority=0;
}
static void gm_port_send(void*unused,GM_U32 code,GM_U32 value){GM_U32 i;(void)unused;
 if(gm_notify_count>=8){gm_notify_dropped++;return;}
 i=(gm_notify_head+gm_notify_count++)%8;gm_notify_code[i]=(GM_U8)code;gm_notify_value[i]=(GM_U8)value;
}
/* Basic sound/video status requests have no recovered standalone packet yet. */
static void gm_port_refresh(void*unused){(void)unused;}
/* Bluetooth streaming (source C9) is "local" authority in the factory mode table;
 * the factory Bluetooth app (btNeoP) acknowledged it with E0 02 04 C9. Standalone
 * G Market has no btNeoP running, so it sends that acknowledgment itself. In
 * Media mode UComH supervises the real btNeoP, which sends it (0x78B04). */
static void gm_port_authority(void*unused,GM_U32 value){(void)unused;if(value==GM_MODE_LOCAL&&!gm_media_mode)gm_port_send(0,4,0xc9);}
static const GM_MODE_PORT gm_mode_port={0,gm_port_start,gm_port_end,gm_port_send,gm_port_authority,gm_port_refresh,0,0};
static void gm_radio_publish(GM_U32 now){GM_U32 i;GM_RADIO_VIEW*v=&gm_radio_view;
 v->phase=gm_radio.phase;v->capable=gm_radio_capable(&gm_radio,now);v->band=gm_radio.band;
 v->frequency=gm_radio.basic_valid?gm_radio.frequency:0;
 for(i=0;i<6;i++)v->presets[i]=gm_radio.preset_valid?gm_radio.presets[i]:0;
 v->result=gm_radio.result;v->operation=gm_radio.operation;v->error=gm_radio.error;
 v->selected_source=(GM_U32)gm_mode.selected;v->revision=gm_radio.revision;
 v->busy=gm_radio_ui_queued||gm_preset_request||gm_radio.pending||gm_radio.inflight||gm_radio_out_n;
}
static void gm_radio_stop(GM_U32 error){gm_radio_revoke(&gm_radio,error);gm_sound_stop(error);gm_radio_out_n=0;gm_radio_ui_queued=0;gm_notify_count=0;gm_mode_reset(&gm_mode);}
/* Protocol requests only. Display history is supplied by an owned controller
 * module, never reconstructed from arbitrary MCU/IPC packets. */
static GM_U32 gm_runtime_vui_display(GM_U32 current,GM_U32 previous){GM_U32 result;
 if(!gm_lock_now())return GM_BUSY;
 result=gm_vui_route_display(&gm_vui_route,current,previous,1,GetTickCount());ReleaseMutex(gm_lock);return result;
}
/* UI: ask the car to switch source (GM_MODE_RADIO/CD/AUX/USB, or GM_MODE_LOCAL
 * for Bluetooth audio). Completion is the car's own E0 14 report. */
static GM_U32 gm_runtime_source_request(GM_U32 mode){GM_U32 result=GM_ACCEPTED;
 if(!gm_lock_now())return GM_BUSY;
 if(WaitForSingleObject(gm_stop,0)==0||gm_transport_view!=GM_TRANSPORT_ATTACHED||gm_core.boot.phase!=GM_BOOT_HANDOFF||gm_status_init.phase!=GM_INIT_SUBMITTED)result=GM_UNAVAILABLE;
 else if(gm_source_out_n)result=GM_BUSY;
 else{GM_U8*q=gm_source_out;
  if(mode==GM_MODE_RADIO){q[0]=0x8f;q[1]=1;q[2]=1;gm_source_out_n=3;}
  else if(mode==GM_MODE_CD){q[0]=0xa1;q[1]=1;q[2]=1;gm_source_out_n=3;}
  else if(mode==GM_MODE_AUX){q[0]=0xc0;q[1]=1;q[2]=1;gm_source_out_n=3;}
  else if(mode==GM_MODE_USB){q[0]=0xad;q[1]=2;q[2]=1;q[3]=0;gm_source_out_n=4;}
  else if(mode==GM_MODE_LOCAL){q[0]=0xc9;q[1]=1;q[2]=1;gm_source_out_n=3;}
  else result=GM_INVALID;
  if(result==GM_ACCEPTED){gm_source_requested=mode;gm_source_requested_at=GetTickCount();gm_source_written=0;}}
 ReleaseMutex(gm_lock);if(result==GM_ACCEPTED)gm_event_set(gm_wake);return result;
}
/* UI: the source the car reports (E0 14 byte, or 0 if none yet), current authority,
 * whether the last request was written (0 pending, 1 written, 2 failed). */
static int gm_runtime_source(GM_U32*source,GM_U32*authority,GM_U32*written){
 if(!gm_lock_now())return 0;*source=gm_mode.selected>0?(GM_U32)gm_mode.selected:0;*authority=gm_mode.authority;*written=gm_source_written;
 ReleaseMutex(gm_lock);return 1;}
/* UI: physical dash/steering-wheel USB seek & random key counters (UComH 0xAD/0x52, 0x58). */
static int gm_runtime_usb_keys(GM_U32*next,GM_U32*prev,GM_U32*rnd){
 if(!gm_lock_now())return 0;*next=gm_um.usb_seek_next;*prev=gm_um.usb_seek_prev;*rnd=gm_um.usb_random_key;
 ReleaseMutex(gm_lock);return 1;}
/* UI: acquire (release=0) or release (1) the prompt-audio route for a UI sound.
 * Refused while a voice session owns the voice route. */
static GM_U32 gm_runtime_tone(int release){GM_U32 result,v;
 if(!gm_lock_now())return GM_BUSY;v=gm_vui_route.use.phase;
 if(WaitForSingleObject(gm_stop,0)==0||gm_transport_view!=GM_TRANSPORT_ATTACHED||gm_core.boot.phase!=GM_BOOT_HANDOFF||gm_status_init.phase!=GM_INIT_SUBMITTED)result=GM_UNAVAILABLE;
 else if(!release&&v!=GM_VUI_IDLE&&v!=GM_VUI_RELEASED&&v!=GM_VUI_DETACHED)result=GM_BUSY;
 else result=release?gm_speech_end(&gm_tone,GetTickCount()):gm_speech_begin(&gm_tone,GetTickCount());
 ReleaseMutex(gm_lock);if(result==GM_ACCEPTED)gm_event_set(gm_wake);return result;
}
/* Current lease phase (GM_SPEECH_*), or GM_SPEECH_DETACHED without a car link. */
static GM_U32 gm_runtime_tone_phase(void){GM_U32 r;
 if(!gm_lock_now())return 0xffffffffu;
 r=gm_transport_view==GM_TRANSPORT_ATTACHED?gm_tone.phase:GM_SPEECH_DETACHED;ReleaseMutex(gm_lock);return r;}
static GM_U32 gm_runtime_vui_request(int release){GM_U32 result;
 if(!gm_lock_now())return GM_BUSY;
 if(WaitForSingleObject(gm_stop,0)==0||gm_transport_view!=GM_TRANSPORT_ATTACHED||gm_core.boot.phase!=GM_BOOT_HANDOFF||gm_status_init.phase!=GM_INIT_SUBMITTED)result=GM_UNAVAILABLE;
 else result=release?gm_vui_route_end(&gm_vui_route,GetTickCount()):gm_vui_route_begin(&gm_vui_route,GetTickCount());
 ReleaseMutex(gm_lock);if(result==GM_ACCEPTED)gm_event_set(gm_wake);return result;
}
static GM_U32 gm_worker(void*unused){GM_COMMAND command;GM_U8 packet[GM_MAX_PACKET];GM_U32 n,result,now,ticket,epoch,actual,i,closed,stop_at=0,vui_error=0;int live=0,fault=0,have,init_write,stopping=0;(void)unused;
 if(gm_transport_requested){
  if(gm_media_mode){if(gm_factory_media_absent()&&gm_umce_open())live=1;else if(!gm_umce.error)gm_umce.error=170;}
  else if(gm_factory_owners_absent()&&gm_mim_open(&gm_link)&&gm_mim_start(&gm_link))live=1;
  if(WaitForSingleObject(gm_lock,100)==0){
   if(live){GM_U32 t0=GetTickCount();
    if(++gm_transport_epoch==0)gm_transport_epoch=1;
    if(gm_media_mode)gm_um_attach(&gm_um,(GM_U32)gm_umce.peer,(GM_U32)gm_umce.window,t0);
    else{gm_boot_attach(&gm_core.boot,t0,5000);
     if(gm_native_mim_mode){gm_um_reset(&gm_um);gm_um.epoch=gm_transport_epoch;gm_um.phase=GM_UM_REGISTERED;gm_um.attached_at=t0;gm_um.registered_at=t0;}}
    gm_transport=GM_TRANSPORT_ATTACHED;
    gm_radio_attach(&gm_radio,gm_transport_epoch);gm_mode_reset(&gm_mode);
    gm_vui_route_attach(&gm_vui_route,gm_runtime_vui_write,gm_runtime_vui_clock,0);gm_tone.no_ack=gm_car_mode()?1u:0u;gm_speech_reset(&gm_tone);}
   else{gm_transport=GM_TRANSPORT_FAILED;gm_transport_error=gm_media_mode?gm_umce.error:gm_link.error?gm_link.error:170;}
   gm_transport_view=gm_transport;gm_transport_view_error=gm_transport_error;
   ReleaseMutex(gm_lock);
  }else fault=1;
  if(!live&&(gm_link.port||gm_link.reader||gm_link.owner)){
   closed=gm_mim_close(&gm_link);
   if(closed!=GM_OK){gm_transport=GM_TRANSPORT_UNKNOWN;gm_transport_error=gm_link.error;}
  }
 }
 for(;;){
  if(!stopping&&WaitForSingleObject(gm_stop,0)==0){stopping=1;stop_at=GetTickCount();}
  WaitForSingleObject(gm_wake,gm_transport_requested?20:100);
  if(live&&!fault){
   for(i=0;i<GM_MIM_RING;i++){GM_UM_INPUT in;in.kind=0;
    if(gm_media_mode){result=gm_umce_take(&in);if(result==GM_OK){n=in.bytes;{GM_U32 k;for(k=0;k<n;k++)packet[k]=in.data[k];}}}
    else result=gm_mim_take(&gm_link,packet,&n);
    if(result==GM_UNKNOWN){fault=1;gm_transport_error=gm_media_mode?gm_umce.error:gm_link.error;break;}
    if(result!=GM_OK)break;
    if(WaitForSingleObject(gm_lock,100)!=0){fault=1;gm_transport_error=170;break;}
    now=GetTickCount();
    if(gm_media_mode){
     if(in.kind==GM_UM_INPUT_INTRODUCTION){gm_um_introduction(&gm_um,&in);ReleaseMutex(gm_lock);continue;}
     /* Endpoint first: an ACC-on from initOfAvApp opens the gates before
      * the replayed E0 14 source-on reaches the mode coordinator. */
     gm_um_receive(&gm_um,packet,n,now);gm_um_gates(&gm_um,&gm_core.boot,&gm_status_init);
    }else if(gm_native_mim_mode){
     /* OEM UComH_New.exe @ 0x44408[7] -> 0x1e6f8: Micom watchdog poll E0 xx 18
      * MUST be answered immediately with E0 01 08 or Micom hardware-resets the AP! */
     if(packet[0]==0xe0&&n>=3&&packet[2]==0x18){
      gm_mim_wdt_pong=1u;gm_mim_wdt_count++;
     }else{
      if(packet[0]==0xe0&&n>=4&&packet[2]==0x12&&gm_core.boot.phase==GM_BOOT_HANDOFF)gm_mim_acc_pong=1u;
      /* Decode reverse (E0 95), climate DATC (31 92/9A/93), USB keys (AD 52/58),
       * and car power/source frames directly from MIM1:. */
      gm_um_receive(&gm_um,packet,n,now);
      /* Discard UComH-only LibSystem replies (E0 02 02/03 70), keep display ACK (E0 06 0B). */
      while(gm_um.count){GM_U8 tmp[GM_MAX_PACKET];GM_U32 tn=0;
       if(gm_um.out[gm_um.head][0]==0xe0&&gm_um.out[gm_um.head][2]==0x0b)break;
       gm_um_next(&gm_um,tmp,&tn);}
     }
    }
    gm_receive(&gm_core,packet,n,now);
    gm_vui_route_receive(&gm_vui_route,packet,n,0,1,now);gm_speech_receive(&gm_tone,packet,n,1,now);
    gm_radio_receive(&gm_radio,packet,n,now);gm_sound_receive(&gm_sound,packet,n,now);gm_mode_now=now;{int ignored;gm_mode_receive(&gm_mode,&gm_mode_port,packet,n,&ignored);}
    ReleaseMutex(gm_lock);
   }
  }
  if(fault&&live){
   if(gm_media_mode){gm_umce_close();closed=GM_OK;}else closed=gm_mim_close(&gm_link);live=0;
   gm_transport=closed==GM_OK?GM_TRANSPORT_FAILED:GM_TRANSPORT_UNKNOWN;
   if(closed!=GM_OK)gm_transport_error=gm_link.error;
  }
  if(WaitForSingleObject(gm_lock,100)!=0)continue;
  gm_event_reset(gm_wake);now=GetTickCount();gm_tick(&gm_core,now);gm_vui_tick(&gm_vui_route.use,now);gm_speech_tick(&gm_tone,now);gm_radio_tick(&gm_radio,now);gm_sound_tick(&gm_sound,now);
  if(gm_sound.exclusive&&!gm_sound_owner_ok())gm_sound_stop(1167);
  if(gm_sound_refresh_request){gm_sound_refresh_request=0;
   if(gm_sound_owner_ok()&&!gm_sound.pending&&!gm_sound.inflight&&!gm_sound_out_n){
    if(!gm_sound.exclusive){gm_sound_begin(&gm_sound,&gm_core.boot,&gm_status_init,gm_transport_epoch,1,now);gm_sound.hold_values=gm_car_mode();}
    else gm_sound.query_valid=0;
   }
  }
  gm_transport_view=gm_transport;gm_transport_view_error=gm_transport_error;
  if(fault){gm_mim_wdt_pong=gm_mim_acc_pong=0;if(gm_car_mode()){gm_um_detach(&gm_um);if(gm_media_mode)gm_um_gates(&gm_um,&gm_core.boot,&gm_status_init);}gm_radio_stop(gm_transport_error);gm_init_abort(&gm_status_init,gm_transport_error);gm_disconnected(&gm_core,now);gm_vui_route_disconnect(&gm_vui_route);gm_speech_disconnect(&gm_tone);fault=0;}
  if(stopping){GM_VUI_USE*s=&gm_vui_route.use;
   if(stopping==1){gm_radio_stop(995);
    if(s->phase==GM_VUI_ACQUIRING&&s->attempts)gm_vui_unknown(s,995);
    if(s->phase==GM_VUI_GRANTED||(s->phase==GM_VUI_UNKNOWN&&s->action==4))gm_vui_route_end(&gm_vui_route,now);
    if(gm_tone.phase==GM_SPEECH_GRANTED||gm_tone.phase==GM_SPEECH_UNKNOWN)gm_speech_end(&gm_tone,now);
    stopping=2;
   }
   if((s->phase!=GM_VUI_RELEASING&&gm_tone.phase!=GM_SPEECH_RELEASING)||(GM_U32)(now-stop_at)>=3200){
    if(s->phase==GM_VUI_RELEASING)gm_vui_unknown(s,1460);
    if(s->phase==GM_VUI_UNKNOWN&&s->action)vui_error=s->error?s->error:1167;
    ReleaseMutex(gm_lock);break;
   }
  }
  /* Media registration: once the UI window is up (HGAMedia 0x21C2C registers
   * from its CBase init). Sent outside the lock; UComH's nested init replay
   * lands on the endpoint thread's ring meanwhile. One attempt per attach. */
  if(gm_media_mode&&live&&!fault&&!stopping&&gm_um.phase==GM_UM_REGISTERING&&!gm_um.registration_sent&&WaitForSingleObject(gm_media_event,0)==0){
   GM_U32 tag,register_epoch=gm_um.epoch;GM_U8 id;
   if(gm_um_registration(&gm_um,&tag,&id)==GM_OK){gm_um.registration_sent=1;ReleaseMutex(gm_lock);result=gm_umce_register(tag,id);
    if(WaitForSingleObject(gm_lock,100)!=0){fault=1;gm_transport_error=170;continue;}
    gm_um_registered(&gm_um,register_epoch,result==GM_SUBMITTED,gm_umce.error,GetTickCount());gm_um_gates(&gm_um,&gm_core.boot,&gm_status_init);
    gm_event_set(gm_wake);
   }
  }
  if(gm_media_mode&&live&&!fault&&gm_um.phase==GM_UM_REGISTERED){gm_um_tick(&gm_um,GetTickCount());if(gm_um.phase==GM_UM_READY){gm_um_gates(&gm_um,&gm_core.boot,&gm_status_init);gm_event_set(gm_wake);}}
  /* Native MIM1: Run-state promotion. Let normal E0 13 + E0 12 -> E0 01 02
   * (AN_SYS_ACC_ON, UComH 0x15394 -> 0x14b34) complete whenever possible; if the
   * MCU was already awake (no cold-start burst after 1.5 s), still queue E0 01 02
   * via GM_BOOT_SEND_ACC instead of skipping straight to HANDOFF! */
  if(gm_native_mim_mode&&live&&!fault){
   if(gm_core.boot.phase==GM_BOOT_WAITING&&(GM_U32)(now-gm_core.boot.started_at)>=1500u){
    gm_core.boot.seen_ready=1;gm_core.boot.seen_acc=1;gm_core.boot.phase=GM_BOOT_ACC_PENDING;gm_core.boot.pending=GM_BOOT_SEND_ACC;gm_core.boot.inflight=0;
   }
   if(gm_core.boot.phase==GM_BOOT_HANDOFF&&gm_um.phase!=GM_UM_READY){
    gm_um.phase=GM_UM_READY;gm_um.ready_reason=gm_um.acc_on?GM_UM_READY_ACC:GM_UM_READY_RUN;
   }
  }
  gm_media_view_phase=gm_car_mode()?gm_um.phase:0;
  have=0;init_write=0;epoch=gm_core.boot.epoch;
  /* Highest priority in /native-mim: Micom watchdog pong (E0 01 08) and ACC_ON reply (E0 01 02). */
  if(gm_native_mim_mode&&live&&!fault&&gm_mim_wdt_pong){
   gm_mim_wdt_pong=0;packet[0]=0xe0;packet[1]=1;packet[2]=0x08;n=3;have=1;init_write=10;
  }else if(gm_native_mim_mode&&live&&!fault&&gm_mim_acc_pong){
   gm_mim_acc_pong=0;packet[0]=0xe0;packet[1]=1;packet[2]=0x02;n=3;have=1;init_write=10;
  }else{
   have=live&&!fault?gm_boot_next(&gm_core.boot,packet,&n,&ticket):0;
  }
  /* Media's own LibSystem replies (E0 02 02/03 70, display-change ACK). */
  if(gm_car_mode()&&live&&!fault&&!have&&(gm_um.phase==GM_UM_REGISTERED||gm_um.phase==GM_UM_READY)&&gm_um_next(&gm_um,packet,&n)){have=1;init_write=8;}
  if(live&&gm_core.boot.phase==GM_BOOT_UNKNOWN){fault=1;gm_transport_error=1460;}
  /* Media mode: UComH initOfAvApp 0x17648 submits these three queries itself. */
  if(!gm_media_mode&&live&&!fault&&gm_core.boot.phase==GM_BOOT_HANDOFF&&WaitForSingleObject(gm_media_event,0)==0){
   if(gm_status_init.phase==GM_INIT_DETACHED)gm_init_begin(&gm_status_init,now,5000);
   gm_init_tick(&gm_status_init,now);
   if(gm_status_init.phase==GM_INIT_UNKNOWN){fault=1;gm_transport_error=gm_status_init.error;}
   else if(!have){have=gm_init_next(&gm_status_init,packet,&n,&ticket);init_write=have;epoch=gm_status_init.epoch;}
  }
  if(live&&!fault&&!have&&gm_core.boot.phase==GM_BOOT_HANDOFF&&gm_status_init.phase==GM_INIT_SUBMITTED){
   if(gm_speech_next(&gm_tone,now,packet,&n,&ticket)==GM_OK){have=1;init_write=6;epoch=gm_tone.epoch;}
   else if(gm_vui_next(&gm_vui_route.use,now,packet,&n,&ticket)==GM_OK){have=1;init_write=2;epoch=gm_vui_route.use.epoch;}
   else if(gm_notify_count){packet[0]=0xe0;packet[1]=2;packet[2]=gm_notify_code[gm_notify_head];packet[3]=gm_notify_value[gm_notify_head];
    n=4;gm_notify_head=(gm_notify_head+1)%8;gm_notify_count--;have=1;init_write=3;}
   else if(gm_sound_out_n&&gm_sound_owner_ok()){for(i=0;i<gm_sound_out_n;i++)packet[i]=gm_sound_out[i];n=gm_sound_out_n;ticket=gm_sound_out_ticket;
    gm_sound_out_n=0;have=1;init_write=5;epoch=gm_sound.epoch;}
   else if(gm_source_out_n){for(i=0;i<gm_source_out_n;i++)packet[i]=gm_source_out[i];n=gm_source_out_n;gm_source_out_n=0;have=1;init_write=7;}
   else if(gm_clock_out_n){for(i=0;i<gm_clock_out_n;i++)packet[i]=gm_clock_out[i];n=gm_clock_out_n;gm_clock_out_n=0;have=1;init_write=9;}
   else if(gm_radio_out_n){for(i=0;i<gm_radio_out_n;i++)packet[i]=gm_radio_out[i];n=gm_radio_out_n;ticket=gm_radio_out_ticket;
    gm_radio_out_n=0;have=1;init_write=4;epoch=gm_radio.epoch;}
   else if(gm_radio_next(&gm_radio,packet,&n,&ticket)==GM_OK){have=1;init_write=4;epoch=gm_radio.epoch;}
   else if(gm_radio_refresh(&gm_radio,now,packet,&n,&ticket)==GM_OK){have=1;init_write=4;epoch=gm_radio.epoch;}
   else if(gm_sound_owner_ok()&&gm_sound_next(&gm_sound,now,packet,&n,&ticket)==GM_OK){have=1;init_write=5;epoch=gm_sound.epoch;}
  }
  /* Command adapters remain unavailable until full initialization/arbitration.
   * No backend operation runs while the UI snapshot/queue mutex is held. */
  if(have){
   ReleaseMutex(gm_lock);result=gm_link_write(packet,n,&actual);
   if(WaitForSingleObject(gm_lock,100)!=0){fault=1;gm_transport_error=170;continue;}
   if(init_write==8||init_write==9||init_write==10){}
   else if(init_write==7)gm_source_written=result==GM_SUBMITTED&&actual==n?1:2;
   else if(init_write==6)gm_speech_written(&gm_tone,epoch,ticket,result,actual,gm_link_error,GetTickCount());
   else if(init_write==5)gm_sound_written(&gm_sound,epoch,ticket,result,actual,gm_link_error,GetTickCount());
   else if(init_write==4)gm_radio_written(&gm_radio,epoch,ticket,result,actual,gm_link_error,GetTickCount());
   else if(init_write==3){}
   else if(init_write==2)gm_vui_written(&gm_vui_route.use,epoch,ticket,result,actual,gm_link_error,GetTickCount());
   else if(init_write)gm_init_written(&gm_status_init,epoch,ticket,result==GM_SUBMITTED,actual,gm_link_error);
   else gm_boot_written(&gm_core.boot,epoch,ticket,result==GM_SUBMITTED,actual,gm_link_error);
   if(result!=GM_SUBMITTED){fault=1;gm_transport_error=gm_link_error;}
  }
  if(gm_preset_request&&!gm_radio_out_n){GM_U32 slot=gm_preset_request&255,store=gm_preset_request>>8;gm_preset_request=0;
   gm_preset_result=live&&!fault&&gm_radio_capable(&gm_radio,now)?gm_radio_request(&gm_radio,store?GM_RADIO_STORE:GM_RADIO_RECALL,(int)slot,now,gm_radio_out,&gm_radio_out_n,&gm_radio_out_ticket):GM_UNAVAILABLE;
   if(gm_preset_result==GM_OK)gm_preset_result=GM_ACCEPTED;
  }
  while(gm_pop(&gm_core,&command)){
   if(command.sequence==gm_sound_ui_queued)gm_sound_ui_queued=0;
   if(command.sequence==gm_radio_ui_queued)gm_radio_ui_queued=0;
   /* Seek/tune use the dedicated radio capability, one write per worker pass. */
   if((command.operation==GM_SEEK||command.operation==GM_TUNE||command.operation==GM_BAND)&&live&&!fault&&!gm_radio_out_n&&gm_radio_capable(&gm_radio,now)){
    result=gm_radio_request(&gm_radio,command.operation==GM_BAND?GM_RADIO_BAND:command.operation==GM_SEEK?GM_RADIO_SEEK:GM_RADIO_TUNE,command.argument,now,gm_radio_out,&gm_radio_out_n,&gm_radio_out_ticket);
    gm_submitted(&gm_core,&command,result==GM_OK?GM_ACCEPTED:result,now);continue;
   }
   if((command.operation==GM_VOLUME||command.operation==GM_MUTE)&&live&&!fault&&!gm_sound_out_n&&gm_sound_owner_ok()){
    result=gm_sound_request(&gm_sound,command.operation==GM_VOLUME?GM_SOUND_VOLUME:GM_SOUND_MUTE,command.argument,now,gm_sound_out,&gm_sound_out_n,&gm_sound_out_ticket);
    gm_submitted(&gm_core,&command,result==GM_OK?GM_ACCEPTED:result,now);continue;
   }
   result=gm_encode(&gm_core,&command,packet,&n);
   /* No guessed MIM initialization and no fallback to a factory owner.
    * An encoded command cannot be reported submitted without a backend. */
   if(result==GM_OK&&n)result=GM_UNAVAILABLE;
   gm_submitted(&gm_core,&command,result,now);
  }
  gm_radio_publish(now);gm_sound_publish(now);ReleaseMutex(gm_lock);
 }
 if(live){if(gm_media_mode){gm_umce_close();closed=GM_OK;}else closed=gm_mim_close(&gm_link);
  gm_transport=closed==GM_OK?GM_TRANSPORT_STOPPED:GM_TRANSPORT_UNKNOWN;gm_transport_error=gm_media_mode?gm_umce.error:gm_link.error;}
 if(vui_error){gm_transport=GM_TRANSPORT_UNKNOWN;gm_transport_error=vui_error;}
 if(WaitForSingleObject(gm_lock,100)==0){
  if(gm_transport_requested)gm_disconnected(&gm_core,GetTickCount());
  gm_init_detach(&gm_status_init);if(gm_car_mode()){gm_um_detach(&gm_um);gm_media_view_phase=gm_um.phase;}
  gm_vui_route_disconnect(&gm_vui_route);gm_speech_disconnect(&gm_tone);gm_radio_stop(1167);gm_radio_disconnect(&gm_radio);gm_radio_publish(GetTickCount());gm_sound_publish(GetTickCount());
  gm_transport_view=gm_transport;gm_transport_view_error=gm_transport_error;ReleaseMutex(gm_lock);
 }
 return gm_transport==GM_TRANSPORT_UNKNOWN?3:0;
}
/* 0: no car link; 1: own MIM1: (raw probe or /native-mim); 2: Media mode behind UComH. */
static int gm_runtime_start_mode(int transport_requested){GM_U32 session;
 if(transport_requested<0||transport_requested>2)return 0;
 gm_singleton=CreateMutexW(0,0,GM_L("GMarketReplacement-v1-runtime"));
 if(!gm_singleton)return 0;
 if(WaitForSingleObject(gm_singleton,0)!=0){CloseHandle(gm_singleton);gm_singleton=0;return 0;}
 gm_lock=CreateMutexW(0,0,0);gm_wake=CreateEventW(0,1,0,0);gm_stop=CreateEventW(0,1,0,0);gm_media_event=CreateEventW(0,1,0,0);
 if(!gm_lock||!gm_wake||!gm_stop||!gm_media_event)return 0;
 session=GetTickCount()^(GM_U32)gm_singleton^0x47524d31u;if(!session)session=1;
 gm_reset(&gm_core,session);gm_ui_snapshot=gm_core.state;
 gm_init_reset(&gm_status_init);
 gm_vui_route_reset(&gm_vui_route);
 gm_radio_reset(&gm_radio);gm_sound_reset(&gm_sound);gm_sound_out_n=gm_sound_ui_queued=gm_sound_refresh_request=0;gm_mode_reset(&gm_mode);gm_radio_publish(GetTickCount());gm_sound_publish(GetTickCount());
 gm_media_mode=transport_requested==2;gm_native_mim_mode=(transport_requested==1&&gm_native_mim_pending)?1u:0u;gm_native_mim_pending=0u;
 gm_core.keep_state=gm_car_mode();gm_radio_hold=gm_car_mode();gm_um_reset(&gm_um);gm_media_view_phase=0;gm_link_error=0;
 gm_transport_requested=transport_requested!=0;gm_transport=gm_transport_requested?GM_TRANSPORT_STARTING:GM_TRANSPORT_DISABLED;gm_transport_error=0;
 gm_transport_view=gm_transport;gm_transport_view_error=0;
 gm_thread=CreateThread(0,0,gm_worker,0,0,0);return gm_thread!=0;
}
/* Normal candidate startup never attaches hardware. Explicit transport mode is
 * for the original-ROM integration probe until activation gates are complete. */
static int gm_runtime_start(void){return gm_runtime_start_mode(0);}
/* UI: 0 outside car-link mode, else the endpoint phase (GM_UM_*). */
static GM_U32 gm_runtime_media_phase(void){GM_U32 r;if(!gm_car_mode())return 0;if(!gm_lock_now())return GM_UM_REGISTERING;r=gm_media_view_phase;ReleaseMutex(gm_lock);return r;}
static void gm_runtime_media_ready(void){if(gm_media_event)gm_event_set(gm_media_event);if(gm_wake)gm_event_set(gm_wake);}
static GM_U32 gm_runtime_receive(const void*bytes,GM_U32 count){GM_U32 result;
 if(!gm_lock_now())return GM_BUSY;result=gm_enqueue(&gm_core,bytes,count);ReleaseMutex(gm_lock);
 if(result==GM_ACCEPTED)gm_event_set(gm_wake);return result;
}
static GM_U32 gm_runtime_command(GM_U32 operation,int argument){GM_COMMAND q;
 q.magic=GM_MAGIC;q.version=GM_VERSION;q.bytes=sizeof q;q.session=gm_ui_snapshot.session;
 if(gm_sequence==0xffffffffu)return GM_REJECTED;q.sequence=++gm_sequence;
 q.operation=operation;q.argument=argument;q.argument2=0;return gm_runtime_receive(&q,sizeof q);
}
static GM_U32 gm_runtime_preset(int slot,int store){
 if(slot<1||slot>6||(store!=0&&store!=1))return GM_INVALID;
 if(!gm_lock_now())return GM_BUSY;
 if(gm_preset_request||gm_radio_ui_queued){ReleaseMutex(gm_lock);return GM_BUSY;}
 gm_preset_request=(GM_U32)slot|((GM_U32)store<<8);gm_preset_result=GM_ACCEPTED;ReleaseMutex(gm_lock);gm_event_set(gm_wake);return GM_ACCEPTED;
}
static GM_U32 gm_runtime_radio_control(GM_U32 operation,int argument){GM_COMMAND q;GM_U32 result;
 if(operation!=GM_BAND&&operation!=GM_TUNE&&operation!=GM_SEEK)return GM_INVALID;
 q.operation=operation;q.argument=argument;q.argument2=0;if(!gm_args(&q))return GM_INVALID;
 if(!gm_lock_now())return GM_BUSY;
 if(gm_radio_ui_queued||gm_preset_request||gm_radio.pending||gm_radio.inflight||gm_radio_out_n){ReleaseMutex(gm_lock);return GM_BUSY;}
 if(!gm_radio_capable(&gm_radio,GetTickCount())){ReleaseMutex(gm_lock);return GM_UNAVAILABLE;}
 if(operation==GM_BAND&&(GM_U32)argument==gm_radio.band){ReleaseMutex(gm_lock);return GM_OK;}
 if(gm_sequence==0xffffffffu){ReleaseMutex(gm_lock);return GM_REJECTED;}
 q.magic=GM_MAGIC;q.version=GM_VERSION;q.bytes=sizeof q;q.session=gm_core.state.session;q.sequence=++gm_sequence;
 result=gm_enqueue(&gm_core,&q,sizeof q);if(result==GM_ACCEPTED)gm_radio_ui_queued=q.sequence;
 ReleaseMutex(gm_lock);if(result==GM_ACCEPTED)gm_event_set(gm_wake);return result;
}
static int gm_runtime_radio(GM_RADIO_VIEW*out){if(!gm_lock_now())return 0;*out=gm_radio_view;
 out->capable=gm_radio_capable(&gm_radio,GetTickCount());out->busy=gm_radio_ui_queued||gm_preset_request||gm_radio.pending||gm_radio.inflight||gm_radio_out_n;
 if(!out->capable){out->frequency=0;{unsigned i;for(i=0;i<6;i++)out->presets[i]=0;}}
 ReleaseMutex(gm_lock);return 1;}
static int gm_runtime_sound(GM_SOUND_VIEW*out){if(!gm_lock_now())return 0;gm_sound_publish(GetTickCount());*out=gm_sound_view;ReleaseMutex(gm_lock);return 1;}
static GM_U32 gm_runtime_sound_control(GM_U32 operation,int argument){GM_COMMAND q;GM_U32 r;
 if(operation!=GM_VOLUME&&operation!=GM_MUTE)return GM_INVALID;q.operation=operation;q.argument=argument;q.argument2=0;if(!gm_args(&q))return GM_INVALID;
 if(!gm_lock_now())return GM_BUSY;
 if(gm_sound_ui_queued||gm_sound_refresh_request||gm_sound.pending||gm_sound.inflight||gm_sound_out_n){ReleaseMutex(gm_lock);return GM_BUSY;}
 if(!gm_sound_owner_ok()||!gm_sound_capable(&gm_sound,GetTickCount())){ReleaseMutex(gm_lock);return GM_UNAVAILABLE;}
 if(gm_sequence==0xffffffffu){ReleaseMutex(gm_lock);return GM_REJECTED;}
 q.magic=GM_MAGIC;q.version=GM_VERSION;q.bytes=sizeof q;q.session=gm_core.state.session;q.sequence=++gm_sequence;
 r=gm_enqueue(&gm_core,&q,sizeof q);if(r==GM_ACCEPTED)gm_sound_ui_queued=q.sequence;
 ReleaseMutex(gm_lock);if(r==GM_ACCEPTED)gm_event_set(gm_wake);return r;
}
static GM_U32 gm_runtime_sound_refresh(void){GM_U32 r=GM_ACCEPTED;if(!gm_lock_now())return GM_BUSY;
 if(!gm_sound_owner_ok())r=GM_UNAVAILABLE;
 else if(gm_sound_ui_queued||gm_sound_refresh_request||gm_sound.pending||gm_sound.inflight||gm_sound_out_n)r=GM_BUSY;
 else gm_sound_refresh_request=1;
 ReleaseMutex(gm_lock);if(r==GM_ACCEPTED)gm_event_set(gm_wake);return r;
}
static void gm_runtime_snapshot(void){if(gm_lock_now()){gm_ui_snapshot=gm_core.state;ReleaseMutex(gm_lock);}}
static void gm_runtime_close(void){
 if(gm_stop)gm_event_set(gm_stop);if(gm_wake)gm_event_set(gm_wake);
 if(gm_thread){if(WaitForSingleObject(gm_thread,3500)!=0||gm_transport==GM_TRANSPORT_UNKNOWN)ExitThread(3);CloseHandle(gm_thread);gm_thread=0;}
 if(gm_stop)CloseHandle(gm_stop);if(gm_wake)CloseHandle(gm_wake);if(gm_lock)CloseHandle(gm_lock);
 if(gm_media_event)CloseHandle(gm_media_event);
 if(gm_singleton){ReleaseMutex(gm_singleton);CloseHandle(gm_singleton);}
 gm_lock=gm_wake=gm_stop=gm_singleton=gm_media_event=0;
}
