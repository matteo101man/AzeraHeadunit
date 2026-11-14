#include "pcm-in.h"
static void gm_input_zero(void*p,GM_U32 n){GM_U8*b=p;while(n--)*b++=0;}
static GM_U32 gm_input_unknown(GM_PCM_IN*s,GM_U32 e){s->phase=GM_INPUT_UNKNOWN;s->error=e?e:13;if(!s->cause_error)s->cause_error=s->error;return GM_UNKNOWN;}
void gm_input_init(GM_PCM_IN*s){if(s)gm_input_zero(s,sizeof *s);}
GM_U32 gm_input_open(GM_PCM_IN*s,const GM_INPUT_API*api,GM_U32 epoch,GM_U32 rate,GM_U32 now){GM_U32 i,e;GM_PCM_FORMAT f;
 if(!s||!api||!epoch||rate<8000||rate>48000)return GM_INVALID;
 if(s->phase!=GM_INPUT_CLOSED||s->wave)return GM_BUSY;
 if(!api->open||!api->prepare||!api->add||!api->start||!api->reset||!api->unprepare||!api->close)return GM_UNAVAILABLE;
 s->api=*api;s->phase=GM_INPUT_OPENING;s->epoch=epoch;s->authorized=1;s->rate=rate;s->error=s->cause_error=0;s->borrowed=s->cursor=0;s->last_progress=now;
 gm_input_zero(&f,sizeof f);f.format=1;f.channels=1;f.rate=rate;f.bytes_per_second=rate*2;f.alignment=2;f.bits=16;
 e=s->api.open(&s->wave,0xffffffffu,&f,(void*)gm_input_callback,s);
 if(e||!s->wave)return gm_input_unknown(s,e?e:13);
 for(i=0;i<GM_INPUT_SLOTS;i++){GM_INPUT_BUFFER*b=&s->buffers[i];gm_input_zero(&b->header,sizeof b->header);b->header.data=b->bytes;b->header.length=GM_INPUT_BYTES;b->done=0;
  b->phase=GM_INPUT_PREPARED;e=s->api.prepare(s->wave,&b->header);
  if(e){b->phase=GM_INPUT_BUFFER_UNKNOWN;return gm_input_unknown(s,e);}
 }
 s->phase=GM_INPUT_STOPPED;return GM_OK;
}
void gm_input_callback(GM_U32 wave,GM_U32 message,void*context,GM_U32 header,GM_U32 unused){GM_PCM_IN*s=context;GM_U32 i;(void)unused;
 if(!s||!wave||wave!=s->wave||message!=0x3c0)return;
 if(s->phase!=GM_INPUT_STARTING&&s->phase!=GM_INPUT_RUNNING)return;
 for(i=0;i<GM_INPUT_SLOTS;i++){GM_INPUT_BUFFER*b=&s->buffers[i];
  if(header==(GM_U32)&b->header&&(b->header.flags&1)&&(b->phase==GM_INPUT_SUBMITTING||b->phase==GM_INPUT_QUEUED))b->done=1;
 }
}
static GM_U32 gm_input_queue(GM_PCM_IN*s,GM_INPUT_BUFFER*b){GM_U32 e;
 b->header.recorded=0;b->header.flags&=~1u;b->done=0;b->phase=GM_INPUT_SUBMITTING;
 e=s->api.add(s->wave,&b->header);
 if(e){b->phase=GM_INPUT_BUFFER_UNKNOWN;return gm_input_unknown(s,e);}
 b->phase=GM_INPUT_QUEUED;return GM_OK;
}
GM_U32 gm_input_start(GM_PCM_IN*s,GM_U32 epoch,GM_U32 now){GM_U32 i,e;
 if(!s)return GM_INVALID;if(s->phase!=GM_INPUT_STOPPED||s->borrowed)return GM_BUSY;
 if(!s->authorized||!epoch||epoch!=s->epoch)return GM_UNAVAILABLE;
 s->phase=GM_INPUT_STARTING;s->last_progress=now;s->cursor=0;
 for(i=0;i<GM_INPUT_SLOTS;i++){e=gm_input_queue(s,&s->buffers[i]);if(e!=GM_OK)return e;}
 e=s->api.start(s->wave);if(e)return gm_input_unknown(s,e);
 s->phase=GM_INPUT_RUNNING;return GM_OK;
}
GM_U32 gm_input_has(GM_PCM_IN*s){GM_INPUT_BUFFER*b;
 if(!s||s->phase!=GM_INPUT_RUNNING||!s->authorized||s->borrowed)return 0;
 b=&s->buffers[s->cursor];return b->phase==GM_INPUT_QUEUED&&b->done&&(b->header.flags&1);
}
GM_U32 gm_input_poll(GM_PCM_IN*s,GM_U32 now){GM_U32 i;
 if(!s)return GM_INVALID;if(s->phase==GM_INPUT_UNKNOWN)return GM_UNKNOWN;
 if(s->phase!=GM_INPUT_RUNNING||!s->authorized)return GM_UNAVAILABLE;
 for(i=0;i<GM_INPUT_SLOTS;i++){GM_INPUT_BUFFER*b=&s->buffers[i];
  if(b->phase==GM_INPUT_QUEUED&&b->done&&(b->header.flags&1)){
   if(b->header.recorded>GM_INPUT_BYTES||(b->header.recorded&1))return gm_input_unknown(s,13);
  }
 }
 /* Only consumption of a newly completed frame advances progress. A stuck
  * recognizer must not keep the capture owner alive by repeatedly polling. */
 if((GM_U32)(now-s->last_progress)>=GM_INPUT_STALL_MS)return gm_input_unknown(s,1460);
 return GM_OK;
}
GM_U32 gm_input_get(GM_PCM_IN*s,const void**data,GM_U32*samples,GM_U32 now){GM_U32 i,e;GM_INPUT_BUFFER*b;
 if(data)*data=0;if(samples)*samples=0;
 if(!s||!data||!samples)return GM_INVALID;
 e=gm_input_poll(s,now);if(e!=GM_OK)return e;
 if(s->borrowed)return GM_BUSY;
 /* Preserve submission order even when later callback notifications arrive
  * first. Requeue appends the returned buffer to the same bounded ring. */
 i=s->cursor;b=&s->buffers[i];
  if(b->phase==GM_INPUT_QUEUED&&b->done&&(b->header.flags&1)){
   b->phase=GM_INPUT_BORROWED;s->borrowed=i+1;s->cursor=(i+1)%GM_INPUT_SLOTS;s->last_progress=now;
   *data=b->bytes;*samples=b->header.recorded/2;return GM_OK;
  }
 return GM_BUSY;
}
GM_U32 gm_input_return(GM_PCM_IN*s,const void*data){GM_INPUT_BUFFER*b;
 if(!s||!data)return GM_INVALID;if(!s->borrowed||s->borrowed>GM_INPUT_SLOTS)return GM_INVALID;
 b=&s->buffers[s->borrowed-1];if(b->phase!=GM_INPUT_BORROWED||data!=b->bytes)return GM_INVALID;
 /* Return is permitted after revocation/failure so the caller can release
  * its lease. Unknown driver state never permits requeue or automatic reuse. */
 if(s->phase==GM_INPUT_RUNNING&&s->authorized){
  GM_U32 e=gm_input_queue(s,b);
  s->borrowed=0;return e;
 }
 b->phase=GM_INPUT_PREPARED;b->done=0;s->borrowed=0;return GM_OK;
}
void gm_input_revoke(GM_PCM_IN*s){if(s)s->authorized=0;}
GM_U32 gm_input_stop(GM_PCM_IN*s){GM_U32 i,e,unknown;
 if(!s)return GM_INVALID;if(s->phase==GM_INPUT_CLOSED||s->phase==GM_INPUT_STOPPED)return GM_OK;
 if(!s->wave||!s->api.reset)return gm_input_unknown(s,s->error?s->error:13);
 /* Ignore reset callbacks; the successful reset is the ownership boundary. */
 unknown=s->phase==GM_INPUT_UNKNOWN;
 s->phase=GM_INPUT_OPENING;e=s->api.reset(s->wave);if(e)return gm_input_unknown(s,e);
 for(i=0;i<GM_INPUT_SLOTS;i++){GM_INPUT_BUFFER*b=&s->buffers[i];if(b->phase!=GM_INPUT_FREE&&b->phase!=GM_INPUT_BORROWED){b->phase=GM_INPUT_PREPARED;b->done=0;}}
 /* Reset does not establish that a failed preparation succeeded. After any
  * uncertain operation, require full unprepare/close before another start. */
 s->phase=unknown?GM_INPUT_UNKNOWN:GM_INPUT_STOPPED;if(!unknown)s->error=0;return GM_OK;
}
GM_U32 gm_input_close(GM_PCM_IN*s){GM_U32 i,e;
 if(!s)return GM_INVALID;if(s->phase==GM_INPUT_CLOSED)return GM_OK;
 if(s->borrowed)return GM_BUSY;
 e=gm_input_stop(s);if(e!=GM_OK)return e;
 for(i=0;i<GM_INPUT_SLOTS;i++){GM_INPUT_BUFFER*b=&s->buffers[i];if(b->phase!=GM_INPUT_FREE){
  e=s->api.unprepare(s->wave,&b->header);if(e)return gm_input_unknown(s,e);
  b->phase=GM_INPUT_FREE;b->done=0;
 }}
 e=s->api.close(s->wave);if(e)return gm_input_unknown(s,e);
 s->wave=0;s->phase=GM_INPUT_CLOSED;s->authorized=0;s->error=0;return GM_OK;
}
