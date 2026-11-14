/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI) */
#include "mfi-control.h"
static void mc_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
void cp_mfi_control_stop(CP_MFI_CONTROL*c){if(!c)return;if(c->client&&c->client->epoch==c->epoch)cp_mfi_stop(c->client);if(c->control&&c->control->epoch==c->epoch)cp_control_stop(c->control);
 c->client=0;c->control=0;c->active=c->started=c->ready=c->bytes=0;mc_zero(&c->job,sizeof c->job);mc_zero(c->response,sizeof c->response);
}
static uint32_t mc_fail(CP_MFI_CONTROL*c,uint32_t r){cp_mfi_control_stop(c);c->error=r;return r;}
uint32_t cp_mfi_control_start(CP_MFI_CONTROL*c,CP_CONTROL*control,CP_MFI_CLIENT*client,uint32_t epoch){if(!c||!control||!client||!epoch||c->active||c->control||c->client||c->error||!control->active||control->auth==CP_CTRL_AUTH_FAILED||control->job_taken||!client->bound||client->state!=CP_MFI_IDLE||control->epoch!=epoch||client->epoch!=epoch)return CP_CSM_INVALID;
 c->control=control;c->client=client;c->epoch=epoch;c->active=1;return 0;
}
uint32_t cp_mfi_control_step(CP_MFI_CONTROL*c,uint32_t now){uint32_t r;if(!c)return CP_CSM_INVALID;if(c->error)return c->error;if(!c->active||!c->control||!c->client)return CP_CSM_DEAD;
 if(c->control->epoch!=c->epoch||c->client->epoch!=c->epoch)return mc_fail(c,CP_CSM_STALE);
 r=cp_control_tick(c->control,c->epoch,now);if(r)return mc_fail(c,r);
 if(!c->job.kind){r=cp_control_request(c->control,&c->job);if(r==CP_CSM_WAIT)return r;if(r)return mc_fail(c,r);}
 if(!c->control->job.kind||!c->control->job_taken||c->control->job.token!=c->job.token)return mc_fail(c,CP_CSM_STALE);
 if(c->job.kind!=CP_CTRL_CERTIFICATE&&c->job.kind!=CP_CTRL_SIGNATURE)return mc_fail(c,CP_CSM_INVALID);
 if(!c->started){c->last_mfi=cp_mfi_start(c->client,c->epoch,c->job.token,c->job.kind,c->job.challenge,c->job.bytes,now);if(c->last_mfi==CP_MFI_WAIT)return CP_CSM_WAIT;if(c->last_mfi)return mc_fail(c,c->last_mfi==CP_MFI_STALE?CP_CSM_STALE:CP_CSM_DEAD);c->started=1;c->submitted++;}
 if(!c->ready){c->last_mfi=cp_mfi_step(c->client,c->epoch,now);if(c->last_mfi==CP_MFI_WAIT)return CP_CSM_WAIT;if(c->last_mfi)return mc_fail(c,c->last_mfi==CP_MFI_STALE?CP_CSM_STALE:CP_CSM_DEAD);
  c->last_mfi=cp_mfi_take(c->client,c->epoch,c->job.token,c->response,sizeof c->response,&c->bytes);if(c->last_mfi)return mc_fail(c,CP_CSM_DEAD);c->ready=1;
 }
 r=cp_control_complete(c->control,c->epoch,c->job.token,c->response,c->bytes,now);if(r==CP_CSM_WAIT)return r;if(r)return mc_fail(c,r);
 c->completed++;c->started=c->ready=c->bytes=0;mc_zero(&c->job,sizeof c->job);mc_zero(c->response,sizeof c->response);return 0;
}
