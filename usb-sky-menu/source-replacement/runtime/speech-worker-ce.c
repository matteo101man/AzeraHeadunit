#include "speech-worker-ce.h"
extern void*CreateThread(void*,GM_U32,GM_U32(*)(void*),void*,GM_U32,GM_U32*);
extern GM_U32 WaitForSingleObject(void*,GM_U32);
extern int CloseHandle(void*);
static void*gm_threads_ce_start(void*c,GM_U32(*entry)(void*),void*arg){
 (void)c;if(!entry)return 0;return CreateThread(0,0,entry,arg,0,0);
}
static GM_U32 gm_threads_ce_poll(void*c,void*h){GM_U32 e;
 (void)c;if(!h)return GM_INVALID;e=WaitForSingleObject(h,0);
 return e==0?GM_OK:(e==258?GM_BUSY:GM_UNKNOWN);
}
static GM_U32 gm_threads_ce_close(void*c,void*h){GM_U32 e;
 e=gm_threads_ce_poll(c,h);if(e!=GM_OK)return e;
 return CloseHandle(h)?GM_OK:GM_UNKNOWN;
}
void gm_speech_threads_ce(GM_SPEECH_THREADS*t){
 if(t){t->context=0;t->start=gm_threads_ce_start;t->poll=gm_threads_ce_poll;t->close=gm_threads_ce_close;}
}
