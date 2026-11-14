#include "speech-result.h"
extern void*GetProcAddressW(void*,const unsigned short*);
static void gm_result_zero(void*p,GM_U32 n){GM_U8*b=p;while(n--)*b++=0;}
static GM_U32 gm_result_error(GM_SPEECH_RESULT*r,GM_U32 e,GM_U32 uncertain){
 r->error=e?e:13;if(!r->cause_error)r->cause_error=r->error;
 if(uncertain){r->phase=GM_RESULT_UNKNOWN;r->session->phase=GM_SESSION_UNKNOWN;return GM_UNKNOWN;}return GM_UNAVAILABLE;
}
void gm_speech_result_init(GM_SPEECH_RESULT*r){if(r)gm_result_zero(r,sizeof *r);}
GM_U32 gm_speech_result_bind(GM_SPEECH_RESULT*r,GM_SPEECH_SESSION*s){
 if(!r||!s)return GM_INVALID;
 if(r->phase!=GM_RESULT_EMPTY||r->session||s->result_owner)return GM_BUSY;
 if(s->phase!=GM_SESSION_BOUND||!s->armed||!s->epoch||!s->module||!s->library||s->library->phase!=GM_LIBRARY_READY||s->library->module!=s->module||s->library->owner!=s->engine)return GM_UNAVAILABLE;
 r->create=(GM_U32(*)(GM_U32,GM_U32*))GetProcAddressW(s->module,(const unsigned short*)L"lhs_pakDlgCreateResult");
 r->borrow=(GM_U32(*)(GM_U32,const char**))GetProcAddressW(s->module,(const unsigned short*)L"lhs_pakResBorrowUserChoice");
 r->close=(GM_U32(*)(GM_U32*))GetProcAddressW(s->module,(const unsigned short*)L"lhs_pakResClose");
 r->slot=(GM_U32(*)(GM_U32,const char*,const char***,GM_U32*))GetProcAddressW(s->module,(const unsigned short*)L"lhs_pakResBorrowSlotStringValue");
 if(!r->create||!r->borrow||!r->close||!r->slot){r->create=0;r->borrow=0;r->close=0;r->slot=0;r->error=127;return GM_UNAVAILABLE;}
 r->session=s;r->epoch=s->epoch;r->phase=GM_RESULT_BOUND;s->result_owner=r;return GM_OK;
}
GM_U32 gm_speech_result_create(GM_SPEECH_RESULT*r,GM_U32 epoch){GM_U32 e;GM_SPEECH_SESSION*s;
 if(!r||!epoch)return GM_INVALID;if(r->phase==GM_RESULT_UNKNOWN)return GM_UNKNOWN;
 s=r->session;if(!s||s->result_owner!=r)return GM_UNAVAILABLE;
 if(epoch!=r->epoch||epoch!=s->epoch)return GM_REJECTED;
 if(r->phase!=GM_RESULT_BOUND||r->handle||s->result_live||s->run_active||s->stop_active)return GM_BUSY;
 if(!s->armed||s->phase!=GM_SESSION_LIVE||!s->completed||!s->handle||s->run_error||s->stop_error||!s->library||s->library->phase!=GM_LIBRARY_READY||s->library->module!=s->module||s->library->owner!=s->engine||!s->engine||s->engine->phase!=GM_ENGINE_READY||s->engine->step!=GM_ENGINE_DONE||!s->engine->root||!s->engine->vad||s->engine->orphaned)return GM_UNAVAILABLE;
 r->phase=GM_RESULT_CREATING;s->result_live=1;e=r->create(s->handle,&r->handle);
 if(e||!r->handle)return gm_result_error(r,e,1);
 r->phase=GM_RESULT_LIVE;return GM_OK;
}
GM_U32 gm_speech_result_choice(GM_SPEECH_RESULT*r,GM_SPEECH_CHOICE*out){const char*p=0;GM_U32 e,i;GM_SPEECH_SESSION*s;
 if(!r||!out)return GM_INVALID;gm_result_zero(out,sizeof *out);
 if(r->phase==GM_RESULT_UNKNOWN)return GM_UNKNOWN;s=r->session;
 if(r->phase!=GM_RESULT_LIVE||!r->handle||!s||s->result_owner!=r||!s->result_live||s->epoch!=r->epoch||!s->armed||s->phase!=GM_SESSION_LIVE)return GM_UNAVAILABLE;
 e=r->borrow(r->handle,&p);if(e||!p)return gm_result_error(r,e,0);
 for(i=0;i<sizeof out->choice;i++){out->choice[i]=p[i];if(!p[i])break;}
 if(i==sizeof out->choice||!i){gm_result_zero(out,sizeof *out);return gm_result_error(r,87,0);}
 out->epoch=r->epoch;out->length=i;out->valid=1;return GM_OK;
}
GM_U32 gm_speech_result_slot(GM_SPEECH_RESULT*r,const char*key,GM_SPEECH_SLOT*out){const char**p=0;GM_U32 e,count=0,i,j;GM_SPEECH_SESSION*s;
 if(!r||!out)return GM_INVALID;gm_result_zero(out,sizeof *out);if(!key)return GM_INVALID;
 for(i=0;i<sizeof out->key&&key[i];i++){}if(!i||i==sizeof out->key)return GM_INVALID;
 if(r->phase==GM_RESULT_UNKNOWN)return GM_UNKNOWN;s=r->session;
 if(r->phase!=GM_RESULT_LIVE||!r->handle||!s||s->result_owner!=r||!s->result_live||s->epoch!=r->epoch||!s->armed||s->phase!=GM_SESSION_LIVE)return GM_UNAVAILABLE;
 e=r->slot(r->handle,key,&p,&count);if(e)return gm_result_error(r,e,0);
 if(count>GM_RESULT_SLOT_VALUES||(count&&!p))return gm_result_error(r,87,0);
 for(i=0;i<count;i++){
  if(!p[i]){gm_result_zero(out,sizeof *out);return gm_result_error(r,87,0);}
  for(j=0;j<sizeof out->values[i];j++){out->values[i][j]=p[i][j];if(!p[i][j])break;}
  if(j==sizeof out->values[i]){gm_result_zero(out,sizeof *out);return gm_result_error(r,87,0);}
  out->lengths[i]=j;
 }
 for(i=0;key[i];i++)out->key[i]=key[i];out->epoch=r->epoch;out->count=count;out->valid=1;return GM_OK;
}
GM_U32 gm_speech_result_close(GM_SPEECH_RESULT*r){GM_U32 e,before;GM_SPEECH_SESSION*s;
 if(!r)return GM_INVALID;if(r->phase==GM_RESULT_UNKNOWN)return GM_UNKNOWN;
 s=r->session;if(!s||s->result_owner!=r)return GM_UNAVAILABLE;
 if(s->run_active||s->stop_active||r->phase==GM_RESULT_CREATING)return GM_BUSY;
 if(!r->handle)return r->phase==GM_RESULT_BOUND?GM_OK:GM_UNAVAILABLE;
 before=r->handle;e=r->close(&r->handle);
 if(e||r->handle){r->handle=before;return gm_result_error(r,e,1);}
 s->result_live=0;r->phase=GM_RESULT_BOUND;return GM_OK;
}
GM_U32 gm_speech_result_clear(GM_SPEECH_RESULT*r){GM_SPEECH_SESSION*s;
 if(!r)return GM_INVALID;if(r->phase==GM_RESULT_EMPTY)return GM_OK;
 if(r->phase==GM_RESULT_UNKNOWN)return GM_UNKNOWN;s=r->session;
 if(!s||s->result_owner!=r)return GM_UNAVAILABLE;
 if(r->handle||s->result_live||s->run_active||s->stop_active||r->phase!=GM_RESULT_BOUND)return GM_BUSY;
 s->result_owner=0;gm_result_zero(r,sizeof *r);return GM_OK;
}
