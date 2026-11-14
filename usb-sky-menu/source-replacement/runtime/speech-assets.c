#include "speech-assets.h"
#define GM_ASSET_W(s) ((const unsigned short*)L##s)
static const unsigned short*const gm_asset_common[6]={
 GM_ASSET_W("\\DiskA3\\ASR\\Test_PhoneBook.asr"),0,0,
 GM_ASSET_W("\\DiskA3\\ASR\\myvoicetags.vtg"),
 GM_ASSET_W("\\DiskA3\\ASR\\myprofile.bin"),
 GM_ASSET_W("\\DiskA3\\ASR\\mydsm.bin")};
static const unsigned short*const gm_asset_config[3]={
 GM_ASSET_W("\\DiskA\\Application\\ASR\\Nuance\\SpeechPAK\\data\\enu\\speechpak\\cnc\\utf8lew2config.bin"),
 GM_ASSET_W("\\DiskA\\Application\\ASR\\Nuance\\SpeechPAK\\data\\enu\\speechpak\\cnc\\utf8lew2config_FRC.bin"),
 GM_ASSET_W("\\DiskA\\Application\\ASR\\Nuance\\SpeechPAK\\data\\enu\\speechpak\\cnc\\utf8lew2config_SPM.bin")};
static const unsigned short*const gm_asset_prompts[3]={
 GM_ASSET_W("\\DiskA\\Application\\ASR\\Nuance\\SpeechPAK\\data\\enu\\speechpak\\cnc\\utf8leprompts.bin"),
 GM_ASSET_W("\\DiskA\\Application\\ASR\\Nuance\\SpeechPAK\\data\\enu\\speechpak\\cnc\\utf8leprompts_FRC.bin"),
 GM_ASSET_W("\\DiskA\\Application\\ASR\\Nuance\\SpeechPAK\\data\\enu\\speechpak\\cnc\\utf8leprompts_SPM.bin")};
const unsigned short*gm_speech_asset_path(GM_U32 language,GM_U32 i){
 if(i>=6||language<1||language>3)return 0;
 return i==1?gm_asset_config[language-1]:i==2?gm_asset_prompts[language-1]:gm_asset_common[i];
}
void gm_speech_assets_init(GM_SPEECH_ASSETS*s){GM_U32 i;GM_U8*p=(GM_U8*)s;if(s)for(i=0;i<sizeof *s;i++)p[i]=0;}
static GM_U32 gm_assets_fail(GM_SPEECH_ASSETS*s,GM_U32 error,GM_U32 unknown){
 s->error=error?error:13;if(!s->cause_error)s->cause_error=s->error;
 s->phase=unknown?GM_ASSETS_UNKNOWN:GM_ASSETS_FAILED;return unknown?GM_UNKNOWN:GM_REJECTED;
}
GM_U32 gm_speech_assets_load(GM_SPEECH_ASSETS*s,const GM_SPEECH_ASSET_API*a,GM_U32 language){GM_U32 i,e,n,got;GM_U8 tail;
 if(!s||!a||language<1||language>3)return GM_INVALID;
 if(s->phase!=GM_ASSETS_EMPTY||s->pinned)return GM_BUSY;
 if(!a->open||!a->size||!a->read||!a->close||!a->allocate||!a->release)return GM_UNAVAILABLE;
 s->api=*a;s->language=language;s->phase=GM_ASSETS_LOADING;s->error=s->cause_error=0;
 for(i=0;i<6;i++){
  s->index=i;s->file=0;e=s->api.open(gm_speech_asset_path(language,i),&s->file);
  if(e){
   if(s->file)return gm_assets_fail(s,e,1);
   if((e==2||e==3)&&i!=1&&i!=2){s->items[i].missing=1;continue;}
   return gm_assets_fail(s,e,0);
  }
  if(!s->file){s->orphaned=1;return gm_assets_fail(s,13,1);}
  e=s->api.size(s->file,&n);if(e)return gm_assets_fail(s,e,0);
  if(!n&&i!=1&&i!=2){
   e=s->api.close(s->file);if(e)return gm_assets_fail(s,e,1);
   s->file=0;s->items[i].missing=2;continue;
  }
  if(!n||n>GM_SPEECH_ASSET_LIMIT)return gm_assets_fail(s,n?223:13,0);
  s->items[i].data=s->api.allocate(n);
  if(!s->items[i].data)return gm_assets_fail(s,8,0);
  got=0;e=s->api.read(s->file,s->items[i].data,n,&got);
  if(e||got!=n)return gm_assets_fail(s,e?e:38,0);
  got=0;e=s->api.read(s->file,&tail,1,&got);
  if(e||got)return gm_assets_fail(s,e?e:13,0);
  e=s->api.close(s->file);if(e)return gm_assets_fail(s,e,1);
  s->file=0;s->items[i].bytes=n;
 }
 s->index=6;s->phase=GM_ASSETS_READY;return GM_OK;
}
GM_U32 gm_speech_assets_pin(GM_SPEECH_ASSETS*s){if(!s)return GM_INVALID;if(s->phase!=GM_ASSETS_READY)return GM_UNAVAILABLE;if(s->pinned)return GM_BUSY;s->pinned=1;return GM_OK;}
GM_U32 gm_speech_assets_unpin(GM_SPEECH_ASSETS*s){if(!s)return GM_INVALID;if(!s->pinned)return GM_INVALID;s->pinned=0;return GM_OK;}
GM_U32 gm_speech_assets_clear(GM_SPEECH_ASSETS*s){GM_U32 i,e;
 if(!s)return GM_INVALID;if(s->pinned)return GM_BUSY;
 if(s->orphaned)return GM_UNKNOWN;
 if(s->file){e=s->api.close(s->file);if(e)return gm_assets_fail(s,e,1);s->file=0;}
 for(i=6;i>0;i--)if(s->items[i-1].data){e=s->api.release(s->items[i-1].data);if(e)return gm_assets_fail(s,e,1);s->items[i-1].data=0;}
 for(i=0;i<6;i++){s->items[i].bytes=0;s->items[i].missing=0;}
 s->phase=GM_ASSETS_EMPTY;s->error=0;return GM_OK;
}
