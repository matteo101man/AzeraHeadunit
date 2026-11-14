/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI) */
#include "ce-ncm-discovery.h"
static uint32_t nd16(const uint8_t*p){return p[0]|(uint32_t)p[1]<<8;}
static uint32_t nd32(const uint8_t*p){return nd16(p)|(nd16(p+2)<<16);}
static void nd_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
static int nd_equal(const uint8_t*a,const uint8_t*b,uint32_t n){while(n--)if(*a++!=*b++)return 0;return 1;}
static int nd_range(const void*p,uint32_t n){return p&&(uintptr_t)p<=UINTPTR_MAX-n;}
static const uint8_t*nd_device(CP_CE_IO*io,const CP_CE_NCM_ID*id){
 const uint8_t*(*get)(CPIO_HANDLE)=(const uint8_t*(*)(CPIO_HANDLE))io->api.fn[12];const uint8_t*d=get(io->device),*c;
 if(!nd_range(d,32)||nd32(d)!=32||d[4]!=18||d[5]!=1||!d[21]||d[21]>8||
  nd16(d+12)!=id->vid||nd16(d+14)!=id->pid||nd16(d+16)!=id->release)return 0;
 c=(const uint8_t*)(uintptr_t)nd32(d+28);
 if(!nd_range(c,32)||nd32(c)!=32||c[4]!=9||c[5]!=2||c[9]!=id->configuration)return 0;
 return d;
}
uint32_t cp_ce_ncm_discover(CP_CE_IO*io,const CP_CE_NCM_ID*id,CP_CE_NCM_DISCOVERY*out,uint32_t timeout){
 uint8_t raw[4096],header[9],values[8]={0};const uint8_t*d,*control,*ends;
 CP_CE_NCM_DISCOVERY v;CP_CE_MATCH match;CPIO_REQUEST q;uint32_t i,j,n=0,r,total=0,selected=0,seen=0,requests=0;
 const uint8_t*(*find)(const void*,uint8_t,uint8_t);
 if(!out)return CP_FIND_INVALID;nd_zero(out,sizeof *out);nd_zero(&v,sizeof v);
 if(!io||!id||!io->device||!io->api.fn[12]||!io->api.fn[6]||io->opened||io->pending||io->retained||timeout<1||timeout>30000||
  id->vid>65535||id->pid>65535||id->release>65535||!id->configuration||id->configuration>255||
  (id->control_hint!=CP_NCM_ANY&&id->control_hint>255)||(id->alt_hint!=CP_NCM_ANY&&(!id->alt_hint||id->alt_hint>255)))return CP_FIND_INVALID;
 d=nd_device(io,id);if(!d)return CP_FIND_INVALID;
 for(i=0;i<d[21];i++){
  q=(CPIO_REQUEST){0x80,6,(uint16_t)(0x0200|i),0,9};requests++;
  r=cp_ceio_control(io,&q,raw,sizeof raw,timeout,&n);if(r){out->io_result=r;r=CP_FIND_IO;goto failed;}
  if(n!=9||raw[0]!=9||raw[1]!=2||nd16(raw+2)<9||!raw[5]){r=CP_FIND_INVALID;goto failed;}
  for(j=0;j<i;j++)if(values[j]==raw[5]){r=CP_FIND_INVALID;goto failed;}values[i]=raw[5];
  if(raw[5]==id->configuration){seen++;selected=i;total=nd16(raw+2);for(j=0;j<9;j++)header[j]=raw[j];}
 }
 if(!seen){r=CP_FIND_MISSING;goto failed;}if(seen!=1){r=CP_FIND_AMBIGUOUS;goto failed;}
 if(total>sizeof raw){r=CP_FIND_UNSUPPORTED;goto failed;}
 q=(CPIO_REQUEST){0x80,6,(uint16_t)(0x0200|selected),0,(uint16_t)total};requests++;
 r=cp_ceio_control(io,&q,raw,sizeof raw,timeout,&n);if(r){out->io_result=r;r=CP_FIND_IO;goto failed;}
 if(n!=total||!nd_equal(raw,header,9)){r=CP_FIND_INVALID;goto failed;}
 r=cp_ncm_find(raw,n,id->configuration,id->control_hint,id->alt_hint,&v.function);if(r)goto failed;
 d=nd_device(io,id);if(!d){r=CP_FIND_INVALID;goto failed;}
 match=(CP_CE_MATCH){id->vid,id->pid,id->release,id->configuration,v.function.data,v.function.alt,10,0,
  v.function.data_protocol,v.function.in[2],v.function.out[2]};
 r=cp_ce_cache_bulk(d,&match,&v.bulk);
 if(r||!nd_equal(v.bulk.in,v.function.in,7)||!nd_equal(v.bulk.out,v.function.out,7)){r=CP_FIND_INVALID;goto failed;}
 find=(const uint8_t*(*)(const void*,uint8_t,uint8_t))io->api.fn[6];control=find(d,(uint8_t)v.function.control,0);
 if(!nd_range(control,28)||nd32(control)!=28||control[4]!=9||control[5]!=4||control[6]!=v.function.control||control[7]||
  control[8]!=(v.function.notify[0]?1u:0u)||control[9]!=2||control[10]!=13||control[11]!=v.function.control_protocol){r=CP_FIND_INVALID;goto failed;}
 if(v.function.notify[0]){ends=(const uint8_t*)(uintptr_t)nd32(control+20);
  if(!nd_range(ends,20)||nd32(ends)!=20||!nd_equal(ends+4,v.function.notify,7)){r=CP_FIND_INVALID;goto failed;}
 }
 v.configuration_index=selected;v.configuration_value=id->configuration;v.control_requests=requests;v.native_cache_checked=1;*out=v;return CP_FIND_OK;
failed:out->control_requests=requests;return r;
}
