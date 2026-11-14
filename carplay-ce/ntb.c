/* SPDX-FileCopyrightText: 2025-2026 Lasse Heitgres
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)
 * Translated/modified for Windows CE ARM, 2026. See NOTICE and LICENSE. */
#include "ntb.h"
static uint32_t cp_u16(const uint8_t*p){return p[0]|(uint32_t)p[1]<<8;}
static uint32_t cp_u32(const uint8_t*p){return cp_u16(p)|cp_u16(p+2)<<16;}
static void cp_put16(uint8_t*p,uint32_t n){p[0]=(uint8_t)n;p[1]=(uint8_t)(n>>8);}
static void cp_put32(uint8_t*p,uint32_t n){cp_put16(p,n);cp_put16(p+2,n>>16);}
static void cp_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
static int cp_overlap(uint32_t a,uint32_t n,uint32_t b,uint32_t m){return a<b+m&&b<a+n;}
const char*cp_ntb_legal_notice(void){return "Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)";}
uint32_t cp_ntb_parse(const uint8_t*p,uint32_t n,CP_NTB_VIEW*out){
 CP_NTB_VIEW v;uint32_t tables[CP_NTB_MAX_TABLES],sizes[CP_NTB_MAX_TABLES],nt=0,idx,block,i,j;
 if(!out)return CP_NTB_INVALID;cp_zero(out,sizeof *out);
 if(!p||n<12||n>CP_NTB_MAX_BYTES)return CP_NTB_INVALID;
 if(cp_u32(p)!=0x484d434eu||cp_u16(p+4)!=12)return CP_NTB_INVALID;
 block=cp_u16(p+8);idx=cp_u16(p+10);
 if(block<12||block>n||n-block>1)return CP_NTB_INVALID;
 if(n>block&&((block%512)!=0||p[block]!=0))return CP_NTB_INVALID;
 cp_zero(&v,sizeof v);v.sequence=cp_u16(p+6);v.block_bytes=block;
 while(idx){uint32_t size,next,end,off,terminated=0,sig;
  if(nt==CP_NTB_MAX_TABLES)return CP_NTB_LIMIT;
  if(idx<12||idx+12>block)return CP_NTB_INVALID;
  sig=cp_u32(p+idx);if(sig==0x314d434eu)return CP_NTB_CRC_UNSUPPORTED;if(sig!=0x304d434eu)return CP_NTB_INVALID;
  size=cp_u16(p+idx+4);next=cp_u16(p+idx+6);
  if(size<12||size%4||idx+size>block)return CP_NTB_INVALID;
  for(i=0;i<nt;i++)if(cp_overlap(idx,size,tables[i],sizes[i]))return CP_NTB_INVALID;
  tables[nt]=idx;sizes[nt++]=size;end=idx+size;
  for(off=idx+8;off<end;off+=4){uint32_t at=cp_u16(p+off),length=cp_u16(p+off+2);
   if(!at&&!length){terminated=1;continue;}
   if(terminated||!at||!length||at<12||at+length>block)return CP_NTB_INVALID;
   if(v.count==CP_NTB_MAX_FRAMES)return CP_NTB_LIMIT;
   v.offset[v.count]=at;v.length[v.count++]=length;
  }
  if(!terminated)return CP_NTB_INVALID;
  idx=next;
 }
 for(i=0;i<v.count;i++){
  for(j=0;j<nt;j++)if(cp_overlap(v.offset[i],v.length[i],tables[j],sizes[j]))return CP_NTB_INVALID;
  for(j=0;j<i;j++)if(cp_overlap(v.offset[i],v.length[i],v.offset[j],v.length[j]))return CP_NTB_INVALID;
 }
 if(!nt&&block!=12)return CP_NTB_INVALID;
 *out=v;return CP_NTB_OK;
}
uint32_t cp_ntb_build(const uint8_t*frame,uint32_t n,uint32_t sequence,uint8_t*out,uint32_t capacity,uint32_t*written){uint32_t block,total,i;uintptr_t a,b;
 if(!written)return CP_NTB_INVALID;*written=0;
 if(!frame||!out||!n||sequence>65535)return CP_NTB_INVALID;
 if(n>65535u-28u)return CP_NTB_LIMIT;
 block=28+n;total=block+(block%512==0);
 if(capacity<total)return CP_NTB_LIMIT;
 a=(uintptr_t)frame;b=(uintptr_t)out;
 if(a<=b?(uintptr_t)(b-a)<n:(uintptr_t)(a-b)<total)return CP_NTB_INVALID;
 cp_put32(out,0x484d434eu);cp_put16(out+4,12);cp_put16(out+6,sequence);cp_put16(out+8,block);cp_put16(out+10,12);
 cp_put32(out+12,0x304d434eu);cp_put16(out+16,16);cp_put16(out+18,0);cp_put16(out+20,28);cp_put16(out+22,n);cp_put32(out+24,0);
 for(i=0;i<n;i++)out[28+i]=frame[i];if(total>block)out[block]=0;
 *written=total;return CP_NTB_OK;
}
