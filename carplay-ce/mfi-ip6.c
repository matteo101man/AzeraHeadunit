/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI) */
#include "mfi-ip6.h"
static uint32_t mi_valid(CP_MFI_IP6*c){return c&&c->lease&&c->generation&&*c->lease==c->generation;}
static uint32_t mi_result(uint32_t r){return r==CP_IP6_OK?CP_MFI_OK:r==CP_IP6_WAIT?CP_MFI_WAIT:CP_MFI_IO;}
static uint32_t mi_open(void*p){CP_MFI_IP6*c=p;int32_t error;uint32_t r;if(!mi_valid(c))return CP_MFI_STALE;if(c->owned||cp_ip6_tcp_state(c->slot,&error)!=CP_TCP_UNUSED)return CP_MFI_IO;r=cp_ip6_tcp_connect(c->slot,c->peer,c->port);if(!r)c->owned=1;return mi_result(r);}
static uint32_t mi_state(void*p){CP_MFI_IP6*c=p;int32_t error;uint32_t r;if(!mi_valid(c))return CP_MFI_STALE;if(!c->owned)return CP_MFI_IO;r=cp_ip6_tcp_state(c->slot,&error);return r==CP_TCP_CONNECTED?CP_MFI_OK:r==CP_TCP_CONNECTING?CP_MFI_WAIT:CP_MFI_IO;}
static uint32_t mi_write(void*p,const uint8_t*data,uint32_t n,uint32_t*sent){CP_MFI_IP6*c=p;*sent=0;if(!mi_valid(c))return CP_MFI_STALE;if(!c->owned)return CP_MFI_IO;return mi_result(cp_ip6_tcp_write(c->slot,data,n,sent));}
static uint32_t mi_read(void*p,uint8_t*out,uint32_t cap,uint32_t*n){CP_MFI_IP6*c=p;int32_t error;uint32_t r,state;*n=0;if(!mi_valid(c))return CP_MFI_STALE;if(!c->owned)return CP_MFI_IO;r=cp_ip6_tcp_read(c->slot,out,cap,n);if(r==CP_IP6_WAIT){state=cp_ip6_tcp_state(c->slot,&error);if(state==CP_TCP_EOF||state==CP_TCP_FAILED||state==CP_TCP_UNUSED)return CP_MFI_DEAD;}return mi_result(r);}
static void mi_close(void*p){CP_MFI_IP6*c=p;if(!c)return;if(c->owned&&mi_valid(c)){if(cp_ip6_tcp_close(c->slot))cp_ip6_tcp_abort(c->slot);}c->owned=0;}
uint32_t cp_mfi_ip6_transport(CP_MFI_IP6*c,uint32_t slot,const uint8_t peer[16],uint16_t port,const uint32_t*lease,CP_MFI_TRANSPORT*out){uint32_t i,any=0;if(!c||!peer||!port||!lease||!*lease||!out||slot>=4||c->owned||peer[0]==0xff)return CP_MFI_INVALID;for(i=0;i<16;i++)any|=peer[i];if(!any)return CP_MFI_INVALID;
 c->slot=slot;c->lease=lease;c->generation=*lease;c->port=port;for(i=0;i<16;i++)c->peer[i]=peer[i];*out=(CP_MFI_TRANSPORT){c,mi_open,mi_state,mi_write,mi_read,mi_close};return 0;
}
