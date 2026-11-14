#include "speech-events.h"
void gm_speech_events_init(GM_SPEECH_EVENTS*s){GM_U32 i;if(s)for(i=0;i<sizeof *s;i++)((GM_U8*)s)[i]=0;}
static GM_U32 gm_speech_event_emit(void*context,GM_U32 message){
 GM_SPEECH_EVENTS*s=context;GM_SPEECH_EVENT*e;
 if(!s||!s->bound)return 1;
 if(!s->armed||s->failed)return 1;
 /* Latch loss instead of silently continuing an incomplete lifecycle. */
 if(s->count==GM_SPEECH_EVENT_SLOTS||s->sequence==0xffffffffu){s->failed=1;s->error=111;return 1;}
 e=&s->queue[(s->head+s->count)%GM_SPEECH_EVENT_SLOTS];
 e->message=message;e->epoch=s->epoch;e->sequence=++s->sequence;s->count++;return 0;
}
static GM_U32 gm_speech_stream_6(void*context){return gm_speech_event_emit(context,GM_SPEECH_STREAM_8006);}
static GM_U32 gm_speech_stream_7(void*context){return gm_speech_event_emit(context,GM_SPEECH_STREAM_8007);}
static GM_U32 gm_speech_stream_8(void*context){return gm_speech_event_emit(context,GM_SPEECH_STREAM_8008);}
/* Factory fourth callback calls an empty diagnostic function and returns zero. */
static GM_U32 gm_speech_stream_diagnostic(void*context,GM_U32 value){(void)context;(void)value;return 0;}
GM_U32 gm_speech_events_bind(GM_SPEECH_EVENTS*s,GM_U32 epoch){
 if(!s||!epoch)return GM_INVALID;
 if(s->bound)return GM_BUSY;
 s->bound=s->armed=1;s->epoch=epoch;
 s->table[0]=24;s->table[1]=(GM_U32)s;
 s->table[2]=(GM_U32)gm_speech_stream_6;s->table[3]=(GM_U32)gm_speech_stream_7;
 s->table[4]=(GM_U32)gm_speech_stream_8;s->table[5]=(GM_U32)gm_speech_stream_diagnostic;
 return GM_OK;
}
GM_U32 gm_speech_events_pop(GM_SPEECH_EVENTS*s,GM_U32 epoch,GM_SPEECH_EVENT*out){
 if(!s||!out||!epoch)return GM_INVALID;
 if(!s->bound||!s->armed||epoch!=s->epoch)return GM_REJECTED;
 if(s->failed)return GM_UNKNOWN;
 if(!s->count)return GM_BUSY;
 *out=s->queue[s->head];s->head=(s->head+1)%GM_SPEECH_EVENT_SLOTS;s->count--;return GM_OK;
}
void gm_speech_events_revoke(GM_SPEECH_EVENTS*s){
 GM_U32 i;if(!s)return;s->armed=0;s->head=s->count=0;
 for(i=0;i<sizeof s->queue;i++)((GM_U8*)s->queue)[i]=0;
}
