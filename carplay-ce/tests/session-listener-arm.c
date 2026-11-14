/* Production binding/route/control; explicit network and link boundaries. */
#include "csm.c"
#include "csm-control.c"
#include "csm-iap.c"
#include "session-wire.c"
#include "session-control.c"
#include "session-route.c"
#include "session-listener.c"
static CP_IAP_LINK link;static CP_CONTROL auth;static CP_CSM_IAP bridge;static CP_SESSION_CONTROL session;static CP_SESSION_LISTENER bound;
static uint32_t lease=1,preferred=1,listen_error,opens,closes,aborts,state=CP_TCP_UNUSED,wire_bytes;
static uint8_t address_bytes[16]={0xfe,0x80,0,0,0,0,0,0,0,0xa0,0xb0,0xff,0xfe,0xc0,0xd0,0xe0},wire[CP_CSM_MAX];
static CP_SESSION_LISTENER_CONFIG cfg={0,1,7000,&lease,"AZERA-LAB-ONLY","","0.1-lab"};
static CP_CSM_IDENTITY identity={"Azera","CE","Lab","TEST","1","1","en",1,1,0};static CP_CSM_BUILD message;
uint32_t cp_ip6_address(uint8_t*out,uint32_t*p){csm_copy(out,address_bytes,16);*p=preferred;return 0;}
uint32_t cp_ip6_tcp_listen(uint32_t listener,uint16_t port,uint32_t slot){if(listener!=0||port!=7000||slot!=1)return CP_IP6_INVALID;opens++;if(listen_error)return listen_error;state=CP_TCP_LISTENING;return 0;}
uint32_t cp_ip6_tcp_unlisten(uint32_t listener){if(listener!=0)return CP_IP6_INVALID;closes++;state=CP_TCP_UNUSED;return 0;}
void cp_ip6_tcp_abort(uint32_t slot){if(slot==1){aborts++;state=CP_TCP_UNUSED;}}
uint32_t cp_ip6_tcp_state(uint32_t slot,int32_t*error){*error=0;return slot==1?state:CP_TCP_UNUSED;}
uint32_t cp_iap_send(CP_IAP_LINK*c,uint32_t epoch,uint8_t s,const uint8_t*p,uint32_t n,uint32_t now){(void)c;(void)epoch;(void)now;if(s!=10||wire_bytes+n>sizeof wire)return CP_IAP_INVALID;csm_copy(wire+wire_bytes,p,n);wire_bytes+=n;return 0;}
uint32_t cp_iap_event(CP_IAP_LINK*c,uint8_t*s,uint8_t*p,uint32_t cap,uint32_t*n){(void)c;(void)s;(void)p;(void)cap;*n=0;return CP_IAP_WAIT;}
void cp_iap_eof(CP_IAP_LINK*c,uint32_t epoch){if(c->epoch==epoch)c->state=CP_IAP_STOPPED;}
static uint32_t eq(const char*a,const char*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static uint32_t seed(void){cp_session_listener_stop(&bound);cp_csm_iap_stop(&bridge);cp_control_stop(&auth);csm_zero(&bridge,sizeof bridge);csm_zero(&link,sizeof link);preferred=1;lease=1;listen_error=opens=closes=aborts=wire_bytes=0;state=CP_TCP_UNUSED;address_bytes[15]=0xe0;link.epoch=23;link.state=CP_IAP_NORMAL;link.peer.wire=link.config.wire=4096;
 if(cp_control_init(&auth,&identity,23)||cp_csm_iap_start(&bridge,&link,&auth,23))return 0;auth.auth=CP_CTRL_AUTH_OK;auth.identification=CP_CTRL_ID_ACCEPTED;return 1;}
static uint32_t open(void){return cp_session_listener_open(&bound,&bridge,&session,23,&cfg);}
static uint32_t offer(void){cp_session_wired_availability(&message,1,0,0);return cp_session_control_message(&session,23,message.data,message.bytes);}
uint32_t Run(void){uint32_t bits=0,n;CP_SESSION_WIRE decoded;
 if(!seed())return bits;preferred=0;if(open()!=CP_CSM_WAIT||opens||session.active||bound.active)return bits;bits|=1;
 preferred=1;lease=0;if(open()!=CP_CSM_INVALID||opens)return bits;lease=1;cfg.port=65536;if(open()!=CP_CSM_INVALID||opens)return bits;cfg.port=7000;bits|=2;
 if(open()||!bound.active||!bound.opened||bridge.route!=&bound.route||!eq(bound.endpoint.address,"fe80:0000:0000:0000:00a0:b0ff:fec0:d0e0")||bound.endpoint.port!=7000||bound.endpoint.listener_generation!=1)return bits;bits|=4;
 if(open()!=CP_CSM_INVALID||opens!=1||cp_session_listener_step(&bound)||session.queued)return bits;bits|=8;
 if(offer()||cp_session_listener_step(&bound)||!session.queued)return bits;cp_csm_iap_step(&bridge,1);
 if(!session.sent||cp_session_decode(wire,wire_bytes,&decoded)||decoded.port!=7000||decoded.ip_count[0]!=1||decoded.source_version.bytes!=7||decoded.device_id.bytes!=14)return bits;bits|=16;
 cp_session_listener_stop(&bound);if(bridge.active||session.active||bound.active||bound.opened||bound.bridge||bound.session||closes!=1||aborts!=1||bound.endpoint.address[0])return bits;cp_session_listener_stop(&bound);if(closes!=1||aborts!=1)return bits;bits|=32;
 if(!seed())return bits;listen_error=CP_IP6_WAIT;if(open()!=CP_CSM_WAIT||session.active||bound.active||bridge.route||closes)return bits;bits|=64;
 listen_error=CP_IP6_ERROR;if(open()!=CP_CSM_INVALID||session.active||bound.active||bridge.route)return bits;bits|=128;
 if(!seed())return bits;bridge.control_messages=1;if(open()!=CP_CSM_INVALID||session.active||bound.active||bound.opened||bridge.route||!bridge.active||!auth.active||closes!=1)return bits;bits|=256;
 if(!seed()||open())return bits;lease=2;state=CP_TCP_CONNECTED;if(cp_session_listener_step(&bound)!=CP_CSM_STALE||bound.active||closes||aborts||state!=CP_TCP_CONNECTED)return bits;bits|=512;
 if(!seed()||open())return bits;state=CP_TCP_FAILED;if(cp_session_listener_step(&bound)!=CP_CSM_DEAD||bound.active||bridge.active||closes!=1||aborts!=1)return bits;bits|=1024;
 if(!seed()||open())return bits;preferred=0;if(cp_session_listener_step(&bound)!=CP_CSM_DEAD||bound.active||bridge.active)return bits;bits|=2048;
 if(!seed()||open())return bits;address_bytes[15]=0xe1;if(cp_session_listener_step(&bound)!=CP_CSM_DEAD||bound.active||bridge.active)return bits;bits|=4096;
 if(!seed())return bits;for(n=0;n<sizeof cfg.device_id;n++)cfg.device_id[n]='x';if(open()!=CP_CSM_INVALID||opens)return bits;bits|=8192;
 return bits;
}
