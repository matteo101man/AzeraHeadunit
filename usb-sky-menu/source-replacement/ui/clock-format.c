/* Standalone-owned preference; factory clock settings are never touched. */
extern int RegOpenKeyExW(H,const W*,U32,U32,H*);
extern int RegCreateKeyExW(H,const W*,U32,W*,U32,U32,void*,H*,U32*);
extern int RegQueryValueExW(H,const W*,U32*,U32*,unsigned char*,U32*);
extern int RegSetValueExW(H,const W*,U32,U32,const unsigned char*,U32);
extern int RegFlushKey(H);
extern int RegCloseKey(H);
static int gm_clock_format24=1,gm_clock_format_draft=1;
static int gm_clock_format_dirty,gm_clock_format_saved,gm_clock_format_result;
static U32 gm_clock_format_error,gm_clock_format_close_error,gm_clock_format_wrote;
static const W*gm_clock_format_key=L("Software\\GMarketStandalone\\v1");
static const W*gm_clock_format_name=L("HourFormat24");
static U32 gm_clock_format_query(H key,U32*value){
 U32 type=0,size=4,number=0;int error;
 error=RegQueryValueExW(key,gm_clock_format_name,0,&type,(unsigned char*)&number,&size);
 if(error)return (U32)error;
 if(type!=4||size!=4||number>1)return 13;
 *value=number;return 0;
}
static void gm_clock_format_load(void){
 H key=0;U32 value=1,error,close_error=0;
 gm_clock_format24=1;gm_clock_format_saved=0;gm_clock_format_result=0;
 gm_clock_format_wrote=0;gm_clock_format_close_error=0;
 error=(U32)RegOpenKeyExW((H)0x80000001u,gm_clock_format_key,0,0,&key);
 if(!error){
  if(!key)error=6;
  else{error=gm_clock_format_query(key,&value);close_error=(U32)RegCloseKey(key);}
 }
 gm_clock_format_close_error=close_error;
 if(!error&&close_error)error=close_error;
 if(!error){gm_clock_format24=(int)value;gm_clock_format_saved=1;gm_clock_format_result=1;}
 else if(error!=2){gm_clock_format_result=2;}
 gm_clock_format_error=error;
 gm_clock_format_draft=gm_clock_format24;gm_clock_format_dirty=0;
}
static void gm_clock_format_open(void){gm_clock_format_load();}
static void gm_clock_format_choose(int format24){
 gm_clock_format_draft=format24!=0;
 gm_clock_format_dirty=gm_clock_format_draft!=gm_clock_format24||!gm_clock_format_saved;
 gm_clock_format_result=0;gm_clock_format_error=0;gm_clock_format_close_error=0;
 gm_clock_format_wrote=0;
}
static void gm_clock_format_apply(void){
 H key=0;U32 value,readback=2,error,close_error=0,disposition=0;
 if(!gm_clock_format_dirty)return;
 value=(U32)gm_clock_format_draft;
 gm_clock_format_wrote=0;gm_clock_format_close_error=0;
 if(value>1){gm_clock_format_result=2;gm_clock_format_error=87;return;}
 error=(U32)RegCreateKeyExW((H)0x80000001u,gm_clock_format_key,0,0,0,0,0,&key,&disposition);
 if(!error){
  if(!key)error=6;
  else{
   error=(U32)RegSetValueExW(key,gm_clock_format_name,0,4,(const unsigned char*)&value,4);
   if(!error){
    gm_clock_format_wrote=1;
    error=(U32)RegFlushKey(key);
    if(!error){error=gm_clock_format_query(key,&readback);if(!error&&readback!=value)error=13;}
   }
   close_error=(U32)RegCloseKey(key);
  }
 }
 gm_clock_format_close_error=close_error;
 if(!error&&close_error)error=close_error;
 gm_clock_format_error=error;
 if(error){gm_clock_format_result=gm_clock_format_wrote?3:2;return;}
 gm_clock_format24=(int)value;gm_clock_format_saved=1;
 gm_clock_format_dirty=0;gm_clock_format_result=1;
}
static int gm_clock_display_hour(int hour){
 if(hour<0||hour>23)return -1;
 return gm_clock_format24?hour:hour%12?hour%12:12;
}
static const W*gm_clock_period(int hour){
 if(hour<0||hour>23||gm_clock_format24)return L("");
 return hour<12?L("AM"):L("PM");
}
static void gm_clock_format_button(H dc,const W*text,int x,int y,int width){
 gm_puffy_button(dc,x,y,width,48,1,0);
 if(!gm_action_caption(dc,text,x,y,width,48,1))label(dc,text,x,y,width,48,22,rgb(29,61,99),0);
}
static void gm_clock_format_draw(H dc){
 W text[100],*out;
 label(dc,L("Choose how the clock shows hours."),30,74,730,34,22,rgb(29,61,99),0);
 gm_clock_format_button(dc,L("12-hour  /  AM and PM"),30,124,350);
 gm_clock_format_button(dc,L("24-hour"),410,124,350);
 label(dc,gm_clock_format_draft?L("Selected: 24-hour"):L("Selected: 12-hour"),30,190,730,34,22,rgb(29,61,99),0);
 label(dc,gm_clock_format_draft?L("Example: 00:05    13:05"):L("Example: 12:05 AM    1:05 PM"),30,232,730,34,20,rgb(29,61,99),0);
 gm_clock_format_button(dc,L("Apply"),30,294,350);
 gm_clock_format_button(dc,L("Cancel / reload"),410,294,350);
 if(gm_clock_format_result>=2){
  out=controller_copy(text,gm_clock_format_result==3?L("Save unverified; value may have changed. Error "):L("Preference unavailable or save failed. Error "));
  controller_number(out,(int)gm_clock_format_error);
 }else controller_copy(text,gm_clock_format_dirty?L("Unsaved selection. Apply to save."):
   gm_clock_format_saved?L("Saved preference loaded and verified."):L("24-hour default. No preference saved."));
 gm_status_label(dc,text,30,354,730,28,16,rgb(29,61,99),0);
 label(dc,L("This changes the display format, not the time or time zone."),30,392,730,26,16,rgb(29,61,99),0);
}
static int gm_clock_format_tap(int x,int y){
 if(y>=124&&y<172){if(x>=30&&x<380){gm_clock_format_choose(0);return 1;}if(x>=410&&x<760){gm_clock_format_choose(1);return 1;}}
 if(y>=294&&y<342){if(x>=30&&x<380){gm_clock_format_apply();return 1;}if(x>=410&&x<760){gm_clock_format_load();return 1;}}
 return 0;
}
