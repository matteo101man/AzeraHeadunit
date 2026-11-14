#include "speech-vad.h"
static void gm_vad_zero(void*p,GM_U32 n){GM_U8*b=p;while(n--)*b++=0;}
void gm_speech_vad_init(GM_SPEECH_VAD*s){if(s)gm_vad_zero(s,sizeof *s);}
static GM_U32 gm_vad_fail(GM_SPEECH_VAD*s,GM_U32 e,GM_U32 unknown){
 if(s){s->failed=1;s->error=e?e:13;if(!s->cause_error)s->cause_error=s->error;if(unknown)s->unknown=1;}return 1;
}
static int gm_vad_allowed(GM_SPEECH_VAD*s){return s&&s->bound&&s->armed&&!s->failed&&!s->unknown;}
static GM_U32 gm_vad_load(void*ctx,void**out,GM_U32*bytes,GM_U32*valid){
 GM_SPEECH_VAD*s=ctx;GM_U32 i;GM_U8*p;
 if(!out||!bytes||!valid)return gm_vad_fail(s,87,0);
 *out=0;*bytes=*valid=0;
 if(!gm_vad_allowed(s))return 1;
 if(s->borrowed)return gm_vad_fail(s,170,0);
 if(!s->tags_bytes){*valid=1;return 0;}
 p=s->api.allocate(s->tags_bytes);if(!p)return gm_vad_fail(s,8,0);
 for(i=0;i<s->tags_bytes;i++)p[i]=((const GM_U8*)s->tags)[i];
 s->borrowed=p;s->borrowed_bytes=s->tags_bytes;*out=p;*bytes=s->tags_bytes;*valid=1;return 0;
}
static GM_U32 gm_vad_release(void*ctx,void*p){GM_SPEECH_VAD*s=ctx;GM_U32 e;
 if(!s||!s->bound||s->unknown)return 1;
 if(!p)return 0;
 if(p!=s->borrowed)return gm_vad_fail(s,87,0);
 e=s->api.release(p);if(e)return gm_vad_fail(s,e,1);
 s->borrowed=0;s->borrowed_bytes=0;return 0;
}
static GM_U32 gm_vad_save(void*ctx,GM_U32 event,GM_U32 reset,const void*data,GM_U32 bytes){
 GM_SPEECH_VAD*s=ctx;GM_U32 base,i,e;GM_U8*p;(void)event;
 if(!gm_vad_allowed(s))return 1;
 if(!bytes)return 0;
 if(!data||bytes>GM_SPEECH_ASSET_LIMIT||s->pending)return gm_vad_fail(s,87,0);
 base=reset?0:s->tags_bytes;if(base>GM_SPEECH_ASSET_LIMIT-bytes)return gm_vad_fail(s,223,0);
 p=s->api.allocate(base+bytes);if(!p)return gm_vad_fail(s,8,0);
 for(i=0;i<base;i++)p[i]=((const GM_U8*)s->tags)[i];
 for(i=0;i<bytes;i++)p[base+i]=((const GM_U8*)data)[i];
 s->pending=p;s->pending_bytes=base+bytes;e=s->api.save_tags(p,base+bytes);
 if(e)return gm_vad_fail(s,e,e==GM_UNKNOWN);
 if(s->tags_owned){e=s->api.release((void*)s->tags);if(e)return gm_vad_fail(s,e,1);}
 s->tags=p;s->tags_bytes=base+bytes;s->tags_owned=1;s->pending=0;s->pending_bytes=0;return 0;
}
static int gm_vad_delimiter(char c){return c==' '||c==','||c=='-'||c=='_'||c=='.'||c=='\t'||c=='\n'||c=='\r';}
static GM_U32 gm_vad_number_callback(void*ctx,const char*text){
 GM_SPEECH_VAD*s=ctx;char local[GM_VAD_NUMBER_BYTES];GM_U32 i,n=0;char c;
 if(!gm_vad_allowed(s))return 1;
 if(!text)return gm_vad_fail(s,87,0);
 if(s->number_pending)return gm_vad_fail(s,170,0);
 /* Bound the source scan as well as the normalized destination. */
 for(i=0;i<256;i++){
  c=text[i];if(!c)break;if(gm_vad_delimiter(c))continue;
  if(!((c>='0'&&c<='9')||c=='*'||c=='#'||(c=='+'&&!n))||n>=GM_VAD_NUMBER_BYTES-1)return gm_vad_fail(s,87,0);
  local[n++]=c;
 }
 if(i==256||!n||(n==1&&local[0]=='+'))return gm_vad_fail(s,87,0);
 local[n]=0;for(i=0;i<=n;i++)s->number[i]=local[i];s->number_pending=1;return 0;
}
GM_U32 gm_speech_vad_bind(GM_SPEECH_VAD*s,const GM_SPEECH_ASSETS*a,const GM_SPEECH_VAD_API*api,GM_U32 epoch){GM_U32 i;
 if(!s||!a||!api||!epoch)return GM_INVALID;if(s->bound)return GM_BUSY;
 if(a->phase!=GM_ASSETS_READY||!api->allocate||!api->release||!api->save_tags)return GM_UNAVAILABLE;
 if(a->items[3].bytes>GM_SPEECH_ASSET_LIMIT||(a->items[3].bytes&&!a->items[3].data))return GM_INVALID;
 s->api=*api;s->tags=a->items[3].data;s->tags_bytes=a->items[3].bytes;s->epoch=epoch;s->bound=s->armed=1;
 s->table[0]=40;s->table[1]=(GM_U32)s;s->table[2]=(GM_U32)gm_vad_load;
 s->table[3]=(GM_U32)gm_vad_release;s->table[4]=(GM_U32)gm_vad_save;s->table[5]=(GM_U32)gm_vad_number_callback;
 for(i=6;i<10;i++)s->table[i]=0;return GM_OK;
}
GM_U32 gm_speech_vad_number(GM_SPEECH_VAD*s,GM_U32 epoch,char*out){GM_U32 i;
 if(!s||!out||!epoch)return GM_INVALID;if(!s->bound||!s->armed||s->epoch!=epoch)return GM_REJECTED;
 if(s->failed||s->unknown)return GM_UNKNOWN;if(!s->number_pending)return GM_BUSY;
 for(i=0;i<GM_VAD_NUMBER_BYTES;i++)out[i]=s->number[i];gm_vad_zero(s->number,sizeof s->number);s->number_pending=0;return GM_OK;
}
void gm_speech_vad_revoke(GM_SPEECH_VAD*s){if(s){s->armed=0;s->number_pending=0;gm_vad_zero(s->number,sizeof s->number);}}
GM_U32 gm_speech_vad_clear(GM_SPEECH_VAD*s){GM_U32 e;
 if(!s)return GM_INVALID;if(s->unknown)return GM_UNKNOWN;if(s->armed||s->borrowed)return GM_BUSY;
 if(s->pending){e=s->api.release(s->pending);if(e)return gm_vad_fail(s,e,1),GM_UNKNOWN;s->pending=0;s->pending_bytes=0;}
 if(s->tags_owned){e=s->api.release((void*)s->tags);if(e)return gm_vad_fail(s,e,1),GM_UNKNOWN;s->tags_owned=0;}
 s->tags=0;s->tags_bytes=0;return GM_OK;
}
