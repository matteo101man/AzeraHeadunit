/* Verified exported C wrappers in the recovered OEM DLLs. Use existing
 * process state, never LoadLibrary or initialize duplicate controllers. */
extern H FindWindowW(const W*,const W*);
typedef void (*COMMAND)(void);
typedef int (*GETTER)(void);
typedef void (*BANDCOMMAND)(int);
static COMMAND seekup,seekdown,tuneup,tunedown,audioon,audiooff,mutetoggle,volup,voldown;
static GETTER getband,getvolume,getmute,getauthority;
static COMMAND xmstart,usbstart;
static BANDCOMMAND setband;
static int controller_ready,controller_band=-1,controller_volume=-1,controller_mute=-1;
static const W *controller_status=L("Open Homebrew from Hyundai Radio or Sound.");
static void *oemexport(H module,const W *name){return module?GetProcAddressW(module,name):0;}
static void controller_init(void){
#ifndef AZERA_STANDALONE
 H radio=GetModuleHandleW(L("LibRadio.dll")),sound=GetModuleHandleW(L("LibSound.dll"));
 setband=(BANDCOMMAND)oemexport(radio,L("lRadioSetBand"));
 seekup=(COMMAND)oemexport(radio,L("lRadioSeekUp"));seekdown=(COMMAND)oemexport(radio,L("lRadioSeekDown"));
 tuneup=(COMMAND)oemexport(radio,L("lRadioTuneUp"));tunedown=(COMMAND)oemexport(radio,L("lRadioTuneDown"));
 getband=(GETTER)oemexport(radio,L("lRadioGetBand"));
 audioon=(COMMAND)oemexport(sound,L("lSoundSendAudioOnCode"));audiooff=(COMMAND)oemexport(sound,L("lSoundSendAudioOffCode"));
 mutetoggle=(COMMAND)oemexport(sound,L("lSoundSendMuteToggleCode"));
 volup=(COMMAND)oemexport(sound,L("lSoundSendVolumeUpCode"));voldown=(COMMAND)oemexport(sound,L("lSoundSendVolumeDnCode"));
 getauthority=(GETTER)oemexport(sound,L("lSoundGetSoundAuthority"));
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
static void controller_poll(void){
 int band=getband?getband():-1,volume=getvolume?getvolume():-1,mute=getmute?getmute():-1;
 if(band!=controller_band||volume!=controller_volume||mute!=controller_mute){controller_band=band;controller_volume=volume;controller_mute=mute;}
}
static int controller_transport(void){
#ifndef AZERA_STANDALONE
 return FindWindowW(L("UComH"),0)!=0;
#else
 return 0;
#endif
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
