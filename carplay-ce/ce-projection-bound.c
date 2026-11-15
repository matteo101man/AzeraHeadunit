/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ce-projection-bound.h"
extern void*CreateMutexW(void*,int,const uint16_t*);
extern uint32_t WaitForSingleObject(void*,uint32_t);
extern int ReleaseMutex(void*);
extern void*CreateFileMappingW(void*,void*,uint32_t,uint32_t,uint32_t,const uint16_t*);
extern void*MapViewOfFile(void*,uint32_t,uint32_t,uint32_t,uint32_t);
uint32_t cp_ce_projection_open_bound(CP_CE_PROJECTION_CLIENT*c,uint32_t token,const CP_CE_PROJECTION_MATCH*g,uint32_t now){uint32_t r;CP_PROJECTION_INPUT_SHARED*m;
 if(!c||!token||!g||!g->session||!g->epoch||!g->revision||!g->width||!g->height||g->view_width<2||g->view_height<2)return CP_PI_INVALID;
 if(c->active||c->closing||c->mutex||c->mapping||c->view)return CP_PI_WAIT;c->client=token;c->result=CP_PI_WAIT;
 c->mutex=CreateMutexW(0,0,CP_PROJECTION_INPUT_LOCK);if(!c->mutex)goto fail;c->mapping=CreateFileMappingW((void*)0xffffffffu,0,4,0,sizeof(*c->view),CP_PROJECTION_INPUT_MAP);if(!c->mapping)goto fail;c->view=MapViewOfFile(c->mapping,2,0,0,sizeof(*c->view));if(!c->view)goto fail;
 r=WaitForSingleObject(c->mutex,0);if(r!=0&&r!=0x80)goto fail;c->locked=1;if(r==0x80){c->abandoned=1;goto fail;}m=c->view;
 if(!cp_projection_input_valid(m,now)||m->session!=g->session||m->epoch!=g->epoch||m->revision!=g->revision||m->width!=g->width||m->height!=g->height||(int32_t)m->left!=g->left||(int32_t)m->top!=g->top||m->view_width!=g->view_width||m->view_height!=g->view_height)goto fail;
 c->session=g->session;c->epoch=g->epoch;c->revision=g->revision;if(cp_projection_input_claim(m,c->session,c->epoch,c->revision,token,now))goto fail;
 if(!ReleaseMutex(c->mutex)){c->closing=1;return CP_PI_WAIT;}c->locked=0;c->active=1;c->result=0;return 0;
fail:cp_ce_projection_close(c,now);return CP_PI_WAIT;
}

static uint32_t pb_enter(CP_CE_PROJECTION_CLIENT*c,const CP_CE_PROJECTION_MATCH*g,uint32_t now){uint32_t r;CP_PROJECTION_INPUT_SHARED*m;if(!c||!g)return CP_PI_INVALID;if(!c->active||c->closing||!c->view)return CP_PI_STALE;
 if(!c->locked){r=WaitForSingleObject(c->mutex,0);if(r!=0&&r!=0x80){c->cancel_pending=1;return CP_PI_WAIT;}c->locked=1;if(r==0x80)c->abandoned=1;}m=c->view;
 if(c->abandoned||!cp_projection_input_valid(m,now)||m->session!=g->session||m->epoch!=g->epoch||m->revision!=g->revision||m->width!=g->width||m->height!=g->height||(int32_t)m->left!=g->left||(int32_t)m->top!=g->top||m->view_width!=g->view_width||m->view_height!=g->view_height||m->client!=c->client){c->active=0;c->closing=c->abandoned=1;if(ReleaseMutex(c->mutex))c->locked=0;return CP_PI_STALE;}return 0;
}
uint32_t cp_ce_projection_bound_message(CP_CE_PROJECTION_CLIENT*c,const CP_CE_PROJECTION_MATCH*g,uint32_t m,uint32_t w,uint32_t l,uint32_t now){uint32_t r;if(m!=0x201&&m!=0x200&&m!=0x202&&m!=8&&m!=0x1f&&m!=0x215)return CP_PI_INVALID;r=pb_enter(c,g,now);return r?r:cp_ce_projection_message(c,m,w,l,now);}
uint32_t cp_ce_projection_bound_refresh(CP_CE_PROJECTION_CLIENT*c,const CP_CE_PROJECTION_MATCH*g,uint32_t now){uint32_t r=pb_enter(c,g,now);return r?r:cp_ce_projection_refresh(c,now);}
