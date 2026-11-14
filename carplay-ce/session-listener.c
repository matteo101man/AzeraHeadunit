/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "session-listener.h"
static void sl_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
static uint32_t sl_string(char*out,const char*in,uint32_t cap,uint32_t required){uint32_t n=0,i;while(n<cap&&in[n])n++;if(n==cap||(required&&!n)||cp_csm_utf8((const uint8_t*)in,n))return CP_CSM_INVALID;for(i=0;i<=n;i++)out[i]=in[i];return 0;}
static void sl_address(char*out,const uint8_t*ip){static const char hex[]="0123456789abcdef";uint32_t i,k=0;for(i=0;i<16;i++){out[k++]=hex[ip[i]>>4];out[k++]=hex[ip[i]&15];if((i&1)&&i!=15)out[k++]=':';}out[k]=0;}
void cp_session_listener_stop(CP_SESSION_LISTENER*c){if(!c)return;
 if(c->bridge&&c->bridge->epoch==c->epoch&&c->bridge->route==&c->route)cp_csm_iap_stop(c->bridge);
 if(c->session&&c->session->epoch==c->epoch)cp_session_control_stop(c->session);
 if(c->opened&&c->lease&&*c->lease==c->generation){cp_ip6_tcp_unlisten(c->listener);cp_ip6_tcp_abort(c->slot);}
 c->bridge=0;c->session=0;c->lease=0;c->active=c->opened=0;sl_zero(&c->endpoint,sizeof c->endpoint);sl_zero(&c->route,sizeof c->route);
}
uint32_t cp_session_listener_open(CP_SESSION_LISTENER*c,CP_CSM_IAP*bridge,CP_SESSION_CONTROL*session,uint32_t epoch,const CP_SESSION_LISTENER_CONFIG*cfg){CP_SESSION_ENDPOINT e;uint8_t ip[16];uint32_t preferred,r;
 if(!c||!bridge||!session||!cfg||!epoch||!cfg->lease||!*cfg->lease||cfg->listener>=2||cfg->slot>=4||!cfg->port||cfg->port>65535||c->active||c->opened||c->bridge||c->session||session->active||!bridge->active||bridge->epoch!=epoch||!bridge->control||bridge->control->epoch!=epoch||bridge->route)return CP_CSM_INVALID;
 sl_zero(&e,sizeof e);if(sl_string(e.device_id,cfg->device_id,sizeof e.device_id,1)||sl_string(e.public_key,cfg->public_key,sizeof e.public_key,0)||sl_string(e.source_version,cfg->source_version,sizeof e.source_version,1))return CP_CSM_INVALID;
 r=cp_ip6_address(ip,&preferred);if(r)return CP_CSM_DEAD;if(!preferred)return CP_CSM_WAIT;sl_address(e.address,ip);e.port=cfg->port;e.listener_generation=*cfg->lease;
 r=cp_ip6_tcp_listen(cfg->listener,(uint16_t)cfg->port,cfg->slot);if(r)return r==CP_IP6_WAIT?CP_CSM_WAIT:CP_CSM_INVALID;
 r=cp_session_control_start(session,bridge->control,epoch);if(r){cp_ip6_tcp_unlisten(cfg->listener);return r;}
 r=cp_session_route_init(&c->route,session);if(!r)r=cp_csm_iap_bind(bridge,&c->route);
 if(r){cp_session_control_stop(session);cp_ip6_tcp_unlisten(cfg->listener);sl_zero(&c->route,sizeof c->route);return r;}
 c->bridge=bridge;c->session=session;c->lease=cfg->lease;c->epoch=epoch;c->generation=*cfg->lease;c->listener=cfg->listener;c->slot=cfg->slot;c->endpoint=e;c->opened=c->active=1;return 0;
}
uint32_t cp_session_listener_step(CP_SESSION_LISTENER*c){uint8_t ip[16];char address[64];uint32_t preferred,r,i;int32_t error;
 if(!c||!c->active||!c->bridge||!c->session)return CP_CSM_DEAD;
 if(!c->lease||*c->lease!=c->generation||c->bridge->epoch!=c->epoch||c->session->epoch!=c->epoch){cp_session_listener_stop(c);return CP_CSM_STALE;}
 if(!c->bridge->active||c->bridge->route!=&c->route||!c->session->active){cp_session_listener_stop(c);return CP_CSM_DEAD;}
 r=cp_ip6_tcp_state(c->slot,&error);if(r!=CP_TCP_LISTENING&&r!=CP_TCP_CONNECTED&&r!=CP_TCP_EOF){cp_session_listener_stop(c);return CP_CSM_DEAD;}
 if(cp_ip6_address(ip,&preferred)||!preferred){cp_session_listener_stop(c);return CP_CSM_DEAD;}sl_address(address,ip);for(i=0;address[i]&&address[i]==c->endpoint.address[i];i++);if(address[i]!=c->endpoint.address[i]){cp_session_listener_stop(c);return CP_CSM_DEAD;}
 r=cp_session_control_prepare(c->session,c->epoch,&c->endpoint);if(r==CP_CSM_WAIT)return 0;if(r){cp_session_listener_stop(c);return r;}return 0;
}
