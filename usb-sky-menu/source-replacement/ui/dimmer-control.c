/* Included after brightness.c. The shared worker is the only display writer. */
#include "../runtime/dimmer.c"
static U32 gm_dimmer_mode=GM_DIMMER_AUTO,gm_dimmer_level=5;
static U32 gm_dimmer_draft_mode=GM_DIMMER_AUTO,gm_dimmer_draft_level=5;
static U32 gm_dimmer_enabled,gm_dimmer_owned_pending,gm_dimmer_job_revision;
static U32 gm_dimmer_wanted,gm_dimmer_confirmed,gm_dimmer_confirmed_valid;
static U32 gm_dimmer_status,gm_dimmer_error,gm_dimmer_policy_result=GM_DIMMER_UNKNOWN;
/* status:0 disabled,1 draft,2 waiting,3 confirmed,4 observation unavailable,
 * 5 driver unavailable,6 failure halted,7 worker identity changed. */
static GM_DIMMER_TARGET_STATE gm_dimmer_target;
static U32 gm_dimmer_evaluate_current(void){
 GM_DIMMER_OBSERVATION observation;
 observation.connected=gm_transport_view==GM_TRANSPORT_ATTACHED;
 observation.known=(gm_ui_snapshot.valid&GM_VALID_ILLUMINATION)!=0;
 observation.illumination=observation.known?(U32)gm_ui_snapshot.illumination:0;
 observation.observed_at=gm_ui_snapshot.system_at;observation.now=GetTickCount();
#ifdef AZERA_STANDALONE
 if(gm_car_mode()&&observation.known)observation.observed_at=observation.now;
#endif
 gm_dimmer_policy_result=gm_dimmer_evaluate(gm_dimmer_mode,gm_dimmer_level,&observation,&gm_dimmer_target);
 return gm_dimmer_target.target_valid;
}
static void gm_dimmer_control_disable(void){gm_dimmer_enabled=0;if(!gm_dimmer_owned_pending)gm_dimmer_status=0;}
static int gm_dimmer_submit(U32 explicit_apply){
 if(gm_brightness_thread||gm_brightness_pending||gm_brightness_closing)return 0;
 if(!gm_brightness_valid){gm_dimmer_status=5;return 0;}
 if(!gm_dimmer_evaluate_current()){gm_dimmer_status=4;return 0;}
 if(!explicit_apply&&gm_brightness_value==gm_dimmer_target.raw_brightness){
  gm_dimmer_confirmed=gm_brightness_value;gm_dimmer_confirmed_valid=1;gm_dimmer_status=3;return 1;
 }
 gm_dimmer_wanted=gm_dimmer_target.raw_brightness;
 gm_brightness_change((int)gm_dimmer_wanted-(int)gm_brightness_draft);
 if(!gm_brightness_start(1)){
  gm_dimmer_enabled=0;gm_dimmer_error=gm_brightness_error;gm_dimmer_status=6;return 0;
 }
 gm_dimmer_job_revision=gm_brightness_job_revision;
 gm_dimmer_owned_pending=1;gm_dimmer_confirmed_valid=0;gm_dimmer_status=2;
 return 1;
}
static void gm_dimmer_control_open(H window){
 gm_dimmer_draft_mode=gm_dimmer_mode;gm_dimmer_draft_level=gm_dimmer_level;
 if(gm_dimmer_enabled||gm_dimmer_owned_pending)return;
 if(!gm_dimmer_owned_pending){gm_dimmer_error=0;gm_dimmer_status=0;gm_brightness_open(window);}
}
static void gm_dimmer_control_poll(void){
 if(gm_dimmer_owned_pending){
  if(gm_brightness_job_revision!=gm_dimmer_job_revision){
   gm_dimmer_enabled=0;gm_dimmer_owned_pending=0;gm_dimmer_confirmed_valid=0;gm_dimmer_status=7;return;
  }
  gm_brightness_poll();
  if(gm_brightness_result==7){gm_dimmer_enabled=0;gm_dimmer_error=gm_brightness_close_error;gm_dimmer_confirmed_valid=0;gm_dimmer_status=6;return;}
  if(gm_brightness_thread||gm_brightness_pending)return;
  gm_dimmer_owned_pending=0;
  if(gm_brightness_joined_revision!=gm_dimmer_job_revision||gm_brightness_job.action!=1||
     gm_brightness_job.wanted!=gm_dimmer_wanted){
   gm_dimmer_enabled=0;gm_dimmer_confirmed_valid=0;gm_dimmer_status=7;return;
  }
  if(!gm_brightness_valid||!gm_brightness_job.valid||gm_brightness_error||
     gm_brightness_result!=3||gm_brightness_value!=gm_dimmer_wanted){
   gm_dimmer_enabled=0;gm_dimmer_error=gm_brightness_error;gm_dimmer_confirmed_valid=0;gm_dimmer_status=6;return;
  }
  gm_dimmer_confirmed=gm_brightness_value;gm_dimmer_confirmed_valid=1;
  gm_dimmer_status=gm_dimmer_enabled?3:0;
 }
 if(!gm_dimmer_enabled||gm_dimmer_mode!=GM_DIMMER_AUTO)return;
 /* Evaluate the newest immutable UI snapshot after join, never a queued target. */
 gm_dimmer_submit(0);
}
static int gm_dimmer_control_tap(int x,int y){
 U32 mode;
 if(y>=286&&y<334){
  if(x>=280&&x<510){gm_dimmer_control_disable();return 1;}
  if(x>=530&&x<760){gm_dimmer_draft_mode=gm_dimmer_mode;gm_dimmer_draft_level=gm_dimmer_level;return 1;}
  if(x>=30&&x<260){
   if(gm_dimmer_owned_pending||gm_brightness_thread||gm_brightness_pending||gm_brightness_closing)return 1;
   if(!gm_brightness_valid){gm_dimmer_status=5;return 1;}
   gm_dimmer_mode=gm_dimmer_draft_mode;gm_dimmer_level=gm_dimmer_draft_level;
   gm_dimmer_enabled=1;gm_dimmer_error=0;gm_dimmer_submit(1);return 1;
  }
 }
 if(y>=150&&y<198){
  if(x>=30&&x<260)mode=GM_DIMMER_DAY;
  else if(x>=280&&x<510)mode=GM_DIMMER_AUTO;
  else if(x>=530&&x<760)mode=GM_DIMMER_NIGHT;
  else return 0;
  gm_dimmer_draft_mode=mode;if(!gm_dimmer_owned_pending)gm_dimmer_status=1;return 1;
 }
 if(y>=218&&y<266){
  if(x>=30&&x<195){if(gm_dimmer_draft_level)gm_dimmer_draft_level--;}
  else if(x>=215&&x<380){if(gm_dimmer_draft_level<10)gm_dimmer_draft_level++;}
  else return 0;
  if(!gm_dimmer_owned_pending)gm_dimmer_status=1;return 1;
 }
 return 0;
}
static void gm_dimmer_control_draw(H dc){
 W text[120],*out;
 label(dc,L("Choose how the display follows light"),30,74,730,34,22,rgb(29,61,99),0);
 out=controller_copy(text,L("Selected logical level: "));out=controller_number(out,(int)gm_dimmer_draft_level);controller_copy(out,L(" / 10"));
 label(dc,text,30,112,730,30,20,rgb(29,61,99),0);
 gm_brightness_button(dc,gm_dimmer_draft_mode==0?L("Day selected"):L("Day"),30,150,230);
 gm_brightness_button(dc,gm_dimmer_draft_mode==1?L("Auto selected"):L("Auto"),280,150,230);
 gm_brightness_button(dc,gm_dimmer_draft_mode==2?L("Night selected"):L("Night"),530,150,230);
 gm_brightness_button(dc,L("- 1"),30,218,165);gm_brightness_button(dc,L("+ 1"),215,218,165);
 gm_brightness_button(dc,L("Apply / enable"),30,286,230);gm_brightness_button(dc,L("Disable"),280,286,230);gm_brightness_button(dc,L("Cancel edits"),530,286,230);
 if(gm_dimmer_status==6){out=controller_copy(text,L("Dimming halted; update unverified. Error "));controller_number(out,(int)gm_dimmer_error);}
 else controller_copy(text,gm_dimmer_status==7?L("Dimming halted: another display job replaced this request."):
  gm_dimmer_owned_pending?L("Waiting for display readback. Disable stops future updates."):
  gm_dimmer_status==5?L("Read valid display brightness before applying."):
  gm_dimmer_status==4?(gm_dimmer_policy_result==GM_DIMMER_DISCONNECTED?L("Auto waiting: Vehicle disconnected."):
   gm_dimmer_policy_result==GM_DIMMER_STALE?L("Auto waiting: illumination observation expired."):L("Auto waiting: illumination unavailable.")):
  gm_dimmer_status==1?L("Selection changed. Apply to enable; Cancel reverts edits."):
  !gm_dimmer_enabled?L("Dimming disabled. Apply explicitly to enable."):L("Display brightness read back and confirmed."));
 label(dc,text,30,348,730,48,16,rgb(29,61,99),0);
 label(dc,L("Settings reset when the app restarts. Auto needs fresh vehicle data."),30,398,730,20,14,rgb(29,61,99),0);
}
