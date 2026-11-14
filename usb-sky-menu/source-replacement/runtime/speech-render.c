#include "speech-render.h"
static void gm_render_zero(void*p,GM_U32 n){GM_U8*b=p;while(n--)*b++=0;}
static void gm_render_copy(char*out,const char*in){while(*in)*out++=*in++;*out=0;}
static void gm_render_number(char*p){GM_U32 digit,i,j;for(digit='9';digit>='2';digit--)for(i=0;p[i];i++)if(p[i]==digit&&p[i+1]==' '&&p[i+2]=='1'&&p[i+3]=='0'&&p[i+4]=='0'){for(j=i+1;p[j+2];j++)p[j]=p[j+2];p[j]=0;break;}}
GM_U32 gm_speech_render_prepare(const GM_SPEECH_FRAME*f,GM_U32 epoch,GM_SPEECH_RENDER*out){
 GM_SPEECH_CHOICE choice;GM_SPEECH_FLOW canonical;GM_U32 i,j,e,start,end,depth,n,k,slot,used,standalone;GM_SPEECH_SEGMENT*s;
 if(!out)return GM_INVALID;gm_render_zero(out,sizeof *out);
 if(!f||!epoch)return GM_INVALID;
 if(!f->arguments.valid||f->arguments.epoch!=epoch||f->plan.epoch!=epoch)return GM_REJECTED;
 choice.valid=1;choice.epoch=epoch;choice.length=0;
 for(i=0;i<512;i++){choice.choice[i]=f->plan.event[i];if(!choice.choice[i]){choice.length=i;break;}}if(i==512)return GM_INVALID;
 e=gm_speech_flow_plan(&choice,epoch,f->plan.domain,&canonical);if(e!=GM_OK)return e;
 for(i=0;i<sizeof canonical;i++)if(((const GM_U8*)&canonical)[i]!=((const GM_U8*)&f->plan)[i])return GM_REJECTED;
 if(f->arguments.mask&~1023u)return GM_INVALID;
 for(i=0;i<10;i++){n=f->arguments.lengths[i];if(n>=512||(!(f->arguments.mask&(1u<<i))&&n)||f->arguments.values[i][n])return GM_INVALID;for(j=0;j<n;j++)if(!f->arguments.values[i][j])return GM_INVALID;}
 i=0;
 while(canonical.prompt[i]){
  if(canonical.prompt[i]!='<'||out->count==GM_SPEECH_SEGMENTS){e=GM_INVALID;goto failed;}
  start=i;depth=0;
  do{if(canonical.prompt[i]=='<')depth++;if(canonical.prompt[i]=='>')depth--;i++;if(!canonical.prompt[i]&&depth){e=GM_INVALID;goto failed;}}while(depth);
  end=i;s=&out->segments[out->count];s->type=GM_SAY_PROMPT;used=0;standalone=0;
  for(j=start;j<end;){
   if(j+6<=end&&canonical.prompt[j]=='<'&&canonical.prompt[j+1]=='s'&&canonical.prompt[j+2]=='l'&&canonical.prompt[j+3]=='o'&&canonical.prompt[j+4]=='t'){
    k=j+5;slot=0;if(canonical.prompt[k]>='0'&&canonical.prompt[k]<='9')slot=canonical.prompt[k++]-'0';
    if(canonical.prompt[k]=='>'){
     if(!(f->arguments.mask&(1u<<slot))){e=GM_UNAVAILABLE;goto failed;}
     if(s->count==10){e=GM_INVALID;goto failed;}
     gm_render_copy(s->slots[s->count],f->arguments.values[slot]);gm_render_number(s->slots[s->count]);
     if(j==start&&k+1==end){s->type=GM_SAY_TEXT;gm_render_copy(s->text,s->slots[s->count]);standalone=1;s->count=0;break;}
     if(used+6>=512){e=GM_INVALID;goto failed;}
     s->text[used++]='(';s->text[used++]='d';s->text[used++]='.';s->text[used++]='0';s->text[used++]=(char)('0'+s->count);s->text[used++]=')';s->count++;j=k+1;continue;
    }
   }
   if(used>=511){e=GM_INVALID;goto failed;}s->text[used++]=canonical.prompt[j++];
  }
  if(!standalone)s->text[used]=0;
  if(s->type==GM_SAY_TEXT&&!s->text[0])gm_render_zero(s,sizeof *s);else out->count++;
 }
 out->epoch=epoch;out->valid=1;return GM_OK;
failed:gm_render_zero(out,sizeof *out);return e;
}
