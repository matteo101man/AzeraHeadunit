/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ce-service-bus.h"
extern void*CreateMutexW(void*,int,const uint16_t*);
extern void*CreateFileMappingW(void*,void*,uint32_t,uint32_t,uint32_t,const uint16_t*);
extern void*MapViewOfFile(void*,uint32_t,uint32_t,uint32_t,uint32_t);
extern uint32_t WaitForSingleObject(void*,uint32_t);
extern int ReleaseMutex(void*);extern int UnmapViewOfFile(void*);extern int CloseHandle(void*);
static void csb_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
uint32_t cp_ce_service_leave(CP_CE_SERVICE_BUS*c){if(!c)return CP_APP_INVALID;if(c->locked){if(!ReleaseMutex(c->mutex))return CP_APP_BUSY;c->locked=0;}return 0;}
static uint32_t csb_result(CP_CE_SERVICE_BUS*c,uint32_t r){return cp_ce_service_leave(c)?CP_APP_BUSY:r;}
static uint32_t csb_lock(CP_CE_SERVICE_BUS*c){uint32_t r;if(c->locked)return CP_APP_BUSY;r=WaitForSingleObject(c->mutex,0);if(r==0||r==0x80)c->locked=1;if(r==0x80)return csb_result(c,CP_APP_STALE);return r?CP_APP_BUSY:0;}
static uint32_t csb_open(CP_CE_SERVICE_BUS*c){if(!c||c->mapping||c->mutex||c->shared||c->locked)return CP_APP_INVALID;c->mutex=CreateMutexW(0,0,CP_SERVICE_GATE);if(!c->mutex)return CP_APP_NOT_READY;
 c->mapping=CreateFileMappingW((void*)0xffffffffu,0,4,0,sizeof(CP_SERVICE_STATE),CP_SERVICE_MAP);if(!c->mapping)return CP_APP_NOT_READY;c->shared=MapViewOfFile(c->mapping,2,0,0,sizeof(CP_SERVICE_STATE));if(!c->shared)return CP_APP_NOT_READY;return csb_lock(c);
}
uint32_t cp_ce_service_claim(CP_CE_SERVICE_BUS*c,uint32_t session,uint32_t now){uint32_t r,i;if(!session)return CP_APP_INVALID;r=csb_open(c);if(r)return r;
 if(c->shared->magic){if(!cp_service_valid(c->shared))return csb_result(c,CP_APP_INVALID);if(c->shared->backend_epoch||(uint32_t)(now-c->shared->heartbeat)<CP_SERVICE_TIMEOUT)return csb_result(c,CP_APP_BUSY);if(c->shared->policy.session==session)return csb_result(c,CP_APP_STALE);}
 if(!c->shared->magic){const uint8_t*p=(const uint8_t*)c->shared;for(i=0;i<sizeof(*c->shared);i++)if(p[i])return csb_result(c,CP_APP_INVALID);}
 csb_zero(c->shared,sizeof(*c->shared));r=cp_service_begin(c->shared,session,0,0,now);if(!r){c->session=session;c->owner=1;}return csb_result(c,r);
}
uint32_t cp_ce_service_join(CP_CE_SERVICE_BUS*c,uint32_t now){uint32_t r=csb_open(c);if(r)return r;if(!cp_service_valid(c->shared)||(uint32_t)(now-c->shared->heartbeat)>=CP_SERVICE_TIMEOUT)return csb_result(c,CP_APP_NOT_READY);c->session=c->shared->policy.session;return csb_result(c,0);}
uint32_t cp_ce_service_enter(CP_CE_SERVICE_BUS*c,uint32_t now){uint32_t r;if(!c||!c->shared||!c->mutex||!c->session)return CP_APP_NOT_READY;r=csb_lock(c);if(r)return r;if(!cp_service_valid(c->shared)||c->shared->policy.session!=c->session)return csb_result(c,CP_APP_STALE);if(!c->owner&&(uint32_t)(now-c->shared->heartbeat)>=CP_SERVICE_TIMEOUT)return csb_result(c,CP_APP_STALE);return 0;}
uint32_t cp_ce_service_detach(CP_CE_SERVICE_BUS*c,uint32_t epoch,uint32_t now){uint32_t r;if(!c||!c->shared||!c->mutex||!c->session||c->owner)return CP_APP_INVALID;r=csb_lock(c);if(r)return r;if(!cp_service_valid(c->shared)||c->shared->policy.session!=c->session)return csb_result(c,CP_APP_STALE);r=cp_service_detach(c->shared,c->session,epoch,now);return csb_result(c,r);}
uint32_t cp_ce_service_close(CP_CE_SERVICE_BUS*c){if(!c)return CP_APP_INVALID;if(cp_ce_service_leave(c))return CP_APP_BUSY;
 if(c->owner&&c->shared&&c->shared->magic&&c->shared->policy.session==c->session)return CP_APP_BUSY;
 if(c->shared){if(!UnmapViewOfFile(c->shared))return CP_APP_BUSY;c->shared=0;}
 if(c->mapping){if(!CloseHandle(c->mapping))return CP_APP_BUSY;c->mapping=0;}
 if(c->mutex){if(!CloseHandle(c->mutex))return CP_APP_BUSY;c->mutex=0;}csb_zero(c,sizeof(*c));return 0;
}
