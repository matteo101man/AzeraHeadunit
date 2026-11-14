/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "app-control.h"
static void ca_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
static void ca_revision(CP_APP_CONTROL*c){if(c->revision==0xffffffffu){c->capable=0;c->window_until=0;c->error=CP_APP_LIMIT;}else c->revision++;}
void cp_app_stop(CP_APP_CONTROL*c){if(c)ca_zero(c,sizeof(*c));}
uint32_t cp_app_begin(CP_APP_CONTROL*c,uint32_t session,uint32_t now){if(!c||!session||c->session)return CP_APP_INVALID;cp_app_stop(c);c->session=session;c->revision=1;c->state=CP_APP_OFFLINE;c->rate_started=now;return 0;}
uint32_t cp_app_rebind(CP_APP_CONTROL*c,uint32_t session,uint32_t now){if(!c||!c->session||!session||session==c->session)return CP_APP_INVALID;cp_app_tick(c,now);c->session=session;c->revision=1;c->window_until=c->last_sequence=c->last_result=0;c->state=CP_APP_OFFLINE;c->trusted=c->usb_epoch=c->error=c->busy=c->capable=0;return 0;}
void cp_app_update(CP_APP_CONTROL*c,uint32_t state,uint32_t trusted,uint32_t epoch,uint32_t error,uint32_t busy,uint32_t capable){if(!c||!c->session)return;
 if(state>CP_APP_ERROR||trusted>8||busy>1||capable>1){state=CP_APP_ERROR;trusted=epoch=busy=capable=0;error=CP_APP_INVALID;}
 if(c->state!=state||c->trusted!=trusted||c->usb_epoch!=epoch||c->error!=error||c->busy!=busy||c->capable!=capable){c->state=state;c->trusted=trusted;c->usb_epoch=epoch;c->error=error;c->busy=busy;c->capable=capable;if(!capable)c->window_until=0;ca_revision(c);}
}
void cp_app_tick(CP_APP_CONTROL*c,uint32_t now){if(!c||!c->session)return;if(c->window_until&&(int32_t)(now-c->window_until)>=0){c->window_until=0;ca_revision(c);}if(c->rate_active&&(uint32_t)(now-c->rate_started)>=CP_APP_RATE_MS){c->rate_active=0;c->attempts=0;ca_revision(c);}}
static uint32_t ca_result(CP_APP_CONTROL*c,uint32_t result){c->last_result=result;return result;}
uint32_t cp_app_request(CP_APP_CONTROL*c,uint32_t session,uint32_t revision,uint32_t sequence,uint32_t operation,uint32_t argument,uint32_t now){if(!c||!c->session||!session||session!=c->session)return CP_APP_STALE;cp_app_tick(c,now);
 if(!sequence||sequence<=c->last_sequence)return CP_APP_STALE;c->last_sequence=sequence;
 if(revision!=c->revision)return ca_result(c,CP_APP_STALE);if(argument||(operation!=CP_APP_OPEN&&operation!=CP_APP_CANCEL))return ca_result(c,CP_APP_INVALID);
 if(!c->capable||c->revision==0xffffffffu)return ca_result(c,CP_APP_NOT_READY);
 if(operation==CP_APP_CANCEL){if(c->window_until){c->window_until=0;ca_revision(c);}return ca_result(c,0);}
 if(c->busy)return ca_result(c,CP_APP_BUSY);if(c->window_until)return ca_result(c,CP_APP_BUSY);if(c->rate_active&&c->attempts>=3)return ca_result(c,CP_APP_LIMIT);
 c->window_until=now+CP_APP_WINDOW_MS;if(!c->window_until)c->window_until=0xffffffffu;ca_revision(c);return ca_result(c,0);
}
uint32_t cp_app_take_enrollment(CP_APP_CONTROL*c,uint32_t now){if(!c||!c->session)return CP_APP_NOT_READY;cp_app_tick(c,now);if(!c->capable||!c->window_until||c->busy)return CP_APP_NOT_READY;if(c->rate_active&&c->attempts>=3)return CP_APP_LIMIT;
 c->window_until=0;if(!c->rate_active){c->rate_active=1;c->rate_started=now;c->attempts=0;}c->attempts++;ca_revision(c);return 0;
}
void cp_app_publish(const CP_APP_CONTROL*c,CP_APP_SHARED*m,uint32_t now){if(!c||!m)return;m->magic=CP_APP_MAGIC;m->version=CP_APP_VERSION;m->bytes=sizeof(*m);m->session=c->session;m->revision=c->revision;m->heartbeat=now;m->state=c->state;m->window_until=c->window_until;m->trusted=c->trusted;m->usb_epoch=c->usb_epoch;m->error=c->error;m->busy=c->busy;m->attempts=c->attempts;m->capable=c->capable;m->last_sequence=c->last_sequence;m->last_result=c->last_result;}
uint32_t cp_app_poll(CP_APP_CONTROL*c,CP_APP_SHARED*m,uint32_t now){uint32_t result=0,sequence;if(!c||!m||!c->session)return CP_APP_INVALID;cp_app_tick(c,now);
 if(m->magic&&m->session!=c->session)return CP_APP_STALE;
 sequence=m->command_sequence;if(sequence){result=cp_app_request(c,m->command_session,m->command_revision,sequence,m->command_operation,m->command_argument,now);m->command_sequence=m->command_operation=m->command_revision=m->command_argument=m->command_session=0;}
 cp_app_publish(c,m,now);return result;
}
uint32_t cp_app_snapshot_valid(const CP_APP_SHARED*m,uint32_t now){uint32_t i;if(!m||m->magic!=CP_APP_MAGIC||m->version!=CP_APP_VERSION||m->bytes!=sizeof(*m)||!m->session||!m->revision||m->state>CP_APP_ERROR||m->trusted>8||m->busy>1||m->capable>1||m->last_result>CP_APP_NOT_READY||m->attempts>3||(uint32_t)(now-m->heartbeat)>=3000)return 0;
 if(m->window_until&&((int32_t)(m->window_until-now)<=0||(uint32_t)(m->window_until-now)>CP_APP_WINDOW_MS))return 0;for(i=0;i<11;i++)if(m->reserved[i])return 0;return 1;
}
uint32_t cp_app_submit(CP_APP_SHARED*m,uint32_t session,uint32_t revision,uint32_t sequence,uint32_t operation,uint32_t now){if(!cp_app_snapshot_valid(m,now)||m->session!=session||m->revision!=revision)return CP_APP_STALE;if(!m->capable)return CP_APP_NOT_READY;if(m->command_sequence)return CP_APP_BUSY;if(!sequence||sequence<=m->last_sequence)return CP_APP_STALE;if(operation!=CP_APP_OPEN&&operation!=CP_APP_CANCEL)return CP_APP_INVALID;
 m->command_operation=operation;m->command_revision=revision;m->command_argument=0;m->command_session=session;m->command_sequence=sequence;return 0;
}
