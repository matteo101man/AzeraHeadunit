/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ce-app-control.h"
extern void* CreateMutexW(void*,int,const uint16_t*);
extern void* CreateFileMappingW(void*,void*,uint32_t,uint32_t,uint32_t,const uint16_t*);
extern void* MapViewOfFile(void*,uint32_t,uint32_t,uint32_t,uint32_t);
extern int UnmapViewOfFile(void*);
extern uint32_t WaitForSingleObject(void*,uint32_t);
extern int ReleaseMutex(void*);
extern int CloseHandle(void*);
extern uint32_t GetLastError(void);
static void cab_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
static uint32_t cab_lock(CP_CE_APP_CONTROL*c){uint32_t r;if(c->locked)return 0;r=WaitForSingleObject(c->mutex,0);if(r==0||r==0x80)c->locked=1;return r;}
static uint32_t cab_unlock(CP_CE_APP_CONTROL*c){if(!c->locked)return 0;if(!ReleaseMutex(c->mutex)){c->error=GetLastError();return CP_APP_BUSY;}c->locked=0;return 0;}
uint32_t cp_ce_app_close(CP_CE_APP_CONTROL*c){uint32_t r;if(!c)return CP_APP_INVALID;
 if(c->active&&c->shared&&c->mutex){r=cab_lock(c);if(r!=0&&r!=0x80)return CP_APP_BUSY;if(c->shared->session==c->session){c->shared->capable=0;c->shared->window_until=0;c->shared->state=CP_APP_OFFLINE;}if(cab_unlock(c))return CP_APP_BUSY;c->active=0;}
 if(cab_unlock(c))return CP_APP_BUSY;
 if(c->shared){if(!UnmapViewOfFile(c->shared)){c->error=GetLastError();return CP_APP_BUSY;}c->shared=0;}
 if(c->mapping){if(!CloseHandle(c->mapping)){c->error=GetLastError();return CP_APP_BUSY;}c->mapping=0;}
 if(c->mutex){if(!CloseHandle(c->mutex)){c->error=GetLastError();return CP_APP_BUSY;}c->mutex=0;}cab_zero(c,sizeof(*c));return 0;
}
uint32_t cp_ce_app_open(CP_CE_APP_CONTROL*c,CP_APP_CONTROL*p,uint32_t now){uint32_t r;if(!c||!p||!p->session||c->mapping||c->mutex||c->shared)return CP_APP_INVALID;c->session=p->session;
 c->mutex=CreateMutexW(0,0,CP_APP_LOCK);if(!c->mutex)return CP_APP_NOT_READY;
 c->mapping=CreateFileMappingW((void*)0xffffffffu,0,4,0,sizeof(CP_APP_SHARED),CP_APP_MAP);if(!c->mapping)return CP_APP_NOT_READY;c->shared=MapViewOfFile(c->mapping,2,0,0,sizeof(CP_APP_SHARED));if(!c->shared)return CP_APP_NOT_READY;
 r=cab_lock(c);if(r!=0&&r!=0x80)return CP_APP_BUSY;
 if(r==0x80){cab_unlock(c);return CP_APP_STALE;}
 if(c->shared->magic&&cp_app_snapshot_valid(c->shared,now)){cab_unlock(c);return CP_APP_BUSY;}
 if(c->shared->magic&&c->shared->magic!=CP_APP_MAGIC){cab_unlock(c);return CP_APP_INVALID;}
 cab_zero(c->shared,sizeof(*c->shared));cp_app_publish(p,c->shared,now);c->active=1;if(cab_unlock(c))return CP_APP_BUSY;return 0;
}
uint32_t cp_ce_app_poll(CP_CE_APP_CONTROL*c,CP_APP_CONTROL*p,uint32_t now){uint32_t r,result;if(!c||!p||!c->active||!c->shared||!c->mutex||c->session!=p->session)return CP_APP_NOT_READY;r=cab_lock(c);if(r!=0&&r!=0x80)return CP_APP_BUSY;
 if(r==0x80){cab_unlock(c);return CP_APP_STALE;}if(c->shared->session!=c->session){cab_unlock(c);return CP_APP_STALE;}
 result=cp_app_poll(p,c->shared,now);if(cab_unlock(c))return CP_APP_BUSY;return result;
}
