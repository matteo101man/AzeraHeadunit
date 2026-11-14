/* Saved preference is separate from the display driver's current value. */
#include "../runtime/brightness-settings.c"
static GM_BRIGHTNESS_SETTINGS gm_saved_brightness;
static U32 gm_brightness_preference_action;
static void gm_brightness_preference_open(void){
 gm_brightness_settings_load(&gm_saved_brightness);gm_brightness_preference_action=0;
}
static void gm_brightness_preference_draw(H dc){
 W text[100],*out;
 if(gm_saved_brightness.valid){out=controller_copy(text,L("Saved level: "));controller_number(out,(int)gm_saved_brightness.value);}
 else controller_copy(text,L("Saved brightness unavailable"));
 gm_status_label(dc,text,30,74,730,34,22,rgb(29,61,99),0);
 if(gm_brightness_valid&&!gm_brightness_thread){out=controller_copy(text,L("Last verified display level: "));controller_number(out,(int)gm_brightness_value);}
 else controller_copy(text,L("Verified display level unavailable"));
 gm_status_label(dc,text,30,116,730,34,20,rgb(29,61,99),0);
 gm_brightness_button(dc,L("Save verified level"),30,170,350);
 gm_brightness_button(dc,L("Use saved level"),410,170,350);
 gm_brightness_button(dc,L("Reload saved preference"),30,234,730);
 gm_brightness_button(dc,L("Back to display brightness"),30,362,730);
 if(gm_brightness_preference_action==5)controller_copy(text,L("Saved brightness unavailable. Reload or save a verified level."));
 else if(gm_brightness_preference_action==4)controller_copy(text,L("Display driver unavailable or busy. Reload brightness before continuing."));
 else if(gm_saved_brightness.result>=2){out=controller_copy(text,gm_saved_brightness.wrote?L("Saved value unverified. Error "):L("Preference unavailable. Error "));controller_number(out,(int)gm_saved_brightness.error);}
 else controller_copy(text,gm_brightness_preference_action==1?L("Saved and read back. Use saved selects a draft; Apply changes the display."):L("Use saved selects a draft. Apply changes the display."));
 gm_status_label(dc,text,30,298,730,56,16,rgb(29,61,99),0);
}
static void gm_brightness_preference_tap(int x,int y){
 if(x<30||x>=760)return;
 if(y>=362&&y<410){gm_page=9;return;}
 if(y>=234&&y<282){gm_brightness_preference_open();gm_brightness_preference_action=3;return;}
 if(x<380&&y>=170&&y<218){
  if(!gm_brightness_valid||gm_brightness_thread||gm_brightness_closing){gm_brightness_preference_action=4;return;}
  gm_brightness_settings_save(&gm_saved_brightness,gm_brightness_value);gm_brightness_preference_action=1;return;
 }
 if(x>=410&&y>=170&&y<218){
  if(!gm_saved_brightness.valid){gm_brightness_preference_action=5;return;}
  if(!gm_brightness_valid||gm_brightness_thread||gm_brightness_closing){gm_brightness_preference_action=4;return;}
  gm_dimmer_control_disable();
  gm_brightness_change((int)gm_saved_brightness.value-(int)gm_brightness_draft);
  gm_brightness_preference_action=2;gm_page=9;
 }
}
