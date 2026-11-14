/* Opt-in radio fixture; the real CE USB worker exclusively owns AWMailbox. */
#include "../shared/wifi_control.h"
static unsigned usb_wifi_state=AW_ONLINE,usb_wifi_revision=1,usb_wifi_off_count,usb_wifi_scan_count;
static int usb_wifi_request(const USBRequest*r,void*data){uint8_t*p=data;
 if(r->type==0xc0&&r->request==AW_STATUS&&r->length==32){ab_zero(p,32);ab_copy(p,"AZWS",4);p[4]=1;p[5]=(uint8_t)usb_wifi_state;
  if(usb_wifi_state==AW_ONLINE){p[16]=192;p[17]=168;p[18]=4;p[19]=2;}
  ab_w32(p+24,usb_wifi_revision);ab_w32(p+28,ab_crc(p,28));return 1;}
 if(r->type==0x40&&r->request==AW_COMMAND&&aw_valid_command(p,r->length)){
  if(p[5]==AW_OFF){usb_wifi_state=AW_DISABLED;usb_wifi_off_count++;}
  else if(p[5]==AW_SCAN){usb_wifi_scan_count++;usb_wifi_state=AW_IDLE;}
  else usb_wifi_state=AW_ONLINE;usb_wifi_revision++;return 1;}
 return 0;}
