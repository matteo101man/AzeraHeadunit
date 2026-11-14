/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)
 * Negotiated CE NCM layout, bounds and ownership checks added 2026. */
#include "ncm.h"
static uint32_t ncm16(const uint8_t*p){return p[0]|(uint32_t)p[1]<<8;}
static uint32_t ncm32(const uint8_t*p){return ncm16(p)|ncm16(p+2)<<16;}
static void ncm_put16(uint8_t*p,uint32_t n){p[0]=(uint8_t)n;p[1]=(uint8_t)(n>>8);}
static void ncm_put32(uint8_t*p,uint32_t n){ncm_put16(p,n);ncm_put16(p+2,n>>16);}
static void ncm_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
static int ncm_pow(uint32_t n){return n>=4&&n<=32768&&!(n&(n-1));}
static uint32_t ncm_min(uint32_t a,uint32_t b){return a<b?a:b;}
static uint32_t ncm_ndp(uint32_t alignment){return (12+alignment-1)&~(alignment-1);}
static uint32_t ncm_frame(uint32_t ndp,uint32_t divisor,uint32_t remainder){
 uint32_t at=ndp+16;return at+((remainder-(at+14))&(divisor-1));
}
static int ncm_side(uint32_t max,uint32_t divisor,uint32_t remainder,uint32_t alignment,uint32_t frame){
 return max>=2048&&max<=32768&&ncm_pow(divisor)&&ncm_pow(alignment)&&remainder<divisor&&
  frame>=14&&frame<=32740&&ncm_frame(ncm_ndp(alignment),divisor,remainder)+frame<=max;
}
static int ncm_valid(const CP_NCM_PARAMS*p){return p&&(p->formats&1)&&
 ncm_side(p->rx_max,p->rx_divisor,p->rx_remainder,p->rx_alignment,p->frame_max)&&
 ncm_side(p->tx_max,p->tx_divisor,p->tx_remainder,p->tx_alignment,p->frame_max)&&
 p->formats<=65535&&p->max_tx_datagrams<=65535;}
uint32_t cp_ncm_parameters(const uint8_t*p,uint32_t n,uint32_t frame,CP_NCM_PARAMS*out){CP_NCM_PARAMS v;
 if(!out)return CP_NCM_INVALID;ncm_zero(out,sizeof *out);
 if(!p||n!=28||ncm16(p)!=28||ncm16(p+14)||frame<14||frame>32740)return CP_NCM_INVALID;
 ncm_zero(&v,sizeof v);v.formats=ncm16(p+2);if(!(v.formats&1))return CP_NCM_UNSUPPORTED;
 if(ncm32(p+4)<2048||ncm32(p+16)<2048)return CP_NCM_INVALID;
 v.rx_max=ncm_min(ncm32(p+4),16384);v.tx_max=ncm_min(ncm32(p+16),32768);
 v.rx_divisor=ncm16(p+8);v.rx_remainder=ncm16(p+10);v.rx_alignment=ncm16(p+12);
 v.tx_divisor=ncm16(p+20);v.tx_remainder=ncm16(p+22);v.tx_alignment=ncm16(p+24);
 v.frame_max=frame;v.max_tx_datagrams=ncm16(p+26);
 if(!ncm_side(v.rx_max,v.rx_divisor,v.rx_remainder,v.rx_alignment,frame))v.rx_max=ncm_min(ncm32(p+4),32768);
 if(!ncm_valid(&v))return CP_NCM_INVALID;*out=v;return CP_NCM_OK;
}
uint32_t cp_ncm_build(const CP_NCM_PARAMS*p,const uint8_t*frame,uint32_t n,uint32_t seq,uint8_t*out,uint32_t cap,uint32_t*written){
 uint32_t ndp,at,block,total,i;uintptr_t a,b;
 if(!written)return CP_NCM_INVALID;*written=0;
 if(!ncm_valid(p)||!frame||!out||n<14||seq>65535)return CP_NCM_INVALID;
 if(n>p->frame_max)return CP_NCM_LIMIT;
 ndp=ncm_ndp(p->tx_alignment);at=ncm_frame(ndp,p->tx_divisor,p->tx_remainder);block=at+n;
 total=block+(block%512==0&&block<p->tx_max&&block<cap);
 if(block>p->tx_max||total>cap)return CP_NCM_LIMIT;
 a=(uintptr_t)frame;b=(uintptr_t)out;
 if(a<=b?(uintptr_t)(b-a)<n:(uintptr_t)(a-b)<total)return CP_NCM_INVALID;
 ncm_zero(out,at);ncm_put32(out,0x484d434e);ncm_put16(out+4,12);ncm_put16(out+6,seq);
 ncm_put16(out+8,block);ncm_put16(out+10,ndp);ncm_put32(out+ndp,0x304d434e);
 ncm_put16(out+ndp+4,16);ncm_put16(out+ndp+8,at);ncm_put16(out+ndp+10,n);
 for(i=0;i<n;i++)out[at+i]=frame[i];if(total>block)out[block]=0;*written=total;return CP_NCM_OK;
}
uint32_t cp_ncm_parse(const CP_NCM_PARAMS*p,const uint8_t*in,uint32_t n,CP_NTB_VIEW*out){CP_NTB_VIEW v;uint32_t r,i,idx;
 if(!out)return CP_NCM_INVALID;ncm_zero(out,sizeof *out);
 if(!ncm_valid(p)||!in)return CP_NCM_INVALID;
 if(n>p->rx_max)return CP_NCM_LIMIT;
 r=cp_ntb_parse(in,n,&v);if(r)return r==CP_NTB_CRC_UNSUPPORTED?CP_NCM_UNSUPPORTED:CP_NCM_INVALID;
 idx=ncm16(in+10);while(idx){if(idx%p->rx_alignment)return CP_NCM_INVALID;idx=ncm16(in+idx+6);}
 for(i=0;i<v.count;i++)if(v.length[i]<14||v.length[i]>p->frame_max||
  (v.offset[i]+14)%p->rx_divisor!=p->rx_remainder)return CP_NCM_INVALID;
 *out=v;return CP_NCM_OK;
}
