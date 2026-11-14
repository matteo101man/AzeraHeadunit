/* Production receiver coordinator, explicit child/network API boundaries. */
#include "receiver-control.c"
static CP_RECEIVER_CONTROL receiver;static CP_CE_IAP usb;static CP_CSM_IAP csm;static CP_MFI_CONTROL provider;static CP_CONTROL control;static CP_MFI_CLIENT client;static CP_IAP_LINK link,other_link;static CP_CE_IO io;
static uint32_t usb_result,csm_result,provider_result,network_result,fail_at,network_calls,usb_calls,csm_calls,provider_calls,stops;static uint8_t order[32],stop_order[8];static uint32_t at;
uint32_t cp_ce_iap_step(CP_CE_IAP*c,uint32_t now,uint32_t r,uint32_t w){(void)c;(void)now;(void)r;(void)w;order[at++]='U';usb_calls++;return usb_result;}
uint32_t cp_csm_iap_step(CP_CSM_IAP*c,uint32_t now){(void)c;(void)now;order[at++]='C';csm_calls++;return csm_result;}
uint32_t cp_mfi_control_step(CP_MFI_CONTROL*c,uint32_t now){(void)c;(void)now;order[at++]='P';provider_calls++;return provider_result;}
void cp_mfi_control_stop(CP_MFI_CONTROL*c){stop_order[stops++]='P';c->active=0;}
void cp_csm_iap_stop(CP_CSM_IAP*c){stop_order[stops++]='C';c->active=0;}
void cp_ce_iap_stop(CP_CE_IAP*c){stop_order[stops++]='U';c->active=0;}
static uint32_t network(void*p,uint32_t now){(void)p;(void)now;order[at++]='N';network_calls++;return !fail_at||network_calls==fail_at?network_result:0;}
static void zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
static int seed(void){zero(&receiver,sizeof receiver);zero(&usb,sizeof usb);zero(&csm,sizeof csm);zero(&provider,sizeof provider);zero(&control,sizeof control);zero(&client,sizeof client);zero(&link,sizeof link);zero(&io,sizeof io);zero(order,sizeof order);zero(stop_order,sizeof stop_order);
 usb.epoch=csm.epoch=provider.epoch=control.epoch=client.epoch=link.epoch=io.epoch=23;usb.active=csm.active=provider.active=control.active=client.bound=1;link.state=CP_IAP_NORMAL;io.opened=1;usb.link=csm.link=&link;usb.io=&io;csm.control=provider.control=&control;provider.client=&client;
 usb_result=csm_result=provider_result=network_result=fail_at=network_calls=usb_calls=csm_calls=provider_calls=stops=at=0;return cp_receiver_control_start(&receiver,&usb,&csm,&provider,(void*)123,network,23)==0;
}
static int retired(void){return !receiver.active&&!receiver.usb&&!receiver.csm&&!receiver.provider&&!receiver.network&&!receiver.pump&&stops==3&&stop_order[0]=='P'&&stop_order[1]=='C'&&stop_order[2]=='U';}
uint32_t Run(void){uint32_t bits=0;
 if(seed()&&receiver.active&&receiver.epoch==23)bits|=1;
 seed();if(!cp_receiver_control_step(&receiver,1,10,1000)&&at==5&&order[0]=='N'&&order[1]=='U'&&order[2]=='C'&&order[3]=='P'&&order[4]=='N'&&receiver.network_calls==2)bits|=2;
 seed();usb_result=csm_result=provider_result=network_result=1;if(!cp_receiver_control_step(&receiver,1,10,1000)&&receiver.active&&provider_calls==1&&network_calls==2)bits|=4;
 seed();network_result=CP_CSM_DEAD;fail_at=1;if(cp_receiver_control_step(&receiver,1,10,1000)==CP_CSM_DEAD&&!usb_calls&&retired())bits|=8;
 seed();network_result=CP_CSM_DEAD;fail_at=2;if(cp_receiver_control_step(&receiver,1,10,1000)==CP_CSM_DEAD&&provider_calls==1&&retired())bits|=16;
 seed();usb_result=CP_IAPIO_IO;if(cp_receiver_control_step(&receiver,1,10,1000)==CP_CSM_DEAD&&!csm_calls&&!provider_calls&&network_calls==1&&retired())bits|=32;
 seed();csm_result=CP_CSM_LIMIT;if(cp_receiver_control_step(&receiver,1,10,1000)==CP_CSM_LIMIT&&!provider_calls&&retired())bits|=64;
 seed();provider_result=CP_CSM_STALE;if(cp_receiver_control_step(&receiver,1,10,1000)==CP_CSM_STALE&&network_calls==1&&retired())bits|=128;
 seed();csm.active=0;if(cp_receiver_control_step(&receiver,1,10,1000)==CP_CSM_DEAD&&!network_calls&&retired())bits|=256;
 seed();control.auth=CP_CTRL_AUTH_FAILED;if(cp_receiver_control_step(&receiver,1,10,1000)==CP_CSM_DEAD&&!network_calls&&retired())bits|=512;
 seed();usb.epoch=csm.epoch=provider.epoch=control.epoch=client.epoch=link.epoch=io.epoch=24;if(cp_receiver_control_step(&receiver,1,10,1000)==CP_CSM_STALE&&!network_calls&&!stops&&usb.active&&csm.active&&provider.active&&!receiver.active)bits|=1024;
 seed();csm.link=&other_link;if(cp_receiver_control_step(&receiver,1,10,1000)==CP_CSM_INVALID&&!network_calls&&retired())bits|=2048;
 seed();cp_receiver_control_stop(&receiver);if(retired()&&cp_receiver_control_step(&receiver,1,10,1000)==CP_CSM_DEAD&&!network_calls)bits|=4096;
 seed();cp_receiver_control_stop(&receiver);zero(&receiver,sizeof receiver);usb.active=csm.active=provider.active=1;if(cp_receiver_control_start(&receiver,&usb,&csm,&provider,0,0,23)==CP_CSM_INVALID&&!receiver.active&&usb.active&&provider.active)bits|=8192;
 seed();if(cp_receiver_control_start(&receiver,&usb,&csm,&provider,0,network,23)==CP_CSM_INVALID&&receiver.active&&!stops)bits|=16384;
 if(cp_receiver_control_step(0,1,10,1000)==CP_CSM_INVALID)bits|=32768;
 seed();io.opened=0;if(cp_receiver_control_step(&receiver,1,10,1000)==CP_CSM_DEAD&&!network_calls&&retired())bits|=65536;
 return bits;
}
