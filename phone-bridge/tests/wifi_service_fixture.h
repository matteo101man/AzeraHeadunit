#ifndef WIFI_SERVICE_FIXTURE_H
#define WIFI_SERVICE_FIXTURE_H
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <setjmp.h>
typedef int portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(p) ((void)(p))
#define portEXIT_CRITICAL(p) ((void)(p))
#define pdTRUE 1
#define pdFALSE 0
#define pdPASS 1
#define pdMS_TO_TICKS(n) (n)
typedef void *QueueHandle_t;
typedef void *EventGroupHandle_t;
typedef int esp_err_t;
typedef void *esp_event_base_t;
typedef int esp_netif_t;
#define ESP_OK 0
#define ESP_FAIL -1
#define ESP_ERR_INVALID_STATE 259
#define ESP_ERR_NO_MEM 257
#define ESP_ERR_TIMEOUT 263
#define ESP_EVENT_ANY_ID -1
#define WIFI_EVENT ((void*)1)
#define IP_EVENT ((void*)2)
#define WIFI_EVENT_STA_DISCONNECTED 1
#define WIFI_EVENT_STA_STOP 2
#define IP_EVENT_STA_GOT_IP 3
#define WIFI_STORAGE_RAM 1
#define WIFI_MODE_STA 1
#define WIFI_IF_STA 0
#define WIFI_SCAN_TYPE_ACTIVE 0
#define WIFI_AUTH_WPA2_PSK 3
typedef struct {int unused;} wifi_init_config_t;
#define WIFI_INIT_CONFIG_DEFAULT() {0}
typedef struct {struct {struct {uint32_t addr;} ip;} ip_info;} ip_event_got_ip_t;
typedef struct {uint16_t reason;} wifi_event_sta_disconnected_t;
typedef struct {int scan_type;struct {struct {int min,max;} active;} scan_time;} wifi_scan_config_t;
typedef struct {uint8_t ssid[33],authmode,primary;int8_t rssi;} wifi_ap_record_t;
typedef struct {struct {uint8_t ssid[32],password[64];struct {int authmode;} threshold;struct {bool capable;} pmf_cfg;} sta;} wifi_config_t;
static jmp_buf escape;
static uint8_t queued[112];
static int queue_used,empty_cycles,init_calls,start_calls,stop_calls,connect_calls,disconnect_calls,storage_mode;
static int fail_init,fail_scan,fail_stop_event;
static int64_t now;
static unsigned event_bits;
static wifi_config_t configured;
static void (*wifi_handler)(void*,esp_event_base_t,int32_t,void*);
static QueueHandle_t xQueueCreate(unsigned n,unsigned size){return n==1&&size==112?(void*)1:0;}
static void vQueueDelete(QueueHandle_t q){(void)q;}
static int xQueueSend(QueueHandle_t q,const void *p,unsigned ticks){(void)q;(void)ticks;if(queue_used)return 0;memcpy(queued,p,112);queue_used=1;return 1;}
static int xQueueReceive(QueueHandle_t q,void *p,unsigned ticks){(void)q;(void)ticks;if(queue_used){memcpy(p,queued,112);queue_used=0;return 1;}if(empty_cycles-->0)return 0;longjmp(escape,1);return 0;}
static int xTaskCreate(void(*fn)(void*),const char*n,unsigned stack,void*a,unsigned pri,void*h){(void)fn;(void)n;(void)stack;(void)a;(void)pri;(void)h;return 1;}
static EventGroupHandle_t xEventGroupCreate(void){return (void*)1;}
static void vEventGroupDelete(EventGroupHandle_t g){(void)g;}
static unsigned xEventGroupSetBits(EventGroupHandle_t g,unsigned b){(void)g;return event_bits|=b;}
static unsigned xEventGroupClearBits(EventGroupHandle_t g,unsigned b){(void)g;unsigned old=event_bits;event_bits&=~b;return old;}
static unsigned xEventGroupWaitBits(EventGroupHandle_t g,unsigned b,int clear,int all,unsigned ticks){(void)g;(void)all;(void)ticks;unsigned result=event_bits&b;if(clear)event_bits&=~b;return result;}
static int64_t esp_timer_get_time(void){return now;}
static int esp_netif_init(void){return 0;}
static int esp_event_loop_create_default(void){return 0;}
static esp_netif_t *esp_netif_create_default_wifi_sta(void){static int netif;return &netif;}
static int esp_wifi_init(wifi_init_config_t*c){(void)c;init_calls++;return fail_init?ESP_FAIL:0;}
static int esp_event_handler_register(esp_event_base_t b,int32_t id,void(*h)(void*,esp_event_base_t,int32_t,void*),void*a){(void)id;(void)a;if(b==WIFI_EVENT)wifi_handler=h;return 0;}
static int esp_wifi_set_storage(int mode){storage_mode=mode;return 0;}
static int esp_wifi_set_mode(int mode){return mode==WIFI_MODE_STA?0:-1;}
static int esp_wifi_start(void){start_calls++;return 0;}
static int esp_wifi_stop(void){stop_calls++;if(!fail_stop_event)wifi_handler(0,WIFI_EVENT,WIFI_EVENT_STA_STOP,0);return 0;}
static int esp_wifi_set_config(int iface,wifi_config_t*c){(void)iface;configured=*c;return 0;}
static int esp_wifi_disconnect(void){disconnect_calls++;return 0;}
static int esp_wifi_connect(void){connect_calls++;return 0;}
static int esp_wifi_scan_start(wifi_scan_config_t*s,bool block){return fail_scan||!block||s->scan_time.active.max!=120?-1:0;}
static int esp_wifi_scan_get_ap_records(uint16_t*n,wifi_ap_record_t*p){if(*n!=8)return -1;*n=2;memset(p,0,2*sizeof(*p));memcpy(p[0].ssid,"lab",3);p[0].rssi=-40;p[0].authmode=3;p[0].primary=6;memcpy(p[1].ssid,"second",6);return 0;}
static int esp_wifi_clear_ap_list(void){return 0;}
#endif
