/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ce-receiver-config.h"
extern void Sleep(uint32_t);
uint32_t cp_ce_receiver_config(CP_SERVICE_BACKEND*b,CP_CE_HOST_BINDING*binding,CP_HOST_CONFIG*out,uint32_t now){uint32_t r;if(out)cp_crypto_wipe(out,sizeof(*out));if(!b||!binding||!out||b->active||b->channels||b->bus.shared||b->bus.mapping||b->bus.mutex)return CP_APP_INVALID;
 r=cp_ce_service_join(&b->bus,now);if(r)return r;r=cp_ce_host_binding_read(binding,b->bus.session,out);if(r)return r;
 r=cp_ce_service_enter(&b->bus,now);if(!r){if(!b->bus.shared->ready||b->bus.shared->closing)r=CP_APP_NOT_READY;while(cp_ce_service_leave(&b->bus))Sleep(20);}if(r)cp_crypto_wipe(out,sizeof(*out));return r;
}
