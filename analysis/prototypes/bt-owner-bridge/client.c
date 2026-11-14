#include "protocol.h"
extern AB_H FindWindowW(const AB_W*,const AB_W*);
extern AB_U32 GetTickCount(void);
extern AB_U32 GetLastError(void);
extern int SendMessageTimeout(AB_H,AB_U32,AB_U32,AB_U32,AB_U32,AB_U32,AB_U32*);
static AB_U32 client_sequence,client_error;
/* 0: no endpoint, 0x80000000: delivery timeout/failure with unknown execution.
 * Neither means remote pause/play succeeded. Do not automatically retry. */
AB_U32 AbClient(AB_U32 operation,AB_U32 argument){AB_H window;AB_REQUEST r;AB_COPY c;AB_U32 result=0,now;
 window=FindWindowW(AB_CLASS,AB_CLASS);if(!window)return 0;
 now=GetTickCount();if(now<=client_sequence)now=client_sequence+1;if(!now)now=1;client_sequence=now;
 r.magic=AB_MAGIC;r.version=AB_VERSION;r.bytes=sizeof(r);r.sequence=now;r.operation=operation;r.argument=argument;
 c.tag=AB_COPYDATA;c.bytes=sizeof(r);c.data=&r;
 /* This CE firmware accepts SMTO_NORMAL only. Caller must be a dedicated
  * background worker with no UI window, not a painting/touch callback. */
 if(!SendMessageTimeout(window,0x4a,0,(AB_U32)&c,0,250,&result)){client_error=GetLastError();return 0x80000000u;}
 return result;
}
