#include "network_service.h"
#include "usb-stream.h"
#include "wifi_service.h"
#include "wifi_control.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_netif.h"
#include "lwip/tcpip.h"
#include "lwip/ip4_addr.h"
#include "lwip/lwip_napt.h"
#include "netif/ppp/pppos.h"
#include <string.h>

static portMUX_TYPE guard=portMUX_INITIALIZER_UNLOCKED;
static AUStream stream;
static uint8_t command[AU_COMMAND_BYTES];
static bool pending,disconnected,wifi_online,initialized;
/* pcb/iface are accessed in the lwIP core. Worker posts operations serially. */
static ppp_pcb *pcb;
static struct netif iface;
static volatile bool core_busy,core_idle=true;
static volatile unsigned stopping;static unsigned client_prefix;
static bool framed;
static ip4_addr_t offered_dns;

/* 2.0.16: ip_napt_enable_no(n,0) frees the NAT tables unconditionally and
   lwIP's mem_free(NULL) asserts, so disabling NAT that was never enabled (Wi-Fi
   online before the car's PPP link is up) restarted the board (tiT panic,
   ip4_napt.c ip_napt_deinit). NAT is disabled only while this owner enabled it. */
static bool napt_on;
static void napt_off(void){if(napt_on){ip_napt_enable_no(iface.num,0);napt_on=false;}}
static void fault(unsigned code){portENTER_CRITICAL(&guard);au_fault(&stream,code);portEXIT_CRITICAL(&guard);}
static void route(void){bool enable;int ok;
 portENTER_CRITICAL(&guard);enable=wifi_online&&stream.state==AU_LINKED&&!stopping&&netif_is_up(&iface)&&netif_is_link_up(&iface);portEXIT_CRITICAL(&guard);
 /* SDK's pointer API refuses DOWN interfaces, even when disabling. The
    index API also clears NAT after an unexpected PPP link-down callback. */
 if(pcb){if(enable){ok=ip_napt_enable_netif(&iface,1);if(ok)napt_on=true;}else{napt_off();ok=1;}}else{napt_on=false;ok=0;}   /* PPP netif gone: nothing to disable */
 portENTER_CRITICAL(&guard);stream.flags=wifi_online?AU_WIFI:0;if(enable&&ok&&wifi_online&&stream.state==AU_LINKED)stream.flags|=AU_NAPT;portEXIT_CRITICAL(&guard);
}
static u32_t output(ppp_pcb*p,const void*data,u32_t n,void*arg){int ok;(void)p;(void)arg;
 portENTER_CRITICAL(&guard);ok=au_output(&stream,data,n);portEXIT_CRITICAL(&guard);return ok?n:0;}
static void status(ppp_pcb*p,int error,void*arg){(void)p;(void)arg;
 if(error==PPPERR_NONE){portENTER_CRITICAL(&guard);stream.state=AU_LINKED;stream.error=0;portEXIT_CRITICAL(&guard);}
 else if(!stopping)fault(AU_ERR_PPP|((unsigned)error<<16));
 route();
}
static void core(void*arg){unsigned op=(unsigned)(uintptr_t)arg;ip4_addr_t local,remote;
 if(op==AU_START){
  pcb=pppos_create(&iface,output,status,0);
  if(!pcb){fault(AU_ERR_MEMORY);core_idle=true;}
  else{
   core_idle=false;IP4_ADDR(&local,10,77,0,1);IP4_ADDR(&remote,10,77,0,2);
   ppp_set_ipcp_ouraddr(pcb,&local);ppp_set_ipcp_hisaddr(pcb,&remote);
   if(!ip4_addr_isany_val(offered_dns)){ppp_set_ipcp_dnsaddr(pcb,0,&offered_dns);ppp_set_ipcp_dnsaddr(pcb,1,&offered_dns);}
   pcb->settings.fsm_timeout_time=1;pcb->settings.fsm_max_term_transmits=2;
   if(ppp_listen(pcb)!=ERR_OK)fault(AU_ERR_PPP);
   else{portENTER_CRITICAL(&guard);if(stream.state==AU_STARTING)stream.state=AU_LISTENING;portEXIT_CRITICAL(&guard);}
  }
 }else if(op==AU_STOP){
  if(pcb){napt_off();if(pcb->phase!=PPP_PHASE_DEAD)ppp_close(pcb,1);
   if(pcb->phase==PPP_PHASE_DEAD&&ppp_free(pcb)==ERR_OK){pcb=0;core_idle=true;}}
  else core_idle=true;
 }else route();
 core_busy=false;
}
static bool post(unsigned op){if(core_busy)return false;core_busy=true;
 if(tcpip_callback(core,(void*)(uintptr_t)op)!=ERR_OK){core_busy=false;fault(AU_ERR_MEMORY);return false;}return true;}
static void task(void*unused){uint8_t next[AU_COMMAND_BYTES],bytes[AU_PAYLOAD],wifi[AW_STATUS_BYTES];unsigned n,op,state,budget;uint32_t session;bool have,route_dirty=false,last_wifi=false;TickType_t poll=0,stop_poll=0;
 (void)unused;
 for(;;){
  if(xTaskGetTickCount()-poll>=pdMS_TO_TICKS(100)){poll=xTaskGetTickCount();aw_service_status(wifi);
   portENTER_CRITICAL(&guard);wifi_online=aw_valid_status(wifi,sizeof(wifi))&&wifi[5]==AW_ONLINE;
   stream.flags=(stream.flags&~AU_WIFI)|(wifi_online?AU_WIFI:0);if(!wifi_online)stream.flags&=~AU_NAPT;
   if(wifi_online!=last_wifi&&stream.state==AU_LINKED){stream.state=AU_FAULT;stream.error=AU_ERR_WIFI;stream.flags&=~AU_NAPT;}
   route_dirty|=wifi_online!=last_wifi;last_wifi=wifi_online;portEXIT_CRITICAL(&guard);
  }
  portENTER_CRITICAL(&guard);have=pending;if(have){ab_copy(next,command,sizeof(next));pending=false;ab_zero(command,sizeof(command));}
  if(disconnected){disconnected=false;stopping=1;}state=stream.state;portEXIT_CRITICAL(&guard);
  if(have){op=next[5];session=ab_u32(next+8);
   if(op==AU_STOP){portENTER_CRITICAL(&guard);if(stream.session==session)stopping=1;portEXIT_CRITICAL(&guard);}
   else if(op==AU_START&&!stopping&&core_idle&&!core_busy){
    esp_netif_dns_info_t dns;esp_netif_t*station=esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");ip4_addr_set_zero(&offered_dns);
    if(station&&esp_netif_get_dns_info(station,ESP_NETIF_DNS_MAIN,&dns)==ESP_OK&&dns.ip.type==ESP_IPADDR_TYPE_V4)offered_dns.addr=dns.ip.u_addr.ip4.addr;
    portENTER_CRITICAL(&guard);bool ok=au_begin(&stream,session);portEXIT_CRITICAL(&guard);
    if(ok){client_prefix=0;framed=false;post(AU_START);}
   }
   ab_zero(next,sizeof(next));
  }
  if(state==AU_FAULT&&!stopping)stopping=2;
  if(stopping){
   if(core_idle&&!core_busy){if(stopping==1){portENTER_CRITICAL(&guard);au_clear(&stream);portEXIT_CRITICAL(&guard);}stopping=0;}
   else if(!core_busy&&xTaskGetTickCount()-stop_poll>=pdMS_TO_TICKS(50)){stop_poll=xTaskGetTickCount();post(AU_STOP);}
  }else if(!core_busy&&!core_idle){
   for(budget=0;budget<8;budget++){
   portENTER_CRITICAL(&guard);n=au_input(&stream,bytes);portEXIT_CRITICAL(&guard);if(!n)break;
   if(n){unsigned i,first=0;
    if(!framed){for(i=0;i<n;i++){
      if(bytes[i]==0x7e){framed=true;first=i;break;}
      if(bytes[i]==(uint8_t)"CLIENT"[client_prefix])client_prefix++;else client_prefix=bytes[i]=='C'?1:0;
      if(client_prefix==6){portENTER_CRITICAL(&guard);au_output(&stream,(const uint8_t*)"CLIENTSERVER",12);portEXIT_CRITICAL(&guard);client_prefix=0;}}
     if(!framed)first=n;}
    if(first<n&&pppos_input_tcpip(pcb,bytes+first,n-first)!=ERR_OK)fault(AU_ERR_MEMORY);
   }
   }
   if(route_dirty&&post(4))route_dirty=false;
  }
  vTaskDelay(1);
 }
}
bool au_service_init(void){if(initialized||esp_netif_init()!=ESP_OK)return false;
 initialized=xTaskCreate(task,"azera_ppp",4096,0,5,0)==pdPASS;return initialized;}
void au_service_status(uint8_t*out){portENTER_CRITICAL(&guard);au_status(&stream,out);portEXIT_CRITICAL(&guard);}
bool au_service_put(const uint8_t*p,unsigned n){int ok;portENTER_CRITICAL(&guard);ok=au_put(&stream,p,n);portEXIT_CRITICAL(&guard);return ok!=0;}
bool au_service_peek(uint8_t*out){int ok;portENTER_CRITICAL(&guard);ok=au_peek(&stream,out);portEXIT_CRITICAL(&guard);return ok!=0;}
bool au_service_command(const uint8_t*p,unsigned n){int ok=0;if(!au_valid_command(p,n))return false;
 portENTER_CRITICAL(&guard);
 if(p[5]==AU_ACK)ok=au_ack(&stream,p,n);
 else if(p[5]==AU_START&&stream.session==ab_u32(p+8)&&au_active(&stream))ok=1;
 else if(pending)ok=au_equal(p,command,n);
 else if((p[5]==AU_START&&!stream.session)||(p[5]==AU_STOP&&stream.session==ab_u32(p+8))){ab_copy(command,p,n);pending=true;ok=1;}
 portEXIT_CRITICAL(&guard);return ok!=0;}
void au_service_disconnect(void){portENTER_CRITICAL(&guard);disconnected=true;pending=false;ab_zero(command,sizeof(command));portEXIT_CRITICAL(&guard);}
