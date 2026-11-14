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
static void bluetooth_init(void){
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
static void bluetooth_poll(void){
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
static void bluetooth_select_source(void){
 bluetooth_poll();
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
