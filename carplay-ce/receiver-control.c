/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI) */
#include "receiver-control.h"
void cp_receiver_control_stop(CP_RECEIVER_CONTROL*c){if(!c)return;
 if(c->provider&&c->provider->epoch==c->epoch)cp_mfi_control_stop(c->provider);
 if(c->csm&&c->csm->epoch==c->epoch)cp_csm_iap_stop(c->csm);
 if(c->usb&&c->usb->epoch==c->epoch)cp_ce_iap_stop(c->usb);
 c->active=0;c->provider=0;c->csm=0;c->usb=0;c->network=0;c->pump=0;
}
static uint32_t rc_fail(CP_RECEIVER_CONTROL*c,uint32_t r){cp_receiver_control_stop(c);c->error=r;return r;}
static uint32_t rc_check(CP_RECEIVER_CONTROL*c){
 if(!c->usb||!c->csm||!c->provider)return CP_CSM_DEAD;
 if(c->usb->epoch!=c->epoch||c->csm->epoch!=c->epoch||c->provider->epoch!=c->epoch)return CP_CSM_STALE;
 if(!c->usb->active||!c->csm->active||!c->provider->active||!c->usb->link||!c->usb->io||!c->csm->control||!c->provider->client)return CP_CSM_DEAD;
 if(c->usb->link!=c->csm->link||c->csm->control!=c->provider->control)return CP_CSM_INVALID;
 if(c->usb->link->epoch!=c->epoch||c->csm->control->epoch!=c->epoch||c->provider->client->epoch!=c->epoch||c->usb->io->epoch!=c->epoch)return CP_CSM_STALE;
 if(c->usb->io->opened!=1||c->usb->io->pending||c->usb->error||c->csm->error||c->provider->error)return CP_CSM_DEAD;
 if(c->usb->link->state!=CP_IAP_NORMAL||!c->csm->control->active||c->csm->control->auth==CP_CTRL_AUTH_FAILED||!c->provider->client->bound||c->provider->client->state==CP_MFI_FAILED)return CP_CSM_DEAD;
 return 0;
}
uint32_t cp_receiver_control_start(CP_RECEIVER_CONTROL*c,CP_CE_IAP*usb,CP_CSM_IAP*csm,CP_MFI_CONTROL*provider,void*network,uint32_t(*pump)(void*,uint32_t),uint32_t epoch){CP_RECEIVER_CONTROL candidate={0};uint32_t r;
 if(!c||!usb||!csm||!provider||!pump||!epoch||c->active||c->error||c->usb||c->csm||c->provider||c->pump)return CP_CSM_INVALID;
 candidate.usb=usb;candidate.csm=csm;candidate.provider=provider;candidate.epoch=epoch;r=rc_check(&candidate);if(r)return r;
 c->usb=usb;c->csm=csm;c->provider=provider;c->network=network;c->pump=pump;c->epoch=epoch;c->active=1;return 0;
}
uint32_t cp_receiver_control_step(CP_RECEIVER_CONTROL*c,uint32_t now,uint32_t read_timeout,uint32_t write_timeout){uint32_t r;if(!c)return CP_CSM_INVALID;if(c->error)return c->error;if(!c->active||!c->pump)return CP_CSM_DEAD;r=rc_check(c);if(r)return rc_fail(c,r);c->steps++;
 c->last_network=c->pump(c->network,now);c->network_calls++;if(c->last_network!=CP_CSM_OK&&c->last_network!=CP_CSM_WAIT)return rc_fail(c,c->last_network);
 c->last_usb=cp_ce_iap_step(c->usb,now,read_timeout,write_timeout);if(c->last_usb!=CP_IAPIO_OK&&c->last_usb!=CP_IAPIO_WAIT)return rc_fail(c,CP_CSM_DEAD);
 c->last_csm=cp_csm_iap_step(c->csm,now);if(c->last_csm!=CP_CSM_OK&&c->last_csm!=CP_CSM_WAIT)return rc_fail(c,c->last_csm);
 c->last_provider=cp_mfi_control_step(c->provider,now);if(c->last_provider!=CP_CSM_OK&&c->last_provider!=CP_CSM_WAIT)return rc_fail(c,c->last_provider);
 c->last_network=c->pump(c->network,now);c->network_calls++;if(c->last_network!=CP_CSM_OK&&c->last_network!=CP_CSM_WAIT)return rc_fail(c,c->last_network);return 0;
}
