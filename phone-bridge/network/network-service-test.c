#include "network-service-fixture.h"
#include "firmware/main/network_service.c"
#define CHECK(v) do{if(!(v))return __LINE__;if(fixture_failure)return 10000+fixture_failure;}while(0)
static uint8_t full_output[AU_OUTPUT_BYTES];
__declspec(dllexport) unsigned Run(void){uint8_t cmd[20],packet[256],bytes[16],report[32];unsigned before;
 controller=ConvertThreadToFiber(0);CHECK(controller);CHECK(au_service_init());CHECK(!au_service_init());worker_fiber=CreateFiber(65536,Fiber,0);CHECK(worker_fiber);
 au_command(cmd,AU_START,7,0);CHECK(au_service_command(cmd,20));CHECK(au_service_command(cmd,20));Step(2);
 CHECK(stream.session==7&&stream.state==AU_LISTENING&&create_calls==1&&listen_calls==1);
 CHECK(fixture_pcb.ours.addr==0x01004d0a&&fixture_pcb.his.addr==0x02004d0a&&fixture_pcb.dns[0].addr==0x0101a8c0);
 CHECK(au_service_command(cmd,20));Step(1);CHECK(create_calls==1);
 au_frame(packet,7,0,(const uint8_t*)"CL",2);CHECK(au_service_put(packet,256));
 au_frame(packet,7,1,(const uint8_t*)"IENT",4);CHECK(au_service_put(packet,256));bytes[0]=0x7e;bytes[1]=0xff;bytes[2]=3;bytes[3]=0xc0;bytes[4]=0x21;
 au_frame(packet,7,2,bytes,5);CHECK(au_service_put(packet,256));Step(1);
 CHECK(received_size==5&&!memcmp(received,bytes,5));CHECK(au_service_peek(packet)&&ab_u16(packet+6)==12&&!memcmp(packet+16,"CLIENTSERVER",12));
 au_command(cmd,AU_ACK,7,0);CHECK(au_service_command(cmd,20));CHECK(au_service_command(cmd,20));
 Step(12);Connected();CHECK(stream.state==AU_LINKED&&fixture_iface->napt);au_service_status(report);CHECK(au_valid_status(report,32)&&report[6]==3);
 core_context=1;CHECK(output_cb(&fixture_pcb,"reply",5,0)==5);core_context=0;CHECK(au_service_peek(packet)&&ab_u16(packet+6)==5);
 before=nat_on_calls;au_command(cmd,AU_STOP,7,0);CHECK(au_service_command(cmd,20));Step(8);
 CHECK(!stream.session&&stream.state==AU_STOPPED&&freed&&close_calls==1&&free_calls==1&&!fixture_iface->napt&&nat_on_calls==before);
 au_command(cmd,AU_START,8,0);CHECK(au_service_command(cmd,20));Step(2);Connected();CHECK(stream.state==AU_LINKED&&fixture_iface->napt&&create_calls==2);
 fixture_wifi=false;Step(15);CHECK(stream.state==AU_FAULT&&stream.error==AU_ERR_WIFI&&stream.session==8&&freed&&!fixture_iface->napt);
 au_frame(packet,8,0,bytes,5);CHECK(!au_service_put(packet,256));au_command(cmd,AU_START,8,0);CHECK(!au_service_command(cmd,20));
 au_command(cmd,AU_STOP,8,0);CHECK(au_service_command(cmd,20));Step(2);CHECK(!stream.session);
 fixture_wifi=true;Step(12);au_command(cmd,AU_START,9,0);CHECK(au_service_command(cmd,20));Step(2);Connected();CHECK(stream.state==AU_LINKED);
 au_service_disconnect();Step(8);CHECK(!stream.session&&freed&&!fixture_iface->napt&&create_calls==3&&free_calls==3);
 au_command(cmd,AU_START,10,0);CHECK(au_service_command(cmd,20));Step(2);Connected();
 core_context=1;CHECK(output_cb(&fixture_pcb,full_output,sizeof(full_output),0)==sizeof(full_output));CHECK(output_cb(&fixture_pcb,"x",1,0)==0);core_context=0;
 au_service_status(report);CHECK(au_valid_status(report,32)&&report[5]==AU_FAULT&&!(report[6]&AU_NAPT));Step(8);CHECK(freed&&!fixture_iface->napt);
 au_command(cmd,AU_STOP,10,0);CHECK(au_service_command(cmd,20));Step(2);CHECK(!stream.session);
 au_command(cmd,AU_START,11,0);CHECK(au_service_command(cmd,20));Step(2);Connected();CHECK(fixture_iface->napt);
 core_context=1;fixture_iface->up=fixture_iface->link=0;fixture_pcb.phase=PPP_PHASE_DEAD;status_cb(&fixture_pcb,6,0);core_context=0;
 CHECK(stream.state==AU_FAULT&&!fixture_iface->napt);Step(8);CHECK(freed&&free_calls==5);
 au_command(cmd,AU_STOP,11,0);CHECK(au_service_command(cmd,20));Step(2);CHECK(!stream.session);
 DeleteFiber(worker_fiber);CHECK(ConvertFiberToThread());return fixture_failure?10000+fixture_failure:0;
}
