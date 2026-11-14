/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)
 * Bounded C port of iap2-csm wire framing and wired identification profile. */
#include "csm.h"
static void csm_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
static void csm_copy(void*d,const void*s,uint32_t n){uint8_t*a=d;const uint8_t*b=s;while(n--)*a++=*b++;}
static uint32_t csm_u16(const uint8_t*p){return ((uint32_t)p[0]<<8)|p[1];}
static void csm_put16(uint8_t*p,uint32_t n){p[0]=(uint8_t)(n>>8);p[1]=(uint8_t)n;}
uint32_t cp_csm_params(const uint8_t*p,uint32_t n,CP_CSM_VIEW*v){uint32_t at=0,len;if(!v||(!p&&n))return CP_CSM_INVALID;csm_zero(v,sizeof *v);if(n>CP_CSM_MAX)return CP_CSM_LIMIT;v->bytes=n;
 while(at<n){if(n-at<4)goto bad;len=csm_u16(p+at);if(len<4||len>n-at)goto bad;if(v->count==CP_CSM_PARAMS){csm_zero(v,sizeof *v);return CP_CSM_LIMIT;}
  v->params[v->count++]=(CP_CSM_PARAM){csm_u16(p+at+2),at+4,len-4};at+=len;}
 return 0;
bad:csm_zero(v,sizeof *v);return CP_CSM_INVALID;
}
uint32_t cp_csm_parse(const uint8_t*p,uint32_t n,CP_CSM_VIEW*v){uint32_t i,r;if(!v)return CP_CSM_INVALID;csm_zero(v,sizeof *v);
 if(!p||n<6||n>CP_CSM_MAX||csm_u16(p)!=0x4040||csm_u16(p+2)!=n)return CP_CSM_INVALID;
 r=cp_csm_params(p+6,n-6,v);if(r)return r;v->id=csm_u16(p+4);v->bytes=n;for(i=0;i<v->count;i++)v->params[i].offset+=6;return 0;
}
const CP_CSM_PARAM*cp_csm_find(const CP_CSM_VIEW*v,uint32_t id){uint32_t i;if(!v||v->count>CP_CSM_PARAMS)return 0;for(i=0;i<v->count;i++)if(v->params[i].id==id)return &v->params[i];return 0;}
uint32_t cp_csm_utf8(const uint8_t*p,uint32_t n){uint32_t i=0,c,k,min;if(!p&&n)return CP_CSM_INVALID;
 while(i<n){c=p[i++];if(c<128)continue;if(c>=0xc2&&c<=0xdf){k=1;min=0x80;c&=31;}else if(c>=0xe0&&c<=0xef){k=2;min=0x800;c&=15;}else if(c>=0xf0&&c<=0xf4){k=3;min=0x10000;c&=7;}else return CP_CSM_INVALID;
  if(n-i<k)return CP_CSM_INVALID;while(k--){if((p[i]&0xc0)!=0x80)return CP_CSM_INVALID;c=(c<<6)|(p[i++]&63);}if(c<min||c>0x10ffff||(c>=0xd800&&c<=0xdfff))return CP_CSM_INVALID;}
 return 0;
}
uint32_t cp_csm_begin(CP_CSM_BUILD*b,uint32_t id){if(!b||id>65535)return CP_CSM_INVALID;b->bytes=6;b->error=0;csm_put16(b->data,0x4040);csm_put16(b->data+2,6);csm_put16(b->data+4,id);return 0;}
uint32_t cp_csm_add(CP_CSM_BUILD*b,uint32_t id,const uint8_t*p,uint32_t n){if(!b)return CP_CSM_INVALID;if(b->error)return b->error;
 if(b->bytes<6||b->bytes>CP_CSM_MAX||id>65535||(!p&&n)){b->error=CP_CSM_INVALID;return b->error;}
 if(n>CP_CSM_MAX-4||n+4>CP_CSM_MAX-b->bytes){b->error=CP_CSM_LIMIT;return b->error;}
 csm_put16(b->data+b->bytes,n+4);csm_put16(b->data+b->bytes+2,id);csm_copy(b->data+b->bytes+4,p,n);b->bytes+=n+4;csm_put16(b->data+2,b->bytes);return 0;
}
uint32_t cp_csm_string(CP_CSM_BUILD*b,uint32_t id,const char*s,uint32_t cap){uint32_t n=0;if(!b||!s)return CP_CSM_INVALID;while(n<cap&&s[n])n++;if(n==cap||cp_csm_utf8((const uint8_t*)s,n)){b->error=CP_CSM_INVALID;return b->error;}return cp_csm_add(b,id,(const uint8_t*)s,n+1);}
uint32_t cp_csm_identification(CP_CSM_BUILD*b,const CP_CSM_IDENTITY*i){CP_CSM_BUILD group;uint8_t scalar[2],sent[]={0x1d,1,0xaa,1,0xaa,3},received[]={0x1d,0,0x1d,2,0x1d,3,0xaa,0,0xaa,2,0xaa,4,0xaa,5};const char*strings[6];uint32_t k;
 if(!b||!i||i->usb_id>65535||i->usb_interface>255||i->supports_carplay>1)return CP_CSM_INVALID;
 strings[0]=i->name;strings[1]=i->model;strings[2]=i->manufacturer;strings[3]=i->serial;strings[4]=i->firmware;strings[5]=i->hardware;
 cp_csm_begin(b,0x1d01);for(k=0;k<6;k++){if(!strings[k][0]){b->error=CP_CSM_INVALID;return b->error;}cp_csm_string(b,k,strings[k],96);}
 cp_csm_add(b,6,sent,sizeof sent);cp_csm_add(b,7,received,sizeof received);scalar[0]=0;cp_csm_add(b,8,scalar,1);scalar[1]=0;cp_csm_add(b,9,scalar,2);
 if(!i->language[0])b->error=CP_CSM_INVALID;cp_csm_string(b,12,i->language,sizeof i->language);cp_csm_string(b,13,i->language,sizeof i->language);
 cp_csm_begin(&group,0);csm_put16(scalar,i->usb_id);cp_csm_add(&group,0,scalar,2);cp_csm_string(&group,1,"USB",4);cp_csm_add(&group,2,0,0);scalar[0]=(uint8_t)i->usb_interface;cp_csm_add(&group,3,scalar,1);
 if(i->supports_carplay)cp_csm_add(&group,4,0,0);cp_csm_add(&group,5,0,0);cp_csm_add(b,16,group.data+6,group.bytes-6);return b->error;
}
void cp_csm_stream_init(CP_CSM_STREAM*c,uint32_t epoch){if(!c)return;csm_zero(c,sizeof *c);c->epoch=epoch;c->need=6;if(!epoch)c->error=CP_CSM_INVALID;}
void cp_csm_stop(CP_CSM_STREAM*c){if(!c)return;csm_zero(c->data,sizeof c->data);c->bytes=c->ready=0;c->error=CP_CSM_DEAD;}
static uint32_t csm_fail(CP_CSM_STREAM*c,uint32_t r){cp_csm_stop(c);c->error=r;return r;}
uint32_t cp_csm_tick(CP_CSM_STREAM*c,uint32_t epoch,uint32_t now){if(!c)return CP_CSM_INVALID;if(c->epoch!=epoch)return CP_CSM_STALE;if(c->error)return c->error;if(c->bytes&&!c->ready&&now-c->last_byte>8000)return csm_fail(c,CP_CSM_DEAD);return 0;}
uint32_t cp_csm_feed(CP_CSM_STREAM*c,uint32_t epoch,const uint8_t*p,uint32_t n,uint32_t now,uint32_t*used){uint32_t r,k;CP_CSM_VIEW v;if(!used)return CP_CSM_INVALID;*used=0;if(!c||(!p&&n))return CP_CSM_INVALID;r=cp_csm_tick(c,epoch,now);if(r)return r;if(c->ready)return CP_CSM_WAIT;
 while(*used<n){k=c->need-c->bytes;if(k>n-*used)k=n-*used;csm_copy(c->data+c->bytes,p+*used,k);c->bytes+=k;*used+=k;c->last_byte=now;
  if(c->bytes==6&&c->need==6){c->need=csm_u16(c->data+2);if(csm_u16(c->data)!=0x4040||c->need<6)return csm_fail(c,CP_CSM_INVALID);if(c->need>CP_CSM_MAX)return csm_fail(c,CP_CSM_LIMIT);}
  if(c->bytes==c->need){r=cp_csm_parse(c->data,c->bytes,&v);if(r)return csm_fail(c,r);c->ready=1;return 0;}
 }
 return CP_CSM_WAIT;
}
uint32_t cp_csm_take(CP_CSM_STREAM*c,uint8_t*out,uint32_t cap,uint32_t*n){if(!c||!out||!n)return CP_CSM_INVALID;*n=0;if(c->error)return c->error;if(!c->ready)return CP_CSM_WAIT;if(cap<c->bytes)return CP_CSM_LIMIT;csm_copy(out,c->data,c->bytes);*n=c->bytes;c->bytes=c->ready=0;c->need=6;return 0;}
