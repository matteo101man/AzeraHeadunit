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
 bluetooth_init_cache();bt_route_pending=bt_route_changed=bt_route_logged=0;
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
