#ifndef AZERA_NETWORK_SERVICE_FIXTURE_H
#define AZERA_NETWORK_SERVICE_FIXTURE_H
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "usb-stream.h"
#include "../shared/wifi_control.h"
typedef int portMUX_TYPE;
typedef uint32_t TickType_t;
#define portMUX_INITIALIZER_UNLOCKED 0
static unsigned critical_depth,fixture_failure;
#define portENTER_CRITICAL(p) ((void)(p),critical_depth++)
#define portEXIT_CRITICAL(p) ((void)(p),critical_depth--)
#define EXPECT(v) do{if(!(v)&&!fixture_failure)fixture_failure=__LINE__;}while(0)
#define pdMS_TO_TICKS(n) ((n)/10)
#define pdPASS 1
#define ESP_OK 0
#define ERR_OK 0
#define ERR_MEM -1
#define ESP_NETIF_DNS_MAIN 0
#define ESP_IPADDR_TYPE_V4 0
#define PPP_PHASE_DEAD 0
#define PPP_PHASE_RUNNING 9
#define PPPERR_NONE 0
#define PPPERR_USER 5
typedef int esp_netif_t;
typedef struct {uint32_t addr;} ip4_addr_t;
typedef struct {struct {int type;union {ip4_addr_t ip4;}u_addr;}ip;} esp_netif_dns_info_t;
struct netif {int up,link,napt;unsigned num;};
typedef struct {unsigned phase;struct {unsigned fsm_timeout_time,fsm_max_term_transmits;}settings;ip4_addr_t ours,his,dns[2];}ppp_pcb;
typedef int err_t;typedef uint32_t u32_t;
#define IP4_ADDR(p,a,b,c,d) ((p)->addr=(a)|((uint32_t)(b)<<8)|((uint32_t)(c)<<16)|((uint32_t)(d)<<24))
#define ip4_addr_set_zero(p) ((p)->addr=0)
#define ip4_addr_isany_val(p) (!(p).addr)
#define ppp_set_ipcp_ouraddr(p,a) ((p)->ours=*(a))
#define ppp_set_ipcp_hisaddr(p,a) ((p)->his=*(a))
#define ppp_set_ipcp_dnsaddr(p,i,a) ((p)->dns[i]=*(a))
#define netif_is_up(p) ((p)->up)
#define netif_is_link_up(p) ((p)->link)
static void *controller,*worker_fiber;
static void(*worker_fn)(void*),(*queued_core)(void*);
static void *queued_arg;
static unsigned tick,core_context,create_calls,close_calls,free_calls,listen_calls,nat_on_calls;
static bool fixture_wifi=true,freed;
static ppp_pcb fixture_pcb;
static struct netif *fixture_iface;
static u32_t(*output_cb)(ppp_pcb*,const void*,u32_t,void*);
static void(*status_cb)(ppp_pcb*,int,void*);
static uint8_t received[4096];static unsigned received_size;
static int esp_netif_init(void){return 0;}
static esp_netif_t*esp_netif_get_handle_from_ifkey(const char*p){static int sta;return !strcmp(p,"WIFI_STA_DEF")?&sta:0;}
static int esp_netif_get_dns_info(esp_netif_t*s,int kind,esp_netif_dns_info_t*d){(void)s;(void)kind;d->ip.type=0;d->ip.u_addr.ip4.addr=0x0101a8c0;return 0;}
static int xTaskCreate(void(*fn)(void*),const char*name,unsigned stack,void*a,unsigned priority,void*h){(void)name;(void)stack;(void)a;(void)priority;(void)h;worker_fn=fn;return 1;}
static TickType_t xTaskGetTickCount(void){return tick;}
static void vTaskDelay(TickType_t n){EXPECT(n>0&&!critical_depth);tick+=n;SwitchToFiber(controller);}
static int tcpip_callback(void(*fn)(void*),void*arg){EXPECT(!critical_depth&&!queued_core);queued_core=fn;queued_arg=arg;return 0;}
static ppp_pcb*pppos_create(struct netif*n,u32_t(*out)(ppp_pcb*,const void*,u32_t,void*),void(*state)(ppp_pcb*,int,void*),void*arg){
 (void)arg;EXPECT(core_context&&!critical_depth);memset(&fixture_pcb,0,sizeof(fixture_pcb));fixture_iface=n;memset(n,0,sizeof(*n));
 n->num=7;output_cb=out;status_cb=state;freed=false;create_calls++;return &fixture_pcb;}
static int ppp_listen(ppp_pcb*p){EXPECT(core_context&&!freed);p->phase=1;listen_calls++;return 0;}
/* Like ESP-IDF 5.4 ip4_napt.c: enabling allocates the NAT tables once; ip_napt_enable_no(n,0)
   frees them unconditionally, and mem_free(NULL) asserts (the 2.0.15 car crash). */
static bool napt_tables;
static int ip_napt_enable_netif(struct netif*n,int enable){EXPECT(core_context&&!critical_depth);if(!n->up)return 0;if(enable)EXPECT(n->up&&n->link&&!freed);
 if(enable&&!n->napt)napt_tables=true;n->napt=enable;if(enable)nat_on_calls++;return 1;}
static void ip_napt_enable_no(unsigned number,int enable){EXPECT(core_context&&!critical_depth&&number==fixture_iface->num&&!enable);EXPECT(napt_tables);napt_tables=false;fixture_iface->napt=0;}
static int ppp_close(ppp_pcb*p,unsigned carrier){(void)carrier;EXPECT(core_context&&!freed);close_calls++;p->phase=0;fixture_iface->up=fixture_iface->link=0;status_cb(p,PPPERR_USER,0);return 0;}
static int ppp_free(ppp_pcb*p){EXPECT(core_context&&p->phase==0&&!fixture_iface->napt&&!freed);freed=true;free_calls++;return 0;}
static int pppos_input_tcpip(ppp_pcb*p,const uint8_t*data,unsigned n){EXPECT(!core_context&&!freed&&p==&fixture_pcb&&n+received_size<=sizeof(received));
 if(n+received_size<=sizeof(received)){memcpy(received+received_size,data,n);received_size+=n;}return 0;}
void aw_service_status(uint8_t*p){memset(p,0,32);memcpy(p,"AZWS",4);p[4]=1;p[5]=fixture_wifi?AW_ONLINE:AW_DISABLED;ab_w32(p+28,ab_crc(p,28));}
static void RunCore(void){void(*fn)(void*)=queued_core;void*arg=queued_arg;queued_core=0;queued_arg=0;if(fn){core_context=1;fn(arg);core_context=0;}}
static void Step(unsigned n){for(unsigned i=0;i<n;i++){SwitchToFiber(worker_fiber);RunCore();}}
static void Connected(void){core_context=1;fixture_iface->up=fixture_iface->link=1;fixture_pcb.phase=PPP_PHASE_RUNNING;status_cb(&fixture_pcb,0,0);core_context=0;}
static VOID WINAPI Fiber(void*unused){(void)unused;worker_fn(0);EXPECT(0);SwitchToFiber(controller);}
#endif
