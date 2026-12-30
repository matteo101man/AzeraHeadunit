#define AZERA_STANDALONE 1
#include "runtime/ce-runtime.c"
#include "runtime/speech-ui.c"
extern void PostQuitMessage(int);
extern void Sleep(GM_U32);
#include "ui/scene.c"
extern int GetMessageW(MSG*,H,U32,U32);
extern int TranslateMessage(const MSG*);
extern int DispatchMessageW(const MSG*);
extern void PostQuitMessage(int);
typedef struct{U32 tag,bytes;const void*data;} GM_COPYDATA;
static H gm_controller_window;
static int gm_controller_body(H h,U32 m,U32 w,U32 l){
#ifdef GM_VEHICLE_UI_FIXTURE
 /* The private peer can request the real worker's cooperative shutdown.
  * It cannot assign transport, snapshot, readiness or reply state. */
 if(m==0x8403&&w==GM_MAGIC&&l==1){
  if(!gm_thread||WaitForSingleObject(gm_thread,0)==0)return GM_REJECTED;
  return gm_event_set(gm_stop)&&gm_event_set(gm_wake)?GM_ACCEPTED:GM_UNKNOWN;
 }
#endif
 if(m==0x4a){const GM_COPYDATA*cd=(const GM_COPYDATA*)l;
  if(!cd||cd->tag!=GM_MAGIC||cd->bytes!=sizeof(GM_COMMAND))return GM_INVALID;
  return gm_runtime_receive(cd->data,cd->bytes);
 }
 /* Scalar discovery only. Session + revision bracket multi-field reads.
  * An external client must read all fields on its worker, never UI thread. */
 if(m==0x8401){GM_U32 value=0;if(!gm_lock_now())return -1;
  if(w==0)value=GM_VERSION;else if(w==1)value=gm_core.state.session;
  else if(w==2)value=gm_core.state.revision;else if(w==3)value=gm_core.state.valid;
  else if(w==4)value=gm_core.state.source;else if(w==5)value=gm_core.state.volume;
  else if(w==6)value=gm_core.state.frequency;else if(w==7)value=gm_core.state.last.sequence;
  else if(w==8)value=gm_core.state.last.result;else if(w==9)value=0; /* takeover locked */
  else if(w==10)value=gm_transport_view;else if(w==11)value=gm_core.boot.phase;
  else if(w==12)value=gm_core.life.phase;else if(w==13)value=gm_transport_view_error;
  else if(w==14)value=gm_ui_voice.phase;else if(w==15)value=gm_ui_voice_last;else if(w==16)value=gm_ui_voice_requests;
  else if(w==17)value=gm_page;else if(w==18)value=gm_clock_dirty;else if(w==19)value=gm_clock_result;
  /* UComH Media endpoint (Media mode only; zero otherwise). Observations. */
  else if(w==130)value=gm_media_mode?gm_um.phase:0;else if(w==131)value=gm_um.ready_reason;
  else if(w==132)value=gm_um.acc_on;else if(w==133)value=gm_um.display_acks;
  else if(w==134)value=gm_um.power_on|gm_um.power_off<<16;else if(w==135)value=(GM_U32)gm_mode.selected;
  else if(w==136)value=gm_radio.phase;else if(w==137)value=gm_um.received;
  /* Read immutable storage results only after the UI has joined the worker. */
  else if(w==120)value=gm_storage_thread!=0;
  else if(w==121)value=gm_storage_ready;
  else if(w==122)value=gm_storage_thread?0:gm_storage_job.count;
  else if(w==123)value=gm_storage_thread?0:gm_storage_job.error;
  else if(w==124)value=gm_storage_thread?0:gm_storage_job.preview;
  else if(w==125)value=gm_storage_thread?0:gm_storage_job.bytes;
  else if(w==126)value=gm_storage_ready&&gm_storage_job.preview&&gm_storage_job.bytes>=2?gm_storage_job.data[0]|((U32)gm_storage_job.data[1]<<8):0;
  else if(w==127)value=gm_storage_thread?0:gm_storage_job.offset;
  else if(w==128)value=gm_storage_page;
  else if(w==129)value=gm_storage_thread?0:gm_storage_job.limited;
  else if(w>=190&&w<194&&gm_storage_ready&&!gm_storage_job.preview){
   U32 index=gm_storage_page*4+w-190,k;
   if(index<gm_storage_job.count){value=2166136261u;for(k=0;k<260&&gm_storage_job.entries[index].name[k];k++)value=(value^gm_storage_job.entries[index].name[k])*16777619u;}
  }
  else if(w==200)value=gm_status_modal;
  else if(w==201)value=gm_status_present;
  else if(w==220)value=gm_microphone_thread!=0;
  else if(w==221)value=gm_microphone_view.phase;
  else if(w==222)value=gm_microphone_ui_error?gm_microphone_ui_error:gm_microphone_view.error;
  else if(w==223)value=gm_microphone_view.cleanup;
  else if(w==224)value=gm_microphone_view.source;
  else if(w==225)value=gm_microphone_gain;
  else if(w==226)value=gm_microphone_view.meter.valid?gm_microphone_view.meter.peak:0;
  else if(w==227)value=gm_microphone_view.meter.valid?gm_microphone_view.meter.raw_peak:0;
  else if(w==228)value=gm_microphone_view.meter.valid?gm_microphone_view.meter.clipped:0;
  else if(w==229)value=gm_microphone_view.meter.valid;
  else if(w==230)value=gm_microphone_view.frames;
  else if(w==231)value=gm_microphone_view.epoch;
  else if(w==232)value=gm_microphone_source;
  else if(w==233)value=gm_microphone_closing;
  else if(w==234)value=gm_microphone_thread?0xffffffffu:gm_microphone_job.capture.phase;
  else if(w==240)value=gm_carplay_thread!=0;
  else if(w==241)value=gm_carplay_ready();
  else if(w==242)value=gm_carplay_result;
  else if(w==243)value=gm_carplay_view.state;
  else if(w==244)value=gm_carplay_view.window_until;
  else if(w==245)value=gm_carplay_view.trusted;
  else if(w==246)value=gm_carplay_unconfirmed!=0;
  else if(w==247)value=gm_carplay_closing;
  else if(w==248)value=gm_carplay_sequence;
  else if(w==249)value=gm_carplay_view.session;
  else if(w==250)value=gm_carplay_video_thread!=0;
  else if(w==251)value=gm_carplay_video_presented;
  else if(w==252)value=gm_carplay_video_sequence;
  else if(w==253)value=gm_carplay_video_revision;
  else if(w==254)value=gm_carplay_video_starts;
  else if(w==255)value=gm_carplay_video_frames;
  else if(w==256)value=gm_carplay_video_drained();
  else if(w==257)value=gm_carplay_touch_thread!=0;
  else if(w==258)value=gm_carplay_touch.ready&&!gm_carplay_touch.stop;
  else if(w==259)value=gm_carplay_touch.forwarded;
  else if(w==260)value=gm_carplay_touch.cancel_serial;
  else if(w==261)value=gm_carplay_touch_token;
  else if(w==262)value=gm_carplay_touch_contact;
  else if(w==263)value=gm_carplay_touch_drained();
  else if(w==264)value=gm_carplay_touch.ui_heartbeat;
  else if(w==265)value=gm_carplay_screen_thread!=0;
  else if(w==266)value=gm_carplay_screen_result;
  else if(w==267)value=gm_carplay_screen_unknown;
  else if(w==268)value=gm_carplay_screen_serial;
  else if(w==269)value=gm_carplay_screen_consumed;
  else if(w==270)value=gm_carplay_screen_generation;


#ifdef GM_VEHICLE_UI_FIXTURE
  else if(w==202)value=gm_tuner_valid;
  else if(w==203)value=gm_tuner_view.capable;
  else if(w==204)value=gm_tuner_view.band;
  else if(w==205)value=gm_tuner_view.frequency;
  else if(w==206)value=gm_tuner_view.revision;
  else if(w==207)value=gm_tuner_view.busy;
#endif
  else if(w==130)value=gm_files_thread!=0;
  else if(w==131)value=gm_files_view.link;
  else if(w==132)value=gm_files_view.state;
  else if(w==133)value=gm_files_view.error;
  else if(w==134)value=gm_files_view.cleanup;
  else if(w==135)value=gm_files_view.offset;
  else if(w==136)value=gm_files_view.size;
  else if(w==137)value=gm_files_view.result;
  else if(w==160)value=gm_wifi_thread!=0;
  else if(w==161)value=gm_wifi_view.bridge.link;
  else if(w==162)value=gm_wifi_view.bridge.status[5];
  else if(w==163)value=gm_wifi_view.bridge.ap_count;
  else if(w==164)value=gm_wifi_view.queued||gm_wifi_view.bridge.pending;
  else if(w==165)value=gm_wifi_view.error;
  else if(w==166)value=gm_wifi_password_length; /* Length only; never password bytes. */
  else if(w==167)value=gm_wifi_view.bridge.result;
  else if(w==168)value=gm_wifi_view.bridge.generation;
  else if(w==169)value=gm_wifi_view.network.state;
  else if(w==170)value=gm_wifi_view.network.error;
  else if(w==171)value=ab_u32(gm_wifi_view.network.ipv4);
  else if(w==172)value=gm_wifi_view.network.epoch;
  else if(w==20)value=gm_clock_edit.year;else if(w==21)value=gm_clock_edit.month;else if(w==22)value=gm_clock_edit.day;
  else if(w==23)value=gm_clock_edit.hour;else if(w==24)value=gm_clock_edit.minute;
  else if(w==25)value=gm_system_info_valid;else if(w==26)value=gm_system_info_version.major;
  else if(w==27)value=gm_system_info_memory.total_physical;else if(w==28)value=gm_system_info_memory.available_physical;
  else if(w==29)value=gm_clock_error;
  else if(w==30)value=gm_clock_format24;else if(w==31)value=gm_clock_format_draft;else if(w==32)value=gm_clock_format_dirty;
  else if(w==33)value=gm_clock_format_result;else if(w==34)value=gm_clock_format_error;else if(w==35)value=gm_clock_format_saved;
  else if(w==36)value=gm_time_zone_dirty;else if(w==37)value=gm_time_zone_result;else if(w==38)value=gm_time_zone_error;
  else if(w==39)value=gm_time_zone_selected;else if(w==40)value=gm_time_zone_dst;else if(w==41)value=gm_time_zone_current.bias;
  else if(w==42)value=gm_clock_display_hour(gm_clock_edit.hour);
  else if(w==43)value=gm_brightness_value;else if(w==44)value=gm_brightness_draft;else if(w==45)value=gm_brightness_valid;
  else if(w==46)value=gm_brightness_dirty;else if(w==47)value=gm_brightness_pending;else if(w==48)value=gm_brightness_result;
  else if(w==49)value=gm_brightness_error;else if(w==50)value=gm_brightness_write_attempted;
  else if(w==51)value=gm_vehicle_reverse_view;else if(w==52)value=gm_vehicle_illumination_view;
  else if(w==53)value=gm_vehicle_age;else if(w==54)value=gm_vehicle_transport;
  else if(w==55)value=gm_ui_snapshot.revision;else if(w==56)value=gm_ui_snapshot.system_at;
  else if(w==57)value=gm_ui_snapshot.hardware_ready;else if(w==58)value=gm_ui_snapshot.initialization_ready;
  else if(w==59){if(!gm_link.lock||WaitForSingleObject(gm_link.lock,0)!=0){ReleaseMutex(gm_lock);return -1;}value=gm_link.received;ReleaseMutex(gm_link.lock);}
  else if(w==60)value=gm_ui_snapshot.received_at;
  else if(w==65)value=gm_saved_brightness.valid;else if(w==66)value=gm_saved_brightness.value;
  else if(w==67)value=gm_saved_brightness.error;else if(w==68)value=gm_saved_brightness.result;
  else if(w==69)value=gm_saved_brightness.wrote;else if(w==70)value=gm_brightness_preference_action;
  else if(w==71)value=gm_saved_brightness.close_error;
  else if(w==72)value=gm_dimmer_mode;else if(w==73)value=gm_dimmer_level;
  else if(w==74)value=gm_dimmer_draft_mode;else if(w==75)value=gm_dimmer_draft_level;
  else if(w==76)value=gm_dimmer_enabled;else if(w==77)value=gm_dimmer_owned_pending;
  else if(w==78)value=gm_dimmer_job_revision;else if(w==79)value=gm_dimmer_wanted;
  else if(w==80)value=gm_dimmer_confirmed;else if(w==81)value=gm_dimmer_confirmed_valid;
  else if(w==82)value=gm_dimmer_status;else if(w==83)value=gm_dimmer_error;
  else if(w==84)value=gm_dimmer_policy_result;
  else if(w==85)value=gm_brightness_job_revision;else if(w==86)value=gm_brightness_joined_revision;
  else if(w==87)value=bt_menu_open;else if(w==88)value=bt_menu_page;
  else if(w==89)value=bt_owner_available;else if(w==90)value=bt_owner_thread!=0;
  else if(w==91)value=bt_saved_thread!=0;else if(w==92)value=bt_owner_stopping;
  else if(w==93)value=bt_call_ready;else if(w==94)value=bt_owner_operation;
  else if(w==95){while(value<40&&bt_dial_number[value])value++;}
  else if(w==96)value=bt_contacts_ready;else if(w==97)value=gm_ui_bt_control_ready();
  else if(w==98)value=bt_owner_close_error;else if(w==99)value=bt_saved_close_error;
#ifdef GM_VEHICLE_UI_FIXTURE
  else if(w==61)value=gm_thread&&WaitForSingleObject(gm_thread,0)==0;
  else if(w>=180&&w<=187){GM_U32 r[8];gm_sound_publish(GetTickCount());r[0]=gm_sound_view.phase;r[1]=gm_sound_view.capable;r[2]=gm_sound_view.volume;r[3]=gm_sound_view.mute_code;
   r[4]=gm_sound_view.result;r[5]=gm_sound_view.busy;r[6]=gm_sound_view.error;r[7]=(GM_U32)gm_sound_draft;value=r[w-180];}
  else if(w>=62&&w<=64){if(!gm_thread||WaitForSingleObject(gm_thread,0)!=0){ReleaseMutex(gm_lock);return -1;}value=w==62?(gm_link.port!=0):w==63?(gm_link.owner!=0):(gm_link.reader!=0);}
  else if(w>=110&&w<=119){GM_U32 r[10];r[0]=gm_radio.phase;r[1]=gm_radio_capable(&gm_radio,GetTickCount());r[2]=gm_radio.band;
   r[3]=gm_radio.basic_valid?gm_radio.frequency:0;r[4]=gm_radio.result;r[5]=(GM_U32)gm_mode.selected;r[6]=gm_radio.revision;
   r[7]=gm_radio.operation;r[8]=gm_notify_dropped;r[9]=gm_radio.preset_valid?gm_radio.presets[0]:0;value=r[w-110];}
#endif
  else {ReleaseMutex(gm_lock);return -1;}ReleaseMutex(gm_lock);return value;
 }
 if(m==0x8402){U32 i;int result=-1;if(!gm_lock_now())return -1;
  for(i=0;i<GM_HISTORY;i++)if(gm_core.history[i].sequence==w&&w&&gm_core.history[i].session==l){result=gm_core.history[i].result;break;}
  ReleaseMutex(gm_lock);return result;
 }
 return DefWindowProcW(h,m,w,l);
}
/* Compiled only into the private connection fixture. Normal deployment cannot
 * activate the MIM transport by finding a file. */
#ifdef GM_VEHICLE_UI_FIXTURE
static int gm_vehicle_fixture_enabled(void){
 const char expected[]="GM-VEHICLE-PRIVATE-V1";char data[32];U32 n=0,i;H f;
 f=CreateFileW(L("\\DiskB\\GM-VEHICLE-PRIVATE.OK"),0x80000000u,1,0,3,0,0);
 if(f==(H)0xffffffffu||!f)return 0;
 if(!ReadFile(f,data,sizeof data,&n,0)){CloseHandle(f);return 0;}
 if(!CloseHandle(f)||n!=sizeof expected-1)return 0;
 for(i=0;i<n;i++)if(data[i]!=expected[i])return 0;return 1;
}
#endif
/* EMULATOR-ONLY: hardware transport stays off in the shipped build (activation
 * gates incomplete). A GM-TRANSPORT-EMULATOR-ONLY.marker file beside GMarket.exe,
 * staged only by the emulator launcher, starts it so the simulated car's
 * source/radio/volume can be previewed. Never copy this file to the car. */
static int gm_transport_emulator_marker(void){W path[260];U32 n=GetModuleFileNameW(0,path,260),i;const W*name=L("GM-TRANSPORT-EMULATOR-ONLY.marker");
 if(!n||n>=200)return 0;while(n&&path[n-1]!='\\'&&path[n-1]!='/')n--;if(!n)return 0;for(i=0;name[i];i++)path[n+i]=name[i];path[n+i]=0;return GetFileAttributesW(path)!=0xffffffffu;}
/* Freeze diagnosis: cross-process requests land here inside GetMessage. */
static int gm_controller_proc(H h,U32 m,U32 w,U32 l){int r;gm_heartbeat_controller(m,1);r=gm_controller_body(h,m,w,l);gm_heartbeat_controller(m,0);return r;}
void CollectorEntry(void){WC c={0};MSG message={0};
#ifdef GM_VEHICLE_UI_FIXTURE
 if(!gm_vehicle_fixture_enabled()||!gm_runtime_start_mode(1)){gm_runtime_close();ExitThread(1);return;}
#else
 /* PATH_Av seat: GMarketBoot.exe passes /ucomh-media (UCOMH-MEDIA-NOTES.md).
  * Native ROM supervisor: /native-mim grants direct MIM1: hardware ownership. */
 {int m=gm_runtime_media_requested()?2:gm_runtime_native_mim_requested()?(gm_runtime_enable_native_mim(),1):gm_transport_emulator_marker();
  if(!gm_runtime_start_mode(m)){gm_runtime_close();ExitThread(1);return;}}
#endif
 gm_clock_format_load();
 triedlog=1;startlog();
 gm_clock_keep_start();   /* after the log opens: the start-up clock fix is logged */   /* runtime log on the USB stick (before 1.6.0 only the old menu hook started it) */
 instance=GetModuleHandleW(0);c.instance=instance;c.proc=(void*)gm_controller_proc;
 c.name=L("GMarketController-v1");
 if(!RegisterClassW(&c))goto failed;
 gm_controller_window=CreateWindowExW(0,c.name,L("G Market controller"),0,0,0,0,0,0,0,instance,0);
 if(!gm_controller_window)goto failed;
 c.proc=(void*)appproc;c.name=L("AzeraMenuAppWindow");c.brush=(H)6;
 if(!RegisterClassW(&c))goto failed;
 parent=0;openapp();if(!app)goto failed;
 gm_runtime_media_ready();
 while(app&&GetMessageW(&message,0,0,0)>0){volatile U32 here=0;gm_heartbeat_dispatch(&message,(U32)&here,1);TranslateMessage(&message);DispatchMessageW(&message);gm_heartbeat_dispatch(&message,(U32)&here,0);}
 {GM_U32 start=GetTickCount();while(!gm_ui_voice_drained()&&(GM_U32)(GetTickCount()-start)<3500){gm_ui_voice_shutdown();gm_ui_voice_poll();Sleep(10);}if(!gm_ui_voice_drained())ExitThread(3);}
 bluetooth_workers_shutdown();
 while(!bluetooth_workers_drained()){bluetooth_workers_shutdown();bluetooth_menu_poll();Sleep(10);}
 gm_brightness_close();while(!gm_brightness_drained()){gm_brightness_poll();Sleep(10);}
 gm_carplay_close();while(!gm_carplay_drained()){gm_carplay_poll();Sleep(10);}
 gm_runtime_close();ExitThread(gm_exit_code);return;   /* 0x4155: GMarketBoot installs a waiting update, then restarts us */
failed:
 gm_runtime_close();ExitThread(2);
}
