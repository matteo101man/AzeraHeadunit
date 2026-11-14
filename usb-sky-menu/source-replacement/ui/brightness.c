/* UI owns the snapshot. Worker owns the job until actual terminal join. */
#include "../runtime/brightness-ce.c"
extern H CreateThread(void*,U32,U32(*)(void*),void*,U32,U32*);
extern U32 WaitForSingleObject(H,U32);
extern int CloseHandle(H);
static H gm_brightness_window,gm_brightness_thread;
static GM_BRIGHTNESS_JOB gm_brightness_job;
static U32 gm_brightness_value,gm_brightness_draft,gm_brightness_valid;
static U32 gm_brightness_dirty,gm_brightness_pending,gm_brightness_closing;
static U32 gm_brightness_error,gm_brightness_close_error,gm_brightness_started;
static U32 gm_brightness_result,gm_brightness_write_attempted;
/* UI-thread identity: published only for a created job and a fully joined,
 * successfully closed handle. A failed cleanup cannot confirm completion. */
static U32 gm_brightness_job_revision,gm_brightness_joined_revision;
/* result: 0 neutral,1 pending,2 queried,3 applied,4 failure,5 still pending,
 * 6 close waiting,7 terminal handle close failure. */
static int gm_brightness_start(U32 action){
 U32 error;
 if(gm_brightness_thread||gm_brightness_closing)return 0;
 if(!gm_brightness_window||(action&&!gm_brightness_valid))return 0;
 gm_brightness_job.window=gm_brightness_window;
 gm_brightness_job.action=action;gm_brightness_job.wanted=gm_brightness_draft;
 gm_brightness_started=GetTickCount();gm_brightness_error=gm_brightness_close_error=0;
 gm_brightness_write_attempted=0;
 SetLastError(0);
 gm_brightness_thread=CreateThread(0,0,gm_brightness_ce_run,&gm_brightness_job,0,0);
 if(!gm_brightness_thread){error=GetLastError();gm_brightness_error=error?error:8;gm_brightness_result=4;return 0;}
 if(!++gm_brightness_job_revision)gm_brightness_job_revision=1;
 gm_brightness_pending=1;gm_brightness_result=1;return 1;
}
static void gm_brightness_open(H window){
 if(gm_brightness_thread||gm_brightness_closing)return;
 gm_brightness_window=window;gm_brightness_valid=0;gm_brightness_dirty=0;
 gm_brightness_start(0);
}
static void gm_brightness_poll(void){
 U32 wait,error;
 if(!gm_brightness_thread)return;
 wait=WaitForSingleObject(gm_brightness_thread,0);
 if(wait==258){
  if(gm_brightness_closing)gm_brightness_result=6;
  else if(GetTickCount()-gm_brightness_started>=3500)gm_brightness_result=5;
  return;
 }
 if(wait!=0){gm_brightness_result=5;gm_brightness_error=GetLastError();return;}
 /* A completed worker's immutable result is read only after the kernel join. */
 if(!gm_brightness_pending)return;
 gm_brightness_pending=0;
 gm_brightness_error=gm_brightness_job.error;
 gm_brightness_write_attempted=gm_brightness_job.write_attempted;
 SetLastError(0);
 if(!CloseHandle(gm_brightness_thread)){
  error=GetLastError();gm_brightness_close_error=error?error:6;
  gm_brightness_valid=0;gm_brightness_result=7;return;
 }
 gm_brightness_thread=0;
 gm_brightness_joined_revision=gm_brightness_job_revision;
 if(gm_brightness_closing)return;
 if(!gm_brightness_job.valid){gm_brightness_valid=0;gm_brightness_result=4;return;}
 gm_brightness_value=gm_brightness_job.actual;gm_brightness_valid=1;
 gm_brightness_draft=gm_brightness_value;gm_brightness_dirty=0;
 gm_brightness_result=gm_brightness_job.action?3:2;
}
static void gm_brightness_close(void){gm_brightness_closing=1;if(gm_brightness_thread)gm_brightness_result=6;}
static int gm_brightness_drained(void){return gm_brightness_thread==0;}
static void gm_brightness_change(int delta){
 int value;
 if(!gm_brightness_valid||gm_brightness_thread||gm_brightness_closing)return;
 value=(int)gm_brightness_draft+delta;if(value<0)value=0;if(value>255)value=255;
 gm_brightness_draft=(U32)value;gm_brightness_dirty=gm_brightness_draft!=gm_brightness_value;
 gm_brightness_result=0;gm_brightness_error=0;
}
static void gm_brightness_button(H dc,const W*text,int x,int y,int width){
 gm_puffy_button(dc,x,y,width,48,1,0);
 if(!gm_action_caption(dc,text,x,y,width,48,1))label(dc,text,x,y,width,48,22,rgb(29,61,99),0);
}
static void gm_brightness_draw(H dc){
 W text[100],*out;
 label(dc,L("Manual display brightness"),30,74,730,34,22,rgb(29,61,99),0);
 if(gm_brightness_valid){out=controller_copy(text,L("Selected level: "));out=controller_number(out,(int)gm_brightness_draft);controller_copy(out,L(" / 255"));}
 else controller_copy(text,L("Brightness information unavailable"));
 label(dc,text,30,116,730,34,24,rgb(29,61,99),0);
 gm_brightness_button(dc,L("- 16"),30,170,165);gm_brightness_button(dc,L("+ 16"),215,170,165);
 gm_brightness_button(dc,L("Minimum"),410,170,165);gm_brightness_button(dc,L("Maximum"),595,170,165);
 gm_brightness_button(dc,L("Apply"),30,254,350);gm_brightness_button(dc,L("Cancel / reload"),410,254,350);
 if(gm_brightness_result==7){out=controller_copy(text,L("Driver finished; cleanup failed. Error "));controller_number(out,(int)gm_brightness_close_error);}
 else if(gm_brightness_result==4){out=controller_copy(text,gm_brightness_write_attempted?L("Update unverified; brightness may have changed. Error "):L("Brightness unavailable. Error "));controller_number(out,(int)gm_brightness_error);}
 else controller_copy(text,gm_brightness_result==6?L("Waiting for the display driver before closing."):
  gm_brightness_result==5?L("Display driver still pending. Controls are waiting."):
  gm_brightness_pending?L("Waiting for the display driver..."):
  gm_brightness_dirty?L("Unsaved selection. Apply to change brightness."):
  gm_brightness_result==3?L("Brightness updated and read back."):
  gm_brightness_valid?L("Current brightness read from the display driver."):L("Reload to request brightness information."));
 gm_status_label(dc,text,30,328,730,44,16,rgb(29,61,99),0);
}
static int gm_brightness_tap(int x,int y){
 if(gm_brightness_thread||gm_brightness_closing)return 0;
 if(y>=170&&y<218){
  if(x>=30&&x<195){gm_brightness_change(-16);return 1;}
  if(x>=215&&x<380){gm_brightness_change(16);return 1;}
  if(x>=410&&x<575){gm_brightness_change(-255);return 1;}
  if(x>=595&&x<760){gm_brightness_change(255);return 1;}
 }
 if(y>=254&&y<302){
  if(x>=30&&x<380){if(gm_brightness_valid&&gm_brightness_dirty)gm_brightness_start(1);return 1;}
  if(x>=410&&x<760){gm_brightness_valid=0;gm_brightness_start(0);return 1;}
 }
 return 0;
}
