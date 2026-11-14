/* Preserve the verified BLE/Wi-Fi project; interpose only in this lab image. */
#define tud_vendor_control_xfer_cb azera_base_control
#define app_main azera_base_main
#include "../../../firmware/main/main.c"
#undef tud_vendor_control_xfer_cb
#undef app_main
#include "network_service.h"
#include "usb-stream.h"
static uint8_t network_usb[AU_FRAME_BYTES];
bool tud_vendor_control_xfer_cb(uint8_t port,uint8_t stage,tusb_control_request_t const*r){
 if(r->bRequest<AU_STATUS||r->bRequest>AU_PEEK)return azera_base_control(port,stage,r);
 if(r->wIndex||r->wValue||r->bmRequestType_bit.type!=TUSB_REQ_TYPE_VENDOR||r->bmRequestType_bit.recipient!=TUSB_REQ_RCPT_DEVICE)return false;
 bool in=r->bmRequestType_bit.direction==TUSB_DIR_IN;
 if(stage==CONTROL_STAGE_SETUP){
  if(in&&r->bRequest==AU_STATUS&&r->wLength==AU_STATUS_BYTES){au_service_status(network_usb);return tud_control_xfer(port,r,network_usb,AU_STATUS_BYTES);}
  if(in&&r->bRequest==AU_PEEK&&r->wLength==AU_FRAME_BYTES)return au_service_peek(network_usb)&&tud_control_xfer(port,r,network_usb,AU_FRAME_BYTES);
  if(!in&&((r->bRequest==AU_COMMAND&&r->wLength==AU_COMMAND_BYTES)||(r->bRequest==AU_PUT&&r->wLength==AU_FRAME_BYTES)))return tud_control_xfer(port,r,network_usb,r->wLength);
  return false;
 }
 if(stage==CONTROL_STAGE_DATA){if(in)return true;
  if(r->bRequest==AU_COMMAND)return au_service_command(network_usb,AU_COMMAND_BYTES);
  if(r->bRequest==AU_PUT)return au_service_put(network_usb,AU_FRAME_BYTES);
  return false;
 }
 return stage==CONTROL_STAGE_ACK;
}
void tud_umount_cb(void){au_service_disconnect();}
void app_main(void){if(!au_service_init()){ESP_LOGE("azera_network","PPP service unavailable");return;}azera_base_main();}
