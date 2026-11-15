/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ce-screen-control.h"
extern void* CreateMutexW(void*,int,const uint16_t*);
extern void* CreateFileMappingW(void*,void*,uint32_t,uint32_t,uint32_t,const uint16_t*);
extern void* MapViewOfFile(void*,uint32_t,uint32_t,uint32_t,uint32_t);
extern int UnmapViewOfFile(void*);
extern uint32_t WaitForSingleObject(void*,uint32_t);
extern int ReleaseMutex(void*);
extern int CloseHandle(void*);
static uint32_t cs_lock(CP_CE_SCREEN_CONTROL*c){uint32_t r;if(c->locked)return 0;r=WaitForSingleObject(c->mutex,0);if(r==0||r==0x80)c->locked=1;return r;}
static uint32_t cs_unlock(CP_CE_SCREEN_CONTROL*c){if(c->locked){if(!ReleaseMutex(c->mutex))return CP_SC_WAIT;c->locked=0;}return 0;}
static int cs_same(const CP_CE_SCREEN_CONTROL*c){return c->view&&c->view->session==c->session&&c->view->epoch==c->epoch&&c->view->generation==c->generation;}
uint32_t cp_ce_screen_control_close(CP_CE_SCREEN_CONTROL*c){uint32_t r;if(!c)return CP_SC_INVALID;c->closing=1;
 if(c->active){r=cs_lock(c);if(r!=0&&r!=0x80)return CP_SC_WAIT;if(cs_same(c))cp_crypto_wipe(c->view,sizeof(*c->view));if(cs_unlock(c))return CP_SC_WAIT;c->active=0;}
 if(cs_unlock(c))return CP_SC_WAIT;if(c->view){if(!UnmapViewOfFile(c->view))return CP_SC_WAIT;c->view=0;}
 if(c->mapping){if(!CloseHandle(c->mapping))return CP_SC_WAIT;c->mapping=0;}if(c->mutex){if(!CloseHandle(c->mutex))return CP_SC_WAIT;c->mutex=0;}cp_crypto_wipe(c,sizeof(*c));return 0;
}
uint32_t cp_ce_screen_control_open(CP_CE_SCREEN_CONTROL*c,CP_SCREEN_CONTROL_OWNER*o,uint32_t now){uint32_t r;if(!c||!o||!o->active||c->mutex||c->mapping||c->view||c->active||c->closing)return CP_SC_INVALID;
 if(cp_screen_control_refresh(o))return CP_SC_STALE;c->session=o->session;c->epoch=o->epoch;c->generation=o->generation;
 c->mutex=CreateMutexW(0,0,CP_SCREEN_CONTROL_LOCK);if(!c->mutex)return CP_SC_INVALID;
 c->mapping=CreateFileMappingW((void*)0xffffffffu,0,4,0,sizeof(*c->view),CP_SCREEN_CONTROL_MAP);if(!c->mapping)return CP_SC_INVALID;
 c->view=MapViewOfFile(c->mapping,2,0,0,sizeof(*c->view));if(!c->view)return CP_SC_INVALID;
 r=cs_lock(c);if(r!=0&&r!=0x80)return CP_SC_WAIT;if(r==0x80){cs_unlock(c);return CP_SC_STALE;}
 if(c->view->magic){if(c->view->magic!=CP_SCREEN_CONTROL_MAGIC){cs_unlock(c);return CP_SC_INVALID;}if(cp_screen_control_valid(c->view,now)){cs_unlock(c);return CP_SC_WAIT;}}
 cp_crypto_wipe(c->view,sizeof(*c->view));r=cp_screen_control_publish(o,c->view,now);if(!r)c->active=1;if(cs_unlock(c))return CP_SC_WAIT;return r;
}
uint32_t cp_ce_screen_control_poll(CP_CE_SCREEN_CONTROL*c,CP_SCREEN_CONTROL_OWNER*o,uint32_t now){uint32_t r,ack;if(!c||!o||!c->active||c->closing||!o->active||c->session!=o->session||c->epoch!=o->epoch||c->generation!=o->generation)return CP_SC_STALE;
 if(cs_unlock(c))return CP_SC_WAIT;(void)cp_screen_control_refresh(o);
 if(!c->pending){r=cs_lock(c);if(r!=0&&r!=0x80)return CP_SC_WAIT;if(r==0x80||!cs_same(c)){cs_unlock(c);return CP_SC_STALE;}
  r=cp_screen_control_take(o,c->view,&c->work,now);if(!r)c->pending=1;else if(r!=CP_SC_WAIT){cs_unlock(c);return r;}
  ack=cp_screen_control_publish(o,c->view,now);if(cs_unlock(c))return CP_SC_WAIT;if(ack)return ack;if(!c->pending)return CP_SC_WAIT;
 }
 if(!c->applied){c->result=cp_screen_control_apply(o,&c->work,now);if(c->result!=CP_SC_WAIT)c->applied=1;}
 r=cs_lock(c);if(r!=0&&r!=0x80)return CP_SC_WAIT;if(r==0x80){cs_unlock(c);return CP_SC_STALE;}
 ack=cp_screen_control_ack(o,c->view,&c->work,c->result,now);r=c->result;
 if(!ack&&c->applied){cp_crypto_wipe(&c->work,sizeof c->work);c->pending=c->applied=0;}
 if(cs_unlock(c))return CP_SC_WAIT;if(ack)return ack;return r;
}
uint32_t cp_ce_screen_control_beat(CP_CE_SCREEN_CONTROL*c,CP_SCREEN_CONTROL_OWNER*o,uint32_t now){uint32_t r,result;
 if(!c||!o||!c->active||c->closing||!o->active||c->session!=o->session||c->epoch!=o->epoch||c->generation!=o->generation)return CP_SC_STALE;
 if(cs_unlock(c))return CP_SC_WAIT;(void)cp_screen_control_refresh(o);r=cs_lock(c);if(r!=0&&r!=0x80)return CP_SC_WAIT;
 if(r==0x80||!cs_same(c)){cs_unlock(c);return CP_SC_STALE;}result=cp_screen_control_publish(o,c->view,now);if(cs_unlock(c))return CP_SC_WAIT;return result;
}
