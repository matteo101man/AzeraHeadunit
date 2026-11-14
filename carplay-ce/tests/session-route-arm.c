/* Production routing/control/session with explicit reliable-link boundaries. */
#define Run BaseRun
#include "csm-iap-arm.c"
#undef Run
#include "session-wire.c"
#include "session-control.c"
#include "session-route.c"
static CP_SESSION_CONTROL projected;static CP_CSM_ROUTE route;
static CP_SESSION_ENDPOINT endpoint={"fe80::1234","AZERA-LAB","","1.0-lab",7000,17};
static uint32_t routes_seed(void){if(!seed())return 0;cp_session_control_stop(&projected);return !cp_session_control_start(&projected,&control,23)&&!cp_session_route_init(&route,&projected)&&!cp_csm_iap_bind(&bridge,&route);}
static uint32_t authenticate(void){uint8_t fixture=42;
 message(0x1d00);message(0x1d02);message(0xaa00);if(cp_control_request(&control,&job)||cp_control_complete(&control,23,job.token,&fixture,1,1))return 0;steps(3);
 cp_csm_begin(&packet,0xaa02);cp_csm_add(&packet,0,&fixture,1);push(10,packet.data,packet.bytes);steps(3);
 if(cp_control_request(&control,&job)||cp_control_complete(&control,23,job.token,&fixture,1,1))return 0;steps(3);message(0xaa05);
 out_bytes=send_calls=0;return bridge.active&&control.auth==CP_CTRL_AUTH_OK&&control.identification==CP_CTRL_ID_ACCEPTED;
}
static void offered(uint32_t value){cp_session_wired_availability(&packet,value,0,0);push(10,packet.data,packet.bytes);steps(3);}
uint32_t Run(void){uint32_t bits=0,n,t,initial,at,fragments;uint8_t other;CP_SESSION_WIRE v;
 if(BaseRun()!=65535)return bits;bits|=1;
 if(!routes_seed()||cp_csm_iap_bind(&bridge,&route)!=CP_CSM_INVALID||!authenticate()||projected.offered||control.unknown_messages)return bits;bits|=2;
 offered(1);if(!projected.offered||control.unknown_messages||cp_session_control_prepare(&projected,23,&endpoint))return bits;steps(3);
 if(!projected.sent||projected.queued||bridge.tx_owner||bridge.tx_token||cp_session_decode(out,out_bytes,&v)||v.id!=0x4301||v.port!=7000)return bits;bits|=4;
 initial=out_bytes;offered(1);steps(3);if(out_bytes!=initial||!projected.sent)return bits;bits|=8;
 if(!routes_seed()||!authenticate())return bits;offered(1);if(cp_session_control_prepare(&projected,23,&endpoint))return bits;link.peer.wire=32;available=1;cp_csm_iap_step(&bridge,1);t=bridge.tx_token;
 if(!t||bridge.tx_owner!=1||bridge.tx_offset!=22||!projected.leased||projected.sent)return bits;
 n=bridge.tx_size;available=100;steps(20);if(!projected.sent||out_bytes!=n||cp_session_decode(out,out_bytes,&v)||v.id!=0x4301)return bits;bits|=16;
 if(!routes_seed()||!authenticate())return bits;offered(1);if(cp_session_control_prepare(&projected,23,&endpoint))return bits;link.peer.wire=11;available=10000;cp_csm_iap_step(&bridge,1);
 if(bridge.tx_offset!=4||!bridge.tx_owner||projected.sent)return bits;bits|=32;
 /* Explicit base-output scheduling fixture: queue a valid identity frame
  * without restarting identification (which correctly retires a live start).
  * The producer must not change even when its token collides with the start. */
 initial=bridge.tx_size;cp_csm_identification(&control.output,&identity);control.output_token=projected.token;control.output_kind=0;steps(3);
 if(!bridge.tx_owner||!control.output_token)return bits;
 link.peer.wire=32;available=10000;steps(60);if(!projected.sent||out_bytes<=initial||cp_session_decode(out,initial,&v)||v.id!=0x4301||out[initial+4]!=0x1d||out[initial+5]!=1)return bits;bits|=64;
 if(!routes_seed()||!authenticate())return bits;offered(1);if(cp_session_control_prepare(&projected,23,&endpoint))return bits;
 /* Idle arbitration chooses the base output first, then the session. */
 cp_csm_identification(&control.output,&identity);control.output_token=projected.token;control.output_kind=0;steps(10);
 at=((uint32_t)out[2]<<8)|out[3];if(out[4]!=0x1d||out[5]!=1||!projected.sent||cp_session_decode(out+at,out_bytes-at,&v)||v.id!=0x4301)return bits;bits|=128;
 if(!routes_seed()||!authenticate())return bits;offered(1);available=0;if(cp_session_control_prepare(&projected,23,&endpoint))return bits;steps(2);fragments=bridge.sent_fragments;offered(0);
 if(bridge.active||projected.active||projected.control||bridge.route||bridge.tx_token||bridge.tx_owner||control.active||link.state!=CP_IAP_STOPPED||bridge.sent_fragments!=fragments)return bits;bits|=256;
 if(!routes_seed()||!authenticate())return bits;offered(1);if(cp_session_control_prepare(&projected,23,&endpoint))return bits;steps(3);offered(0);
 if(bridge.active||projected.active||bridge.error!=CP_CSM_DEAD)return bits;bits|=512;
 if(!routes_seed()||!authenticate())return bits;offered(1);available=1;link.peer.wire=32;if(cp_session_control_prepare(&projected,23,&endpoint))return bits;steps(1);message(0xaa04);
 if(bridge.active||projected.control||projected.queued||bridge.tx_token||projected.output.bytes)return bits;bits|=1024;
 if(!routes_seed()||!authenticate())return bits;offered(1);available=1;link.peer.wire=32;if(cp_session_control_prepare(&projected,23,&endpoint))return bits;steps(1);t=out_bytes;cp_session_control_stop(&projected);available=100;steps(1);
 if(bridge.active||out_bytes!=t||bridge.route||bridge.tx_token)return bits;bits|=2048;
 if(!routes_seed()||!authenticate())return bits;offered(1);if(cp_session_control_prepare(&projected,23,&endpoint))return bits;available=0;steps(1);
 /* A replaced session epoch must survive stale bridge retirement. */
 projected.epoch=24;steps(1);if(bridge.active||!projected.active||projected.epoch!=24||projected.output.bytes==0)return bits;cp_session_control_stop(&projected);bits|=4096;
 if(!routes_seed())return bits;offered(1);if(bridge.active||bridge.error!=CP_CSM_INVALID)return bits;bits|=8192;
 if(!routes_seed()||!authenticate())return bits;push(11,(const uint8_t*)"xyz",3);steps(1);cp_session_control_stop(&projected);
 if(cp_csm_iap_other(&bridge,&other,copyout,sizeof copyout,&n)!=CP_CSM_DEAD||bridge.active||bridge.have_input)return bits;bits|=16384;
 if(!routes_seed()||!authenticate())return bits;offered(1);if(cp_session_control_prepare(&projected,23,&endpoint))return bits;send_error=CP_IAP_DEAD;steps(1);
 if(bridge.active||projected.active||projected.output.bytes||bridge.tx_token||bridge.route)return bits;bits|=32768;
 if(!routes_seed()||!authenticate())return bits;offered(1);available=1;link.peer.wire=32;if(cp_session_control_prepare(&projected,23,&endpoint))return bits;steps(1);t=out_bytes;available=0;message(0x1d00);
 if(bridge.active||projected.active||out_bytes!=t||control.active)return bits;bits|=65536;
 if(!routes_seed()||!authenticate())return bits;offered(1);if(cp_session_control_prepare(&projected,23,&endpoint))return bits;link.state=CP_IAP_STOPPED;steps(1);
 if(bridge.active||projected.active||bridge.route||projected.control||projected.output.bytes)return bits;bits|=131072;
 return bits;
}
