#include "brightness-settings.h"
typedef unsigned short GM_BS_W;
typedef void* GM_BS_H;
#define GM_BS_L(s) ((const GM_BS_W*)L##s)
extern int RegOpenKeyExW(GM_BS_H,const GM_BS_W*,GM_U32,GM_U32,GM_BS_H*);
extern int RegCreateKeyExW(GM_BS_H,const GM_BS_W*,GM_U32,GM_BS_W*,GM_U32,GM_U32,void*,GM_BS_H*,GM_U32*);
extern int RegQueryValueExW(GM_BS_H,const GM_BS_W*,GM_U32*,GM_U32*,unsigned char*,GM_U32*);
extern int RegSetValueExW(GM_BS_H,const GM_BS_W*,GM_U32,GM_U32,const unsigned char*,GM_U32);
extern int RegFlushKey(GM_BS_H);
extern int RegCloseKey(GM_BS_H);
static const GM_BS_W*gm_bs_key=GM_BS_L("Software\\GMarketStandalone\\v1");
static const GM_BS_W*gm_bs_name=GM_BS_L("ManualBrightness");
static GM_U32 gm_bs_query(GM_BS_H key,GM_U32*out){
 GM_U32 type=0,size=4,value=0,error;
 error=(GM_U32)RegQueryValueExW(key,gm_bs_name,0,&type,(unsigned char*)&value,&size);
 if(error)return error;
 if(type!=4||size!=4||value>255)return 13;
 *out=value;return 0;
}
void gm_brightness_settings_reset(GM_BRIGHTNESS_SETTINGS*s){
 GM_U32 n;unsigned char*p;if(!s)return;p=(unsigned char*)s;
 for(n=0;n<sizeof *s;n++)p[n]=0;
}
void gm_brightness_settings_load(GM_BRIGHTNESS_SETTINGS*s){
 GM_BS_H key=0;GM_U32 value=0,error,closed=0;if(!s)return;
 gm_brightness_settings_reset(s);
 error=(GM_U32)RegOpenKeyExW((GM_BS_H)0x80000001u,gm_bs_key,0,0,&key);
 if(!error){if(!key)error=6;else{error=gm_bs_query(key,&value);closed=(GM_U32)RegCloseKey(key);}}
 s->close_error=closed;if(!error&&closed)error=closed;s->error=error;
 if(error){s->result=2;return;}
 s->value=s->draft=value;s->valid=s->draft_valid=1;s->result=1;
}
void gm_brightness_settings_cancel(GM_BRIGHTNESS_SETTINGS*s){gm_brightness_settings_load(s);}
int gm_brightness_settings_choose(GM_BRIGHTNESS_SETTINGS*s,GM_U32 value){
 if(!s)return 0;
 if(value>255){s->error=87;s->result=2;return 0;}
 s->draft=value;s->draft_valid=1;s->dirty=!s->valid||value!=s->value;
 s->result=s->error=s->close_error=s->wrote=0;return 1;
}
int gm_brightness_settings_save(GM_BRIGHTNESS_SETTINGS*s,GM_U32 value){
 GM_BS_H key=0;GM_U32 readback=0,error,closed=0,disposition=0;
 if(!s)return 0;
 s->wrote=s->close_error=0;
 if(!gm_brightness_settings_choose(s,value))return 0;
 if(!s->dirty){s->error=0;s->result=s->valid?1:2;return s->valid!=0;}
 error=(GM_U32)RegCreateKeyExW((GM_BS_H)0x80000001u,gm_bs_key,0,0,0,0,0,&key,&disposition);
 if(!error){
  if(!key)error=6;
  else{
   error=(GM_U32)RegSetValueExW(key,gm_bs_name,0,4,(const unsigned char*)&value,4);
   if(!error){s->wrote=1;error=(GM_U32)RegFlushKey(key);
    if(!error){error=gm_bs_query(key,&readback);if(!error&&readback!=value)error=13;}}
   closed=(GM_U32)RegCloseKey(key);
  }
 }
 s->close_error=closed;if(!error&&closed)error=closed;s->error=error;
 if(error){s->result=s->wrote?3:2;if(s->wrote)s->valid=0;return 0;}
 s->value=value;s->valid=1;s->dirty=0;s->result=1;return 1;
}
