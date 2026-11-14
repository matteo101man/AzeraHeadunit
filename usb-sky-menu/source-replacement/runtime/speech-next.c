#include "speech-next.h"
static int gm_next_equal(const char*a,const char*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static int gm_next_vad(const char*name){
 static const char*const names[]={"DialogVAD","DialogDialNumber","DialogDialName","DialogRecordings","DialogStoreVoicetag","DialogAddressBookConfirm","DialogDeleteAllVoicetags","DialogDeleteVoicetag","DialogChangeVoicetag","DialogPlayAllVoicetags","DialogPlayAllTexttags","DialogRedial","DialogVADSettings","DialogPostTraining","DialogDialogModeConfirm"};GM_U32 i;
 for(i=0;i<sizeof names/sizeof names[0];i++)if(gm_next_equal(name,names[i]))return 1;return 0;
}
static GM_U32 gm_next_unknown(GM_SPEECH_SESSION*s,GM_U32 e){s->error=e?e:13;if(!s->cause_error)s->cause_error=s->error;s->phase=GM_SESSION_UNKNOWN;return GM_UNKNOWN;}
GM_U32 gm_speech_next_apply(GM_SPEECH_SESSION*s,const GM_SPEECH_FLOW*plan,GM_U32 epoch){
 GM_SPEECH_CHOICE choice;GM_SPEECH_FLOW canonical;GM_SPEECH_ENGINE*engine;GM_U32 i,e,device,before;
 if(!s||!plan||!epoch)return GM_INVALID;
 if(s->phase==GM_SESSION_UNKNOWN)return GM_UNKNOWN;
 if(epoch!=s->epoch||plan->epoch!=epoch)return GM_REJECTED;
 /* Recompute the exact plan; caller modifications cannot smuggle navigation,
  * a different device name, unresolved history or unchecked prompt data. */
 choice.valid=1;choice.epoch=epoch;choice.length=0;
 for(i=0;i<sizeof choice.choice;i++){choice.choice[i]=plan->event[i];if(!choice.choice[i]){choice.length=i;break;}}
 if(i==sizeof choice.choice)return GM_INVALID;
 e=gm_speech_flow_plan(&choice,epoch,plan->domain,&canonical);if(e!=GM_OK)return e;
 for(i=0;i<sizeof canonical;i++)if(((const GM_U8*)plan)[i]!=((const GM_U8*)&canonical)[i])return GM_REJECTED;
 if(!(canonical.flags&GM_FLOW_DIALOGUE)||(canonical.flags&(GM_FLOW_HISTORY|GM_FLOW_CONTROL|GM_FLOW_SLOTS|GM_FLOW_SELECTOR)))return GM_UNAVAILABLE;
 if(s->run_active||s->stop_active||s->result_live||(s->phase!=GM_SESSION_BOUND&&s->phase!=GM_SESSION_LIVE))return GM_BUSY;
 if(s->phase==GM_SESSION_BOUND&&s->handle)return GM_BUSY;
 if(s->phase==GM_SESSION_LIVE&&!s->handle)return GM_UNAVAILABLE;
 engine=s->engine;
 if(!s->armed||!s->create||!s->close||!s->module||!s->library||s->library->phase!=GM_LIBRARY_READY||s->library->module!=s->module||s->library->owner!=engine||!engine||engine->phase!=GM_ENGINE_READY||engine->step!=GM_ENGINE_DONE||!engine->root||engine->orphaned||s->orphaned||s->run_error||s->stop_error)return GM_UNAVAILABLE;
 device=gm_next_vad(canonical.dialogue)?engine->vad:engine->cnc;if(!device)return GM_UNAVAILABLE;
 s->phase=GM_SESSION_CREATING;
 if(s->handle){before=s->handle;e=s->close(&s->handle);
  if(e){if(!s->handle)s->orphaned=1;s->handle=before;return gm_next_unknown(s,e);}
  if(s->handle)return gm_next_unknown(s,13);
 }
 s->completed=0;e=s->create(device,canonical.dialogue,&s->handle);
 if(e||!s->handle){if(!s->handle)s->orphaned=1;return gm_next_unknown(s,e?e:13);}
 s->phase=GM_SESSION_LIVE;return GM_OK;
}
