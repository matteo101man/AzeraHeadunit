/* SPDX-License-Identifier: GPL-3.0-or-later
 * CE receiver wrapper around unmodified lwIP 2.2.1 (BSD). See third_party/lwip/COPYING.
 * Single owner, bounded queues; callbacks never block or call OS USB routines. */
#include "ip6.h"
#include "lwip/init.h"
#include "lwip/netif.h"
#include "lwip/timeouts.h"
#include "lwip/ethip6.h"
#include "lwip/mld6.h"
#include "lwip/udp.h"
#include "lwip/tcp.h"
#include "netif/ethernet.h"
#include <string.h>
#define IP6_FRAME 1514u
#define IP6_QUEUE 16u
#define IP6_TCP_SLOTS 4u
#define IP6_UDP_SLOTS 4u
#define IP6_LISTEN_SLOTS 2u
#define IP6_RX 16384u
typedef struct{uint32_t bytes;uint8_t data[1516];} IPV6_FRAME;
typedef struct{struct udp_pcb*pcb;uint32_t ready,bytes,dropped;uint8_t data[1452],peer[16];uint16_t port;} IPV6_UDP;
typedef struct{struct tcp_pcb*pcb;uint32_t state,read,write;int32_t error;uint8_t data[IP6_RX];} IPV6_TCP;
typedef struct{struct tcp_pcb*pcb;uint32_t slot;} IPV6_LISTENER;
static IPV6_LISTENER listeners[IP6_LISTEN_SLOTS];
static struct netif nic;static uint32_t initialized,active,clock_ms,out_read,out_write,fatal;
static uint32_t(*entropy)(void);static IPV6_FRAME frames[IP6_QUEUE];static IPV6_UDP udp_slots[IP6_UDP_SLOTS];static IPV6_TCP tcp_slots[IP6_TCP_SLOTS];
uint32_t sys_now(void){return clock_ms;}
uint32_t cp_ip6_random(void){if(!entropy){cp_ip6_panic();return 0;}return entropy();}
void cp_ip6_panic(void){fatal=1;__builtin_trap();}
static uint32_t result(err_t e){return e==ERR_OK?CP_IP6_OK:e==ERR_MEM||e==ERR_BUF||e==ERR_WOULDBLOCK?CP_IP6_WAIT:CP_IP6_ERROR;}
static err_t transmit(struct netif*n,struct pbuf*p){IPV6_FRAME*f;(void)n;
 if(!active||p->tot_len<14||p->tot_len>IP6_FRAME)return ERR_IF;if(out_write-out_read>=IP6_QUEUE)return ERR_MEM;
 f=&frames[out_write%IP6_QUEUE];f->bytes=p->tot_len;if(pbuf_copy_partial(p,f->data,p->tot_len,0)!=p->tot_len)return ERR_BUF;out_write++;return ERR_OK;}
static err_t netinit(struct netif*n){n->name[0]='a';n->name[1]='z';n->mtu=1500;n->hwaddr_len=6;n->output_ip6=ethip6_output;n->linkoutput=transmit;
 n->flags=NETIF_FLAG_BROADCAST|NETIF_FLAG_ETHERNET|NETIF_FLAG_MLD6;return ERR_OK;}
static void address(ip_addr_t*out,const uint8_t*bytes){IP_SET_TYPE_VAL(*out,IPADDR_TYPE_V6);memcpy(ip_2_ip6(out)->addr,bytes,16);ip6_addr_assign_zone(ip_2_ip6(out),IP6_UNICAST,&nic);}
uint32_t cp_ip6_start(const uint8_t*mac,uint32_t now,uint32_t(*random)(void)){uint32_t i,nonzero=0;
 if(active||!mac||!random||fatal)return CP_IP6_INVALID;for(i=0;i<6;i++)nonzero|=mac[i];if(!nonzero||(mac[0]&1))return CP_IP6_INVALID;
 clock_ms=now;entropy=random;if(!initialized){lwip_init();initialized=1;}memset(&nic,0,sizeof nic);memcpy(nic.hwaddr,mac,6);
 active=1;out_read=out_write=0;if(!netif_add_noaddr(&nic,0,netinit,ethernet_input)){active=0;return CP_IP6_ERROR;}
 netif_set_default(&nic);netif_create_ip6_linklocal_address(&nic,1);netif_set_ip6_autoconfig_enabled(&nic,1);netif_set_link_up(&nic);netif_set_up(&nic);return CP_IP6_OK;
}
void cp_ip6_tick(uint32_t now){clock_ms=now;if(active)sys_check_timeouts();}
uint32_t cp_ip6_address(uint8_t*out,uint32_t*preferred){if(!active||!out||!preferred)return CP_IP6_INVALID;
 memcpy(out,netif_ip6_addr(&nic,0)->addr,16);*preferred=ip6_addr_ispreferred(netif_ip6_addr_state(&nic,0));return CP_IP6_OK;}
uint32_t cp_ip6_input(const uint8_t*frame,uint32_t n){struct pbuf*p;err_t e;
 if(!active||!frame||n<14||n>IP6_FRAME||frame[12]!=0x86||frame[13]!=0xdd)return CP_IP6_INVALID;
 p=pbuf_alloc(PBUF_RAW,(u16_t)n,PBUF_POOL);if(!p)return CP_IP6_WAIT;if(pbuf_take(p,frame,(u16_t)n)){pbuf_free(p);return CP_IP6_ERROR;}
 e=nic.input(p,&nic);if(e)pbuf_free(p);return result(e);
}
uint32_t cp_ip6_output(uint8_t*out,uint32_t cap,uint32_t*n){IPV6_FRAME*f;if(!n)return CP_IP6_INVALID;*n=0;
 if(!active||!out)return CP_IP6_INVALID;if(out_read==out_write)return CP_IP6_WAIT;f=&frames[out_read%IP6_QUEUE];if(cap<f->bytes)return CP_IP6_LIMIT;
 memcpy(out,f->data,f->bytes);*n=f->bytes;out_read++;return CP_IP6_OK;}
static void udp_receive(void*arg,struct udp_pcb*pcb,struct pbuf*p,const ip_addr_t*peer,u16_t port){IPV6_UDP*s=arg;(void)pcb;
 if(s->ready||p->tot_len>sizeof s->data){s->dropped++;pbuf_free(p);return;}
 s->bytes=pbuf_copy_partial(p,s->data,p->tot_len,0);memcpy(s->peer,ip_2_ip6(peer)->addr,16);s->port=port;s->ready=1;pbuf_free(p);
}
uint32_t cp_ip6_udp_open(uint32_t slot,uint16_t port){IPV6_UDP*s;err_t e;if(!active||slot>=IP6_UDP_SLOTS)return CP_IP6_INVALID;s=&udp_slots[slot];if(s->pcb)return CP_IP6_INVALID;
 s->pcb=udp_new_ip_type(IPADDR_TYPE_V6);if(!s->pcb)return CP_IP6_WAIT;e=udp_bind(s->pcb,IP6_ADDR_ANY,port);if(e){udp_remove(s->pcb);s->pcb=0;return result(e);}
 s->ready=0;udp_recv(s->pcb,udp_receive,s);return CP_IP6_OK;}
uint32_t cp_ip6_udp_close(uint32_t slot){IPV6_UDP*s;if(slot>=IP6_UDP_SLOTS)return CP_IP6_INVALID;s=&udp_slots[slot];if(s->pcb)udp_remove(s->pcb);memset(s,0,sizeof(*s));return CP_IP6_OK;}
uint32_t cp_ip6_udp_send(uint32_t slot,const uint8_t*peer,uint16_t port,const uint8_t*data,uint32_t n){ip_addr_t dest;struct pbuf*p;err_t e;
 if(!active||slot>=IP6_UDP_SLOTS||!udp_slots[slot].pcb||!peer||!port||(!data&&n))return CP_IP6_INVALID;if(n>1452)return CP_IP6_LIMIT;
 address(&dest,peer);p=pbuf_alloc(PBUF_TRANSPORT,(u16_t)n,PBUF_RAM);if(!p)return CP_IP6_WAIT;if(n)pbuf_take(p,data,(u16_t)n);
 e=udp_sendto(udp_slots[slot].pcb,p,&dest,port);pbuf_free(p);return result(e);}
uint32_t cp_ip6_udp_read(uint32_t slot,uint8_t*data,uint32_t cap,uint32_t*n,uint8_t*peer,uint16_t*port){IPV6_UDP*s;
 if(!n)return CP_IP6_INVALID;*n=0;if(!active||slot>=IP6_UDP_SLOTS||!data||!peer||!port)return CP_IP6_INVALID;s=&udp_slots[slot];if(!s->ready)return CP_IP6_WAIT;
 if(cap<s->bytes)return CP_IP6_LIMIT;memcpy(data,s->data,s->bytes);memcpy(peer,s->peer,16);*port=s->port;*n=s->bytes;s->ready=0;return CP_IP6_OK;}
uint32_t cp_ip6_join(const uint8_t*group){ip6_addr_t dest;if(!active||!group||group[0]!=255)return CP_IP6_INVALID;memcpy(dest.addr,group,16);ip6_addr_assign_zone(&dest,IP6_MULTICAST,&nic);return result(mld6_joingroup_netif(&nic,&dest));}
static void tcp_error(void*arg,err_t error){IPV6_TCP*s=arg;s->pcb=0;s->error=error;s->state=CP_TCP_FAILED;}
static err_t connected(void*arg,struct tcp_pcb*pcb,err_t error){IPV6_TCP*s=arg;(void)pcb;s->error=error;s->state=error?CP_TCP_FAILED:CP_TCP_CONNECTED;return error;}
static err_t tcp_receive(void*arg,struct tcp_pcb*pcb,struct pbuf*p,err_t error){IPV6_TCP*s=arg;uint32_t n,i;(void)pcb;
 if(error)return error;if(!p){s->state=CP_TCP_EOF;return ERR_OK;}n=p->tot_len;if(n>IP6_RX-(s->write-s->read))return ERR_MEM;
 for(i=0;i<n;i++)s->data[(s->write+i)%IP6_RX]=pbuf_get_at(p,(u16_t)i);s->write+=n;pbuf_free(p);return ERR_OK;
}
static uint32_t tcp_idle_state(uint32_t slot){uint32_t i;for(i=0;i<IP6_LISTEN_SLOTS;i++)if(listeners[i].pcb&&listeners[i].slot==slot)return CP_TCP_LISTENING;return CP_TCP_UNUSED;}
static err_t tcp_accept_connection(void*arg,struct tcp_pcb*pcb,err_t error){IPV6_LISTENER*l=arg;IPV6_TCP*s;
 if(!pcb)return ERR_VAL;
 if(error||!active||!l->pcb||l->slot>=IP6_TCP_SLOTS){tcp_abort(pcb);return ERR_ABRT;}s=&tcp_slots[l->slot];
 if(s->pcb||s->state!=CP_TCP_LISTENING){tcp_abort(pcb);return ERR_ABRT;}
 s->pcb=pcb;s->read=s->write=0;s->error=0;s->state=CP_TCP_CONNECTED;tcp_arg(pcb,s);tcp_recv(pcb,tcp_receive);tcp_err(pcb,tcp_error);tcp_backlog_accepted(pcb);return ERR_OK;
}
uint32_t cp_ip6_tcp_listen(uint32_t listener,uint16_t port,uint32_t slot){IPV6_LISTENER*l;IPV6_TCP*s;struct tcp_pcb*pcb,*bound;ip_addr_t local;err_t e;
 if(!active||listener>=IP6_LISTEN_SLOTS||slot>=IP6_TCP_SLOTS||!port)return CP_IP6_INVALID;
 if(!ip6_addr_ispreferred(netif_ip6_addr_state(&nic,0)))return CP_IP6_WAIT;l=&listeners[listener];s=&tcp_slots[slot];if(l->pcb||s->pcb||s->state!=CP_TCP_UNUSED||tcp_idle_state(slot)!=CP_TCP_UNUSED)return CP_IP6_INVALID;
 pcb=tcp_new_ip_type(IPADDR_TYPE_V6);if(!pcb)return CP_IP6_WAIT;address(&local,(const uint8_t*)netif_ip6_addr(&nic,0)->addr);tcp_bind_netif(pcb,&nic);e=tcp_bind(pcb,&local,port);
 if(e){tcp_abort(pcb);return result(e);}bound=tcp_listen_with_backlog_and_err(pcb,1,&e);if(!bound){tcp_abort(pcb);return result(e);}
 l->pcb=bound;l->slot=slot;s->state=CP_TCP_LISTENING;s->error=0;s->read=s->write=0;tcp_arg(bound,l);tcp_accept(bound,tcp_accept_connection);return CP_IP6_OK;
}
uint32_t cp_ip6_tcp_unlisten(uint32_t listener){IPV6_LISTENER*l;err_t e;uint32_t slot;if(listener>=IP6_LISTEN_SLOTS)return CP_IP6_INVALID;l=&listeners[listener];if(!l->pcb)return CP_IP6_OK;
 slot=l->slot;e=tcp_close(l->pcb);if(e)return result(e);l->pcb=0;l->slot=0;if(tcp_slots[slot].state==CP_TCP_LISTENING)tcp_slots[slot].state=CP_TCP_UNUSED;return CP_IP6_OK;
}
uint32_t cp_ip6_tcp_peer(uint32_t slot,uint8_t*peer,uint16_t*port){IPV6_TCP*s;if(!active||slot>=IP6_TCP_SLOTS||!peer||!port)return CP_IP6_INVALID;s=&tcp_slots[slot];if(!s->pcb||(s->state!=CP_TCP_CONNECTED&&s->state!=CP_TCP_EOF))return CP_IP6_WAIT;memcpy(peer,ip_2_ip6(&s->pcb->remote_ip)->addr,16);*port=s->pcb->remote_port;return CP_IP6_OK;}
uint32_t cp_ip6_tcp_connect(uint32_t slot,const uint8_t*peer,uint16_t port){IPV6_TCP*s;ip_addr_t dest;err_t e;
 if(!active||slot>=IP6_TCP_SLOTS||!peer||!port)return CP_IP6_INVALID;s=&tcp_slots[slot];if(s->pcb||s->state!=CP_TCP_UNUSED)return CP_IP6_INVALID;
 s->pcb=tcp_new_ip_type(IPADDR_TYPE_V6);if(!s->pcb)return CP_IP6_WAIT;s->read=s->write=0;s->error=0;s->state=CP_TCP_CONNECTING;
 tcp_arg(s->pcb,s);tcp_recv(s->pcb,tcp_receive);tcp_err(s->pcb,tcp_error);address(&dest,peer);e=tcp_connect(s->pcb,&dest,port,connected);
 if(e){tcp_arg(s->pcb,0);tcp_err(s->pcb,0);tcp_abort(s->pcb);s->pcb=0;s->state=CP_TCP_UNUSED;}return result(e);
}
uint32_t cp_ip6_tcp_state(uint32_t slot,int32_t*error){if(slot>=IP6_TCP_SLOTS||!error)return CP_TCP_FAILED;*error=tcp_slots[slot].error;return tcp_slots[slot].state;}
uint32_t cp_ip6_tcp_write(uint32_t slot,const uint8_t*data,uint32_t n,uint32_t*written){IPV6_TCP*s;err_t e;uint32_t amount;
 if(!written)return CP_IP6_INVALID;*written=0;if(!active||slot>=IP6_TCP_SLOTS||(!data&&n))return CP_IP6_INVALID;s=&tcp_slots[slot];
 if(!s->pcb||(s->state!=CP_TCP_CONNECTED&&s->state!=CP_TCP_EOF))return CP_IP6_WAIT;amount=n<tcp_sndbuf(s->pcb)?n:tcp_sndbuf(s->pcb);if(amount>65535)amount=65535;if(!amount)return n?CP_IP6_WAIT:CP_IP6_OK;
 e=tcp_write(s->pcb,data,(u16_t)amount,TCP_WRITE_FLAG_COPY);if(e)return result(e);*written=amount;tcp_output(s->pcb);return CP_IP6_OK;
}
uint32_t cp_ip6_tcp_read(uint32_t slot,uint8_t*out,uint32_t cap,uint32_t*read){IPV6_TCP*s;uint32_t n,i;if(!read)return CP_IP6_INVALID;*read=0;
 if(!active||slot>=IP6_TCP_SLOTS||!out)return CP_IP6_INVALID;s=&tcp_slots[slot];n=s->write-s->read;if(n>cap)n=cap;if(n>65535)n=65535;if(!n)return CP_IP6_WAIT;
 for(i=0;i<n;i++)out[i]=s->data[(s->read+i)%IP6_RX];s->read+=n;*read=n;if(s->pcb)tcp_recved(s->pcb,(u16_t)n);return CP_IP6_OK;
}
uint32_t cp_ip6_tcp_close(uint32_t slot){IPV6_TCP*s;err_t e;if(slot>=IP6_TCP_SLOTS)return CP_IP6_INVALID;s=&tcp_slots[slot];if(!s->pcb){s->state=tcp_idle_state(slot);s->read=s->write=0;return CP_IP6_OK;}
 tcp_arg(s->pcb,0);tcp_recv(s->pcb,0);tcp_err(s->pcb,0);e=tcp_close(s->pcb);
 if(e){tcp_arg(s->pcb,s);tcp_recv(s->pcb,tcp_receive);tcp_err(s->pcb,tcp_error);return result(e);}s->pcb=0;s->state=tcp_idle_state(slot);s->read=s->write=0;return CP_IP6_OK;}
void cp_ip6_tcp_abort(uint32_t slot){IPV6_TCP*s;if(slot>=IP6_TCP_SLOTS)return;s=&tcp_slots[slot];if(s->pcb){tcp_arg(s->pcb,0);tcp_err(s->pcb,0);tcp_abort(s->pcb);s->pcb=0;}s->state=tcp_idle_state(slot);s->read=s->write=0;}
void cp_ip6_stop(void){uint32_t i;if(!active)return;for(i=0;i<IP6_LISTEN_SLOTS;i++)cp_ip6_tcp_unlisten(i);for(i=0;i<IP6_TCP_SLOTS;i++)cp_ip6_tcp_abort(i);
 for(i=0;i<IP6_UDP_SLOTS;i++){if(udp_slots[i].pcb)udp_remove(udp_slots[i].pcb);memset(&udp_slots[i],0,sizeof udp_slots[i]);}
 netif_set_down(&nic);netif_set_link_down(&nic);netif_remove(&nic);active=0;out_read=out_write=0;
}
