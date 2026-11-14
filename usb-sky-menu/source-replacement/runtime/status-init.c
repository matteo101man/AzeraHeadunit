#include "status-init.h"
void gm_init_reset(GM_STATUS_INIT*s){GM_U8*p=(GM_U8*)s;GM_U32 n=sizeof *s;while(n--)*p++=0;}
void gm_init_detach(GM_STATUS_INIT*s){GM_U32 epoch=s->epoch;gm_init_reset(s);s->epoch=epoch;}
int gm_init_begin(GM_STATUS_INIT*s,GM_U32 now,GM_U32 deadline){GM_U32 epoch=s->epoch;
 if(s->phase!=GM_INIT_DETACHED||epoch==0xffffffffu||!deadline||deadline>60000)return 0;
 gm_init_reset(s);s->epoch=epoch+1;s->phase=GM_INIT_PENDING;s->next=1;s->started_at=now;s->deadline_ms=deadline;return 1;
}
int gm_init_next(GM_STATUS_INIT*s,GM_U8*p,GM_U32*n,GM_U32*ticket){
 if(!s||!p||!n||!ticket)return 0;*n=*ticket=0;
 if(s->phase!=GM_INIT_PENDING||s->inflight||s->next<1||s->next>3)return 0;
 /* Original UCom 17648 -> 14C38 -> 1BB0C, unchanged query order. */
 p[0]=s->next==2?0xd0:0xe0;p[1]=1;p[2]=s->next==1?0x85:s->next==2?0x49:0x0a;
 *n=3;*ticket=s->next;s->inflight=s->next;s->next=0;return 1;
}
int gm_init_written(GM_STATUS_INIT*s,GM_U32 epoch,GM_U32 ticket,int ok,GM_U32 actual,GM_U32 error){
 if(!s||s->phase!=GM_INIT_PENDING||epoch!=s->epoch||!ticket||ticket!=s->inflight)return 0;
 s->inflight=0;
 if(!ok||actual!=3){s->phase=GM_INIT_UNKNOWN;s->error=error;s->next=0;return 1;}
 s->submitted++;if(ticket==3)s->phase=GM_INIT_SUBMITTED;else s->next=ticket+1;return 1;
}
void gm_init_tick(GM_STATUS_INIT*s,GM_U32 now){
 if(s->phase==GM_INIT_PENDING&&(GM_U32)(now-s->started_at)>=s->deadline_ms){s->phase=GM_INIT_UNKNOWN;s->next=s->inflight=0;s->error=1460;}
}
void gm_init_abort(GM_STATUS_INIT*s,GM_U32 error){
 if(s->phase!=GM_INIT_PENDING)return;
 s->phase=s->inflight||s->submitted?GM_INIT_UNKNOWN:GM_INIT_CANCELLED;
 s->next=s->inflight=0;s->error=error;
}
