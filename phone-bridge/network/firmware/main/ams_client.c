/* Apple Media Service (AMS) GATT client for the already bonded iPhone.
   The iPhone connects to our bridge service as central; AMS is a GATT server
   on the iPhone, discovered on the same link once it is encrypted and bonded.
   All GATT work runs in the NimBLE host task (listener + gattc callbacks).
   Subscriptions: Track (Artist, Title, Duration), Player (PlaybackInfo).
   One discovery attempt per secure link; no retries, no polling, no reads. */
#include "ams_client.h"
#include "now_playing.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "host/ble_hs.h"
#include "nimble/nimble_port.h"
#include <string.h>

#define AMS_PLAYER 0
#define AMS_QUEUE 1
#define AMS_TRACK 2
#define AMS_PLAYER_PLAYBACK_INFO 1
#define AMS_TRACK_ARTIST 0
#define AMS_TRACK_TITLE 2
#define AMS_TRACK_DURATION 3
#define AMS_FLAG_TRUNCATED 1
#define AMS_NOTIFY_MAX 256

enum {AMS_IDLE,AMS_SERVICE,AMS_CHARS,AMS_DESCRIPTORS,AMS_CCCD,AMS_SUB_TRACK,AMS_SUB_PLAYER,AMS_READY,AMS_FAILED};

static const char *AMS_TAG="azera_ams";
/* 89D3502B-0F36-433A-8EF4-C502AD55F8DC, 2F7CABCE-808D-411F-9A0C-BB92BA96C102 */
static const ble_uuid128_t ams_service_uuid=BLE_UUID128_INIT(0xdc,0xf8,0x55,0xad,0x02,0xc5,0xf4,0x8e,0x3a,0x43,0x36,0x0f,0x2b,0x50,0xd3,0x89);
static const ble_uuid128_t ams_update_uuid=BLE_UUID128_INIT(0x02,0xc1,0x96,0xba,0x92,0xbb,0x0c,0x9a,0x1f,0x41,0x8d,0x80,0xce,0xab,0x7c,0x2f);
static const uint8_t ams_track_subscription[]={AMS_TRACK,AMS_TRACK_ARTIST,AMS_TRACK_TITLE,AMS_TRACK_DURATION};
static const uint8_t ams_player_subscription[]={AMS_PLAYER,AMS_PLAYER_PLAYBACK_INFO};
static const uint8_t ams_cccd_notify[]={1,0};

static portMUX_TYPE ams_lock=portMUX_INITIALIZER_UNLOCKED;
static ANState ams_now;          /* published; ams_lock */
static uint32_t ams_generation;  /* survives disconnects so CE always sees change */
/* Host-task-only discovery state. */
static uint8_t ams_step=AMS_IDLE;
static uint16_t ams_conn=0xffff,ams_svc_start,ams_svc_end,ams_update_handle,ams_update_end,ams_cccd;
static bool ams_update_found;
static struct ble_gap_event_listener ams_listener;
static struct ble_npl_event ams_register_event;

/* ---- pure parsing, also executed by the host test ---- */
static unsigned ams_text(char *dst,unsigned max,const uint8_t *v,unsigned n,bool *cut) {
    unsigned i,k=n;
    for(i=0;i<n;i++)if(!v[i]){k=i;break;}
    if(k>max){*cut=true;k=max;}
    /* Never end inside a UTF-8 sequence (ours or the iPhone's truncation). */
    if(k){unsigned j=k,need;while(j>1&&(v[j-1]&0xc0)==0x80)j--;
        need=v[j-1]>=0xf0?4:v[j-1]>=0xe0?3:v[j-1]>=0xc0?2:1;
        if((v[j-1]&0xc0)!=0x80&&k-(j-1)<need){k=j-1;*cut=true;}}
    for(i=0;i<k;i++)dst[i]=(char)(v[i]<0x20||v[i]==0x7f?' ':v[i]);
    for(;i<max;i++)dst[i]=0;
    return k;
}
/* Decimal text to thousandths: "245.123" -> 245123. Stops at ',' or end. */
static bool ams_milli(const uint8_t *v,unsigned n,unsigned *at,int64_t *out) {
    unsigned i=*at,digits=0,fraction=0;bool negative=false;int64_t x=0;
    while(i<n&&v[i]==' ')i++;
    if(i<n&&(v[i]=='-'||v[i]=='+')){negative=v[i]=='-';i++;}
    while(i<n&&v[i]>='0'&&v[i]<='9'){if(++digits>12)return false;x=x*10+(v[i]-'0');i++;}
    x*=1000;
    if(i<n&&v[i]=='.'){i++;
        while(i<n&&v[i]>='0'&&v[i]<='9'){static const int scale[3]={100,10,1};if(fraction<3)x+=(v[i]-'0')*scale[fraction];fraction++;digits++;i++;}}
    while(i<n&&v[i]==' ')i++;
    if(!digits||(i<n&&v[i]!=','))return false;
    if(i<n)i++;
    *at=i;*out=negative?-x:x;return true;
}
static uint32_t ams_clamp_u32(int64_t x){return x<0?0:x>0xffffffffLL?0xffffffffu:(uint32_t)x;}
/* Apply one Entity Update notification: EntityID, AttributeID, Flags, Value. */
static bool ams_apply(ANState *s,const uint8_t *p,unsigned n,int64_t now_us) {
    const uint8_t *v=p+3;unsigned len,at=0;bool cut;int64_t a,b,c;
    if(n<3)return false;
    len=n-3;cut=(p[2]&AMS_FLAG_TRUNCATED)!=0;
    if(p[0]==AMS_TRACK) {
        if(p[1]==AMS_TRACK_TITLE){s->title_len=(uint8_t)ams_text(s->title,AN_TITLE_MAX,v,len,&cut);s->flags=(uint8_t)((s->flags&~AN_TITLE_CUT)|(cut?AN_TITLE_CUT:0));}
        else if(p[1]==AMS_TRACK_ARTIST){s->artist_len=(uint8_t)ams_text(s->artist,AN_ARTIST_MAX,v,len,&cut);s->flags=(uint8_t)((s->flags&~AN_ARTIST_CUT)|(cut?AN_ARTIST_CUT:0));}
        else if(p[1]==AMS_TRACK_DURATION){if(!len)s->duration_ms=0;else if(ams_milli(v,len,&at,&a)&&at==len)s->duration_ms=ams_clamp_u32(a);else return false;}
        else return false;
        s->flags|=AN_TRACK;
    } else if(p[0]==AMS_PLAYER&&p[1]==AMS_PLAYER_PLAYBACK_INFO) {
        if(!len){s->flags&=(uint8_t)~AN_PLAYER;s->state=AN_UNKNOWN;s->elapsed_ms=0;s->rate_milli=0;}
        else {
            if(!ams_milli(v,len,&at,&a)||!ams_milli(v,len,&at,&b)||!ams_milli(v,len,&at,&c)||at!=len)return false;
            s->state=(a==0||a==1000||a==2000||a==3000)?(uint8_t)(a/1000):AN_UNKNOWN;
            s->rate_milli=b<-100000000?-100000000:b>100000000?100000000:(int32_t)b;
            s->elapsed_ms=ams_clamp_u32(c);s->sample_us=now_us;s->flags|=AN_PLAYER;
        }
    } else return false;
    s->generation++;return true;
}

/* ---- published state ---- */
static void ams_publish_reset(bool subscribed) {
    portENTER_CRITICAL(&ams_lock);
    memset(&ams_now,0,sizeof(ams_now));ams_now.state=AN_UNKNOWN;ams_now.generation=++ams_generation;
    if(subscribed)ams_now.flags=AN_SUBSCRIBED;
    portEXIT_CRITICAL(&ams_lock);
}
void ams_client_snapshot(uint8_t *out) {
    ANState copy;int64_t now=esp_timer_get_time();
    portENTER_CRITICAL(&ams_lock);copy=ams_now;portEXIT_CRITICAL(&ams_lock);
    an_encode(&copy,now,out);
}

/* ---- discovery (host task) ---- */
static void ams_fail(const char *why,int status) {
    ams_step=AMS_FAILED;ESP_LOGW(AMS_TAG,"AMS unavailable: %s (%d)",why,status);
}
static int ams_on_write(uint16_t conn,const struct ble_gatt_error *error,struct ble_gatt_attr *attr,void *arg);
static int ams_write(uint16_t handle,const uint8_t *value,unsigned n,uint8_t next) {
    int rc=ble_gattc_write_flat(ams_conn,handle,value,(uint16_t)n,ams_on_write,0);
    if(rc){ams_fail("write",rc);return rc;}
    ams_step=next;return 0;
}
static int ams_on_write(uint16_t conn,const struct ble_gatt_error *error,struct ble_gatt_attr *attr,void *arg) {
    (void)attr;(void)arg;
    if(conn!=ams_conn)return 0;
    if(error->status){ams_fail("subscribe",error->status);return 0;}
    if(ams_step==AMS_CCCD)ams_write(ams_update_handle,ams_track_subscription,sizeof(ams_track_subscription),AMS_SUB_TRACK);
    else if(ams_step==AMS_SUB_TRACK)ams_write(ams_update_handle,ams_player_subscription,sizeof(ams_player_subscription),AMS_SUB_PLAYER);
    else if(ams_step==AMS_SUB_PLAYER){
        ams_step=AMS_READY;
        portENTER_CRITICAL(&ams_lock);ams_now.flags|=AN_SUBSCRIBED;ams_now.generation=++ams_generation;portEXIT_CRITICAL(&ams_lock);
        ESP_LOGI(AMS_TAG,"AMS subscribed");
    }
    return 0;
}
static int ams_on_descriptor(uint16_t conn,const struct ble_gatt_error *error,uint16_t chr,const struct ble_gatt_dsc *dsc,void *arg) {
    (void)chr;(void)arg;
    if(conn!=ams_conn||ams_step!=AMS_DESCRIPTORS)return 0;
    if(!error->status){
        if(!ams_cccd&&dsc->handle>ams_update_handle&&!ble_uuid_cmp(&dsc->uuid.u,BLE_UUID16_DECLARE(BLE_GATT_DSC_CLT_CFG_UUID16)))ams_cccd=dsc->handle;
        return 0;
    }
    if(error->status!=BLE_HS_EDONE){ams_fail("descriptors",error->status);return 0;}
    if(!ams_cccd){ams_fail("no CCCD",0);return 0;}
    ams_write(ams_cccd,ams_cccd_notify,sizeof(ams_cccd_notify),AMS_CCCD);
    return 0;
}
static int ams_on_characteristic(uint16_t conn,const struct ble_gatt_error *error,const struct ble_gatt_chr *chr,void *arg) {
    int rc;(void)arg;
    if(conn!=ams_conn||ams_step!=AMS_CHARS)return 0;
    if(!error->status){
        if(ams_update_found&&ams_update_end==ams_svc_end&&chr->def_handle>ams_update_handle)ams_update_end=(uint16_t)(chr->def_handle-1);
        if(!ams_update_found&&!ble_uuid_cmp(&chr->uuid.u,&ams_update_uuid.u)&&(chr->properties&BLE_GATT_CHR_PROP_NOTIFY)){
            ams_update_found=true;ams_update_handle=chr->val_handle;ams_update_end=ams_svc_end;}
        return 0;
    }
    if(error->status!=BLE_HS_EDONE){ams_fail("characteristics",error->status);return 0;}
    if(!ams_update_found||ams_update_end<=ams_update_handle){ams_fail("no Entity Update",0);return 0;}
    ams_step=AMS_DESCRIPTORS;ams_cccd=0;
    rc=ble_gattc_disc_all_dscs(ams_conn,ams_update_handle,ams_update_end,ams_on_descriptor,0);
    if(rc)ams_fail("descriptors",rc);
    return 0;
}
static int ams_on_service(uint16_t conn,const struct ble_gatt_error *error,const struct ble_gatt_svc *svc,void *arg) {
    int rc;(void)arg;
    if(conn!=ams_conn||ams_step!=AMS_SERVICE)return 0;
    if(!error->status){if(!ams_svc_end){ams_svc_start=svc->start_handle;ams_svc_end=svc->end_handle;}return 0;}
    if(error->status!=BLE_HS_EDONE){ams_fail("service",error->status);return 0;}
    if(!ams_svc_end){ams_fail("no AMS service",0);return 0;}
    ams_step=AMS_CHARS;ams_update_found=false;
    rc=ble_gattc_disc_all_chrs(ams_conn,ams_svc_start,ams_svc_end,ams_on_characteristic,0);
    if(rc)ams_fail("characteristics",rc);
    return 0;
}
static void ams_begin(uint16_t conn) {
    int rc;
    ams_conn=conn;ams_svc_start=ams_svc_end=ams_update_handle=ams_update_end=ams_cccd=0;ams_update_found=false;
    ams_step=AMS_SERVICE;ams_publish_reset(false);
    rc=ble_gattc_disc_svc_by_uuid(conn,&ams_service_uuid.u,ams_on_service,0);
    if(rc)ams_fail("service",rc);
}
static int ams_gap(struct ble_gap_event *event,void *arg) {
    struct ble_gap_conn_desc d;(void)arg;
    if(event->type==BLE_GAP_EVENT_ENC_CHANGE) {
        /* One attempt per secure link: re-encryption on the same link is ignored. */
        if(event->enc_change.status||ble_gap_conn_find(event->enc_change.conn_handle,&d))return 0;
        if(!d.sec_state.encrypted||!d.sec_state.authenticated||!d.sec_state.bonded)return 0;
        if(ams_step!=AMS_IDLE&&ams_conn==event->enc_change.conn_handle)return 0;
        ams_begin(event->enc_change.conn_handle);
    } else if(event->type==BLE_GAP_EVENT_DISCONNECT) {
        if(event->disconnect.conn.conn_handle!=ams_conn)return 0;
        ams_step=AMS_IDLE;ams_conn=0xffff;ams_publish_reset(false);
    } else if(event->type==BLE_GAP_EVENT_NOTIFY_RX) {
        uint8_t value[AMS_NOTIFY_MAX];uint16_t n=0;ANState next;
        if(event->notify_rx.conn_handle!=ams_conn||event->notify_rx.attr_handle!=ams_update_handle||ams_step<AMS_SUB_TRACK||ams_step>AMS_READY)return 0;
        if(OS_MBUF_PKTLEN(event->notify_rx.om)>sizeof(value)||ble_hs_mbuf_to_flat(event->notify_rx.om,value,sizeof(value),&n))return 0;
        portENTER_CRITICAL(&ams_lock);next=ams_now;portEXIT_CRITICAL(&ams_lock);
        if(!ams_apply(&next,value,n,esp_timer_get_time()))return 0;
        portENTER_CRITICAL(&ams_lock);next.generation=++ams_generation;ams_now=next;portEXIT_CRITICAL(&ams_lock);
    }
    return 0;
}
static void ams_register(struct ble_npl_event *ev) {
    (void)ev;
    if(ble_gap_event_listener_register(&ams_listener,ams_gap,0))ESP_LOGE(AMS_TAG,"listener unavailable");
}
/* ble_gap_init() resets listeners, so register from the host task after sync. */
static void ams_wait_sync(void *unused) {
    (void)unused;
    while(!ble_hs_synced())vTaskDelay(pdMS_TO_TICKS(100));
    ble_npl_event_init(&ams_register_event,ams_register,0);
    ble_npl_eventq_put(nimble_port_get_dflt_eventq(),&ams_register_event);
    vTaskDelete(0);
}
bool ams_client_init(void) {
    ams_publish_reset(false);
    return xTaskCreate(ams_wait_sync,"azera_ams",2048,0,3,0)==pdPASS;
}
