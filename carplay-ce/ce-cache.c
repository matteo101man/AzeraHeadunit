/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI), see NOTICE.
 * Original CE6 target ABI: device32/config32/interface28/endpoint20 bytes.
 */
#include "ce-cache.h"
static uint32_t cc32(const uint8_t*p){return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint32_t cc16(const uint8_t*p){return p[0]|(uint32_t)p[1]<<8;}
static void cc_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
static int cc_extent(const void*p,uint32_t n){return p&&(uintptr_t)p<=UINTPTR_MAX-n;}
static int cc_endpoint(const uint8_t*p){uint32_t n=cc16(p+4);return p[0]==7&&p[1]==5&&p[3]==2&&!(p[2]&0x70)&&(p[2]&15)&&(n==8||n==16||n==32||n==64||n==512);}
uint32_t cp_ce_cache_bulk(const void*device,const CP_CE_MATCH*m,CP_CE_BULK_PAIR*out){
 const uint8_t*d=device,*c,*interfaces,*found=0,*ends,*p;CP_CE_BULK_PAIR result;uint32_t n,i,j,seen=0;
 if(!out)return CP_CACHE_INVALID;cc_zero(out,sizeof(*out));cc_zero(&result,sizeof result);
 if(!device||!m||m->vid>65535||m->pid>65535||m->release>65535||m->configuration>255||!m->configuration||m->number>255||m->alt>255||m->klass>255||m->subclass>255||m->protocol>255||m->in_address>255||m->out_address>255||!(m->in_address&128)||(m->out_address&128))return CP_CACHE_INVALID;
 if(!cc_extent(d,32)||cc32(d)!=32||d[4]!=18||d[5]!=1||!d[21]||d[21]>8)return CP_CACHE_INVALID;
 if(cc16(d+12)!=m->vid||cc16(d+14)!=m->pid||cc16(d+16)!=m->release)return CP_CACHE_MISMATCH;
 c=(const uint8_t*)(uintptr_t)cc32(d+28);
 if(!cc_extent(c,32)||cc32(c)!=32||c[4]!=9||c[5]!=2)return CP_CACHE_INVALID;
 if(c[9]!=m->configuration)return CP_CACHE_MISMATCH;
 n=cc32(c+20);interfaces=(const uint8_t*)(uintptr_t)cc32(c+24);
 if(!n||n>64||!cc_extent(interfaces,n*28))return CP_CACHE_INVALID;
 for(i=0;i<n;i++){p=interfaces+i*28;if(cc32(p)!=28||p[4]!=9||p[5]!=4)return CP_CACHE_INVALID;
  if(p[6]==m->number&&p[7]==m->alt){if(found)return CP_CACHE_INVALID;found=p;}
 }
 if(!found)return CP_CACHE_MISSING;
 if(found[8]!=2||found[9]!=m->klass||found[10]!=m->subclass||found[11]!=m->protocol)return CP_CACHE_MISMATCH;
 ends=(const uint8_t*)(uintptr_t)cc32(found+20);if(!cc_extent(ends,40))return CP_CACHE_INVALID;
 for(i=0;i<2;i++){p=ends+i*20;if(cc32(p)!=20||!cc_endpoint(p+4))return CP_CACHE_INVALID;
  if(p[6]==m->in_address){if(seen&1)return CP_CACHE_INVALID;for(j=0;j<7;j++)result.in[j]=p[4+j];seen|=1;}
  else if(p[6]==m->out_address){if(seen&2)return CP_CACHE_INVALID;for(j=0;j<7;j++)result.out[j]=p[4+j];seen|=2;}
  else return CP_CACHE_MISMATCH;
 }
 if(seen!=3)return CP_CACHE_MISSING;result.number=m->number;result.alt=m->alt;
 for(i=0;i<sizeof result;i++)((uint8_t*)out)[i]=((const uint8_t*)&result)[i];return CP_CACHE_OK;
}
