/* Shared ARM/native binary command harness; never linked in production. */
#include "timing.h"
static CP_TIMING clock;
static uint32_t get32(const uint8_t*p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint64_t get64(const uint8_t*p){return get32(p)|((uint64_t)get32(p+4)<<32);}
static void put32(uint8_t*p,uint32_t v){uint32_t i;for(i=0;i<4;i++){p[i]=(uint8_t)v;v>>=8;}}
static void put64(uint8_t*p,uint64_t v){put32(p,(uint32_t)v);put32(p+4,(uint32_t)(v>>32));}
void timing_fixture(const uint8_t*in,uint8_t*out){uint32_t i,r=CP_TIME_INVALID,n=0,op=get32(in),epoch=get32(in+4),now=get32(in+8),erased=1;uint64_t v=0;
 for(i=0;i<128;i++)out[i]=0;
 if(op==0)r=cp_timing_begin(&clock,epoch,now,get64(in+16));
 else if(op==1){r=cp_timing_request(&clock,epoch,now,out+64);if(!r)n=32;}
 else if(op==2)r=cp_timing_packet(&clock,epoch,now,in+24,get32(in+12),out+64,&n);
 else if(op==3)r=cp_timing_now(&clock,epoch,now,&v);
 else if(op==4){cp_timing_stop(&clock);r=0;}
 else if(op==5){for(i=0;i<32;i++)out[64+i]=in[24+i];r=cp_timing_packet(&clock,epoch,now,out+64,get32(in+12),out+64,&n);}
 put32(out,r);put32(out+4,n);put64(out+8,clock.ntp);put64(out+16,clock.pending);put64(out+24,clock.best_rtt);put64(out+32,(uint64_t)clock.best_offset);
 put32(out+40,clock.last_ms);put32(out+44,clock.active);put32(out+48,clock.waiting);put32(out+52,clock.synced);put32(out+56,clock.samples);put32(out+60,clock.adjustments);
 put32(out+96,clock.picks);put32(out+100,clock.index);put32(out+104,clock.pending_ms);put32(out+108,clock.epoch);put32(out+112,sizeof clock);
 for(i=0;i<sizeof clock;i++)if(((const uint8_t*)&clock)[i])erased=0;put32(out+116,erased);put32(out+120,clock.remainder);
}
uint8_t timing_command[64],timing_result[128];
uint32_t Run(uint32_t unused){(void)unused;timing_fixture(timing_command,timing_result);return get32(timing_result);}
