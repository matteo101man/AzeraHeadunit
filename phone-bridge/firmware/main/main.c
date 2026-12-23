#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_random.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "nvs_flash.h"
#include "tinyusb.h"
#include "tusb.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/ble_sm.h"
#include "host/util/util.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
#include "bridge_protocol.h"
#include <stdatomic.h>
#ifdef AZERA_WIFI_LAB
#include "wifi_service.h"
#include "wifi_control.h"
#endif

static const char *TAG="azera_bridge";
static portMUX_TYPE guard=portMUX_INITIALIZER_UNLOCKED;
static ABQueue to_ce,to_phone;
static uint32_t epoch;
static bool authorized;
static atomic_bool linked,synced;
static uint16_t last_usb_ack,last_ble_ack;
static bool has_usb_ack,has_ble_ack;
static uint8_t address_type;
static uint32_t passkey;
static int64_t pair_until;
static bool pairing_open(void) {
    portENTER_CRITICAL(&guard);
    bool open=esp_timer_get_time()<pair_until;
    portEXIT_CRITICAL(&guard);return open;
}
static void open_pairing(void) {
    portENTER_CRITICAL(&guard);pair_until=esp_timer_get_time()+60000000;portEXIT_CRITICAL(&guard);
}
static uint8_t usb_data[112];
#ifdef AZERA_WIFI_LAB
static uint8_t aw_chunk[112];static unsigned aw_chunk_next;   /* chunked AW_COMMAND (wValue 1, 2) */
#endif
/* UUID base 83f6a100-97a8-4ed7-9de9-47c8ef236a10; final byte identifies characteristic. */
static const ble_uuid128_t service_uuid=BLE_UUID128_INIT(0x10,0x6a,0x23,0xef,0xc8,0x47,0xe9,0x9d,0xd7,0x4e,0xa8,0x97,0x00,0xa1,0xf6,0x83);
static const ble_uuid128_t tx_uuid=BLE_UUID128_INIT(0x11,0x6a,0x23,0xef,0xc8,0x47,0xe9,0x9d,0xd7,0x4e,0xa8,0x97,0x00,0xa1,0xf6,0x83);
static const ble_uuid128_t rx_uuid=BLE_UUID128_INIT(0x12,0x6a,0x23,0xef,0xc8,0x47,0xe9,0x9d,0xd7,0x4e,0xa8,0x97,0x00,0xa1,0xf6,0x83);
static const ble_uuid128_t ack_uuid=BLE_UUID128_INIT(0x13,0x6a,0x23,0xef,0xc8,0x47,0xe9,0x9d,0xd7,0x4e,0xa8,0x97,0x00,0xa1,0xf6,0x83);
static void reset_link(bool secure) {
    portENTER_CRITICAL(&guard);
    authorized=secure;epoch++;ab_zero(&to_ce,sizeof(to_ce));ab_zero(&to_phone,sizeof(to_phone));
    has_usb_ack=has_ble_ack=false;
    portEXIT_CRITICAL(&guard);
}
static int access_gatt(uint16_t conn,uint16_t attr,struct ble_gatt_access_ctxt *ctxt,void *arg) {
    uint8_t frame[20];uint16_t len=0;int ok=0;uintptr_t which=(uintptr_t)arg;
    (void)conn;(void)attr;
    if(which==2 && ctxt->op==BLE_GATT_ACCESS_OP_READ_CHR) {
        portENTER_CRITICAL(&guard);bool ready=authorized;ab_peek(&to_phone,frame);portEXIT_CRITICAL(&guard);
        if(!ready)return BLE_ATT_ERR_INSUFFICIENT_AUTHEN;
        return os_mbuf_append(ctxt->om,frame,20)==0?0:BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    if(ctxt->op!=BLE_GATT_ACCESS_OP_WRITE_CHR)return BLE_ATT_ERR_UNLIKELY;
    unsigned expected=which==1?20:2;
    if(OS_MBUF_PKTLEN(ctxt->om)!=expected||ble_hs_mbuf_to_flat(ctxt->om,frame,sizeof(frame),&len)||len!=expected)return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    portENTER_CRITICAL(&guard);
    if(authorized) {
        if(which==1)ok=ab_push(&to_ce,frame);
        else {
            uint16_t seq=ab_u16(frame);
            ok=ab_ack(&to_phone,seq);
            if(ok){last_ble_ack=seq;has_ble_ack=true;}
            else ok=has_ble_ack&&last_ble_ack==seq;
        }
    }
    portEXIT_CRITICAL(&guard);
    return ok?0:BLE_ATT_ERR_UNLIKELY;
}
static const struct ble_gatt_svc_def services[]={
    {.type=BLE_GATT_SVC_TYPE_PRIMARY,.uuid=&service_uuid.u,.characteristics=(struct ble_gatt_chr_def[]){
        {.uuid=&tx_uuid.u,.access_cb=access_gatt,.arg=(void*)1,.flags=BLE_GATT_CHR_F_WRITE|BLE_GATT_CHR_F_WRITE_ENC|BLE_GATT_CHR_F_WRITE_AUTHEN},
        {.uuid=&rx_uuid.u,.access_cb=access_gatt,.arg=(void*)2,.flags=BLE_GATT_CHR_F_READ|BLE_GATT_CHR_F_READ_ENC|BLE_GATT_CHR_F_READ_AUTHEN},
        {.uuid=&ack_uuid.u,.access_cb=access_gatt,.arg=(void*)3,.flags=BLE_GATT_CHR_F_WRITE|BLE_GATT_CHR_F_WRITE_ENC|BLE_GATT_CHR_F_WRITE_AUTHEN},
        {0}}}, {0}
};
static void advertise(void);
static int gap_event(struct ble_gap_event *event,void *arg) {
    (void)arg;
    if(event->type==BLE_GAP_EVENT_CONNECT) {
        linked=event->connect.status==0;
        if(linked){reset_link(false);ble_gap_security_initiate(event->connect.conn_handle);}else advertise();
    } else if(event->type==BLE_GAP_EVENT_DISCONNECT) {linked=false;reset_link(false);advertise();}
    else if(event->type==BLE_GAP_EVENT_ENC_CHANGE) {
        struct ble_gap_conn_desc d;
        bool secure=!event->enc_change.status&&!ble_gap_conn_find(event->enc_change.conn_handle,&d)&&d.sec_state.encrypted&&d.sec_state.authenticated;
        reset_link(secure);
        ESP_LOGI(TAG,"Authenticated phone: %s",secure?"yes":"no");
    } else if(event->type==BLE_GAP_EVENT_PASSKEY_ACTION) {
        if(!pairing_open()){ble_gap_terminate(event->passkey.conn_handle,BLE_ERR_REM_USER_CONN_TERM);return 0;}
        struct ble_sm_io io={.action=event->passkey.params.action};
        if(io.action==BLE_SM_IOACT_DISP){io.passkey=passkey;ESP_LOGI(TAG,"Enter this PIN on iPhone: %06lu",(unsigned long)passkey);ble_sm_inject_io(event->passkey.conn_handle,&io);}
    } else if(event->type==BLE_GAP_EVENT_REPEAT_PAIRING) {return BLE_GAP_REPEAT_PAIRING_IGNORE;}
    return 0;
}
static void advertise(void) {
    if(!synced||linked||!pairing_open())return;
    struct ble_hs_adv_fields fields={0};
    fields.flags=BLE_HS_ADV_F_DISC_GEN|BLE_HS_ADV_F_BREDR_UNSUP;
    fields.uuids128=(ble_uuid128_t*)&service_uuid;fields.num_uuids128=1;fields.uuids128_is_complete=1;
    if(ble_gap_adv_set_fields(&fields))return;
    struct ble_hs_adv_fields scan={0};const char *name="Azera Bridge Lab";
    scan.name=(const uint8_t*)name;scan.name_len=16;scan.name_is_complete=1;ble_gap_adv_rsp_set_fields(&scan);
    struct ble_gap_adv_params p={0};p.conn_mode=BLE_GAP_CONN_MODE_UND;p.disc_mode=BLE_GAP_DISC_MODE_GEN;
    ble_gap_adv_start(address_type,0,BLE_HS_FOREVER,&p,gap_event,0);
}
static void on_sync(void) {if(!ble_hs_id_infer_auto(0,&address_type)){synced=true;advertise();}}
static void host_task(void *p) {(void)p;nimble_port_run();nimble_port_freertos_deinit();}

static const tusb_desc_device_t descriptor={
    .bLength=sizeof(tusb_desc_device_t),.bDescriptorType=TUSB_DESC_DEVICE,.bcdUSB=0x0200,
    .bDeviceClass=0xff,.bDeviceSubClass=0x41,.bDeviceProtocol=1,.bMaxPacketSize0=64,
    .idVendor=AB_VID,.idProduct=AB_PID,.bcdDevice=AB_RELEASE,.iManufacturer=1,.iProduct=2,.iSerialNumber=3,.bNumConfigurations=1
};
static const uint8_t config_desc[]={
    TUD_CONFIG_DESCRIPTOR(1,1,0,TUD_CONFIG_DESC_LEN+TUD_VENDOR_DESC_LEN,0,100),
    TUD_VENDOR_DESCRIPTOR(0,0,0x01,0x81,64)
};
static const char *strings[]={ (const char[]){0x09,0x04},"Azera development","Azera BLE USB Bridge (LAB)","AZERA-LAB-0001" };

bool tud_vendor_control_xfer_cb(uint8_t rhport,uint8_t stage,tusb_control_request_t const *r) {
    if(r->wIndex||r->bmRequestType_bit.type!=TUSB_REQ_TYPE_VENDOR||r->bmRequestType_bit.recipient!=TUSB_REQ_RCPT_DEVICE)return false;
    bool in=r->bmRequestType_bit.direction==TUSB_DIR_IN;
#ifdef AZERA_WIFI_LAB
    if(stage==CONTROL_STAGE_SETUP) {
        if(in&&r->bRequest==AW_STATUS&&r->wLength==AW_STATUS_BYTES&&!r->wValue) {
            aw_service_status(usb_data);return tud_control_xfer(rhport,r,usb_data,AW_STATUS_BYTES);
        }
        if(in&&r->bRequest==AW_AP&&r->wLength==AW_AP_BYTES) {
            return aw_service_ap(r->wValue,usb_data)?tud_control_xfer(rhport,r,usb_data,AW_AP_BYTES):false;
        }
        if(!in&&r->bRequest==AW_COMMAND&&r->wLength==AW_COMMAND_BYTES&&!r->wValue)
            return tud_control_xfer(rhport,r,usb_data,AW_COMMAND_BYTES);
        /* 2.0.8: the same command in 64-byte chunks (wValue = chunk + 1), because a
         * multi-packet control transfer hung the car's USB stack (2.0.7 car run). */
        if(!in&&r->bRequest==AW_COMMAND&&(r->wValue==1||r->wValue==2)&&r->wLength==(r->wValue==1?64:AW_COMMAND_BYTES-64)) {
            if(r->wValue==1)aw_chunk_next=1;else if(aw_chunk_next!=2)return false;
            return tud_control_xfer(rhport,r,aw_chunk+(r->wValue==1?0:64),r->wLength);
        }
    }
    if(stage==CONTROL_STAGE_DATA&&!in&&r->bRequest==AW_COMMAND) {
        if(!r->wValue)return aw_service_submit(usb_data,AW_COMMAND_BYTES);
        if(r->wValue==1){aw_chunk_next=2;return true;}
        aw_chunk_next=0;return aw_service_submit(aw_chunk,AW_COMMAND_BYTES);
    }
    /* 2.0.13: an IN read's DATA stage must return true. False made TinyUSB stall the
     * status stage of every AW_STATUS/AW_AP read (2.0.12 car run: scans finished
     * but no network ever reached the car). */
    if(r->bRequest>=AW_STATUS&&r->bRequest<=AW_AP)return stage==CONTROL_STAGE_ACK||(stage==CONTROL_STAGE_DATA&&in);
#endif
    if(stage==CONTROL_STAGE_SETUP) {
        if(in&&r->bRequest==AB_INFO&&r->wLength==16&&!r->wValue) {
            ab_zero(usb_data,20);usb_data[0]='A';usb_data[1]='Z';usb_data[2]='B';usb_data[3]='R';usb_data[4]=1;usb_data[5]=20;
            /* 2.0.14: bit 1 of byte 6 = byte 7 holds the frames waiting for the car, so
             * the car reads AB_PEEK only when one is waiting (was 20 empty reads a second). */
            portENTER_CRITICAL(&guard);usb_data[6]=(authorized?1:0)|2;usb_data[7]=(uint8_t)to_ce.count;ab_w32(usb_data+8,epoch);portEXIT_CRITICAL(&guard);
            return tud_control_xfer(rhport,r,usb_data,16);
        }
        if(in&&r->bRequest==AB_PEEK&&r->wLength==20&&!r->wValue) {
            portENTER_CRITICAL(&guard);ab_peek(&to_ce,usb_data);portEXIT_CRITICAL(&guard);
            return tud_control_xfer(rhport,r,usb_data,20);
        }
        if(!in&&r->bRequest==AB_PUT&&r->wLength==20&&!r->wValue)return tud_control_xfer(rhport,r,usb_data,20);
        if(!in&&r->bRequest==AB_ACK&&!r->wLength) {
            portENTER_CRITICAL(&guard);
            bool valid=(to_ce.count&&ab_u16(to_ce.frames[to_ce.head]+4)==r->wValue)||(has_usb_ack&&last_usb_ack==r->wValue);
            portEXIT_CRITICAL(&guard);
            return valid?tud_control_status(rhport,r):false;
        }
        return false;
    }
    if(stage==CONTROL_STAGE_DATA&&!in&&r->bRequest==AB_PUT) {
        portENTER_CRITICAL(&guard);int ok=authorized?ab_push(&to_phone,usb_data):0;portEXIT_CRITICAL(&guard);return ok!=0;
    }
    if(stage==CONTROL_STAGE_ACK&&!in&&r->bRequest==AB_ACK) {
        portENTER_CRITICAL(&guard);
        if(ab_ack(&to_ce,r->wValue)){last_usb_ack=r->wValue;has_usb_ack=true;}
        portEXIT_CRITICAL(&guard);
    }
    return true;
}
void app_main(void) {
    esp_err_t e=nvs_flash_init();if(e!=ESP_OK){ESP_LOGE(TAG,"NVS unavailable (%d); preserve bonds, do not auto-erase",e);return;}
    epoch=esp_random();passkey=100000+(esp_random()%900000);open_pairing();
#ifdef AZERA_WIFI_LAB
    if(!aw_service_init()){ESP_LOGE(TAG,"Wi-Fi command worker unavailable");return;}
#endif
    const tinyusb_config_t cfg={.device_descriptor=&descriptor,.string_descriptor=strings,.string_descriptor_count=4,.external_phy=false,.configuration_descriptor=config_desc};
    ESP_ERROR_CHECK(tinyusb_driver_install(&cfg));
    ESP_ERROR_CHECK(nimble_port_init());
    ble_hs_cfg.sync_cb=on_sync;ble_hs_cfg.sm_io_cap=BLE_HS_IO_DISPLAY_ONLY;ble_hs_cfg.sm_bonding=1;ble_hs_cfg.sm_mitm=1;ble_hs_cfg.sm_sc=1;
    ble_hs_cfg.sm_our_key_dist=BLE_SM_PAIR_KEY_DIST_ENC|BLE_SM_PAIR_KEY_DIST_ID;ble_hs_cfg.sm_their_key_dist=ble_hs_cfg.sm_our_key_dist;
    ble_svc_gap_init();ble_svc_gatt_init();ble_svc_gap_device_name_set("Azera Bridge Lab");
    if(ble_gatts_count_cfg(services)||ble_gatts_add_svcs(services)){ESP_LOGE(TAG,"GATT setup failed");return;}
    extern void ble_store_config_init(void);ble_store_config_init();nimble_port_freertos_init(host_task);
    gpio_config_t button={.pin_bit_mask=1ULL<<0,.mode=GPIO_MODE_INPUT,.pull_up_en=1};gpio_config(&button);
    ESP_LOGI(TAG,"Lab pairing window 60s. BOOT button reopens it. PIN %06lu",(unsigned long)passkey);
    bool was_down=false;
    for(;;){bool down=!gpio_get_level(0);if(down&&!was_down){open_pairing();advertise();}
        was_down=down;if(!linked&&!pairing_open())ble_gap_adv_stop();vTaskDelay(pdMS_TO_TICKS(100));}
}
