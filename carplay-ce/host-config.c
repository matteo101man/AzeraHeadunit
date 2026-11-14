/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "host-config.h"
extern int RegOpenKeyExW(void*,const uint16_t*,uint32_t,uint32_t,void**);
extern int RegQueryValueExW(void*,const uint16_t*,uint32_t*,uint32_t*,uint8_t*,uint32_t*);
extern int RegCloseKey(void*);
static void chc_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
uint32_t cp_host_config_valid(const CP_HOST_CONFIG*c){uint32_t i,n,start=1;const uint16_t*d;if(!c||c->enabled>1||(c->backend_flags&~3u))return 0;d=c->store_directory;
 for(n=0;n<220&&d[n];n++);if(n==220)return 0;if(!n)return !c->enabled;if(d[0]!='\\'||d[1]=='\\'||d[n-1]=='\\'||(c->enabled&&c->backend_flags!=3))return 0;
 for(i=1;i<=n;i++){uint16_t ch=d[i];if(ch=='\\'||!ch){if(i==start||d[i-1]=='.'||d[i-1]==' ')return 0;start=i+1;}else if(ch<32||ch=='/'||ch==':'||ch=='*'||ch=='?'||ch=='"'||ch=='<'||ch=='>'||ch=='|')return 0;}return 1;
}
uint32_t cp_ce_host_config_close(CP_HOST_CONFIG_READER*c){int r;if(!c)return CP_HOST_INVALID;if(c->key){r=RegCloseKey(c->key);if(r){c->os_error=(uint32_t)r;return CP_HOST_IO;}c->key=0;}return 0;}
static uint32_t chc_dword(CP_HOST_CONFIG_READER*c,const uint16_t*name,uint32_t*out){uint32_t type=0,bytes=4;int r=RegQueryValueExW(c->key,name,0,&type,(uint8_t*)out,&bytes);if(r){c->os_error=(uint32_t)r;return CP_HOST_IO;}return type==4&&bytes==4?0:CP_HOST_INVALID;}
uint32_t cp_ce_host_config_read(CP_HOST_CONFIG_READER*c,CP_HOST_CONFIG*out){uint32_t version=0,type=0,bytes=440,r=0,i;int error;if(!c||!out||c->key)return CP_HOST_INVALID;chc_zero(out,sizeof(*out));c->os_error=0;
 error=RegOpenKeyExW((void*)0x80000002u,CP_HOST_KEY,0,0,&c->key);if(error){c->key=0;c->os_error=(uint32_t)error;return error==2?0:CP_HOST_IO;}
 r=chc_dword(c,(const uint16_t*)L"Version",&version);if(!r&&version!=1)r=CP_HOST_INVALID;
 if(!r)r=chc_dword(c,(const uint16_t*)L"Enabled",&out->enabled);if(!r)r=chc_dword(c,(const uint16_t*)L"BackendFlags",&out->backend_flags);
 if(!r){error=RegQueryValueExW(c->key,(const uint16_t*)L"StoreDirectory",0,&type,(uint8_t*)out->store_directory,&bytes);
  if(error==2&&!out->enabled){out->store_directory[0]=0;}else if(error){c->os_error=(uint32_t)error;r=CP_HOST_IO;}else if(type!=1||bytes<2||bytes>440||(bytes&1)||out->store_directory[bytes/2-1])r=CP_HOST_INVALID;
  else for(i=0;i+1<bytes/2;i++)if(!out->store_directory[i])r=CP_HOST_INVALID;
 }
 if(!r&&!cp_host_config_valid(out))r=CP_HOST_INVALID;if(cp_ce_host_config_close(c))r=CP_HOST_IO;if(r)chc_zero(out,sizeof(*out));return r;
}
