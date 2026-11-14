
typedef unsigned int U32;typedef unsigned short W;typedef void *H;
#define L(s) ((const W*)L##s)
static H app,parent;
static void logline(const W*s){}
static H GetModuleHandleW(const W*n){return 0;}
static void *GetProcAddressW(H h,const W*n){return 0;}
static int GetWindowTextW(H h,W*t,int n){return 0;}
static int same(const W*a,const W*b){return 0;}
static int DestroyWindow(H h){return 0;}
int transportavailable=1;
H FindWindowW(const W*a,const W*b){return transportavailable?(H)1:0;}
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
static void controller_init(void){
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
 if(controller_default_started)return;
 controller_default_started=1;controller_poll();
 if(!audioon||!controller_transport()){
  controller_status=L("Audio controller unavailable; unmute request not sent.");logline(controller_status);return;
 }
 audioon();controller_status=L("Audio enable / unmute requested; waiting for Hyundai.");logline(controller_status);
 if(soundstatusrequest){soundstatusrequest();logline(L("OEM sound status requested after audio enable."));}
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

int statussent=0;void statusfn(void){statussent++;}
int mockband=0x81,mockvolume=12,mockmute=-1,mockauthority=1,mockbasic=1,audiosent=0;
unsigned char record[128]={0};
int bandfn(void){return mockband;}int volumefn(void){return mockvolume;}
int mutefn(void){return mockmute;}int authorityfn(void){return mockauthority;}
int basicfn(void){return mockbasic;}const unsigned char *recordfn(void){return record;}
void audiofn(void){audiosent++;}
void Entry(void){getband=bandfn;getvolume=volumefn;getmute=mutefn;getauthority=authorityfn;getbasic=basicfn;getradiostatus=recordfn;audioon=audiofn;soundstatusrequest=statusfn;}
void DisableAudio(void){audioon=0;}
void Poll(void){controller_poll();}
void Start(void){controller_start_default();}
const W *Frequency(void){return controller_frequency_text();}
const W *Volume(void){return controller_volume_text();}
const W *Source(void){return controller_source_text();}
int Seeking(void){return controller_seek_active;}int Direction(void){return controller_seek_direction;}
int Active(void){return controller_active_source;}int Freq(void){return controller_frequency;}int Vol(void){return controller_volume;}
