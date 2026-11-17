#ifndef GM_CORE_H
#define GM_CORE_H
#include "protocol.h"
#include "bootstrap.h"
#include "stream.h"
#include "lifecycle.h"
typedef struct {
 GM_SNAPSHOT state;
 GM_COMMAND queue[GM_QUEUE_CAPACITY];
 GM_RESULT history[GM_HISTORY];
 GM_U32 head,count,history_next,highest_sequence;
 GM_BOOT boot;
 GM_STREAM stream;
 GM_LIFECYCLE life;
 /* Media mode: keep the last reported car values (UComH forwards changes only). */
 GM_U32 keep_state;
} GM_CORE;
void gm_reset(GM_CORE*,GM_U32);
GM_U32 gm_enqueue(GM_CORE*,const void*,GM_U32);
int gm_pop(GM_CORE*,GM_COMMAND*);
GM_U32 gm_encode(const GM_CORE*,const GM_COMMAND*,GM_U8*,GM_U32*);
void gm_submitted(GM_CORE*,const GM_COMMAND*,GM_U32,GM_U32);
void gm_tick(GM_CORE*,GM_U32);
int gm_receive(GM_CORE*,const GM_U8*,GM_U32,GM_U32);
GM_U32 gm_app_event(GM_CORE*,const GM_U8*,GM_U32,int,GM_U32);
GM_U32 gm_ingest(GM_CORE*,const GM_U8*,GM_U32,GM_U32,GM_U32*);
void gm_disconnected(GM_CORE*,GM_U32);
int gm_ready_to_activate(GM_U32 required,GM_U32 implemented,GM_U32 native,GM_U32 physical);
#endif
