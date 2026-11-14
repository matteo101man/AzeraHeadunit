/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). */
#include "session-control.h"
static void sc_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
static void sc_copy(void*d,const void*s,uint32_t n){uint8_t*a=d;const uint8_t*b=s;while(n--)*a++=*b++;}
void cp_session_control_stop(CP_SESSION_CONTROL*c){if(!c)return;sc_zero(&c->output,sizeof c->output);c->control=0;c->active=c->offered=c->queued=c->leased=c->sent=c->token=c->generation=0;c->error=CP_CSM_DEAD;}
static uint32_t sc_check(CP_SESSION_CONTROL*c,uint32_t epoch){if(!c)return CP_CSM_INVALID;if(c->epoch!=epoch)return CP_CSM_STALE;if(!c->active||!c->control)return CP_CSM_DEAD;
 if(c->control->epoch!=epoch){cp_session_control_stop(c);c->error=CP_CSM_STALE;return CP_CSM_STALE;}
 if(!c->control->active||c->control->error||c->control->auth==CP_CTRL_AUTH_FAILED||c->control->identification==CP_CTRL_ID_REJECTED){cp_session_control_stop(c);return CP_CSM_DEAD;}
 if(c->control->auth!=CP_CTRL_AUTH_OK||c->control->identification!=CP_CTRL_ID_ACCEPTED){if(c->offered||c->queued||c->sent){cp_session_control_stop(c);return CP_CSM_DEAD;}return CP_CSM_WAIT;}return 0;
}
uint32_t cp_session_control_start(CP_SESSION_CONTROL*c,CP_CONTROL*auth,uint32_t epoch){uint32_t sequence;if(!c||!auth||!epoch||auth->epoch!=epoch||!auth->active||auth->error||auth->auth==CP_CTRL_AUTH_FAILED)return CP_CSM_INVALID;if(c->active)return CP_CSM_WAIT;
 sequence=c->next_token;sc_zero(c,sizeof *c);c->next_token=sequence;c->epoch=epoch;c->control=auth;c->active=1;return 0;
}
uint32_t cp_session_control_tick(CP_SESSION_CONTROL*c,uint32_t epoch){return sc_check(c,epoch);}
uint32_t cp_session_control_message(CP_SESSION_CONTROL*c,uint32_t epoch,const uint8_t*f,uint32_t n){CP_SESSION_WIRE v;uint32_t r=sc_check(c,epoch);if(r)return r;r=cp_session_decode(f,n,&v);if(r)return r;if(v.id==0x4301)return CP_CSM_INVALID;
 if(v.id!=0x4300)return 0;
 if(!v.availability[0].present||!v.availability[0].has_available)return 0;
 if(!v.availability[0].available){if(c->leased||c->sent){cp_session_control_stop(c);return CP_CSM_DEAD;}sc_zero(&c->output,sizeof c->output);c->queued=c->offered=c->sent=c->token=c->generation=0;return 0;}
 c->offered=1;return 0;
}
uint32_t cp_session_control_prepare(CP_SESSION_CONTROL*c,uint32_t epoch,const CP_SESSION_ENDPOINT*e){const char*ip;uint32_t r=sc_check(c,epoch);if(r)return r;if(!e||!e->listener_generation||!e->port||e->port>65535||!e->address[0]||!e->device_id[0]||!e->source_version[0])return CP_CSM_INVALID;
 if(!c->offered||c->queued||c->sent)return CP_CSM_WAIT;if(c->next_token==0xffffffffu){cp_session_control_stop(c);c->error=CP_CSM_LIMIT;return CP_CSM_LIMIT;}
 ip=e->address;r=cp_session_wired_start(&c->output,&ip,1,sizeof e->address,e->port,e->device_id,sizeof e->device_id);if(r)return r;
 r=cp_csm_string(&c->output,4,e->public_key,sizeof e->public_key);if(!r)r=cp_csm_string(&c->output,5,e->source_version,sizeof e->source_version);
 if(r){sc_zero(&c->output,sizeof c->output);return r;}c->generation=e->listener_generation;c->token=++c->next_token;c->queued=1;return 0;
}
uint32_t cp_session_control_output(CP_SESSION_CONTROL*c,uint8_t*out,uint32_t cap,uint32_t*n,uint32_t*token){uint32_t r;if(!n||!token)return CP_CSM_INVALID;*n=*token=0;if(!out)return CP_CSM_INVALID;r=sc_check(c,c?c->epoch:0);if(r)return r;if(!c->queued)return CP_CSM_WAIT;if(cap<c->output.bytes)return CP_CSM_LIMIT;
 sc_copy(out,c->output.data,c->output.bytes);*n=c->output.bytes;*token=c->token;c->leased=1;return 0;
}
uint32_t cp_session_control_sent(CP_SESSION_CONTROL*c,uint32_t epoch,uint32_t token,uint32_t generation){uint32_t r=sc_check(c,epoch);if(r)return r;if(!c->queued||!c->leased||c->token!=token||c->generation!=generation)return CP_CSM_STALE;
 sc_zero(&c->output,sizeof c->output);c->queued=c->leased=c->token=c->generation=0;c->sent=1;return 0;
}
