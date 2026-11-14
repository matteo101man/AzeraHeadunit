#ifdef AZERA_WIFI_LAB
#include "wifi_service.h"
#include "wifi_control.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/event_groups.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_timer.h"
#include <string.h>

static portMUX_TYPE lock=portMUX_INITIALIZER_UNLOCKED;
static QueueHandle_t commands;
static EventGroupHandle_t events;
static uint8_t state=AW_DISABLED,count,busy;
static uint16_t reason;
static uint32_t error,last_id,generation;
static uint8_t ipv4[4],aps[AW_MAX_AP][AW_AP_BYTES],last_command[AW_COMMAND_BYTES];
static bool has_last,ready,started,joining;
static esp_err_t init_error;
static int64_t join_until;
static esp_netif_t *station;

static void set_state(uint8_t next,esp_err_t err) {
    portENTER_CRITICAL(&lock);state=next;error=(uint32_t)err;generation++;portEXIT_CRITICAL(&lock);
}
static void event(void *arg,esp_event_base_t base,int32_t id,void *data) {
    (void)arg;
    if(base==WIFI_EVENT&&id==WIFI_EVENT_STA_STOP){xEventGroupSetBits(events,1);return;}
    if(base==IP_EVENT&&id==IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *ip=data;
        portENTER_CRITICAL(&lock);
        if(joining){memcpy(ipv4,&ip->ip_info.ip.addr,4);state=AW_ONLINE;error=0;reason=0;join_until=0;generation++;}
        portEXIT_CRITICAL(&lock);
    } else if(base==WIFI_EVENT&&id==WIFI_EVENT_STA_DISCONNECTED) {
        wifi_event_sta_disconnected_t *d=data;
        portENTER_CRITICAL(&lock);memset(ipv4,0,4);
        if(joining){state=AW_FAILED;reason=d->reason;joining=false;join_until=0;generation++;}
        portEXIT_CRITICAL(&lock);
        /* No unbounded reconnect loop. A fresh explicit JOIN retries. */
    }
}
static esp_err_t start(void) {
    esp_err_t e;
    if(init_error)return init_error;
    if(!ready) {
        /* Partial initialization is never retried over an existing netif. */
        init_error=ESP_FAIL;
        if((e=esp_netif_init())!=ESP_OK)return init_error=e;
        if((e=esp_event_loop_create_default())!=ESP_OK&&e!=ESP_ERR_INVALID_STATE)return init_error=e;
        station=esp_netif_create_default_wifi_sta();if(!station)return init_error=ESP_ERR_NO_MEM;
        wifi_init_config_t cfg=WIFI_INIT_CONFIG_DEFAULT();
        if((e=esp_wifi_init(&cfg))!=ESP_OK)return init_error=e;
        if((e=esp_event_handler_register(WIFI_EVENT,ESP_EVENT_ANY_ID,event,0))!=ESP_OK)return init_error=e;
        if((e=esp_event_handler_register(IP_EVENT,IP_EVENT_STA_GOT_IP,event,0))!=ESP_OK)return init_error=e;
        if((e=esp_wifi_set_storage(WIFI_STORAGE_RAM))!=ESP_OK)return init_error=e;
        if((e=esp_wifi_set_mode(WIFI_MODE_STA))!=ESP_OK)return init_error=e;
        ready=true;init_error=ESP_OK;
    }
    if(!started){if((e=esp_wifi_start())!=ESP_OK)return e;started=true;}
    return ESP_OK;
}
static void worker(void *unused) {
    uint8_t command[AW_COMMAND_BYTES];(void)unused;
    for(;;) {
        if(xQueueReceive(commands,command,pdMS_TO_TICKS(250))!=pdTRUE) {
            bool expired=false;
            portENTER_CRITICAL(&lock);
            if(state==AW_CONNECTING&&join_until&&esp_timer_get_time()>=join_until) {
                joining=false;join_until=0;state=AW_FAILED;error=ESP_ERR_TIMEOUT;generation++;expired=true;
            }
            portEXIT_CRITICAL(&lock);
            if(expired)esp_wifi_disconnect();
            continue;
        }
        esp_err_t e=ESP_OK;
        if(command[5]==AW_OFF) {
            portENTER_CRITICAL(&lock);joining=false;join_until=0;memset(ipv4,0,4);count=0;reason=0;portEXIT_CRITICAL(&lock);
            if(started){
                xEventGroupClearBits(events,1);e=esp_wifi_stop();
                if(e==ESP_OK) {
                    /* Drain previous connection events before permitting a new JOIN. */
                    if(xEventGroupWaitBits(events,1,pdTRUE,pdFALSE,pdMS_TO_TICKS(2000))&1)started=false;
                    else {e=ESP_ERR_TIMEOUT;init_error=e;}
                }
            }
            /* Erase the RAM-only driver configuration after the radio stops. */
            if(ready){wifi_config_t empty={0};esp_err_t wipe=esp_wifi_set_config(WIFI_IF_STA,&empty);if(e==ESP_OK)e=wipe;}
            set_state(e==ESP_OK?AW_DISABLED:AW_FAILED,e);
        } else if((e=start())==ESP_OK) {
            if(command[5]==AW_SCAN) {
                bool connected;
                portENTER_CRITICAL(&lock);connected=state==AW_ONLINE;count=0;portEXIT_CRITICAL(&lock);
                set_state(AW_SCANNING,ESP_OK);
                wifi_scan_config_t scan={0};scan.scan_type=WIFI_SCAN_TYPE_ACTIVE;
                scan.scan_time.active.min=40;scan.scan_time.active.max=120;
                e=esp_wifi_scan_start(&scan,true);
                wifi_ap_record_t records[AW_MAX_AP];uint16_t found=AW_MAX_AP;
                if(e==ESP_OK)e=esp_wifi_scan_get_ap_records(&found,records);
                if(e==ESP_OK) {
                    portENTER_CRITICAL(&lock);
                    memset(aps,0,sizeof(aps));count=(uint8_t)found;
                    for(unsigned i=0;i<found;i++) {
                        uint8_t *p=aps[i];p[0]='A';p[1]='Z';p[2]='W';p[3]='A';p[4]=1;
                        p[5]=(uint8_t)records[i].authmode;p[6]=records[i].primary;p[7]=(uint8_t)records[i].rssi;
                        p[8]=(uint8_t)strnlen((const char*)records[i].ssid,32);memcpy(p+12,records[i].ssid,p[8]);
                        ab_w32(p+44,ab_crc(p,44));
                    }
                    portEXIT_CRITICAL(&lock);
                } else esp_wifi_clear_ap_list();
                /* An asynchronous disconnect during the scan must win. */
                portENTER_CRITICAL(&lock);
                if(state==AW_SCANNING){state=e==ESP_OK?(connected?AW_ONLINE:AW_IDLE):AW_FAILED;error=e;generation++;}
                portEXIT_CRITICAL(&lock);
            } else {
                portENTER_CRITICAL(&lock);joining=false;memset(ipv4,0,4);reason=0;count=0;portEXIT_CRITICAL(&lock);
                wifi_config_t cfg={0};memcpy(cfg.sta.ssid,command+12,command[6]);memcpy(cfg.sta.password,command+44,command[7]);
                cfg.sta.threshold.authmode=WIFI_AUTH_WPA2_PSK;cfg.sta.pmf_cfg.capable=true;
                e=esp_wifi_set_config(WIFI_IF_STA,&cfg);memset(&cfg,0,sizeof(cfg));
                if(e==ESP_OK) {
                    portENTER_CRITICAL(&lock);joining=true;join_until=esp_timer_get_time()+20000000;portEXIT_CRITICAL(&lock);
                    set_state(AW_CONNECTING,ESP_OK);e=esp_wifi_connect();
                }
                if(e!=ESP_OK)set_state(AW_FAILED,e);
            }
        } else set_state(AW_FAILED,e);
        memset(command,0,sizeof(command));
        portENTER_CRITICAL(&lock);busy=0;generation++;portEXIT_CRITICAL(&lock);
    }
}
bool aw_service_init(void) {
    events=xEventGroupCreate();if(!events)return false;
    commands=xQueueCreate(1,AW_COMMAND_BYTES);if(!commands){vEventGroupDelete(events);return false;}
    if(xTaskCreate(worker,"azera_wifi",6144,0,4,0)!=pdPASS){vQueueDelete(commands);vEventGroupDelete(events);commands=0;return false;}
    return true;
}
bool aw_service_submit(const uint8_t *p,unsigned n) {
    if(!commands||!aw_valid_command(p,n))return false;
    portENTER_CRITICAL(&lock);
    if(has_last&&ab_u32(p+8)==last_id) {
        bool exact=memcmp(last_command,p,AW_COMMAND_BYTES)==0;portEXIT_CRITICAL(&lock);return exact;
    }
    if(busy||(state==AW_CONNECTING&&p[5]!=AW_OFF)||
       (p[5]==AW_JOIN&&state!=AW_DISABLED&&state!=AW_IDLE)){portEXIT_CRITICAL(&lock);return false;}
    busy=1;
    if(xQueueSend(commands,p,0)!=pdTRUE){busy=0;portEXIT_CRITICAL(&lock);return false;}
    memcpy(last_command,p,AW_COMMAND_BYTES);last_id=ab_u32(p+8);has_last=true;generation++;
    portEXIT_CRITICAL(&lock);return true;
}
void aw_service_status(uint8_t *p) {
    memset(p,0,AW_STATUS_BYTES);p[0]='A';p[1]='Z';p[2]='W';p[3]='S';p[4]=1;
    portENTER_CRITICAL(&lock);p[5]=state;p[6]=count;p[7]=busy;ab_w16(p+8,reason);
    ab_w32(p+12,error);memcpy(p+16,ipv4,4);ab_w32(p+20,last_id);ab_w32(p+24,generation);portEXIT_CRITICAL(&lock);
    ab_w32(p+28,ab_crc(p,28));
}
bool aw_service_ap(unsigned index,uint8_t *p) {
    portENTER_CRITICAL(&lock);bool valid=index<count;if(valid)memcpy(p,aps[index],AW_AP_BYTES);portEXIT_CRITICAL(&lock);return valid;
}
#endif
