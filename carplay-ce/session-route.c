/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "session-route.h"
static uint32_t sr_check(void*p,uint32_t epoch){uint32_t r=cp_session_control_tick(p,epoch);return r==CP_CSM_WAIT?0:r;}
static uint32_t sr_message(void*p,uint32_t epoch,const uint8_t*f,uint32_t n,uint32_t now){uint32_t id,r;(void)now;if(n<6)return CP_CSM_INVALID;id=((uint32_t)f[4]<<8)|f[5];if(id!=0x4300&&id!=0x4301&&id!=0x4e0d&&id!=0x4e0e)return CP_CSM_ROUTE_PASS;r=cp_session_control_message(p,epoch,f,n);
 /* An early session request cannot wait ahead of the auth-complete message
  * on this same ordered stream. Refuse it instead of creating a deadlock. */
 return r==CP_CSM_WAIT?CP_CSM_INVALID:r;}
static uint32_t sr_output(void*p,uint8_t*out,uint32_t cap,uint32_t*n,uint32_t*t){return cp_session_control_output(p,out,cap,n,t);}
static uint32_t sr_sent(void*p,uint32_t epoch,uint32_t token){CP_SESSION_CONTROL*c=p;return cp_session_control_sent(c,epoch,token,c->generation);}
static void sr_stop(void*p,uint32_t epoch){CP_SESSION_CONTROL*c=p;if(c->epoch==epoch)cp_session_control_stop(c);}
uint32_t cp_session_route_init(CP_CSM_ROUTE*r,CP_SESSION_CONTROL*c){if(!r||!c||!c->active||!c->control||!c->epoch||c->control->epoch!=c->epoch)return CP_CSM_INVALID;
 *r=(CP_CSM_ROUTE){c,c->control,c->epoch,sr_check,sr_message,sr_output,sr_sent,sr_stop};return 0;
}
