#include "speech-library.h"
extern void*LoadLibraryW(const unsigned short*);
extern void*GetProcAddressW(void*,const unsigned short*);
extern int FreeLibrary(void*);
extern GM_U32 GetLastError(void);
#define GM_LIBRARY_W(s) ((const unsigned short*)L##s)
static const unsigned short*const gm_speech_exports[10]={
 GM_LIBRARY_W("lhs_CreateSpeechPAK"),GM_LIBRARY_W("lhs_pakCreatePpl"),
 GM_LIBRARY_W("lhs_pakCreateVad"),GM_LIBRARY_W("lhs_pakCreateVde"),
 GM_LIBRARY_W("lhs_pakCreateCnc"),GM_LIBRARY_W("lhs_pakPplAppendSuffix"),
 GM_LIBRARY_W("lhs_pakPplSetAbbreviationDct"),GM_LIBRARY_W("lhs_pakDevClose"),
 GM_LIBRARY_W("lhs_pakPplClose"),GM_LIBRARY_W("lhs_pakClose")};
_Static_assert(sizeof(GM_SPEECH_ENGINE_API)==40,"ARM engine export table ABI");
static void gm_library_zero(void*p,GM_U32 n){GM_U8*b=p;while(n--)*b++=0;}
void gm_speech_library_init(GM_SPEECH_LIBRARY*s){if(s)gm_library_zero(s,sizeof *s);}
static GM_U32 gm_library_error(GM_SPEECH_LIBRARY*s,GM_U32 e){s->error=e?e:13;if(!s->cause_error)s->cause_error=s->error;return s->error;}
static int gm_library_owner_clear(const GM_SPEECH_ENGINE*s){return s&&s->phase==GM_ENGINE_EMPTY&&!s->root&&!s->plain&&!s->ppl&&!s->vad&&!s->vde&&!s->cnc&&!s->orphaned&&!s->assets;}
GM_U32 gm_speech_library_open(GM_SPEECH_LIBRARY*s,GM_SPEECH_ENGINE*owner,const unsigned short*path){GM_U32 i,addresses[10];
 if(!s||!owner||!path||*path!='\\')return GM_INVALID;
 for(i=0;i<260&&path[i];i++);if(i==260)return GM_INVALID;
 if(s->phase!=GM_LIBRARY_EMPTY||s->module)return GM_BUSY;
 if(!gm_library_owner_clear(owner))return GM_BUSY;
 s->error=s->cause_error=0;s->owner=owner;s->module=LoadLibraryW(path);
 if(!s->module){gm_library_error(s,GetLastError());s->owner=0;return GM_UNAVAILABLE;}
 for(i=0;i<10;i++){
  addresses[i]=(GM_U32)GetProcAddressW(s->module,gm_speech_exports[i]);
  if(!addresses[i]){
   gm_library_error(s,127);
   if(!FreeLibrary(s->module)){s->phase=GM_LIBRARY_UNKNOWN;return GM_UNKNOWN;}
   s->module=0;s->owner=0;return GM_UNAVAILABLE;
  }
 }
 /* Publish only after every required export is resolved. */
 for(i=0;i<sizeof s->api;i++)((GM_U8*)&s->api)[i]=((GM_U8*)addresses)[i];
 s->phase=GM_LIBRARY_READY;return GM_OK;
}
GM_U32 gm_speech_library_close(GM_SPEECH_LIBRARY*s){
 if(!s)return GM_INVALID;
 if(s->phase==GM_LIBRARY_EMPTY&&!s->module)return GM_OK;
 if(s->phase==GM_LIBRARY_UNKNOWN)return GM_UNKNOWN;
 if(!gm_library_owner_clear(s->owner))return GM_BUSY;
 if(!s->module){s->phase=GM_LIBRARY_UNKNOWN;gm_library_error(s,13);return GM_UNKNOWN;}
 if(!FreeLibrary(s->module)){s->phase=GM_LIBRARY_UNKNOWN;gm_library_error(s,GetLastError());return GM_UNKNOWN;}
 s->module=0;s->owner=0;s->phase=GM_LIBRARY_EMPTY;s->error=0;gm_library_zero(&s->api,sizeof s->api);return GM_OK;
}
