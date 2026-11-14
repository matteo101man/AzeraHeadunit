#include "speech-history.h"
static void gm_history_zero(void*p,GM_U32 n){GM_U8*b=p;while(n--)*b++=0;}
static void gm_history_copy(void*p,const void*q,GM_U32 n){GM_U8*a=p;const GM_U8*b=q;while(n--)*a++=*b++;}
void gm_speech_history_init(GM_SPEECH_HISTORY*h,GM_U32 epoch){if(h){gm_history_zero(h,sizeof *h);h->epoch=epoch;h->armed=epoch!=0;}}
void gm_speech_history_clear(GM_SPEECH_HISTORY*h){if(h)gm_history_zero(h,sizeof *h);}
GM_U32 gm_speech_history_push(GM_SPEECH_HISTORY*h,const GM_SPEECH_FRAME*f){GM_U32 i,j,e;GM_SPEECH_CHOICE choice;GM_SPEECH_FLOW canonical;
 if(!h||!f)return GM_INVALID;if(!h->armed||!h->epoch)return GM_REJECTED;
 if(h->count>=GM_SPEECH_HISTORY_DEPTH)return GM_BUSY;
 if(f->plan.epoch!=h->epoch||!f->arguments.valid||f->arguments.epoch!=h->epoch)return GM_REJECTED;
 choice.valid=1;choice.epoch=h->epoch;choice.length=0;
 for(i=0;i<512;i++){choice.choice[i]=f->plan.event[i];if(!choice.choice[i]){choice.length=i;break;}}if(i==512)return GM_INVALID;
 e=gm_speech_flow_plan(&choice,h->epoch,f->plan.domain,&canonical);if(e!=GM_OK)return e;
 for(i=0;i<sizeof canonical;i++)if(((const GM_U8*)&canonical)[i]!=((const GM_U8*)&f->plan)[i])return GM_REJECTED;
 if(canonical.flags&(GM_FLOW_CONTROL|GM_FLOW_HISTORY))return GM_UNAVAILABLE;
 if(f->arguments.mask&~1023u)return GM_INVALID;
 for(i=0;i<10;i++){
  if(f->arguments.lengths[i]>=512)return GM_INVALID;
  if(!(f->arguments.mask&(1u<<i))&&f->arguments.lengths[i])return GM_INVALID;
  if(f->arguments.values[i][f->arguments.lengths[i]])return GM_INVALID;
  for(j=0;j<f->arguments.lengths[i];j++)if(!f->arguments.values[i][j])return GM_INVALID;
 }
 gm_history_zero(&h->frames[h->count],sizeof h->frames[0]);
 gm_history_copy(&h->frames[h->count].plan,&canonical,sizeof canonical);
 h->frames[h->count].arguments.valid=1;h->frames[h->count].arguments.epoch=h->epoch;h->frames[h->count].arguments.mask=f->arguments.mask;
 for(i=0;i<10;i++)if(f->arguments.mask&(1u<<i)){h->frames[h->count].arguments.lengths[i]=f->arguments.lengths[i];gm_history_copy(h->frames[h->count].arguments.values[i],f->arguments.values[i],f->arguments.lengths[i]+1);}
 h->count++;return GM_OK;
}
GM_U32 gm_speech_history_restore(GM_SPEECH_HISTORY*h,GM_U32 epoch,GM_U32 back,GM_SPEECH_FRAME*out){GM_U32 index;
 if(!out)return GM_INVALID;gm_history_zero(out,sizeof *out);
 if(!h||!epoch||back>1)return GM_INVALID;
 if(!h->armed||epoch!=h->epoch)return GM_REJECTED;
 if(!h->count||h->count>GM_SPEECH_HISTORY_DEPTH|| (back&&h->count<2))return GM_UNAVAILABLE;
 index=h->count-1-back;gm_history_copy(out,&h->frames[index],sizeof *out);
 if(back){gm_history_zero(&h->frames[h->count-1],sizeof h->frames[0]);h->count--;}
 return GM_OK;
}
