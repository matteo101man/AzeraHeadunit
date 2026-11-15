/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ce-projection-client.h"
extern void* CreateMutexW(void*,int,const uint16_t*);
extern uint32_t WaitForSingleObject(void*,uint32_t);
extern int ReleaseMutex(void*);
extern void* CreateFileMappingW(void*,void*,uint32_t,uint32_t,uint32_t,const uint16_t*);
extern void* MapViewOfFile(void*,uint32_t,uint32_t,uint32_t,uint32_t);
extern int UnmapViewOfFile(void*);
extern int CloseHandle(void*);
static uint32_t pic_unlock(CP_CE_PROJECTION_CLIENT*c){if(!c->locked)return 0;if(!ReleaseMutex(c->mutex))return CP_PI_WAIT;c->locked=0;return 0;}
static uint32_t pic_lock(CP_CE_PROJECTION_CLIENT*c){uint32_t r;if(c->locked)return 0;r=WaitForSingleObject(c->mutex,0);if(r==0||r==0x80){c->locked=1;if(r==0x80){c->active=0;c->closing=1;c->abandoned=1;c->result=CP_PI_STALE;return CP_PI_STALE;}return 0;}return CP_PI_WAIT;}
static uint32_t pic_identity(CP_CE_PROJECTION_CLIENT*c,uint32_t now){return !c->abandoned&&cp_projection_input_valid(c->view,now)&&c->view->session==c->session&&c->view->epoch==c->epoch&&c->view->revision==c->revision&&c->view->client==c->client;}
static uint32_t pic_cancel(CP_CE_PROJECTION_CLIENT*c,uint32_t now){uint32_t r;if(!c->cancel_pending)return 0;r=cp_projection_input_cancel(c->view,c->session,c->epoch,c->revision,c->client,c->leave_pending,now);if(!r){c->cancel_pending=0;c->cancellations++;}return r;}
uint32_t cp_ce_projection_close(CP_CE_PROJECTION_CLIENT*c,uint32_t now){uint32_t r;if(!c)return CP_PI_INVALID;c->active=0;c->closing=1;
 if(c->view&&c->mutex){r=pic_lock(c);if(r==CP_PI_WAIT)return r;if(!r&&pic_identity(c,now)){c->cancel_pending=c->leave_pending=1;r=pic_cancel(c,now);if(r!=CP_PI_OK&&r!=CP_PI_STALE&&r!=CP_PI_LIMIT){pic_unlock(c);return r;}}if(pic_unlock(c))return CP_PI_WAIT;}
 if(c->view){if(!UnmapViewOfFile(c->view))return CP_PI_WAIT;c->view=0;}
 if(c->mapping){if(!CloseHandle(c->mapping))return CP_PI_WAIT;c->mapping=0;}
 if(c->mutex){if(c->locked&&pic_unlock(c))return CP_PI_WAIT;if(!CloseHandle(c->mutex))return CP_PI_WAIT;c->mutex=0;}
 c->session=c->epoch=c->revision=c->client=c->closing=c->cancel_pending=c->leave_pending=c->abandoned=0;return 0;
}
uint32_t cp_ce_projection_open(CP_CE_PROJECTION_CLIENT*c,uint32_t client,uint32_t now){uint32_t r;if(!c||!client)return CP_PI_INVALID;if(c->active||c->closing||c->mutex||c->mapping||c->view)return CP_PI_WAIT;c->client=client;c->result=CP_PI_WAIT;
 c->mutex=CreateMutexW(0,0,CP_PROJECTION_INPUT_LOCK);if(!c->mutex)goto unavailable;
 c->mapping=CreateFileMappingW((void*)0xffffffffu,0,4,0,sizeof(*c->view),CP_PROJECTION_INPUT_MAP);if(!c->mapping)goto unavailable;
 c->view=MapViewOfFile(c->mapping,2,0,0,sizeof(*c->view));if(!c->view)goto unavailable;
 r=pic_lock(c);if(r)goto unavailable;if(!cp_projection_input_valid(c->view,now))goto unavailable;
 c->session=c->view->session;c->epoch=c->view->epoch;c->revision=c->view->revision;r=cp_projection_input_claim(c->view,c->session,c->epoch,c->revision,client,now);if(r)goto unavailable;
 c->active=1;c->result=0;if(pic_unlock(c))return CP_PI_WAIT;return 0;
unavailable:c->result=CP_PI_WAIT;cp_ce_projection_close(c,now);return CP_PI_WAIT;
}
uint32_t cp_ce_projection_refresh(CP_CE_PROJECTION_CLIENT*c,uint32_t now){uint32_t r,u;if(!c)return CP_PI_INVALID;if(c->closing)return cp_ce_projection_close(c,now);if(!c->active||!c->view)return CP_PI_STALE;r=pic_lock(c);if(r){if(r!=CP_PI_WAIT)pic_unlock(c);return r;}
 if(!pic_identity(c,now)){c->active=0;c->closing=1;r=CP_PI_STALE;}else{r=pic_cancel(c,now);if(!r)r=cp_projection_input_claim(c->view,c->session,c->epoch,c->revision,c->client,now);}u=pic_unlock(c);c->result=r;return u?u:r;
}
uint32_t cp_ce_projection_message(CP_CE_PROJECTION_CLIENT*c,uint32_t msg,uint32_t w,uint32_t l,uint32_t now){uint32_t kind,r,u;int32_t x=(int16_t)(l&65535),y=(int16_t)(l>>16);(void)w;if(!c||!c->active||c->closing)return CP_PI_STALE;
 if(msg==8||msg==0x1f||msg==0x215){c->cancel_pending=1;return cp_ce_projection_refresh(c,now);}kind=msg==0x201?CP_PI_DOWN:msg==0x200?CP_PI_MOVE:msg==0x202?CP_PI_UP:0;if(!kind)return CP_PI_WAIT;
 if(c->cancel_pending){r=cp_ce_projection_refresh(c,now);return r?r:CP_PI_WAIT;}r=pic_lock(c);if(r){c->cancel_pending=1;if(r!=CP_PI_WAIT)pic_unlock(c);return r;}
 if(!pic_identity(c,now)){c->active=0;c->closing=1;r=CP_PI_STALE;}else{r=cp_projection_input_submit(c->view,c->session,c->epoch,c->revision,c->client,kind,x,y,now);if(!r)c->submitted++;if(r==CP_PI_LIMIT)c->cancel_pending=1;}u=pic_unlock(c);c->result=r;return u?u:r;
}
