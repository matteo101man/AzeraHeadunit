/* Production control/stream/adapter, explicit reliable-link boundary fixtures. */
#include "csm.c"
#include "csm-control.c"
#include "csm-iap.c"
static CP_IAP_LINK link;static CP_CONTROL control;static CP_CSM_IAP bridge;
static CP_CSM_IDENTITY identity={"Azera Headunit","AzeraCE","Community","LAB-ONLY-0001","0.1","EMULATED","en",1,1,0};
static CP_CSM_BUILD packet;static CP_CTRL_JOB job;
static struct{uint8_t data[CP_IAP_DATA],session;uint32_t bytes;} events[8];
static uint32_t qr,qw,available,send_calls,send_error,eofs,out_bytes;static uint8_t out[CP_CSM_MAX],copyout[CP_CSM_MAX];
uint32_t cp_iap_send(CP_IAP_LINK*c,uint32_t epoch,uint8_t session,const uint8_t*p,uint32_t n,uint32_t now){(void)now;(void)c;(void)epoch;send_calls++;if(send_error)return send_error;if(!available)return CP_IAP_WAIT;if(session!=10||n>CP_IAP_DATA||n>link.peer.wire-10||out_bytes+n>sizeof out)return CP_IAP_INVALID;available--;csm_copy(out+out_bytes,p,n);out_bytes+=n;return 0;}
uint32_t cp_iap_event(CP_IAP_LINK*c,uint8_t*s,uint8_t*p,uint32_t cap,uint32_t*n){(void)c;if(qr==qw)return CP_IAP_WAIT;if(cap<events[qr%8].bytes)return CP_IAP_LIMIT;*s=events[qr%8].session;*n=events[qr%8].bytes;csm_copy(p,events[qr%8].data,*n);qr++;return 0;}
void cp_iap_eof(CP_IAP_LINK*c,uint32_t epoch){if(c->epoch==epoch){eofs++;c->state=CP_IAP_STOPPED;qr=qw;}}
static int seed(void){cp_csm_iap_stop(&bridge);csm_zero(&bridge,sizeof bridge);csm_zero(&link,sizeof link);cp_control_stop(&control);qr=qw=send_calls=send_error=eofs=out_bytes=0;available=100;link.epoch=23;link.state=CP_IAP_NORMAL;link.config.wire=link.peer.wire=4096;cp_control_init(&control,&identity,23);return cp_csm_iap_start(&bridge,&link,&control,23)==0;}
static void push(uint8_t session,const uint8_t*p,uint32_t n){events[qw%8].session=session;events[qw%8].bytes=n;csm_copy(events[qw%8].data,p,n);qw++;}
static void steps(uint32_t n){while(n--)cp_csm_iap_step(&bridge,1);}
static void message(uint32_t id){cp_csm_begin(&packet,id);push(10,packet.data,packet.bytes);steps(3);}
uint32_t Size(void){return sizeof bridge;}
uint32_t Run(void){uint32_t bits=0,n,i,t,r;uint8_t session,data[]={9,8,7};
 if(seed()&&bridge.active&&bridge.link==&link&&bridge.control==&control)bits|=1;
 seed();message(0x1d00);if(control.identification==CP_CTRL_ID_SENT&&bridge.control_messages==1&&bridge.sent_messages==1&&bridge.sent_fragments==1&&out_bytes&&out[4]==0x1d&&out[5]==1)bits|=2;
 seed();cp_csm_begin(&packet,0x1d00);push(10,packet.data,3);push(10,packet.data+3,3);steps(5);if(bridge.control_messages==1&&bridge.input_fragments==2&&control.identification==CP_CTRL_ID_SENT)bits|=4;
 seed();cp_csm_begin(&packet,0xeeee);csm_copy(copyout,packet.data,6);csm_copy(copyout+6,packet.data,6);push(10,copyout,12);steps(5);if(control.unknown_messages==2&&bridge.control_messages==2)bits|=8;
 seed();link.peer.wire=32;available=0;message(0x1d00);available=1;cp_csm_iap_step(&bridge,1);t=bridge.tx_token;if(bridge.tx_offset==22&&control.identification==CP_CTRL_ID_QUEUED&&t){available=100;steps(8);if(control.identification==CP_CTRL_ID_SENT&&bridge.sent_messages==1&&bridge.sent_fragments==8&&out_bytes==174&&!bridge.tx_token)bits|=16;}
 seed();link.peer.wire=11;available=0;message(0x1d00);available=10000;cp_csm_iap_step(&bridge,1);if(bridge.sent_fragments==4&&bridge.tx_offset==4&&control.identification==CP_CTRL_ID_QUEUED)bits|=32;
 seed();push(11,data,3);push(12,0,0);steps(2);n=99;if(cp_csm_iap_other(&bridge,&session,copyout,2,&n)==CP_CSM_LIMIT&&!n&&qr==1&&cp_csm_iap_other(&bridge,&session,copyout,sizeof copyout,&n)==0&&session==11&&n==3&&copyout[0]==9){steps(2);if(!cp_csm_iap_other(&bridge,&session,copyout,sizeof copyout,&n)&&session==12&&!n&&bridge.other_events==2)bits|=64;}
 seed();message(0xaa00);cp_control_request(&control,&job);link.state=CP_IAP_STOPPED;r=cp_csm_iap_step(&bridge,1);if(r==CP_CSM_DEAD&&!bridge.active&&!bridge.control&&!bridge.link&&!control.active&&!control.job.kind)bits|=128;
 seed();link.epoch=control.epoch=24;r=cp_csm_iap_step(&bridge,1);if(r==CP_CSM_STALE&&link.state==CP_IAP_NORMAL&&control.active&&eofs==0&&!bridge.active)bits|=256;
 seed();message(0x1d00);push(11,data,3);steps(1);cp_csm_iap_stop(&bridge);for(i=0;i<sizeof bridge.input&&bridge.input[i]==0;i++);if(!bridge.active&&!bridge.link&&!bridge.control&&!bridge.tx_token&&!bridge.have_input&&!control.active&&link.state==CP_IAP_STOPPED&&i==sizeof bridge.input)bits|=512;
 seed();cp_csm_begin(&packet,0x1d00);packet.data[0]=0;push(10,packet.data,packet.bytes);steps(2);if(!bridge.active&&bridge.error==CP_CSM_INVALID&&!control.active)bits|=1024;
 seed();message(0x1d00);/* Queue another identity, then force failure after snapshot. */available=0;message(0x1d00);send_error=CP_IAP_DEAD;r=cp_csm_iap_step(&bridge,1);if(r==CP_CSM_DEAD&&!bridge.active&&!control.active&&!bridge.tx_token)bits|=2048;
 seed();message(0xaa00);cp_control_request(&control,&job);r=cp_csm_iap_step(&bridge,10001);if(r==CP_CSM_DEAD&&!bridge.active&&!control.active&&!control.job.kind)bits|=4096;
 seed();message(0xaa04);if(!bridge.active&&bridge.error==CP_CSM_DEAD&&!control.active)bits|=8192;
 seed();push(11,data,3);steps(1);link.state=CP_IAP_STOPPED;if(cp_csm_iap_other(&bridge,&session,copyout,sizeof copyout,&n)==CP_CSM_DEAD&&!bridge.have_input&&!bridge.active)bits|=16384;
 seed();cp_csm_iap_stop(&bridge);csm_zero(&bridge,sizeof bridge);link.state=CP_IAP_DETECT;if(cp_csm_iap_start(&bridge,&link,&control,23)==CP_CSM_INVALID&&!bridge.active)bits|=32768;
 return bits;
}
