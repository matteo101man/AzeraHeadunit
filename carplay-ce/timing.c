/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI timing.rs by Lasse Heitgres (https://github.com/f-io/LIVI).
 * Integer 32.32 adaptation: bounded modular differences, no float/libc runtime. */
#include "timing.h"
static void time_zero(void*p,uint32_t n){volatile uint8_t*b=p;while(n--)*b++=0;}
static uint64_t time_read(const uint8_t*p){uint64_t v=0;uint32_t i;for(i=0;i<8;i++)v=(v<<8)|p[i];return v;}
static void time_write(uint8_t*p,uint64_t v){uint32_t i;for(i=0;i<8;i++){p[7-i]=(uint8_t)v;v>>=8;}}
static uint64_t time_ms(uint32_t ms){uint32_t f=ms%1000;return ((uint64_t)(ms/1000)<<32)+(uint64_t)f*4294967u+(f*296u)/1000u;}
static int64_t time_delta(uint64_t a,uint64_t b){uint64_t d=a-b;return d>>63?-(int64_t)(~d)-1:(int64_t)d;}
static uint64_t time_abs(int64_t n){return n<0?(uint64_t)(-(n+1))+1:(uint64_t)n;}
static uint32_t time_current(CP_TIMING*c,uint32_t epoch,uint32_t now){uint32_t elapsed,f;if(!c||!epoch)return CP_TIME_INVALID;if(!c->active)return CP_TIME_DEAD;if(c->epoch!=epoch)return CP_TIME_STALE;elapsed=now-c->last_ms;if(elapsed>60000){cp_timing_stop(c);return CP_TIME_STALE;}f=(elapsed%1000)*296+c->remainder;c->ntp+=((uint64_t)(elapsed/1000)<<32)+(uint64_t)(elapsed%1000)*4294967u+f/1000;c->remainder=f%1000;c->last_ms=now;return 0;}
void cp_timing_stop(CP_TIMING*c){if(c)time_zero(c,sizeof(*c));}
uint32_t cp_timing_begin(CP_TIMING*c,uint32_t epoch,uint32_t now,uint64_t ntp){uint32_t i;if(!c||!epoch||c->active)return CP_TIME_INVALID;cp_timing_stop(c);c->epoch=epoch;c->active=1;c->last_ms=now;c->ntp=ntp;c->picks=2;c->best_rtt=UINT64_MAX;for(i=0;i<8;i++)c->delays[i]=UINT64_MAX;return 0;}
uint32_t cp_timing_now(CP_TIMING*c,uint32_t epoch,uint32_t now,uint64_t*out){uint32_t r;if(!out)return CP_TIME_INVALID;*out=0;r=time_current(c,epoch,now);if(!r)*out=c->ntp;return r;}
static void time_header(uint8_t*out,uint8_t kind){time_zero(out,32);out[0]=0x80;out[1]=kind;out[3]=7;}
uint32_t cp_timing_request(CP_TIMING*c,uint32_t epoch,uint32_t now,uint8_t*out){uint32_t r;if(!out)return CP_TIME_INVALID;time_zero(out,32);r=time_current(c,epoch,now);if(r)return r;if(c->waiting&&now-c->pending_ms<1000)return CP_TIME_WAIT;c->pending=c->ntp;c->pending_ms=now;c->waiting=1;time_header(out,210);time_write(out+24,c->pending);return 0;}
uint32_t cp_timing_packet(CP_TIMING*c,uint32_t epoch,uint32_t now,const uint8_t*p,uint32_t n,uint8_t*out,uint32_t*out_bytes){uint32_t r,i,use;uint64_t t1,t2,t3,rtt;int64_t elapsed,processing,left,right,offset,applied;
 if(!out_bytes||!out)return CP_TIME_INVALID;*out_bytes=0;
 if(!p||n!=32||p[0]!=0x80||(p[1]!=210&&p[1]!=211)||p[2]||p[3]!=7||p[4]||p[5]||p[6]||p[7]){time_zero(out,32);return CP_TIME_INVALID;}
 /* Read before clearing: in-place packet replies are supported. */
 r=p[1];t1=time_read(p+8);t2=time_read(p+16);t3=time_read(p+24);time_zero(out,32);i=time_current(c,epoch,now);if(i)return i;
 if(r==210){time_header(out,211);time_write(out+8,t3);time_write(out+16,c->ntp);time_write(out+24,c->ntp);*out_bytes=32;return 0;}
 if(!c->waiting||now-c->pending_ms>=1000||t1!=c->pending)return CP_TIME_STALE;
 elapsed=time_delta(c->ntp,t1);processing=time_delta(t3,t2);left=time_delta(t2,t1);right=time_delta(t3,c->ntp);
 /* Reject bogus/ambiguous eras, negative processing/RTT and >one-day skew.
  * Bounded operands also make the signed average safe on a 32-bit target. */
 if(elapsed<0||elapsed>(INT64_C(10)<<32)||processing<0||processing>elapsed||time_abs(left)>(UINT64_C(86400)<<32)||time_abs(right)>(UINT64_C(86400)<<32))return CP_TIME_INVALID;
 c->waiting=0;c->pending=c->pending_ms=0;rtt=(uint64_t)(elapsed-processing);offset=(left+right)/2;c->samples++;
 if(rtt<c->best_rtt){c->best_rtt=rtt;c->best_offset=offset;}if(--c->picks)return 0;
 rtt=c->best_rtt;offset=c->best_offset;c->picks=2;c->best_rtt=UINT64_MAX;c->best_offset=0;use=1;
 for(i=0;i<8;i++)if(rtt>c->delays[i])use=0;c->delays[c->index]=rtt;c->index=(c->index+1)&7;if(!use)return 0;
 if(!c->synced||time_abs(offset)>time_ms(128)){applied=offset;c->synced=1;c->index=0;for(i=0;i<8;i++)c->delays[i]=UINT64_MAX;}
 else applied=offset/8;c->ntp+=(uint64_t)applied;c->adjustments++;return 0;
}
