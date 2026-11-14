/* Only OS/allocation/timer interfaces are fixtures. NAPT code and protocol
   headers below are the exact SDK sources used by the firmware build. */
#include <stdlib.h>
#include <string.h>
#include "lwip/ip.h"
#include "lwip/udp.h"
#include "lwip/priv/tcp_priv.h"
#include "lwip/timeouts.h"
#include "lwip/icmp.h"
#include "ip4_napt.c"
struct netif *netif_list;
struct udp_pcb *udp_pcbs;
union tcp_listen_pcbs_t tcp_listen_pcbs;
static struct netif inside,outside;
static unsigned tick=100,random_state=0x12345;
unsigned napt_random(void){random_state=random_state*1664525u+1013904223u;return random_state;}
u32_t sys_now(void){return tick;}
void sys_timeout(u32_t ms,sys_timeout_handler fn,void*arg){(void)ms;(void)fn;(void)arg;}
void sys_untimeout(sys_timeout_handler fn,void*arg){(void)fn;(void)arg;}
void *mem_calloc(mem_size_t n,mem_size_t size){return calloc(n,size);}
void mem_free(void*p){free(p);}
struct pbuf*pbuf_alloc(pbuf_layer layer,u16_t n,pbuf_type type){struct pbuf*p=calloc(1,sizeof(*p)+n);(void)layer;(void)type;if(p){p->payload=p+1;p->len=p->tot_len=n;p->ref=1;}return p;}
u8_t pbuf_free(struct pbuf*p){free(p);return 1;}
struct netif*ip4_route(const ip4_addr_t*dst){(void)dst;return &outside;}
err_t ip4_output_if(struct pbuf*p,const ip4_addr_t*src,const ip4_addr_t*dst,u8_t ttl,u8_t tos,u8_t proto,struct netif*n){(void)p;(void)src;(void)dst;(void)ttl;(void)tos;(void)proto;(void)n;return ERR_OK;}
void icmp_dest_unreach(struct pbuf*p,enum icmp_dur_type t){(void)p;(void)t;}
__declspec(dllexport) int Reset(void){
 if(ip_napt_table)ip_napt_deinit();napt_list=napt_list_last=NO_IDX;napt_free=0;
 memset(&inside,0,sizeof inside);memset(&outside,0,sizeof outside);inside.next=&outside;inside.num=1;outside.num=2;
 inside.flags=outside.flags=NETIF_FLAG_UP|NETIF_FLAG_LINK_UP;
 ip4_addr_set_u32(ip_2_ip4(&inside.ip_addr),PP_HTONL(0x0a4d0001));ip4_addr_set_u32(ip_2_ip4(&outside.ip_addr),PP_HTONL(0xc0a80402));
 netif_list=&inside;tick=100;return ip_napt_enable_netif(&inside,1);}
static int valid(unsigned n,const unsigned char*p){unsigned header;if(n<20||n>1500)return 0;header=(p[0]&15)*4;
 return p[0]>>4==4&&header>=20&&header<=n&&(((unsigned)p[2]<<8)|p[3])==n&&
 ((p[9]==17&&n>=header+8)||(p[9]==6&&n>=header+20)||(p[9]==1&&n>=header+8));}
__declspec(dllexport) int Forward(unsigned char*data,unsigned n){struct pbuf p={0};if(!valid(n,data))return -99;p.payload=data;p.len=p.tot_len=(u16_t)n;return ip_napt_forward(&p,(struct ip_hdr*)data,&inside,&outside);}
__declspec(dllexport) int Receive(unsigned char*data,unsigned n){struct pbuf p={0};if(!valid(n,data))return -99;p.payload=data;p.len=p.tot_len=(u16_t)n;ip_napt_recv(&p,(struct ip_hdr*)data);return 0;}
__declspec(dllexport) void Advance(unsigned ms){tick+=ms;ip_napt_maint();}
__declspec(dllexport) int DisableDown(void){inside.flags=0;ip_napt_enable_no(inside.num,0);return !inside.napt&&!ip_napt_table;}
__declspec(dllexport) unsigned Entries(void){unsigned n=0;u16_t i;for(i=napt_list;ip_napt_table&&i!=NO_IDX;i=ip_napt_table[i].next)n++;return n;}
