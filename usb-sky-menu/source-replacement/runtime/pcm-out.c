#include "pcm-out.h"
static void gm_pcm_zero(void*p,GM_U32 n){GM_U8*b=(GM_U8*)p;while(n--)*b++=0;}
static GM_U32 gm_pcm_unknown(GM_PCM_OUT*s,GM_U32 error){s->phase=GM_PCM_UNKNOWN;s->error=error?error:13;if(!s->cause_error)s->cause_error=s->error;return GM_UNKNOWN;}
void gm_pcm_init(GM_PCM_OUT*s){if(s)gm_pcm_zero(s,sizeof *s);}
GM_U32 gm_pcm_open(GM_PCM_OUT*s,const GM_PCM_API*api,const GM_SPEECH_USE*grant){GM_PCM_FORMAT format;GM_U32 result;
 if(!s||!api||!grant)return GM_INVALID;
 if(s->phase!=GM_PCM_CLOSED)return GM_BUSY;
 if(grant->phase!=GM_SPEECH_GRANTED||grant->detached||!grant->epoch)return GM_UNAVAILABLE;
 if(!api->open||!api->prepare||!api->write||!api->unprepare||!api->reset||!api->close)return GM_UNAVAILABLE;
 gm_pcm_zero(&format,sizeof format);format.format=1;format.channels=1;format.rate=22000;format.bytes_per_second=44000;format.alignment=2;format.bits=16;
 s->api=*api;s->phase=GM_PCM_OPENING;s->grant_epoch=grant->epoch;s->error=s->cause_error=0;
 result=s->api.open(&s->wave,1,&format,(void*)gm_pcm_callback,s);
 if(result||!s->wave)return gm_pcm_unknown(s,result?result:13);
 s->phase=GM_PCM_READY;return GM_OK;
}
void gm_pcm_callback(GM_U32 wave,GM_U32 message,void*context,GM_U32 header,GM_U32 unused){GM_PCM_OUT*s=(GM_PCM_OUT*)context;GM_U32 i;(void)unused;
 if(!s||message!=0x3bd||!wave||wave!=s->wave)return;
 for(i=0;i<GM_PCM_SLOTS;i++){
  GM_PCM_BUFFER*b=&s->buffers[i];
  if(header==(GM_U32)&b->header&&(b->header.flags&1)&&(b->phase==GM_PCM_SUBMITTING||b->phase==GM_PCM_QUEUED))b->done=1;
 }
}
GM_U32 gm_pcm_poll(GM_PCM_OUT*s,GM_U32 now){GM_U32 i,result,pending=0,progress=0;
 if(!s)return GM_INVALID;if(s->phase!=GM_PCM_READY)return GM_UNAVAILABLE;
 for(i=0;i<GM_PCM_SLOTS;i++){GM_PCM_BUFFER*b=&s->buffers[i];
  if(b->phase==GM_PCM_QUEUED&&b->done&&(b->header.flags&1)){
   result=s->api.unprepare(s->wave,&b->header);
   if(result){b->phase=GM_PCM_BUFFER_UNKNOWN;return gm_pcm_unknown(s,result);}
   b->phase=GM_PCM_FREE;b->done=0;gm_pcm_zero(&b->header,sizeof b->header);
   progress=1;
  }
  else if(b->phase==GM_PCM_QUEUED){
   pending=1;
   if((GM_U32)(now-b->submitted_at)>=GM_PCM_LIFETIME_MS)return gm_pcm_unknown(s,1460);
  }
 }
 if(progress)s->last_progress=now;
 if(pending&&(GM_U32)(now-s->last_progress)>=GM_PCM_STALL_MS)return gm_pcm_unknown(s,1460);
 return GM_OK;
}
GM_U32 gm_pcm_submit(GM_PCM_OUT*s,const GM_SPEECH_USE*grant,const void*p,GM_U32 n,GM_U32 now){GM_U32 i,j,result,pending=0;GM_PCM_BUFFER*b=0;
 if(!s||!grant||!p||!n||n>GM_PCM_BYTES||(n&1))return GM_INVALID;
 if(s->phase!=GM_PCM_READY||grant->phase!=GM_SPEECH_GRANTED||grant->detached||grant->epoch!=s->grant_epoch)return GM_UNAVAILABLE;
 result=gm_pcm_poll(s,now);if(result!=GM_OK)return result;
 for(i=0;i<GM_PCM_SLOTS;i++){
  if(!b&&s->buffers[i].phase==GM_PCM_FREE)b=&s->buffers[i];
  if(s->buffers[i].phase==GM_PCM_QUEUED)pending=1;
 }
 if(!b)return GM_BUSY;
 for(j=0;j<n;j++)b->bytes[j]=((const GM_U8*)p)[j];
 gm_pcm_zero(&b->header,sizeof b->header);b->header.data=b->bytes;b->header.length=n;b->done=0;
 /* Mark ownership before native calls, including callbacks inside write. */
 b->phase=GM_PCM_PREPARED;result=s->api.prepare(s->wave,&b->header);
 if(result){b->phase=GM_PCM_BUFFER_UNKNOWN;return gm_pcm_unknown(s,result);}
 b->phase=GM_PCM_SUBMITTING;result=s->api.write(s->wave,&b->header);
 if(result){b->phase=GM_PCM_BUFFER_UNKNOWN;return gm_pcm_unknown(s,result);}
 b->submitted_at=now;b->phase=GM_PCM_QUEUED;
 if(!pending)s->last_progress=now;
 return GM_SUBMITTED;
}
GM_U32 gm_pcm_close(GM_PCM_OUT*s){GM_U32 i,result;
 if(!s)return GM_INVALID;if(s->phase==GM_PCM_CLOSED)return GM_OK;
 if(!s->wave||!s->api.reset||!s->api.close)return gm_pcm_unknown(s,s->error?s->error:13);
 /* Reset establishes that pending driver buffers can be unprepared. No slot
  * becomes reusable while any driver call has an uncertain result. */
 result=s->api.reset(s->wave);if(result)return gm_pcm_unknown(s,result);
 for(i=0;i<GM_PCM_SLOTS;i++){GM_PCM_BUFFER*b=&s->buffers[i];
  if(b->phase!=GM_PCM_FREE){result=s->api.unprepare(s->wave,&b->header);if(result)return gm_pcm_unknown(s,result);b->phase=GM_PCM_FREE;b->done=0;gm_pcm_zero(&b->header,sizeof b->header);}
 }
 result=s->api.close(s->wave);if(result)return gm_pcm_unknown(s,result);
 s->wave=0;s->phase=GM_PCM_CLOSED;s->error=0;return GM_OK;
}
