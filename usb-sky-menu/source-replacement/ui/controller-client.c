/* Maintained UI adapter: no loaded OEM globals and no factory IPC fallback. */
static void controller_init(void){controller_observer_init();controller_ready=0;
 controller_status=L("Hardware initialization pending validation.");}
/* Dedicated radio capability: fresh worker-owned observations only. A seek or
 * tune result is an observation, never a controller confirmation. */
static int controller_radio_shown;
static void controller_radio_poll(void){GM_RADIO_VIEW v;
 if(!gm_runtime_radio(&v))return;
 if(!v.frequency){if(controller_radio_shown){controller_radio_shown=0;controller_status=L("Radio unavailable; waiting for source.");}return;}
 controller_radio_shown=1;
 controller_band=(int)v.band;controller_frequency=(int)v.frequency;controller_active_source=v.band==0x71?0:1;
 if(v.operation==GM_RADIO_STORE&&v.result==GM_RADIO_OBSERVED)controller_status=L("Preset store observed.");
 else if(v.operation&&v.result==GM_RADIO_OBSERVED)controller_status=L("Station change observed.");
 else if(v.operation&&v.result==GM_UNKNOWN)controller_status=L("Radio request outcome unknown.");
 else if(v.capable)controller_status=L("Radio ready.");
 else controller_status=L("Radio station information only.");
}
static void controller_poll(void){GM_SNAPSHOT*s;gm_runtime_snapshot();s=&gm_ui_snapshot;
 controller_band=(s->valid&GM_VALID_RADIO)?s->band:-1;
 controller_frequency=(s->valid&GM_VALID_RADIO)?s->frequency:-1;
 controller_volume=(s->valid&GM_VALID_VOLUME)?s->volume:-1;
 controller_mute=(s->valid&GM_VALID_MUTE)?(s->mute?-2:-1):-1;
 controller_basic_received=(s->valid&GM_VALID_VOLUME)!=0;controller_authority=-1;
 controller_active_source=-1;controller_seek_active=0;controller_seek_direction=-1;
 if(s->valid&GM_VALID_SOURCE){if(s->source==GM_AM)controller_active_source=0;
  else if(s->source==GM_FM)controller_active_source=1;else if(s->source==GM_XM)controller_active_source=2;
  else controller_active_source=3;}
 controller_ready=s->hardware_ready&&s->initialization_ready;
 if(s->last.sequence&&s->last.result==GM_UNAVAILABLE)controller_status=L("This hardware function is not ready.");
 controller_radio_poll();
 /* Media mode: the car's own source report (E0 14 via the mode module) wins
  * over the held radio values, which stay set after leaving the radio. */
 {GM_U32 cs=0,ca=0,cw=0;if(!(s->valid&GM_VALID_SOURCE)&&gm_runtime_source(&cs,&ca,&cw)&&cs){
  if(cs==0x71)controller_active_source=0;else if(cs>=0x70&&cs<=0x83)controller_active_source=1;
  else if(cs==0xc9){controller_active_source=-1;controller_authority=0x20;}
  else if(cs>=0xc0&&cs<=0xc3){controller_active_source=-1;controller_authority=0x12;}
  else if(cs==0xa1||cs==0xa2||cs==0xad)controller_active_source=3;}}
}
static void gm_ui_command(GM_U32 operation,int argument){GM_U32 result=gm_runtime_command(operation,argument);
 controller_status=result==GM_ACCEPTED?L("Request queued; awaiting controller."):
   result==GM_BUSY?L("Controller busy; request not queued."):L("Request rejected.");}
static void controller_start_default(void){/* Preserve unknown power/source; no automatic unmute. */}
static void controller_source(int index){gm_ui_command(GM_SOURCE,index==0?GM_AM:index==1?GM_FM:index==2?GM_XM:GM_USB);}
static void controller_action(int index){
 if(index==2||index==3){gm_ui_command(GM_SEEK,index==3?1:-1);return;}
 if(index==4||index==5){gm_ui_command(GM_TUNE,index==5?1:-1);return;}
 if(index==6||index==7){if(controller_volume<0){controller_status=L("Volume state unavailable.");return;}
  gm_ui_command(GM_VOLUME,controller_volume+(index==7?1:-1));return;}
 if(index==0||index==1){gm_ui_command(GM_MUTE,index==1);return;}
 controller_status=L("Control unavailable.");
}
