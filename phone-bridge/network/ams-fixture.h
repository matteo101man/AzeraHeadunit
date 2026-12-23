#ifndef AZERA_AMS_FIXTURE_H
#define AZERA_AMS_FIXTURE_H
/* Host fixture for firmware/main/ams_client.c: NimBLE GAP/GATT client calls,
   npl event queue, FreeRTOS task and clock are explicit fakes. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
static unsigned fixture_failure,critical_depth;
#define EXPECT(v) do{if(!(v)&&!fixture_failure)fixture_failure=__LINE__;}while(0)
typedef int portMUX_TYPE;typedef uint32_t TickType_t;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(p) ((void)(p),critical_depth++)
#define portEXIT_CRITICAL(p) ((void)(p),critical_depth--)
#define pdMS_TO_TICKS(n) ((TickType_t)(n))
#define pdPASS 1
#define ESP_LOGI(t,...) ((void)(t))
#define ESP_LOGW(t,...) ((void)(t))
#define ESP_LOGE(t,...) ((void)(t))
static int64_t now_us;
static int64_t esp_timer_get_time(void){return now_us;}
static void(*task_fn)(void*);static unsigned delays,deletes,synced_after;
static int xTaskCreate(void(*fn)(void*),const char *n,unsigned stack,void *a,unsigned p,void *h){(void)n;(void)stack;(void)a;(void)p;(void)h;task_fn=fn;return 1;}
static void vTaskDelay(TickType_t t){EXPECT(t>0&&!critical_depth);delays++;}
static void vTaskDelete(void *h){EXPECT(!h);deletes++;}
/* UUIDs */
typedef struct {uint8_t type;} ble_uuid_t;
typedef struct {ble_uuid_t u;uint16_t value;} ble_uuid16_t;
typedef struct {ble_uuid_t u;uint8_t value[16];} ble_uuid128_t;
typedef union {ble_uuid_t u;ble_uuid16_t u16;ble_uuid128_t u128;} ble_uuid_any_t;
#define BLE_UUID_TYPE_16 16
#define BLE_UUID_TYPE_128 128
#define BLE_UUID128_INIT(...) {.u={.type=BLE_UUID_TYPE_128},.value={__VA_ARGS__}}
#define BLE_UUID16_DECLARE(v) (&((ble_uuid16_t){.u={.type=BLE_UUID_TYPE_16},.value=(v)}).u)
static int ble_uuid_cmp(const ble_uuid_t *a,const ble_uuid_t *b){
 if(a->type!=b->type)return 1;
 if(a->type==BLE_UUID_TYPE_16)return ((const ble_uuid16_t*)a)->value!=((const ble_uuid16_t*)b)->value;
 return memcmp(((const ble_uuid128_t*)a)->value,((const ble_uuid128_t*)b)->value,16)!=0;}
#define BLE_GATT_DSC_CLT_CFG_UUID16 0x2902
#define BLE_GATT_CHR_PROP_WRITE 0x08
#define BLE_GATT_CHR_PROP_NOTIFY 0x10
#define BLE_HS_EDONE 14
/* mbuf */
struct os_mbuf {uint8_t data[300];uint16_t len;};
#define OS_MBUF_PKTLEN(m) ((m)->len)
static int ble_hs_mbuf_to_flat(const struct os_mbuf *m,void *flat,uint16_t max,uint16_t *n){if(m->len>max)return 1;memcpy(flat,m->data,m->len);*n=m->len;return 0;}
/* GATT client */
struct ble_gatt_error {uint16_t status,att_handle;};
struct ble_gatt_svc {uint16_t start_handle,end_handle;ble_uuid_any_t uuid;};
struct ble_gatt_chr {uint16_t def_handle,val_handle;uint8_t properties;ble_uuid_any_t uuid;};
struct ble_gatt_dsc {uint16_t handle;ble_uuid_any_t uuid;};
struct ble_gatt_attr {uint16_t handle,offset;struct os_mbuf *om;};
typedef int ble_gatt_disc_svc_fn(uint16_t,const struct ble_gatt_error*,const struct ble_gatt_svc*,void*);
typedef int ble_gatt_chr_fn(uint16_t,const struct ble_gatt_error*,const struct ble_gatt_chr*,void*);
typedef int ble_gatt_dsc_fn(uint16_t,const struct ble_gatt_error*,uint16_t,const struct ble_gatt_dsc*,void*);
typedef int ble_gatt_attr_fn(uint16_t,const struct ble_gatt_error*,struct ble_gatt_attr*,void*);
static unsigned svc_calls,chr_calls,dsc_calls,write_calls;static uint16_t gatt_conn,range_start,range_end,write_handle;
static uint8_t write_value[16];static uint16_t write_len;static ble_uuid128_t svc_uuid;
static ble_gatt_disc_svc_fn *svc_cb;static ble_gatt_chr_fn *chr_cb;static ble_gatt_dsc_fn *dsc_cb;static ble_gatt_attr_fn *write_cb;
static int ble_gattc_disc_svc_by_uuid(uint16_t c,const ble_uuid_t *u,ble_gatt_disc_svc_fn *cb,void *a){(void)a;EXPECT(!critical_depth&&u->type==BLE_UUID_TYPE_128);
 svc_calls++;gatt_conn=c;svc_uuid=*(const ble_uuid128_t*)u;svc_cb=cb;return 0;}
static int ble_gattc_disc_all_chrs(uint16_t c,uint16_t s,uint16_t e,ble_gatt_chr_fn *cb,void *a){(void)a;EXPECT(!critical_depth);chr_calls++;gatt_conn=c;range_start=s;range_end=e;chr_cb=cb;return 0;}
static int ble_gattc_disc_all_dscs(uint16_t c,uint16_t s,uint16_t e,ble_gatt_dsc_fn *cb,void *a){(void)a;EXPECT(!critical_depth);dsc_calls++;gatt_conn=c;range_start=s;range_end=e;dsc_cb=cb;return 0;}
static int ble_gattc_write_flat(uint16_t c,uint16_t h,const void *v,uint16_t n,ble_gatt_attr_fn *cb,void *a){(void)a;EXPECT(!critical_depth&&n<=sizeof(write_value));
 write_calls++;gatt_conn=c;write_handle=h;memcpy(write_value,v,n);write_len=n;write_cb=cb;return 0;}
/* GAP */
#define BLE_GAP_EVENT_CONNECT 0
#define BLE_GAP_EVENT_DISCONNECT 1
#define BLE_GAP_EVENT_ENC_CHANGE 10
#define BLE_GAP_EVENT_NOTIFY_RX 12
struct ble_gap_conn_desc {struct {unsigned encrypted:1,authenticated:1,bonded:1,key_size:5;} sec_state;uint16_t conn_handle;};
struct ble_gap_event {uint8_t type;union {
 struct {int status;uint16_t conn_handle;} enc_change;
 struct {int reason;struct ble_gap_conn_desc conn;} disconnect;
 struct {struct os_mbuf *om;uint16_t attr_handle,conn_handle;uint8_t indication:1;} notify_rx;};};
typedef int ble_gap_event_fn(struct ble_gap_event*,void*);
struct ble_gap_event_listener {ble_gap_event_fn *fn;void *arg;void *link;};
static struct ble_gap_event_listener *listener;static unsigned registers;
static int ble_gap_event_listener_register(struct ble_gap_event_listener *l,ble_gap_event_fn *fn,void *arg){registers++;l->fn=fn;l->arg=arg;listener=l;return 0;}
static struct ble_gap_conn_desc fixture_desc;static uint16_t fixture_conn=0xffff;
static int ble_gap_conn_find(uint16_t c,struct ble_gap_conn_desc *d){if(c!=fixture_conn)return 2;*d=fixture_desc;return 0;}
/* host sync and default event queue */
struct ble_npl_event {void(*fn)(struct ble_npl_event*);void *arg;};
struct ble_npl_eventq {struct ble_npl_event *pending;};
static struct ble_npl_eventq fixture_eventq;
static int ble_hs_synced(void){if(synced_after){synced_after--;return 0;}return 1;}
static void ble_npl_event_init(struct ble_npl_event *e,void(*fn)(struct ble_npl_event*),void *a){e->fn=fn;e->arg=a;}
static struct ble_npl_eventq *nimble_port_get_dflt_eventq(void){return &fixture_eventq;}
static void ble_npl_eventq_put(struct ble_npl_eventq *q,struct ble_npl_event *e){EXPECT(!q->pending);q->pending=e;}
#endif
