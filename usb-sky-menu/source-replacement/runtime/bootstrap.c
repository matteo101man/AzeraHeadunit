#include "bootstrap.h"
void gm_boot_reset(GM_BOOT*b){GM_U32 i;GM_U8*p=(GM_U8*)b;for(i=0;i<sizeof *b;i++)p[i]=0;b->raw_acc=0xffffffffu;}
void gm_boot_detach(GM_BOOT*b){GM_U32 epoch=b->epoch;gm_boot_reset(b);b->epoch=epoch;}
int gm_boot_attach(GM_BOOT*b,GM_U32 now,GM_U32 deadline){
 GM_U32 epoch=b->epoch;
 if(b->phase!=GM_BOOT_DETACHED||!deadline||deadline>60000||epoch==0xffffffffu)return 0;
 gm_boot_reset(b);b->epoch=epoch+1;b->phase=GM_BOOT_ALIVE_PENDING;
 b->pending=GM_BOOT_SEND_ALIVE;b->started_at=now;b->deadline_ms=deadline;return 1;
}
int gm_boot_next(GM_BOOT*b,GM_U8*p,GM_U32*n,GM_U32*ticket){
 *n=0;*ticket=0;if(!p||!b->pending||b->inflight)return 0;
 /* UComH 14AEC and 14B34: application packets E0 01 03 and E0 01 02. */
 p[0]=0xe0;p[1]=1;p[2]=b->pending==GM_BOOT_SEND_ALIVE?3:2;
 *n=3;*ticket=b->pending;b->inflight=b->pending;b->pending=0;return 1;
}
int gm_boot_written(GM_BOOT*b,GM_U32 epoch,GM_U32 ticket,int ok,GM_U32 actual,GM_U32 error){
 if(epoch!=b->epoch||!ticket||ticket!=b->inflight)return 0;
 b->inflight=0;
 /* A failed driver call can follow a partial UART submission. Even zero
  * reported bytes cannot prove that nothing reached hardware. */
 if(!ok||actual!=3){b->phase=GM_BOOT_UNKNOWN;b->error=error;return 1;}
 if(ticket==GM_BOOT_SEND_ALIVE){
  b->phase=GM_BOOT_WAITING;
  if(b->seen_ready&&b->seen_acc){b->phase=GM_BOOT_ACC_PENDING;b->pending=GM_BOOT_SEND_ACC;}
 }else b->phase=GM_BOOT_HANDOFF;
 return 1;
}
int gm_boot_receive(GM_BOOT*b,const GM_U8*p,GM_U32 n){
 if(!p||n<3||n>GM_MAX_PACKET||!p[1]||n!=(GM_U32)p[1]+2||p[0]!=0xe0)return 0;
 if(b->phase!=GM_BOOT_ALIVE_PENDING&&b->phase!=GM_BOOT_WAITING)return 0;
 /* Original initialization latches E0:13 and E0:12, in either order.
  * Original code reads byte 3 unconditionally; reject missing ACC data.
  * raw_acc is deliberately opaque: this is not a guessed ignition enum. */
 if(p[2]==0x13){b->seen_ready=1;}
 else if(p[2]==0x12&&n>=4){b->seen_acc=1;b->raw_acc=p[3];}
 else return 0;
 if(b->phase==GM_BOOT_WAITING&&b->seen_ready&&b->seen_acc){b->phase=GM_BOOT_ACC_PENDING;b->pending=GM_BOOT_SEND_ACC;}
 return 1;
}
void gm_boot_tick(GM_BOOT*b,GM_U32 now){
 if(b->phase>=GM_BOOT_ALIVE_PENDING&&b->phase<=GM_BOOT_ACC_PENDING&&
    (GM_U32)(now-b->started_at)>=b->deadline_ms){
  /* A local bounded-wait policy, not a claimed factory timeout. Invalidate
   * in-flight completions and never automatically retry an uncertain write. */
  b->phase=GM_BOOT_UNKNOWN;b->pending=b->inflight=0;
 }
}
