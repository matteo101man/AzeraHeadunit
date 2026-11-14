#include "speech-flow.h"
typedef struct {const char*event,*prompt,*dialogue;GM_U32 domain;} GM_FLOW_ROW;
#include "speech-flow-table.h"
static int gm_flow_equal(const char*a,const char*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static GM_U32 gm_flow_length(const char*s){GM_U32 n=0;while(s[n])n++;return n;}
static void gm_flow_copy(char*out,const char*in){if(in){while(*in)*out++=*in++;}*out=0;}
GM_U32 gm_speech_flow_plan(const GM_SPEECH_CHOICE*c,GM_U32 epoch,GM_U32 context,GM_SPEECH_FLOW*out){
 GM_U32 i,n,k,bytes;const GM_FLOW_ROW*r=0;
 if(!out)return GM_INVALID;for(i=0;i<sizeof *out;i++)((GM_U8*)out)[i]=0;
 if(!c||!epoch||context<GM_FLOW_PHONE||context>GM_FLOW_MENU)return GM_INVALID;
 if(!c->valid||c->epoch!=epoch)return GM_REJECTED;
 if(!c->length||c->length>=sizeof c->choice||c->choice[c->length])return GM_INVALID;
 for(i=0;i<c->length;i++)if(!c->choice[i])return GM_INVALID;
 for(i=0;i<sizeof gm_flow_rows/sizeof gm_flow_rows[0];i++){
  const char*key=gm_flow_rows[i].event;k=gm_flow_length(key);
  if(gm_flow_equal(c->choice,key)){r=&gm_flow_rows[i];break;}
  /* Factory 0x44468 supports s1-style aliases by matching the final suffix.
   * Preserve the first original row match, then apply navigation partition. */
  if(k>3&&key[0]=='>'&&key[1]=='s'&&key[3]=='.'&&c->length+3>=k&&gm_flow_equal(c->choice+c->length+3-k,key+3)){r=&gm_flow_rows[i];break;}
 }
 if(!r||!r->domain)return GM_UNAVAILABLE;
 out->epoch=epoch;out->index=i;out->domain=r->domain==GM_FLOW_SHARED?context:r->domain;
 gm_flow_copy(out->event,c->choice);gm_flow_copy(out->prompt,r->prompt);gm_flow_copy(out->dialogue,r->dialogue);
 if(r->dialogue){out->flags|=GM_FLOW_DIALOGUE;if(gm_flow_equal(r->dialogue,"dialogue[-0]"))out->flags|=GM_FLOW_HISTORY;}
 if(i<4)out->flags|=GM_FLOW_CONTROL;
 if(i==150||i==202||i==203||i==204||i==211||i==217||i==221||i==243)out->flags|=GM_FLOW_SELECTOR;
 bytes=gm_flow_length(out->prompt);
 for(n=0;n+5<=bytes;n++)if(out->prompt[n]=='<'&&out->prompt[n+1]=='s'&&out->prompt[n+2]=='l'&&out->prompt[n+3]=='o'&&out->prompt[n+4]=='t'){
  out->flags|=GM_FLOW_SLOTS;k=out->prompt[n+5]=='1'?2:1;if(k>out->slot_placeholders)out->slot_placeholders=k;
 }
 out->valid=1;return GM_OK;
}
