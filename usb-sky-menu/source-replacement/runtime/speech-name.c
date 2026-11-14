#include "speech-name.h"
extern void*LoadLibraryW(const unsigned short*);
extern void*GetProcAddressW(void*,const unsigned short*);
extern int FreeLibrary(void*);
extern GM_U32 GetLastError(void);
static int gm_name_clear(const GM_SPEECH_ENGINE*s){return s&&s->phase==GM_ENGINE_EMPTY&&!s->root&&!s->plain&&!s->ppl&&!s->vad&&!s->vde&&!s->cnc&&!s->orphaned&&!s->assets;}
static GM_U32 gm_name_error(GM_SPEECH_NAME*s,GM_U32 e,GM_U32 unknown){s->error=e?e:13;if(!s->cause_error)s->cause_error=s->error;if(unknown)s->phase=GM_NAME_UNKNOWN;return unknown?GM_UNKNOWN:GM_UNAVAILABLE;}
void gm_speech_name_init(GM_SPEECH_NAME*s){GM_U32 i;if(s)for(i=0;i<sizeof *s;i++)((GM_U8*)s)[i]=0;}
GM_U32 gm_speech_name_open(GM_SPEECH_NAME*s,GM_SPEECH_LIBRARY*l,const unsigned short*path,GM_U32 epoch){GM_U32 i;void*address;
 if(!s||!l||!path||*path!='\\'||!epoch)return GM_INVALID;
 for(i=0;i<260&&path[i];i++);if(i==260)return GM_INVALID;
 if(s->phase!=GM_NAME_EMPTY||s->module)return GM_BUSY;
 if(l->phase!=GM_LIBRARY_READY||!l->module||!gm_name_clear(l->owner))return GM_UNAVAILABLE;
 s->error=s->cause_error=0;s->module=LoadLibraryW(path);if(!s->module)return gm_name_error(s,GetLastError(),0);
 /* A different module/path must never lend a name for this engine's root. */
 address=s->module==l->module?GetProcAddressW(s->module,(const unsigned short*)L"lhs_pakDlgBorrowName"):0;
 if(!address){gm_name_error(s,s->module==l->module?127:87,0);
  if(!FreeLibrary(s->module))return gm_name_error(s,GetLastError(),1);s->module=0;return GM_UNAVAILABLE;}
 s->library=l;s->owner=l->owner;s->borrow=(const char*(*)(GM_U32))address;s->epoch=epoch;s->armed=1;s->phase=GM_NAME_READY;return GM_OK;
}
GM_U32 gm_speech_name_dialogue_source(GM_SPEECH_NAME*s,void*context,GM_U32(*current)(void*,GM_U32*),GM_U32 epoch){
 if(!s||!current||!epoch)return GM_INVALID;
 if(s->phase!=GM_NAME_READY||!s->armed||epoch!=s->epoch)return GM_UNAVAILABLE;
 if(s->current_dialogue)return GM_BUSY;
 s->dialogue_context=context;s->current_dialogue=current;return GM_OK;
}
GM_U32 gm_speech_name_borrow(void*context,const char**out){GM_SPEECH_NAME*s=context;const char*name;GM_U32 dialogue=0,e;
 if(!s||!out)return GM_INVALID;*out=0;
 if(s->phase==GM_NAME_UNKNOWN)return GM_UNKNOWN;
 if(s->phase!=GM_NAME_READY||!s->armed||!s->borrow||!s->module||!s->library||!s->owner)return GM_UNAVAILABLE;
 if(s->library->phase!=GM_LIBRARY_READY||s->library->module!=s->module||s->library->owner!=s->owner||
  !s->owner->root||s->owner->phase!=GM_ENGINE_READY||s->owner->step!=GM_ENGINE_DONE||!s->owner->vde||s->owner->orphaned)return gm_name_error(s,170,0);
 if(!s->current_dialogue)return gm_name_error(s,170,0);
 e=s->current_dialogue(s->dialogue_context,&dialogue);
 if(e!=GM_OK||!dialogue)return gm_name_error(s,e?e:170,e==GM_UNKNOWN);
 if(!s->armed||s->library->phase!=GM_LIBRARY_READY)return gm_name_error(s,5,0);
 name=s->borrow(dialogue);
 /* Owner worker serialization is required through return and immediate copy. */
 if(!s->armed)return gm_name_error(s,5,0);*out=name;return GM_OK;
}
void gm_speech_name_revoke(GM_SPEECH_NAME*s){if(s)s->armed=0;}
GM_U32 gm_speech_name_close(GM_SPEECH_NAME*s){
 if(!s)return GM_INVALID;if(s->phase==GM_NAME_UNKNOWN)return GM_UNKNOWN;
 if(s->phase==GM_NAME_EMPTY&&!s->module)return GM_OK;
 if(s->armed||!gm_name_clear(s->owner))return GM_BUSY;
 if(!s->module||!FreeLibrary(s->module))return gm_name_error(s,GetLastError(),1);
 s->module=0;s->library=0;s->owner=0;s->borrow=0;s->current_dialogue=0;s->dialogue_context=0;s->phase=GM_NAME_EMPTY;s->error=0;return GM_OK;
}
