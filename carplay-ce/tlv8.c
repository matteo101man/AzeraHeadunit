/* SPDX-License-Identifier: GPL-3.0-or-later
 * Fragment/separator semantics based on LIVI tlv8.rs by Lasse Heitgres. */
#include "tlv8.h"
void cp_tlv8_clear(CP_TLV8*c){volatile uint8_t*p=(volatile uint8_t*)c;uint32_t i;if(!c)return;for(i=0;i<sizeof(*c);i++)p[i]=0;}
static uint32_t tlv_fail(CP_TLV8*c,uint32_t error){cp_tlv8_clear(c);c->error=error;return error;}
uint32_t cp_tlv8_encode(CP_TLV8*c,const CP_TLV_ITEM*items,uint32_t count){uint32_t i,n,total=0,off,part,j;
 if(!c)return CP_TLV_INVALID;cp_tlv8_clear(c);if(count>CP_TLV_ITEMS)return tlv_fail(c,CP_TLV_LIMIT);if(count&&!items)return tlv_fail(c,CP_TLV_INVALID);
 /* Preflight before any output: bound arithmetic and reject every bad item. */
 for(i=0;i<count;i++){
  n=items[i].bytes;if(items[i].kind>255||(n&&!items[i].data))return tlv_fail(c,CP_TLV_INVALID);
  if(n>CP_TLV_CAP)return tlv_fail(c,CP_TLV_LIMIT);
  total+=n+2*(n?(n+254)/255:1)+(i&&items[i-1].kind==items[i].kind?2:0);
  if(total>CP_TLV_CAP)return tlv_fail(c,CP_TLV_LIMIT);
 }
 for(i=0;i<count;i++){
  if(i&&items[i-1].kind==items[i].kind){c->data[c->bytes++]=255;c->data[c->bytes++]=0;}
  off=0;do{part=items[i].bytes-off;if(part>255)part=255;c->data[c->bytes++]=(uint8_t)items[i].kind;c->data[c->bytes++]=(uint8_t)part;
   for(j=0;j<part;j++)c->data[c->bytes++]=items[i].data[off+j];off+=part;
  }while(off<items[i].bytes);
 }return CP_TLV_OK;
}
uint32_t cp_tlv8_decode(CP_TLV8*c,const uint8_t*p,uint32_t bytes){uint32_t at=0,kind,n,i,last=256,last_bytes=0;CP_TLV_FIELD*f;
 if(!c)return CP_TLV_INVALID;cp_tlv8_clear(c);if(bytes>CP_TLV_CAP)return tlv_fail(c,CP_TLV_LIMIT);if(bytes&&!p)return tlv_fail(c,CP_TLV_INVALID);
 while(at<bytes){
  if(bytes-at<2)return tlv_fail(c,CP_TLV_INVALID);kind=p[at++];n=p[at++];if(n>bytes-at)return tlv_fail(c,CP_TLV_INVALID);
  f=&c->fields[kind];if(kind!=last||last_bytes!=255){f->offset=c->bytes;f->bytes=0;f->present=1;}
  for(i=0;i<n;i++)c->data[c->bytes++]=p[at+i];f->bytes+=n;at+=n;last=kind;last_bytes=n;
 }return CP_TLV_OK;
}
const uint8_t*cp_tlv8_get(const CP_TLV8*c,uint32_t kind,uint32_t*bytes){if(bytes)*bytes=0;if(!c||c->error||kind>255||!c->fields[kind].present)return 0;if(bytes)*bytes=c->fields[kind].bytes;return c->data+c->fields[kind].offset;}
