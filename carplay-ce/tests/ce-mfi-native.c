/* Native CE client over real IPv6/TCP; remote coprocessor is a fixture. */
#include "mfi-client.c"
#include "mfi-ip6.c"
#include "csm.c"
#include "csm-control.c"
#include "mfi-control.c"
/* @NETWORK_HELPERS@ */
static uint32_t provider_info[32]={0x464d5a41,1},generation=1;
static struct{uint8_t before[16];CP_MFI_CLIENT client;uint8_t after[16];} provider_guard;
static CP_MFI_IP6 provider_transport;static CP_MFI_TRANSPORT provider_ops;
static int request(uint32_t token,uint32_t operation,uint32_t challenge_bytes,uint32_t expected){uint32_t i,r,start,n=0;CP_MFI_CLIENT*c=&provider_guard.client;
 for(i=0;i<challenge_bytes;i++)payload[i]=(uint8_t)i;if(token==4)payload[0]=0xff;
 r=cp_mfi_start(c,1,token,operation,payload,challenge_bytes,GetTickCount());if(r){provider_info[19]=100+r;return 0;}
 for(i=0;i<challenge_bytes;i++)payload[i]=0x99;/* start must own the request */
 start=GetTickCount();do{if(!pump()){provider_info[19]=200;return 0;}r=cp_mfi_step(c,1,GetTickCount());if(r!=CP_MFI_WAIT)break;}while(GetTickCount()-start<7000);
 provider_info[14]+=c->sent_bytes;provider_info[15]+=c->received_bytes;
 if(token==4){provider_info[10]=r;provider_info[11]=cp_mfi_start(c,1,5,CP_MFI_CERT,0,0,GetTickCount());provider_info[28]=c->remote_status;if(r!=CP_MFI_REMOTE||provider_info[11]!=CP_MFI_REMOTE)return 0;}
 else{
  if(r||cp_mfi_take(c,1,token,received,sizeof received,&n)||n!=expected){provider_info[19]=300+r;return 0;}
  for(i=0;i<n;i++){uint8_t value=operation==CP_MFI_PROTOCOL?3:(uint8_t)(i^(operation==CP_MFI_CERT?0xc1:0x5a));if(received[i]!=value){provider_info[19]=400;return 0;}}
  provider_info[token+6]=n;
 }
 for(i=0;i<sizeof c->response;i++)if(c->response[i]){provider_info[19]=500;return 0;}
 for(i=0;i<sizeof c->request;i++)if(c->request[i]){provider_info[19]=501;return 0;}
 provider_info[6]++;return 1;
}
static CP_CONTROL provider_control;static CP_MFI_CONTROL provider_bridge;static CP_CSM_BUILD provider_packet;static CP_CSM_VIEW provider_view;
static CP_CSM_IDENTITY provider_identity={"Azera Headunit","AzeraCE","Community","LAB-ONLY-0001","0.1","EMULATED","en",1,1,0};
static int control_job(uint32_t target){uint32_t r,start=GetTickCount();while(provider_control.auth!=target&&GetTickCount()-start<7000){if(!pump())return 0;r=cp_mfi_control_step(&provider_bridge,GetTickCount());if(r!=CP_CSM_OK&&r!=CP_CSM_WAIT){provider_info[19]=610+provider_bridge.last_mfi;return 0;}}
 return provider_control.auth==target;
}
static int provider_control_test(void){uint32_t i,n,token;const CP_CSM_PARAM*p;CP_MFI_CLIENT*c=&provider_guard.client;
 cp_mfi_stop(c);if(cp_mfi_bind(c,&provider_ops,2)||cp_control_init(&provider_control,&provider_identity,2)||cp_mfi_control_start(&provider_bridge,&provider_control,c,2))return 0;
 cp_csm_begin(&provider_packet,0xaa00);if(cp_control_message(&provider_control,2,provider_packet.data,provider_packet.bytes,GetTickCount())||!control_job(CP_CTRL_CERT_QUEUED))return 0;
 provider_info[14]+=c->sent_bytes;provider_info[15]+=c->received_bytes;
 if(cp_control_output(&provider_control,received,sizeof received,&n,&token)||cp_csm_parse(received,n,&provider_view)||provider_view.id!=0xaa01)return 0;
 p=cp_csm_find(&provider_view,0);if(!p||p->bytes!=6000)return 0;for(i=0;i<p->bytes;i++)if(received[p->offset+i]!=(uint8_t)(i^0xc1))return 0;
 if(cp_control_sent(&provider_control,2,token))return 0;for(i=0;i<128;i++)payload[i]=(uint8_t)i;
 cp_csm_begin(&provider_packet,0xaa02);cp_csm_add(&provider_packet,0,payload,128);if(cp_control_message(&provider_control,2,provider_packet.data,provider_packet.bytes,GetTickCount())||!control_job(CP_CTRL_SIGN_QUEUED))return 0;
 provider_info[14]+=c->sent_bytes;provider_info[15]+=c->received_bytes;
 if(cp_control_output(&provider_control,received,sizeof received,&n,&token)||cp_csm_parse(received,n,&provider_view)||provider_view.id!=0xaa03)return 0;
 p=cp_csm_find(&provider_view,0);if(!p||p->bytes!=128)return 0;for(i=0;i<p->bytes;i++)if(received[p->offset+i]!=(uint8_t)(i^0x5a))return 0;
 if(cp_control_sent(&provider_control,2,token))return 0;
 cp_csm_begin(&provider_packet,0xaa05);if(cp_control_message(&provider_control,2,provider_packet.data,provider_packet.bytes,GetTickCount()))return 0;provider_info[30]=provider_control.auth==CP_CTRL_AUTH_OK;
 provider_info[23]=provider_bridge.completed;cp_mfi_control_stop(&provider_bridge);
 return provider_info[30]&&provider_info[23]==2&&!provider_bridge.active&&!provider_bridge.client&&!provider_bridge.control&&!provider_control.active;
}
void CollectorEntry(void){uint32_t i,start;int32_t error;CP_MFI_CLIENT*c=&provider_guard.client;
 if(GetFileAttributesW(NW("\\DiskB\\AZERA-MFI-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(1);return;}
 for(i=0;i<16;i++)provider_guard.before[i]=provider_guard.after[i]=0xa5;
 provider_info[2]=cp_ip6_start(mac,GetTickCount(),random_number)==0;if(!provider_info[2])goto done;
 provider_info[3]=preferred();if(!provider_info[3])goto done;
 provider_info[4]=cp_mfi_ip6_transport(&provider_transport,0,peer,45333,&generation,&provider_ops);if(provider_info[4])goto done;
 provider_info[5]=cp_mfi_bind(c,&provider_ops,1);if(provider_info[5])goto done;
 if(!request(1,CP_MFI_PROTOCOL,0,1)||!request(2,CP_MFI_CERT,0,6000)||!request(3,CP_MFI_SIGN,128,128)||!request(4,CP_MFI_SIGN,1,0))goto done;
 provider_info[17]=provider_info[29]=1;provider_info[22]=provider_control_test();if(!provider_info[22]){if(!provider_info[19])provider_info[19]=600;goto done;}
 start=GetTickCount();while(GetTickCount()-start<1000)if(!pump())goto done;
done:
 provider_info[12]=1;for(i=0;i<16;i++)if(provider_guard.before[i]!=0xa5||provider_guard.after[i]!=0xa5)provider_info[12]=0;
 cp_mfi_stop(c);provider_info[13]=!c->bound&&!c->transport.context&&!c->transport.open&&!c->transport.read&&!c->opened;
 provider_info[16]=cp_ip6_tcp_state(0,&error)==CP_TCP_UNUSED;provider_info[20]=c->state;provider_info[21]=!provider_transport.owned;provider_info[24]=tx;provider_info[25]=rx;provider_info[26]=info[27];provider_info[27]=!random_failed;provider_info[31]=sizeof *c;
 cp_ip6_stop();provider_info[18]=1;
 if(write(NW("\\DiskB\\mfi-info.bin"),provider_info,sizeof provider_info)){static const CPNW done[]=L"\xfeffnative MFi provider probe complete - Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)";write(NW("\\DiskB\\mfi-result.txt"),done,sizeof done-2);}ExitThread(0);
}
