/* SPDX-License-Identifier: GPL-3.0-or-later
 * Wire schema based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). */
#include "session-wire.h"
static void sw_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
static uint32_t sw_scalar(const uint8_t*p,uint32_t n){uint32_t v=0;while(n--)v=(v<<8)|*p++;return v;}
static uint32_t sw_text(const uint8_t*f,uint32_t off,uint32_t n,CP_SESSION_TEXT*t){uint32_t i;if(!n||f[off+n-1])return CP_CSM_INVALID;for(i=0;i+1<n;i++)if(!f[off+i])return CP_CSM_INVALID;if(cp_csm_utf8(f+off,n-1))return CP_CSM_INVALID;t->offset=off;t->bytes=n-1;return 0;}
/* group kind: 0/1 availability, 2/3 start, 4 asset */
static uint32_t sw_group(const uint8_t*f,uint32_t off,uint32_t n,uint32_t kind,CP_SESSION_WIRE*out){CP_CSM_VIEW v;uint32_t r,i,seen=0,id,b,at,bit,type,k,len,max=kind<2?1:kind==2?0:kind==3?4:1;CP_SESSION_TEXT*t;
 r=cp_csm_params(f+off,n,&v);if(r)return r;
 for(i=0;i<v.count;i++){CP_CSM_PARAM*p=&v.params[i];id=p->id;b=p->bytes;at=off+p->offset;if(id>max)continue;bit=1u<<id;
  if(seen&bit)return CP_CSM_INVALID;seen|=bit;
  if(kind<2){CP_SESSION_AVAIL*a=&out->availability[kind];if(id==0){if(b!=1||f[at]>1)return CP_CSM_INVALID;a->has_available=1;a->available=f[at];}else{r=sw_text(f,at,b,&a->identifier);if(r)return r;}}
  else if((kind==2&&id==0)||(kind==3&&id==3)){type=kind-2;if(!b)return CP_CSM_INVALID;for(k=0;k<b;k+=len){len=0;while(len<b-k&&f[at+k+len])len++;if(len==b-k)return CP_CSM_INVALID;len++;if(out->ip_count[type]==CP_SESSION_IPS)return CP_CSM_LIMIT;t=&out->ip[type][out->ip_count[type]++];r=sw_text(f,at+k,len,t);if(r)return r;}}
  else if(kind==3){out->wireless_present|=bit;if(id<2){t=id?&out->passphrase:&out->ssid;r=sw_text(f,at,b,t);if(r)return r;}else{if(b!=1)return CP_CSM_INVALID;if(id==2)out->channel=f[at];else{if(f[at]!=3&&f[at]!=4)return CP_CSM_INVALID;out->security=f[at];}}}
  else if(kind==4){if(!id){r=sw_text(f,at,b,&out->asset_id);if(r)return r;}else{if(b!=4)return CP_CSM_INVALID;out->asset_version=sw_scalar(f+at,b);}}
 }
 if(kind==4&&seen!=3)return CP_CSM_INVALID;return 0;
}
uint32_t cp_session_decode(const uint8_t*f,uint32_t n,CP_SESSION_WIRE*out){CP_CSM_VIEW v;uint32_t r,i,id,b,at,bit,max;CP_SESSION_TEXT*t;
 if(!out)return CP_CSM_INVALID;sw_zero(out,sizeof *out);r=cp_csm_parse(f,n,&v);if(r)return r;
 if(v.id!=0x4300&&v.id!=0x4301&&v.id!=0x4e0d&&v.id!=0x4e0e)return CP_CSM_INVALID;out->id=v.id;max=v.id==0x4301?8:v.id==0x4e0d?0:1;
 for(i=0;i<v.count;i++){CP_CSM_PARAM*p=&v.params[i];id=p->id;b=p->bytes;at=p->offset;if(id>max)continue;bit=1u<<id;if(out->present&bit){r=CP_CSM_INVALID;goto bad;}out->present|=bit;
  if(v.id==0x4300){out->availability[id].present=1;r=sw_group(f,at,b,id,out);if(r)goto bad;}
  else if(v.id==0x4301){if(id<2||id==7){r=sw_group(f,at,b,id==7?4:id+2,out);if(r)goto bad;}
   else if(id==2||id==8){if(b!=(id==2?4u:1u)||(id==8&&f[at]>1)){r=CP_CSM_INVALID;goto bad;}if(id==2)out->port=sw_scalar(f+at,b);else out->mutual_authentication=f[at];}
   else{t=id==3?&out->device_id:id==4?&out->public_key:id==5?&out->source_version:&out->sdk_version;r=sw_text(f,at,b,t);if(r)goto bad;}}
  else if(v.id==0x4e0d){if(b!=1||f[at]>1){r=CP_CSM_INVALID;goto bad;}out->availability[1].has_available=1;out->availability[1].available=f[at];}
  else{r=sw_text(f,at,b,id?&out->usb_id:&out->bluetooth_id);if(r)goto bad;}
 }
 if((v.id==0x4e0d&&out->present!=1)||(v.id==0x4e0e&&out->present!=3)){r=CP_CSM_INVALID;goto bad;}return 0;
bad:sw_zero(out,sizeof *out);return r;
}
static uint32_t sw_fail(CP_CSM_BUILD*b,uint32_t r){if(b){sw_zero(b,sizeof *b);b->error=r;}return r;}
uint32_t cp_session_wired_availability(CP_CSM_BUILD*b,uint32_t available,const char*usb,uint32_t cap){CP_CSM_BUILD g;uint32_t r;uint8_t a=(uint8_t)available;if(!b)return CP_CSM_INVALID;if(available>1)return sw_fail(b,CP_CSM_INVALID);
 cp_csm_begin(&g,0);cp_csm_add(&g,0,&a,1);if(usb)cp_csm_string(&g,1,usb,cap);if(g.error)return sw_fail(b,g.error);cp_csm_begin(b,0x4300);r=cp_csm_add(b,0,g.data+6,g.bytes-6);if(r)return sw_fail(b,r);return 0;
}
uint32_t cp_session_wired_start(CP_CSM_BUILD*b,const char*const*ips,uint32_t count,uint32_t cap,uint32_t port,const char*device,uint32_t dcap){CP_CSM_BUILD g;uint32_t i,r;uint8_t p[4];if(!b)return CP_CSM_INVALID;if(count>CP_SESSION_IPS)return sw_fail(b,CP_CSM_LIMIT);if(count&&!ips)return sw_fail(b,CP_CSM_INVALID);
 cp_csm_begin(&g,0);if(count)cp_csm_add(&g,0,0,0);
 for(i=0;i<count;i++){uint32_t n=0,k;if(!ips[i])return sw_fail(b,CP_CSM_INVALID);while(n<cap&&ips[i][n])n++;if(n==cap||cp_csm_utf8((const uint8_t*)ips[i],n))return sw_fail(b,CP_CSM_INVALID);if(n+1>CP_CSM_MAX-g.bytes)return sw_fail(b,CP_CSM_LIMIT);for(k=0;k<=n;k++)g.data[g.bytes++]=(uint8_t)ips[i][k];}
 if(count){g.data[2]=(uint8_t)(g.bytes>>8);g.data[3]=(uint8_t)g.bytes;g.data[6]=(uint8_t)((g.bytes-6)>>8);g.data[7]=(uint8_t)(g.bytes-6);}
 cp_csm_begin(b,0x4301);cp_csm_add(b,0,g.data+6,g.bytes-6);p[0]=(uint8_t)(port>>24);p[1]=(uint8_t)(port>>16);p[2]=(uint8_t)(port>>8);p[3]=(uint8_t)port;cp_csm_add(b,2,p,4);if(device){r=cp_csm_string(b,3,device,dcap);if(r)return sw_fail(b,r);}if(b->error)return sw_fail(b,b->error);return 0;
}
