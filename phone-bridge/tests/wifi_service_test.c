#include "wifi_service_fixture.h"
#include "../firmware/main/wifi_service.c"
#define CHECK(x) do{if(!(x))return __LINE__;}while(0)
static void execute(void){empty_cycles=0;if(!setjmp(escape))worker(0);}
static void make(uint8_t *p,unsigned op,unsigned id){
    memset(p,0,112);memcpy(p,"AZWC",4);p[4]=1;p[5]=(uint8_t)op;ab_w32(p+8,id);
    if(op==AW_JOIN){p[6]=3;p[7]=8;memcpy(p+12,"lab",3);memcpy(p+44,"12345678",8);}
    ab_w32(p+108,ab_crc(p,108));
}
__declspec(dllexport) int Run(void){
    uint8_t p[112],reply[48];
    CHECK(aw_service_init());aw_service_status(reply);
    CHECK(state==AW_DISABLED&&!init_calls&&!start_calls&&reply[5]==AW_DISABLED);
    make(p,AW_SCAN,1);CHECK(aw_service_submit(p,112));CHECK(aw_service_submit(p,112));
    CHECK(!aw_service_submit(p,111));p[5]=AW_OFF;ab_w32(p+108,ab_crc(p,108));CHECK(!aw_service_submit(p,112));
    make(p,AW_SCAN,2);CHECK(!aw_service_submit(p,112));execute();
    CHECK(state==AW_IDLE&&count==2&&!busy&&init_calls==1&&storage_mode==WIFI_STORAGE_RAM);
    CHECK(aw_service_ap(0,reply)&&reply[8]==3&&!memcmp(reply+12,"lab",3));CHECK(!aw_service_ap(2,reply));
    CHECK(ab_u32(reply+44)==ab_crc(reply,44));
    make(p,AW_JOIN,2);CHECK(aw_service_submit(p,112));execute();
    CHECK(state==AW_CONNECTING&&connect_calls==1&&joining&&configured.sta.threshold.authmode==WIFI_AUTH_WPA2_PSK);
    CHECK(configured.sta.pmf_cfg.capable&&!memcmp(configured.sta.password,"12345678",8));
    make(p,AW_SCAN,3);CHECK(!aw_service_submit(p,112));
    ip_event_got_ip_t got={0};got.ip_info.ip.addr=0x0901a8c0;event(0,IP_EVENT,IP_EVENT_STA_GOT_IP,&got);
    CHECK(state==AW_ONLINE&&!join_until&&ipv4[0]==192&&ipv4[3]==9);
    make(p,AW_JOIN,3);CHECK(!aw_service_submit(p,112));
    make(p,AW_OFF,3);CHECK(aw_service_submit(p,112));execute();
    CHECK(state==AW_DISABLED&&!started&&!joining&&!ipv4[0]&&stop_calls==1);
    for(unsigned i=0;i<sizeof(configured);i++)CHECK(!((uint8_t*)&configured)[i]);
    event(0,IP_EVENT,IP_EVENT_STA_GOT_IP,&got);CHECK(state==AW_DISABLED&&!ipv4[0]);
    make(p,AW_JOIN,4);CHECK(aw_service_submit(p,112));execute();CHECK(state==AW_CONNECTING&&start_calls==2);
    now=20000001;empty_cycles=1;if(!setjmp(escape))worker(0);
    CHECK(state==AW_FAILED&&error==ESP_ERR_TIMEOUT&&!joining&&disconnect_calls==1&&connect_calls==2);
    event(0,IP_EVENT,IP_EVENT_STA_GOT_IP,&got);CHECK(state==AW_FAILED&&!ipv4[0]);
    make(p,AW_JOIN,5);CHECK(!aw_service_submit(p,112));
    make(p,AW_OFF,5);CHECK(aw_service_submit(p,112));execute();
    make(p,AW_JOIN,6);CHECK(aw_service_submit(p,112));execute();
    wifi_event_sta_disconnected_t lost={.reason=202};event(0,WIFI_EVENT,WIFI_EVENT_STA_DISCONNECTED,&lost);
    CHECK(state==AW_FAILED&&reason==202&&connect_calls==3);
    make(p,AW_SCAN,7);fail_scan=1;CHECK(aw_service_submit(p,112));execute();CHECK(state==AW_FAILED&&!count&&!busy);
    make(p,AW_OFF,8);fail_stop_event=1;CHECK(aw_service_submit(p,112));execute();CHECK(state==AW_FAILED&&init_error==ESP_ERR_TIMEOUT);
    make(p,AW_SCAN,9);CHECK(aw_service_submit(p,112));execute();CHECK(state==AW_FAILED&&error==ESP_ERR_TIMEOUT&&init_calls==1);
    return 0;
}
