/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "host-binding.h"
extern void*CreateMutexW(void*,int,const uint16_t*);
extern void*CreateFileMappingW(void*,void*,uint32_t,uint32_t,uint32_t,const uint16_t*);
extern void*MapViewOfFile(void*,uint32_t,uint32_t,uint32_t,uint32_t);
extern uint32_t WaitForSingleObject(void*,uint32_t);
extern int ReleaseMutex(void*);extern int UnmapViewOfFile(void*);extern int CloseHandle(void*);
static void chb_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
static uint32_t chb_leave(CP_CE_HOST_BINDING*c,uint32_t r){if(c->locked){if(!ReleaseMutex(c->mutex))return CP_APP_BUSY;c->locked=0;}return r;}
static uint32_t chb_open(CP_CE_HOST_BINDING*c){uint32_t r;if(c->locked)return chb_leave(c,CP_APP_BUSY);
 if(!c->mutex){c->mutex=CreateMutexW(0,0,CP_HOST_BINDING_GATE);if(!c->mutex)return CP_APP_NOT_READY;}
 if(!c->mapping){c->mapping=CreateFileMappingW((void*)0xffffffffu,0,4,0,sizeof(CP_HOST_DESCRIPTOR),CP_HOST_BINDING_MAP);if(!c->mapping)return CP_APP_NOT_READY;}
 if(!c->shared){c->shared=MapViewOfFile(c->mapping,2,0,0,sizeof(CP_HOST_DESCRIPTOR));if(!c->shared)return CP_APP_NOT_READY;}
 r=WaitForSingleObject(c->mutex,0);if(r==0||r==0x80)c->locked=1;if(r==0x80)return chb_leave(c,CP_APP_STALE);return r?CP_APP_BUSY:0;
}
static uint32_t chb_valid(const CP_HOST_DESCRIPTOR*d){return d->magic==0x48425a41&&d->bytes==sizeof(*d)&&d->version==1&&d->session&&cp_host_config_valid(&d->config);}
uint32_t cp_ce_host_binding_publish(CP_CE_HOST_BINDING*c,uint32_t session,const CP_HOST_CONFIG*config){uint32_t r,i;if(!c||!session||!config||!cp_host_config_valid(config)||c->owner||c->session)return CP_APP_INVALID;r=chb_open(c);if(r)return r;
 if(c->shared->magic){if(!chb_valid(c->shared))return chb_leave(c,CP_APP_INVALID);}else{const uint8_t*p=(const uint8_t*)c->shared;for(i=0;i<sizeof(*c->shared);i++)if(p[i])return chb_leave(c,CP_APP_INVALID);}
 chb_zero(c->shared,sizeof(*c->shared));c->shared->bytes=sizeof(*c->shared);c->shared->version=1;c->shared->session=session;c->shared->config=*config;c->shared->magic=0x48425a41;c->session=session;c->owner=1;return chb_leave(c,0);
}
uint32_t cp_ce_host_binding_read(CP_CE_HOST_BINDING*c,uint32_t session,CP_HOST_CONFIG*out){uint32_t r;if(out)chb_zero(out,sizeof(*out));if(!c||!out||!session||c->owner)return CP_APP_INVALID;r=chb_open(c);if(r)return r;
 if(!chb_valid(c->shared))r=CP_APP_NOT_READY;else if(c->shared->session!=session)r=CP_APP_STALE;else if(!c->shared->config.enabled)r=CP_APP_NOT_READY;else{*out=c->shared->config;c->session=session;r=0;}
 r=chb_leave(c,r);if(r)chb_zero(out,sizeof(*out));return r;
}
uint32_t cp_ce_host_binding_close(CP_CE_HOST_BINDING*c){uint32_t r;if(!c)return CP_APP_INVALID;if(c->locked&&chb_leave(c,0))return CP_APP_BUSY;
 if(c->owner){r=chb_open(c);if(r)return r;if(c->shared->session==c->session)chb_zero(c->shared,sizeof(*c->shared));c->owner=0;if(chb_leave(c,0))return CP_APP_BUSY;}
 if(c->shared){if(!UnmapViewOfFile(c->shared))return CP_APP_BUSY;c->shared=0;}if(c->mapping){if(!CloseHandle(c->mapping))return CP_APP_BUSY;c->mapping=0;}if(c->mutex){if(!CloseHandle(c->mutex))return CP_APP_BUSY;c->mutex=0;}chb_zero(c,sizeof(*c));return 0;
}
