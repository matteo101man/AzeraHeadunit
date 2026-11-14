/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "app-channel.h"
static int cac_current(CP_APP_CHANNEL*c){return c&&c->active&&c->policy&&c->channel&&c->session&&c->policy->session==c->session&&c->policy->usb_epoch==c->epoch;}
static uint32_t cac_admit(void*user,uint32_t epoch,uint32_t now,CP_SETUP_CONFIG*out){CP_APP_CHANNEL*c=user;uint32_t r;
 if(!out||!cac_current(c)||c->epoch!=epoch||!c->channel->active||c->channel->epoch!=epoch)return CP_APP_STALE;
 r=cp_app_take_enrollment(c->policy,now);if(r)return r;*out=c->setup;
 cp_app_update(c->policy,CP_APP_ENROLLING,c->policy->trusted,epoch,0,1,1);return 0;
}
uint32_t cp_app_channel_bind(CP_APP_CHANNEL*c,CP_APP_CONTROL*p,CP_CONTROL_CHANNEL*channel,uint32_t epoch,const CP_SETUP_CONFIG*cfg){uint32_t i,difference=0,r;
 if(!c||c->active||!p||!p->session||!channel||!channel->active||!epoch||channel->epoch!=epoch||p->usb_epoch!=epoch||!cfg||!cfg->identity||!channel->has_identity||!cfg->code||!cfg->code_bytes||cfg->code_bytes>64||!cfg->random||!cfg->save)return CP_APP_INVALID;
 if(cfg->identity->id_bytes!=channel->identity.id_bytes)return CP_APP_INVALID;
 for(i=0;i<channel->identity.id_bytes;i++)difference|=cfg->identity->id[i]^channel->identity.id[i];for(i=0;i<32;i++)difference|=cfg->identity->seed[i]^channel->identity.seed[i];if(difference)return CP_APP_INVALID;
 r=cp_channel_enroll_gate(channel,epoch,cac_admit,c);if(r)return CP_APP_INVALID;
 c->policy=p;c->channel=channel;c->setup=*cfg;c->session=p->session;c->epoch=epoch;c->active=1;return 0;
}
uint32_t cp_app_channel_sync(CP_APP_CHANNEL*c,uint32_t trusted,uint32_t now){uint32_t state,busy,error=0,capable=1;CP_CONTROL_CHANNEL*p;
 if(!cac_current(c))return CP_APP_STALE;p=c->channel;
 if(p->active&&p->epoch!=c->epoch)return CP_APP_STALE;
 if(!p->active){state=p->error&&p->error!=CP_CHANNEL_CLOSED?CP_APP_ERROR:CP_APP_OFFLINE;error=p->error==CP_CHANNEL_CLOSED?0:p->error;busy=0;capable=0;}
 else if(p->encrypted){state=CP_APP_VERIFIED;busy=1;}
 else if(p->setup.epoch){state=CP_APP_ENROLLING;busy=1;}
 else if(p->pair.epoch){state=CP_APP_VERIFYING;busy=1;}
 else{state=CP_APP_WAITING;busy=0;}
 cp_app_tick(c->policy,now);cp_app_update(c->policy,state,trusted,c->epoch,error,busy,capable);return 0;
}
uint32_t cp_app_channel_stop(CP_APP_CHANNEL*c){if(!c)return CP_APP_INVALID;if(c->active&&c->channel&&c->channel->active&&c->channel->enroll_user==c)return CP_APP_BUSY;
 if(cac_current(c))cp_app_update(c->policy,CP_APP_OFFLINE,c->policy->trusted,c->epoch,0,0,0);cp_crypto_wipe(c,sizeof(*c));return 0;
}
