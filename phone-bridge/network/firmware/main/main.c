/* Preserve the verified BLE/Wi-Fi project; interpose only in this lab image. */
#define tud_vendor_control_xfer_cb azera_base_control
#define app_main azera_base_main
#include "../../../firmware/main/main.c"
#undef tud_vendor_control_xfer_cb
#undef app_main
#include "network_service.h"
#include "usb-stream.h"
#include "gateway.h"
#include "ams_client.h"
#include "now_playing.h"
#include "nvs.h"
#include "driver/rmt_tx.h"
#include "wifi_service.h"
#include <string.h>
#include "esp_attr.h"
#include "esp_timer.h"
#include "esp_system.h"
#include "device/dcd.h"
static uint8_t network_usb[AU_FRAME_BYTES];
static uint8_t now_playing_usb[AN_BYTES];
/* Re-enumerate while no driver talks to us. The car forgets its registry at
 * every restart, so its USB driver for this board is registered again only
 * after G Market starts (install/boot.c boot_net_register): a board powered
 * with the car was enumerated before that and got no driver. While the host
 * has enumerated us but sent no vendor request since, drop off the bus for
 * 2 s and come back after 15 s, then 30 s, then every 60 s; once any vendor
 * request arrives (the driver's first bridge-info request) this stays off. */
static volatile bool host_talked;
/* USB history per power-up, kept in NVS ("azera_usb"/"hist", 8 newest) and
 * printed at every start, so a car test can be read back over the UART port:
 * stage 0 = powered only (no host traffic), 1 = host reset/addressed us,
 * 2 = configured (SET_CONFIGURATION), 3 = a driver sent vendor requests.
 * Seconds are since power-up (0 = never). Saved at most every 2 s on change. */
typedef struct{uint32_t boot,stage,mounts,rebinds,connect_s,mount_s,vendor_s,vendor_count,last_s,reset;} usb_hist_t;   /* reset: esp_reset_reason() of that start (4 = panic) */
static usb_hist_t usb_hist[8];static volatile uint32_t usb_mounts,usb_vendor_count;
static void usb_hist_load(void){nvs_handle_t h;size_t n=sizeof(usb_hist);uint32_t boot=0;int i;
 if(nvs_open("azera_usb",NVS_READWRITE,&h)!=ESP_OK)return;
 if(nvs_get_blob(h,"hist",usb_hist,&n)!=ESP_OK||n!=sizeof(usb_hist))memset(usb_hist,0,sizeof(usb_hist));
 nvs_close(h);
 for(i=7;i>=0;i--)if(usb_hist[i].boot)ESP_LOGI("azera_usb","history boot %lu (reset %lu%s): stage %lu, mounts %lu, re-enumerations %lu, connect %lus, configured %lus, driver %lus (%lu requests), last seen %lus",(unsigned long)usb_hist[i].boot,(unsigned long)usb_hist[i].reset,usb_hist[i].reset==4?" CRASH":usb_hist[i].reset==6||usb_hist[i].reset==7?" WATCHDOG":usb_hist[i].reset==9?" BROWNOUT":"",
  (unsigned long)usb_hist[i].stage,(unsigned long)usb_hist[i].mounts,(unsigned long)usb_hist[i].rebinds,(unsigned long)usb_hist[i].connect_s,
  (unsigned long)usb_hist[i].mount_s,(unsigned long)usb_hist[i].vendor_s,(unsigned long)usb_hist[i].vendor_count,(unsigned long)usb_hist[i].last_s);
 boot=usb_hist[0].boot+1;memmove(usb_hist+1,usb_hist,7*sizeof(usb_hist_t));memset(usb_hist,0,sizeof(usb_hist_t));usb_hist[0].boot=boot;usb_hist[0].reset=(uint32_t)esp_reset_reason();}
static void usb_hist_save(void){nvs_handle_t h;if(nvs_open("azera_usb",NVS_READWRITE,&h)!=ESP_OK)return;
 nvs_set_blob(h,"hist",usb_hist,sizeof(usb_hist));nvs_commit(h);nvs_close(h);}
/* USB request trace (2.0.5 car test: the car reset/addressed the board but never
 * configured it, so no driver could load). Every bus reset, unplug, suspend,
 * resume, SETUP packet and endpoint-0 completion of the first 96 events of a
 * power-up is recorded from the USB interrupt (link-time wrap of TinyUSB's
 * dcd_event_handler), kept in NVS slot boot&1 ("trace0"/"trace1", only for
 * power-ups that saw USB traffic) and printed at the next start. The last
 * request before the car gives up shows which enumeration step fails. */
typedef struct{uint32_t ms;uint8_t id,a,b,variant;uint16_t value,length;} usb_ev_t;
#define USB_EV_MAX 96
typedef struct{uint32_t boot,count;usb_ev_t ev[USB_EV_MAX];} usb_trace_t;
static usb_trace_t usb_trace,usb_trace_old;
/* Device descriptor variant, alternated at every re-enumeration and remembered
 * once a driver talks: 0 = as built (bcdUSB 2.00), 1 = bcdUSB 1.10 (a full-speed
 * 2.00 device may be asked for a device qualifier, which it must refuse). */
static volatile uint32_t usb_variant;
/* 2.0.14: the last 48 events once a driver has talked (ring; count = total), saved
 * to NVS "tail" when the car has sent no vendor request for 3 s. The 2.0.13 car run
 * froze with the car going silent after ~1000 requests; this shows its last ones. */
#define USB_TAIL_MAX 48
typedef struct{uint32_t boot,count;usb_ev_t ev[USB_TAIL_MAX];} usb_tail_t;
static usb_tail_t usb_tail,usb_tail_old;
static void IRAM_ATTR usb_ev_fill(usb_ev_t*r,dcd_event_t const*e,uint8_t id){
 r->ms=(uint32_t)(esp_timer_get_time()/1000);r->id=id;r->variant=(uint8_t)usb_variant;r->a=r->b=0;r->value=r->length=0;
 if(id==DCD_EVENT_SETUP_RECEIVED){r->a=e->setup_received.bmRequestType;r->b=e->setup_received.bRequest;r->value=e->setup_received.wValue;r->length=e->setup_received.wLength;}
 else if(id==DCD_EVENT_BUS_RESET)r->a=(uint8_t)e->bus_reset.speed;
 else if(id==DCD_EVENT_XFER_COMPLETE){r->a=e->xfer_complete.ep_addr;r->b=e->xfer_complete.result;r->length=(uint16_t)e->xfer_complete.len;}}
void __real_dcd_event_handler(dcd_event_t const*e,bool in_isr);
void IRAM_ATTR __wrap_dcd_event_handler(dcd_event_t const*e,bool in_isr){uint8_t id=e->event_id;
 if(id==DCD_EVENT_BUS_RESET||id==DCD_EVENT_UNPLUGGED||id==DCD_EVENT_SUSPEND||id==DCD_EVENT_RESUME||id==DCD_EVENT_SETUP_RECEIVED||
    (id==DCD_EVENT_XFER_COMPLETE&&!(e->xfer_complete.ep_addr&0x7f))){uint32_t i=usb_trace.count++;
  if(i<USB_EV_MAX)usb_ev_fill(&usb_trace.ev[i],e,id);
  if(usb_vendor_count){i=usb_tail.count++;usb_ev_fill(&usb_tail.ev[i%USB_TAIL_MAX],e,id);}}
 __real_dcd_event_handler(e,in_isr);}
uint8_t const*__real_tud_descriptor_device_cb(void);
uint8_t const*__wrap_tud_descriptor_device_cb(void){static tusb_desc_device_t d;uint8_t const*p=__real_tud_descriptor_device_cb();
 if(!usb_variant||!p)return p;
 memcpy(&d,p,sizeof(d));d.bcdUSB=0x0110;return (uint8_t const*)&d;}
static const char*usb_req_name(uint8_t type,uint8_t req,uint16_t value){
 if((type&0x60)==0x40)return "vendor request";
 if(req==6)switch(value>>8){case 1:return "GET_DESCRIPTOR device";case 2:return "GET_DESCRIPTOR configuration";case 3:return "GET_DESCRIPTOR string";
  case 6:return "GET_DESCRIPTOR device qualifier";case 7:return "GET_DESCRIPTOR other speed";case 15:return "GET_DESCRIPTOR BOS";default:return "GET_DESCRIPTOR other";}
 switch(req){case 0:return "GET_STATUS";case 1:return "CLEAR_FEATURE";case 3:return "SET_FEATURE";case 5:return "SET_ADDRESS";case 8:return "GET_CONFIGURATION";
  case 9:return "SET_CONFIGURATION";case 10:return "GET_INTERFACE";case 11:return "SET_INTERFACE";default:return "other request";}}
static void usb_ev_print(const usb_ev_t*r);
static void usb_trace_print(const usb_trace_t*t){uint32_t i,n=t->count<USB_EV_MAX?t->count:USB_EV_MAX;
 ESP_LOGI("azera_usb","trace of boot %lu: %lu USB events%s",(unsigned long)t->boot,(unsigned long)t->count,t->count>USB_EV_MAX?" (first 96 kept)":"");
 for(i=0;i<n;i++)usb_ev_print(&t->ev[i]);}
static void usb_tail_print(const usb_tail_t*t){uint32_t i,first=t->count>USB_TAIL_MAX?t->count-USB_TAIL_MAX:0;
 ESP_LOGI("azera_usb","last USB events of boot %lu before the car went silent (%lu after the driver started, last %lu kept):",(unsigned long)t->boot,(unsigned long)t->count,(unsigned long)(t->count-first));
 for(i=first;i<t->count;i++)usb_ev_print(&t->ev[i%USB_TAIL_MAX]);}
static void usb_ev_print(const usb_ev_t*r){
  if(r->id==DCD_EVENT_SETUP_RECEIVED)ESP_LOGI("azera_usb"," %6lums v%u SETUP %02x %02x value %04x length %u  %s",(unsigned long)r->ms,r->variant,r->a,r->b,r->value,r->length,usb_req_name(r->a,r->b,r->value));
  else if(r->id==DCD_EVENT_XFER_COMPLETE)ESP_LOGI("azera_usb"," %6lums v%u EP0 %s done, %u bytes, result %u",(unsigned long)r->ms,r->variant,r->a&0x80?"IN":"OUT",r->length,r->b);
  else ESP_LOGI("azera_usb"," %6lums v%u %s%s",(unsigned long)r->ms,r->variant,r->id==DCD_EVENT_BUS_RESET?"bus reset":r->id==DCD_EVENT_UNPLUGGED?"unplugged":r->id==DCD_EVENT_SUSPEND?"suspend":r->id==9?"remote wakeup sent":"resume",
   r->id==DCD_EVENT_BUS_RESET?(r->a==TUSB_SPEED_FULL?", full speed":r->a==TUSB_SPEED_HIGH?", high speed":", other speed"):"");}
static void usb_trace_load(uint32_t boot){nvs_handle_t h;size_t n;int slot;
 if(nvs_open("azera_usb",NVS_READONLY,&h)!=ESP_OK)return;
 for(slot=0;slot<2;slot++){n=sizeof(usb_trace_old);
  if(nvs_get_blob(h,slot?"trace1":"trace0",&usb_trace_old,&n)==ESP_OK&&n==sizeof(usb_trace_old)&&usb_trace_old.boot)usb_trace_print(&usb_trace_old);}
 {size_t m=sizeof(usb_tail_old);if(nvs_get_blob(h,"tail",&usb_tail_old,&m)==ESP_OK&&m==sizeof(usb_tail_old)&&usb_tail_old.boot)usb_tail_print(&usb_tail_old);}
 nvs_close(h);usb_trace.boot=boot;
 ESP_LOGI("azera_usb","descriptor variant %lu (%s)",(unsigned long)usb_variant,usb_variant?"bcdUSB 1.10":"bcdUSB 2.00");}
static void usb_trace_save(void){nvs_handle_t h;if(nvs_open("azera_usb",NVS_READWRITE,&h)!=ESP_OK)return;
 memcpy(&usb_trace_old,&usb_trace,sizeof(usb_trace));
 nvs_set_blob(h,usb_trace.boot&1?"trace1":"trace0",&usb_trace_old,sizeof(usb_trace_old));nvs_commit(h);nvs_close(h);}
static void usb_tail_save(void){nvs_handle_t h;if(nvs_open("azera_usb",NVS_READWRITE,&h)!=ESP_OK)return;
 memcpy(&usb_tail_old,&usb_tail,sizeof(usb_tail));
 nvs_set_blob(h,"tail",&usb_tail_old,sizeof(usb_tail_old));nvs_commit(h);nvs_close(h);}
static void usb_variant_save(void){nvs_handle_t h;uint32_t v=0;if(nvs_open("azera_usb",NVS_READWRITE,&h)!=ESP_OK)return;
 if(nvs_get_u32(h,"variant",&v)!=ESP_OK||v!=usb_variant){nvs_set_u32(h,"variant",usb_variant);nvs_commit(h);}nvs_close(h);}
/* Status on the board's RGB LED (WS2812; GPIO48 on most N16R8 DevKitC boards,
 * GPIO38 on DevKitC v1.1, both driven), readable in the car without logs:
 *   red blinking  = powered, no USB host has talked to the board (cable/port/hub)
 *   orange        = a host reset it but did not configure it
 *   yellow        = configured, but no driver talks to it (car driver not loaded)
 *   blue          = the car's driver talks to it, Wi-Fi not online
 *   green         = car driver + Wi-Fi online
 *   off for ~2 s  = re-enumerating */
static rmt_channel_handle_t led_ch[2];static rmt_encoder_handle_t led_enc;
static void led_init(void){static const int pins[2]={48,38};int i;
 rmt_bytes_encoder_config_t bc={.bit0={.level0=1,.duration0=3,.level1=0,.duration1=9},.bit1={.level0=1,.duration0=9,.level1=0,.duration1=3},.flags.msb_first=1};
 if(rmt_new_bytes_encoder(&bc,&led_enc)!=ESP_OK){led_enc=0;return;}
 for(i=0;i<2;i++){rmt_tx_channel_config_t c={.gpio_num=pins[i],.clk_src=RMT_CLK_SRC_DEFAULT,.resolution_hz=10000000,.mem_block_symbols=48,.trans_queue_depth=2};
  if(rmt_new_tx_channel(&c,&led_ch[i])!=ESP_OK||rmt_enable(led_ch[i])!=ESP_OK)led_ch[i]=0;}}
static void led_set(uint8_t r,uint8_t g,uint8_t b){static uint8_t grb[3];rmt_transmit_config_t t={.loop_count=0};int i;
 if(!led_enc)return;
 grb[0]=g;grb[1]=r;grb[2]=b;
 for(i=0;i<2;i++)if(led_ch[i]){rmt_transmit(led_ch[i],led_enc,grb,3,&t);rmt_tx_wait_all_done(led_ch[i],50);}}
static void led_show(uint32_t stage,uint32_t sec){uint8_t w[AW_STATUS_BYTES];
 if(stage>=3){aw_service_status(w);if(w[5]==AW_ONLINE)led_set(0,24,0);else led_set(0,0,28);}
 else if(stage==2)led_set(24,18,0);
 else if(stage==1)led_set(28,8,0);
 else led_set(sec&1?28:0,0,0);}
/* 2.0.7/2.0.10: the car's port is USB OTG (MUSBOTG). After SET_CONFIGURATION it sends
 * SET_FEATURE b_hnp_enable (we refuse it) and suspends the bus about 20 ms later if no
 * driver traffic has started, and never resumes it itself. An OTG A-device in a_suspend
 * returns to host when the B-device signals resume: do that every 300 ms (30 times per
 * configuration), and record each one in the USB trace (id 9) so a car run shows it. */
static void usb_trace_note(uint8_t id,uint32_t value){uint32_t i=usb_trace.count++;
 if(i<USB_EV_MAX){usb_ev_t*r=&usb_trace.ev[i];r->ms=(uint32_t)(esp_timer_get_time()/1000);r->id=id;r->variant=(uint8_t)usb_variant;r->a=(uint8_t)value;r->b=0;r->value=(uint16_t)value;r->length=0;}}
static void usb_wake_task(void*unused){uint32_t wakes=0,mounts_seen=0,last=0;(void)unused;
 for(;;){uint32_t now;vTaskDelay(pdMS_TO_TICKS(50));now=(uint32_t)(xTaskGetTickCount()*portTICK_PERIOD_MS);
  if(usb_mounts!=mounts_seen){mounts_seen=usb_mounts;wakes=0;}
  if(tud_mounted()&&tud_suspended()&&!host_talked&&wakes<30&&now-last>=300){wakes++;last=now;dcd_remote_wakeup(0);usb_trace_note(9,wakes);}}}
static void rebind_task(void*unused){uint32_t seen_ms=0,wait_ms=15000,saved_at=0,trace_saved=0,trace_at=0;usb_hist_t last;bool loaded=false,variant_kept=false;(void)unused;
 memset(&last,0,sizeof(last));led_init();
 for(;;){vTaskDelay(pdMS_TO_TICKS(1000));uint32_t now=(uint32_t)(xTaskGetTickCount()*portTICK_PERIOD_MS),sec=now/1000;
  /* live stage for the LED: connected/configured are read now, not the per-boot maximum */
  led_show(host_talked&&tud_mounted()?3:tud_mounted()?2:tud_connected()?1:0,sec);
  if(!loaded&&now>=2000){usb_hist_load();usb_trace_load(usb_hist[0].boot);loaded=true;}   /* the base main has run nvs_flash_init by then */
  /* the enumeration trace matters until a driver talks; then stop writing flash every 2 s */
  if(loaded&&!host_talked&&usb_trace.count!=trace_saved&&now-trace_at>=2000){trace_saved=usb_trace.count;trace_at=now;usb_trace_save();}
  /* 2.0.14: the car has gone quiet for 3 s after talking: keep its last requests */
  {static uint32_t vc_seen,vc_at,tail_kept;uint32_t vc=usb_vendor_count;
   if(vc!=vc_seen){vc_seen=vc;vc_at=now;tail_kept=0;}
   else if(loaded&&vc&&!tail_kept&&now-vc_at>=3000){tail_kept=1;usb_tail.boot=usb_hist[0].boot;usb_tail_save();
    ESP_LOGW("azera_usb","car silent for 3 s after %lu requests: last USB events saved",(unsigned long)vc);}}
  if(loaded&&host_talked&&!variant_kept){variant_kept=true;usb_variant_save();
   ESP_LOGI("azera_usb","driver talks with descriptor variant %lu: kept for the next start",(unsigned long)usb_variant);}
  if(loaded){usb_hist_t*c=&usb_hist[0];
   if(tud_connected()){if(!c->connect_s)c->connect_s=sec;if(c->stage<1)c->stage=1;c->last_s=sec;}
   if(tud_mounted()){if(!c->mount_s)c->mount_s=sec;if(c->stage<2)c->stage=2;}
   if(host_talked){if(!c->vendor_s)c->vendor_s=sec;c->stage=3;}
   c->mounts=usb_mounts;c->vendor_count=usb_vendor_count;
   if(memcmp(c,&last,sizeof(last))&&now-saved_at>=2000){
    bool event=c->stage!=last.stage||c->rebinds!=last.rebinds||c->mounts!=last.mounts||!last.boot;
    if(event||now-saved_at>=60000){usb_hist_save();last=*c;saved_at=now;}}}   /* last_s alone: once a minute */
  if(!tud_connected()||host_talked){seen_ms=0;if(host_talked)wait_ms=15000;continue;}
  if(!seen_ms){seen_ms=now?now:1;continue;}
  /* 2.0.10: configured but the bus is suspended and nobody talked: the car will not
   * resume it (2.0.9 car trace), so try again quickly instead of after 15-60 s */
  if(now-seen_ms<(tud_mounted()&&tud_suspended()?4000u:wait_ms))continue;
  ESP_LOGW("azera_network","no USB driver after %u ms: re-enumerating",(unsigned)wait_ms);
  /* 2 s off the bus: long enough for a hub to report a real unplug, not a glitch */
  /* and come back with the other device descriptor variant */
  led_set(0,0,0);tud_disconnect();usb_variant^=1u;vTaskDelay(pdMS_TO_TICKS(2000));tud_connect();if(loaded)usb_hist[0].rebinds++;
  ESP_LOGW("azera_network","reconnected with descriptor variant %lu",(unsigned long)usb_variant);
  seen_ms=0;wait_ms=wait_ms>=30000?60000:wait_ms*2;}}
void tud_mount_cb(void){host_talked=false;usb_mounts++;}
/* 2.0.7 car run: a 192-byte control IN (now playing) stopped after its first
 * 64-byte packet, which left the car's USB stack stuck (G Market froze and could
 * not be ended). So every payload over one packet can also go in 64-byte chunks:
 * wValue = chunk number + 1 (1..n), wLength = that chunk's size; wValue 0 keeps
 * the old whole-payload form. Chunks must arrive in order, starting at 1. */
#define USB_CHUNK 64u
static uint8_t peek_usb[AU_FRAME_BYTES],put_usb[AU_FRAME_BYTES];static unsigned put_next,peek_ready;
/* 1 if (wValue,wLength) is chunk wValue-1 of a total-byte payload; *off gets its offset. */
static bool usb_chunk(tusb_control_request_t const*r,unsigned total,unsigned*off){unsigned k,len;
 if(!r->wValue)return false;
 k=(unsigned)r->wValue-1u;*off=k*USB_CHUNK;
 if(*off>=total)return false;
 len=total-*off<USB_CHUNK?total-*off:USB_CHUNK;
 return r->wLength==len;}
bool tud_vendor_control_xfer_cb(uint8_t port,uint8_t stage,tusb_control_request_t const*r){unsigned off=0;
 host_talked=true;if(stage==CONTROL_STAGE_SETUP)usb_vendor_count++;
 /* 0x4b: read-only now-playing mailbox (cloud/API.md "Now playing (USB)"). */
 if(r->bRequest==AN_REQUEST){
  if(r->wIndex||r->bmRequestType_bit.type!=TUSB_REQ_TYPE_VENDOR||r->bmRequestType_bit.recipient!=TUSB_REQ_RCPT_DEVICE||r->bmRequestType_bit.direction!=TUSB_DIR_IN)return false;
  if(stage==CONTROL_STAGE_SETUP){
   if(!r->wValue){if(r->wLength!=AN_BYTES)return false;ams_client_snapshot(now_playing_usb);return tud_control_xfer(port,r,now_playing_usb,AN_BYTES);}
   if(!usb_chunk(r,AN_BYTES,&off))return false;
   if(!off)ams_client_snapshot(now_playing_usb);   /* chunk 1 takes the snapshot the others slice */
   return tud_control_xfer(port,r,now_playing_usb+off,r->wLength);}
  return true;
 }
 if(r->bRequest<AU_STATUS||r->bRequest>AU_PEEK)return azera_base_control(port,stage,r);
 if(r->wIndex||r->bmRequestType_bit.type!=TUSB_REQ_TYPE_VENDOR||r->bmRequestType_bit.recipient!=TUSB_REQ_RCPT_DEVICE)return false;
 if(r->wValue&&r->bRequest!=AU_PEEK&&r->bRequest!=AU_PUT)return false;
 bool in=r->bmRequestType_bit.direction==TUSB_DIR_IN;
 if(stage==CONTROL_STAGE_SETUP){
  if(in&&r->bRequest==AU_STATUS&&r->wLength==AU_STATUS_BYTES){au_service_status(network_usb);return tud_control_xfer(port,r,network_usb,AU_STATUS_BYTES);}
  if(in&&r->bRequest==AU_PEEK){
   if(!r->wValue)return r->wLength==AU_FRAME_BYTES&&au_service_peek(network_usb)&&tud_control_xfer(port,r,network_usb,AU_FRAME_BYTES);
   if(!usb_chunk(r,AU_FRAME_BYTES,&off))return false;
   if(!off){peek_ready=0;if(!au_service_peek(peek_usb))return false;peek_ready=1;}   /* nothing waiting: stall chunk 1, as before */
   if(!peek_ready)return false;
   return tud_control_xfer(port,r,peek_usb+off,r->wLength);}
  if(!in&&r->bRequest==AU_COMMAND&&r->wLength==AU_COMMAND_BYTES&&!r->wValue)return tud_control_xfer(port,r,network_usb,AU_COMMAND_BYTES);
  if(!in&&r->bRequest==AU_PUT){
   if(!r->wValue)return r->wLength==AU_FRAME_BYTES&&tud_control_xfer(port,r,network_usb,AU_FRAME_BYTES);
   if(!usb_chunk(r,AU_FRAME_BYTES,&off))return false;
   if(!off)put_next=0;
   if(off!=put_next*USB_CHUNK)return false;   /* out of order: refuse */
   return tud_control_xfer(port,r,put_usb+off,r->wLength);}
  return false;
 }
 if(stage==CONTROL_STAGE_DATA){if(in)return true;
  if(r->bRequest==AU_COMMAND)return au_service_command(network_usb,AU_COMMAND_BYTES);
  if(r->bRequest==AU_PUT){
   if(!r->wValue)return au_service_put(network_usb,AU_FRAME_BYTES);
   if(!usb_chunk(r,AU_FRAME_BYTES,&off))return false;
   put_next++;if(off+r->wLength<AU_FRAME_BYTES)return true;   /* more chunks to come */
   put_next=0;return au_service_put(put_usb,AU_FRAME_BYTES);}
  return false;
 }
 return stage==CONTROL_STAGE_ACK;
}
void tud_umount_cb(void){host_talked=false;au_service_disconnect();}
void app_main(void){if(!au_service_init()){ESP_LOGE("azera_network","PPP service unavailable");return;}
 /* Optional services: a failure leaves the BLE/Wi-Fi/PPP bridge running. */
 if(!ams_client_init())ESP_LOGE("azera_network","AMS client unavailable");
 if(!gateway_init())ESP_LOGE("azera_network","cloud gateway unavailable");
 /* Before the base main, which never returns; the watcher only reads TinyUSB state until the stack is up. */
 /* The descriptor variant a driver last answered, before USB starts (a second
  * nvs_flash_init in the base main returns ESP_OK). */
 {nvs_handle_t h;uint32_t v=0;if(nvs_flash_init()==ESP_OK&&nvs_open("azera_usb",NVS_READONLY,&h)==ESP_OK){if(nvs_get_u32(h,"variant",&v)==ESP_OK&&v<=1)usb_variant=v;nvs_close(h);}}
 if(xTaskCreate(rebind_task,"usb_rebind",4096,0,3,0)!=pdPASS)ESP_LOGE("azera_network","USB re-enumeration watcher unavailable");
 if(xTaskCreate(usb_wake_task,"usb_wake",2048,0,4,0)!=pdPASS)ESP_LOGE("azera_network","USB wake task unavailable");
 azera_base_main();}
