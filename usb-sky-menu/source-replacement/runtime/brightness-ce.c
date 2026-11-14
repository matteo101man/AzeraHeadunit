#include "brightness-ce.h"
extern void*GetDC(void*);
extern int ReleaseDC(void*,void*);
extern int ExtEscape(void*,int,int,const void*,int,void*);
extern GM_U32 GetLastError(void);
extern void SetLastError(GM_U32);
static GM_U32 gm_brightness_ce_error(void){GM_U32 e=GetLastError();return e?e:31;}
GM_U32 gm_brightness_ce_run(void*context){
 GM_BRIGHTNESS_JOB*j=(GM_BRIGHTNESS_JOB*)context;void*dc;
 GM_U32 actual=0xffffffffu,wanted;
 if(!j)return 87;
 j->actual=0;j->valid=j->error=j->write_attempted=0;
 j->set_return=j->get_return=j->release_return=0;
 if(!j->window||j->action>1||(j->action&&j->wanted>255)){j->error=87;return j->error;}
 SetLastError(0);dc=GetDC(j->window);
 if(!dc){j->error=gm_brightness_ce_error();return j->error;}
 if(j->action){
  wanted=j->wanted;j->write_attempted=1;SetLastError(0);
  j->set_return=ExtEscape(dc,0x18a94,4,&wanted,0,0);
  if(j->set_return<=0)j->error=gm_brightness_ce_error();
 }
 SetLastError(0);j->get_return=ExtEscape(dc,0x18a95,0,0,4,&actual);
 if(j->get_return<=0){if(!j->error)j->error=gm_brightness_ce_error();}
 else if(actual>255){if(!j->error)j->error=13;}
 else{
  j->actual=actual;
  if(j->action&&actual!=j->wanted){if(!j->error)j->error=13;}
 }
 SetLastError(0);j->release_return=ReleaseDC(j->window,dc);
 if(!j->release_return&&!j->error)j->error=gm_brightness_ce_error();
 j->valid=j->error==0;return j->error;
}
