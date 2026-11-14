#include "speech-frame.h"
typedef struct {GM_U32 count;const char*keys[2];} GM_SLOT_KEYS;
#include "speech-slot-keys.h"
static void gm_frame_zero(void*p,GM_U32 n){GM_U8*b=p;while(n--)*b++=0;}
static int gm_frame_live(GM_SPEECH_RESULT*r,GM_U32 epoch){GM_SPEECH_SESSION*s=r?r->session:0;return r&&r->epoch==epoch&&r->phase==GM_RESULT_LIVE&&r->handle&&s&&s->epoch==epoch&&s->result_owner==r&&s->result_live&&s->armed&&s->phase==GM_SESSION_LIVE&&!s->run_active&&!s->stop_active;}
GM_U32 gm_speech_frame_from_result(GM_SPEECH_RESULT*r,GM_U32 epoch,GM_U32 context,GM_SPEECH_FRAME*out,GM_SPEECH_SLOT*scratch){
 GM_SPEECH_CHOICE choice;GM_U32 e,i,j;const GM_SLOT_KEYS*keys;
 if(!out||!scratch)return GM_INVALID;gm_frame_zero(out,sizeof *out);gm_frame_zero(scratch,sizeof *scratch);
 if(!r||!epoch)return GM_INVALID;if(r->phase==GM_RESULT_UNKNOWN||(r->session&&r->session->phase==GM_SESSION_UNKNOWN))return GM_UNKNOWN;if(r->epoch!=epoch)return GM_REJECTED;
 if(!gm_frame_live(r,epoch))return GM_UNAVAILABLE;
 e=gm_speech_result_choice(r,&choice);if(e!=GM_OK)goto failed;
 e=gm_speech_flow_plan(&choice,epoch,context,&out->plan);if(e!=GM_OK)goto failed;
 if(out->plan.index>=sizeof gm_slot_keys/sizeof gm_slot_keys[0]){e=GM_INVALID;goto failed;}
 keys=&gm_slot_keys[out->plan.index];
 for(i=0;i<keys->count;i++){
  e=gm_speech_result_slot(r,keys->keys[i],scratch);if(e!=GM_OK)goto failed;
  if(!gm_frame_live(r,epoch)){e=GM_REJECTED;goto failed;}
  if(scratch->count){out->arguments.mask|=1u<<i;out->arguments.lengths[i]=scratch->lengths[0];for(j=0;j<=scratch->lengths[0];j++)out->arguments.values[i][j]=scratch->values[0][j];}
  gm_frame_zero(scratch,sizeof *scratch);
 }
 if(!gm_frame_live(r,epoch)){e=GM_REJECTED;goto failed;}
 out->arguments.valid=1;out->arguments.epoch=epoch;return GM_OK;
failed:gm_frame_zero(out,sizeof *out);gm_frame_zero(scratch,sizeof *scratch);return e;
}
