/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "service-state.h"
static void css_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
uint32_t cp_service_valid(const CP_SERVICE_STATE*c){uint32_t i;if(!c||c->magic!=CP_SERVICE_MAGIC||c->version!=1||c->bytes!=sizeof(*c)||!c->policy.session||!c->policy.revision||c->closing>1||c->ready>1||c->backend_lost>1||c->policy.trusted>8||c->policy.state>CP_APP_ERROR||c->policy.busy>1||c->policy.capable>1||c->policy.attempts>3||c->policy.rate_active>1||c->policy.last_result>CP_APP_NOT_READY)return 0;
 if(c->backend_epoch&&(c->backend_epoch!=c->last_epoch||c->policy.usb_epoch!=c->backend_epoch))return 0;if(!c->backend_epoch&&(c->backend_lost||c->backend_heartbeat||c->policy.usb_epoch))return 0;
 for(i=0;i<8;i++)if(c->reserved[i])return 0;return 1;
}
static uint32_t css_current(CP_SERVICE_STATE*c,uint32_t session){return cp_service_valid(c)&&session&&c->policy.session==session;}
static uint32_t css_backend(CP_SERVICE_STATE*c,uint32_t session,uint32_t epoch){return css_current(c,session)&&epoch&&epoch==c->backend_epoch;}
uint32_t cp_service_begin(CP_SERVICE_STATE*c,uint32_t session,uint32_t ready,uint32_t trusted,uint32_t now){if(!c||c->magic||!session||ready>1||trusted>8)return CP_APP_INVALID;css_zero(c,sizeof(*c));c->magic=CP_SERVICE_MAGIC;c->version=1;c->bytes=sizeof(*c);c->heartbeat=now;c->ready=ready;cp_app_begin(&c->policy,session,now);cp_app_update(&c->policy,ready?CP_APP_WAITING:CP_APP_OFFLINE,trusted,0,0,0,ready);return 0;}
static void css_expire(CP_SERVICE_STATE*c,uint32_t now){if(c->backend_epoch&&!c->backend_lost&&(uint32_t)(now-c->backend_heartbeat)>=CP_SERVICE_TIMEOUT){c->backend_lost=1;cp_app_update(&c->policy,CP_APP_ERROR,c->policy.trusted,c->backend_epoch,CP_APP_STALE,1,0);}}
uint32_t cp_service_tick(CP_SERVICE_STATE*c,uint32_t now){if(!cp_service_valid(c))return CP_APP_INVALID;c->heartbeat=now;cp_app_tick(&c->policy,now);css_expire(c,now);return 0;
}
uint32_t cp_service_ready(CP_SERVICE_STATE*c,uint32_t ready,uint32_t trusted,uint32_t now){if(!cp_service_valid(c)||ready>1||trusted>8)return CP_APP_INVALID;if(c->closing)return CP_APP_NOT_READY;if(c->backend_epoch)return CP_APP_BUSY;cp_app_tick(&c->policy,now);c->ready=ready;cp_app_update(&c->policy,ready?CP_APP_WAITING:CP_APP_OFFLINE,trusted,0,0,0,ready);return 0;}
uint32_t cp_service_attach(CP_SERVICE_STATE*c,uint32_t session,uint32_t epoch,uint32_t now){if(!css_current(c,session))return CP_APP_STALE;if(c->closing||!c->ready)return CP_APP_NOT_READY;if(c->backend_epoch)return CP_APP_BUSY;if(!epoch||epoch<=c->last_epoch)return CP_APP_STALE;
 cp_app_tick(&c->policy,now);c->backend_epoch=c->last_epoch=epoch;c->backend_heartbeat=now;cp_app_update(&c->policy,CP_APP_WAITING,c->policy.trusted,epoch,0,0,1);return 0;
}
uint32_t cp_service_update(CP_SERVICE_STATE*c,uint32_t session,uint32_t epoch,uint32_t state,uint32_t trusted,uint32_t error,uint32_t busy,uint32_t now){if(!css_backend(c,session,epoch))return CP_APP_STALE;if(state>CP_APP_ERROR||trusted>8||busy>1)return CP_APP_INVALID;if(c->backend_lost)return CP_APP_STALE;
 if((uint32_t)(now-c->backend_heartbeat)>=CP_SERVICE_TIMEOUT){css_expire(c,now);return CP_APP_STALE;}c->backend_heartbeat=now;cp_app_tick(&c->policy,now);cp_app_update(&c->policy,state,trusted,epoch,error,busy,c->ready&&!c->closing);return 0;
}
uint32_t cp_service_enroll(CP_SERVICE_STATE*c,uint32_t session,uint32_t epoch,uint32_t now){uint32_t r;if(!css_backend(c,session,epoch))return CP_APP_STALE;if(c->closing||!c->ready)return CP_APP_NOT_READY;if(c->backend_lost||(uint32_t)(now-c->backend_heartbeat)>=CP_SERVICE_TIMEOUT){css_expire(c,now);return CP_APP_STALE;}
 r=cp_app_take_enrollment(&c->policy,now);if(!r){c->backend_heartbeat=now;cp_app_update(&c->policy,CP_APP_ENROLLING,c->policy.trusted,epoch,0,1,1);}return r;
}
uint32_t cp_service_detach(CP_SERVICE_STATE*c,uint32_t session,uint32_t epoch,uint32_t now){if(!css_backend(c,session,epoch))return CP_APP_STALE;cp_app_tick(&c->policy,now);c->backend_epoch=c->backend_heartbeat=c->backend_lost=0;c->policy.window_until=0;cp_app_update(&c->policy,c->ready&&!c->closing?CP_APP_WAITING:CP_APP_OFFLINE,c->policy.trusted,0,0,0,c->ready&&!c->closing);return 0;}
uint32_t cp_service_stop(CP_SERVICE_STATE*c,uint32_t now){if(!cp_service_valid(c))return CP_APP_INVALID;c->closing=1;c->ready=0;cp_app_tick(&c->policy,now);cp_app_update(&c->policy,CP_APP_OFFLINE,c->policy.trusted,c->backend_epoch,0,c->backend_epoch!=0,0);return c->backend_epoch?CP_APP_BUSY:0;}
uint32_t cp_service_dispose(CP_SERVICE_STATE*c){if(!cp_service_valid(c)||!c->closing)return CP_APP_INVALID;if(c->backend_epoch)return CP_APP_BUSY;css_zero(c,sizeof(*c));return 0;}
