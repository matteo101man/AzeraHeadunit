#include "speech-vde.h"
static const char gm_vde_global[]="/DiskA/Application/ASR/Nuance/SpeechPAK/DATA/ENU/speechpak/vde/lew2_globalcommands_stringsids.ctx";
static const char gm_vde_end[]="/DiskA/Application/ASR/Nuance/SpeechPAK/DATA/ENU/speechpak/vde/lew2_end_stringsidsdct.ctx";
void gm_speech_vde_init(GM_SPEECH_VDE*s){GM_U32 i;if(s)for(i=0;i<sizeof *s;i++)((GM_U8*)s)[i]=0;}
static GM_U32 gm_vde_fail(GM_SPEECH_VDE*s,GM_U32 e){if(s){s->failed=1;s->error=e?e:13;if(!s->cause_error)s->cause_error=s->error;}return 1;}
static int gm_vde_live(GM_SPEECH_VDE*s){return s&&s->bound&&s->armed&&!s->failed&&!s->busy;}
/* Factory static-path cases leave length/type untouched. SDK supplies these
 * five arguments; this is not a file reader or an address-grammar generator. */
static GM_U32 gm_vde_context(void*ctx,GM_U32 id,const char**out,GM_U32*length,GM_U32*kind){
 GM_SPEECH_VDE*s=ctx;(void)length;(void)kind;
 if(!out)return gm_vde_fail(s,13);*out=0;
 if(!gm_vde_live(s))return gm_vde_fail(s,170);
 if(id==99){*out=gm_vde_global;return 0;}if(id==98){*out=gm_vde_end;return 0;}
 /* Other original branches build navigation/address grammars. No fallback. */
 return 1;
}
static GM_U32 gm_vde_pronunciation(void*ctx,GM_U32 id,const char**out,GM_U32*length,GM_U32*kind){
 GM_SPEECH_VDE*s=ctx;(void)id;(void)length;(void)kind;
 if(out)*out=0;else return gm_vde_fail(s,13);
 if(!gm_vde_live(s))return gm_vde_fail(s,170);return 1;
}
static GM_U32 gm_vde_address(void*ctx,GM_U32 id,const char**out){
 GM_SPEECH_VDE*s=ctx;(void)id;if(out)*out=0;else return gm_vde_fail(s,13);
 if(!gm_vde_live(s))return gm_vde_fail(s,170);return 1;
}
static GM_U32 gm_vde_list(void*ctx,GM_U32 a,GM_U32 b,GM_U32 index,const char*text,GM_U32 extra){
 GM_SPEECH_VDE*s=ctx;(void)a;(void)b;(void)index;(void)text;(void)extra;
 if(!gm_vde_live(s))return gm_vde_fail(s,170);return 1;
}
static int gm_vde_copy(char*to,const char*from){GM_U32 i;for(i=0;i<512;i++){to[i]=from[i];if(!from[i])return 1;}return 0;}
static GM_U32 gm_vde_command(void*ctx,const char*command,const char*const*slots){
 GM_SPEECH_VDE*s=ctx;GM_U32 i,e;
 if(!gm_vde_live(s))return gm_vde_fail(s,170);
 if(!command)return gm_vde_fail(s,13);
 if(s->sequence==0xffffffffu)return gm_vde_fail(s,111);
 s->busy=1;for(i=0;i<sizeof s->record;i++)((GM_U8*)&s->record)[i]=0;
 if(!gm_vde_copy(s->record.command,command)){s->busy=0;return gm_vde_fail(s,13);}
 if(slots){
  for(i=0;i<GM_VDE_SLOTS&&slots[i];i++){
   if(!gm_vde_copy(s->record.slots[i],slots[i])){s->busy=0;return gm_vde_fail(s,13);}
   s->record.mask|=1u<<i;s->record.count++;
  }
  /* The original callback scans a null-terminated pointer vector. Require
   * termination at the bounded extra entry, never silently truncate. */
  if(i==GM_VDE_SLOTS&&slots[i]){s->busy=0;return gm_vde_fail(s,13);}
 }
 s->record.epoch=s->epoch;s->record.sequence=++s->sequence;
 e=s->api.command(s->api.context,&s->record);
 s->busy=0;if(e!=GM_OK)return gm_vde_fail(s,e);
 if(!s->armed||s->failed)return gm_vde_fail(s,5);return 0;
}
GM_U32 gm_speech_vde_bind(GM_SPEECH_VDE*s,const GM_SPEECH_VDE_API*a,GM_U32 epoch){
 if(!s||!a||!epoch)return GM_INVALID;if(s->bound||s->failed||s->busy)return GM_BUSY;
 if(!a->command)return GM_UNAVAILABLE;
 s->api=*a;s->bound=s->armed=1;s->epoch=epoch;s->table[0]=28;s->table[1]=(GM_U32)s;
 s->table[2]=(GM_U32)gm_vde_context;s->table[3]=(GM_U32)gm_vde_pronunciation;
 s->table[4]=(GM_U32)gm_vde_address;s->table[5]=(GM_U32)gm_vde_list;s->table[6]=(GM_U32)gm_vde_command;return GM_OK;
}
void gm_speech_vde_revoke(GM_SPEECH_VDE*s){if(s)s->armed=0;}
