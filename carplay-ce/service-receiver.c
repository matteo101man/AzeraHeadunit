/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "service-receiver.h"
extern void Sleep(uint32_t);
static void csr_unlock(CP_CE_SERVICE_BUS*b){while(cp_ce_service_leave(b))Sleep(20);}
uint32_t cp_service_backend_open(CP_SERVICE_BACKEND*c,uint32_t epoch,uint32_t trusted,uint32_t now){uint32_t r;if(!c||!epoch||trusted>8||c->active||c->bus.shared||c->bus.mapping||c->bus.mutex||c->channels)return CP_APP_INVALID;
 r=cp_ce_service_join(&c->bus,now);if(r)return r;return cp_service_backend_activate(c,epoch,trusted,now);
}
uint32_t cp_service_backend_activate(CP_SERVICE_BACKEND*c,uint32_t epoch,uint32_t trusted,uint32_t now){uint32_t r;if(!c||!epoch||trusted>8||c->active||c->channels||!c->bus.session||!c->bus.shared||c->bus.owner)return CP_APP_INVALID;r=cp_ce_service_enter(&c->bus,now);if(r)return r;r=cp_service_attach(c->bus.shared,c->bus.session,epoch,now);if(!r){c->epoch=epoch;c->active=1;c->state=CP_APP_WAITING;c->trusted=trusted;c->error=c->busy=0;r=cp_service_update(c->bus.shared,c->bus.session,epoch,c->state,trusted,0,0,now);}csr_unlock(&c->bus);return r;
}
uint32_t cp_service_backend_touch(CP_SERVICE_BACKEND*c,uint32_t now){uint32_t r,closing;if(!c||!c->active)return CP_APP_NOT_READY;r=cp_ce_service_enter(&c->bus,now);if(r)return r;r=cp_service_update(c->bus.shared,c->bus.session,c->epoch,c->state,c->trusted,c->error,c->busy,now);closing=c->bus.shared->closing;csr_unlock(&c->bus);return !r&&closing?CP_APP_NOT_READY:r;}
uint32_t cp_service_backend_retire(CP_SERVICE_BACKEND*c,uint32_t now){uint32_t r;if(!c)return CP_APP_INVALID;if(c->channels)return CP_APP_BUSY;csr_unlock(&c->bus);
 if(c->active){r=cp_ce_service_detach(&c->bus,c->epoch,now);if(r==CP_APP_BUSY)return r;c->active=0;}
 r=cp_ce_service_close(&c->bus);if(r)return r;cp_crypto_wipe(c,sizeof(*c));return 0;
}
static uint32_t csr_admit(void*user,uint32_t epoch,uint32_t now,CP_SETUP_CONFIG*out){CP_SERVICE_CHANNEL*c=user;CP_SERVICE_BACKEND*b;uint32_t r;if(!c||!c->active||!out||!(b=c->backend)||!b->active||c->session!=b->bus.session||epoch!=c->epoch||epoch!=b->epoch||!c->channel->active||c->channel->epoch!=epoch)return CP_APP_STALE;
 r=cp_ce_service_enter(&b->bus,now);if(r)return r;r=cp_service_enroll(b->bus.shared,c->session,epoch,now);csr_unlock(&b->bus);if(!r){b->state=CP_APP_ENROLLING;b->busy=1;b->error=0;*out=c->setup;}return r;
}
uint32_t cp_service_channel_bind(CP_SERVICE_CHANNEL*c,CP_SERVICE_BACKEND*b,CP_CONTROL_CHANNEL*channel,const CP_SETUP_CONFIG*cfg){uint32_t i,difference=0,r;if(!c||c->active||!b||!b->active||b->channels||!channel||!channel->active||channel->epoch!=b->epoch||!channel->has_identity||!cfg||!cfg->identity||!cfg->code||!cfg->code_bytes||cfg->code_bytes>64||!cfg->random||!cfg->save)return CP_APP_INVALID;
 if(cfg->identity->id_bytes!=channel->identity.id_bytes)return CP_APP_INVALID;for(i=0;i<channel->identity.id_bytes;i++)difference|=cfg->identity->id[i]^channel->identity.id[i];for(i=0;i<32;i++)difference|=cfg->identity->seed[i]^channel->identity.seed[i];if(difference)return CP_APP_INVALID;
 r=cp_channel_enroll_gate(channel,b->epoch,csr_admit,c);if(r)return CP_APP_INVALID;c->backend=b;c->channel=channel;c->setup=*cfg;c->session=b->bus.session;c->epoch=b->epoch;c->active=1;b->channels=1;return 0;
}
uint32_t cp_service_channel_sync(CP_SERVICE_CHANNEL*c,uint32_t trusted,uint32_t now){CP_CONTROL_CHANNEL*p;CP_SERVICE_BACKEND*b;if(trusted>8)return CP_APP_INVALID;if(!c||!c->active||!(b=c->backend)||!b->active||b->bus.session!=c->session||b->epoch!=c->epoch)return CP_APP_STALE;p=c->channel;if(p->active&&p->epoch!=c->epoch)return CP_APP_STALE;
 if(!p->active){b->state=p->error&&p->error!=CP_CHANNEL_CLOSED?CP_APP_ERROR:CP_APP_WAITING;b->busy=0;b->error=p->error==CP_CHANNEL_CLOSED?0:p->error;}else{b->state=p->encrypted?CP_APP_VERIFIED:p->setup.epoch?CP_APP_ENROLLING:p->pair.epoch?CP_APP_VERIFYING:CP_APP_WAITING;b->busy=b->state!=CP_APP_WAITING;b->error=0;}b->trusted=trusted;return cp_service_backend_touch(b,now);
}
uint32_t cp_service_channel_stop(CP_SERVICE_CHANNEL*c){if(!c)return CP_APP_INVALID;if(c->active&&c->channel&&c->channel->active)return CP_APP_BUSY;if(c->active&&c->backend&&c->backend->epoch==c->epoch&&c->backend->bus.session==c->session)c->backend->channels=0;cp_crypto_wipe(c,sizeof(*c));return 0;}
