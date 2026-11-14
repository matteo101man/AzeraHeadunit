/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI) */
#include "csm-iap.h"
static void csi_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
static void csi_copy(void*d,const void*s,uint32_t n){uint8_t*a=d;const uint8_t*b=s;while(n--)*a++=*b++;}
void cp_csm_iap_stop(CP_CSM_IAP*c){if(!c)return;
 if(c->route&&c->route->epoch==c->epoch&&c->route->control==c->control)c->route->stop(c->route->context,c->epoch);
 if(c->control&&c->control->epoch==c->epoch)cp_control_stop(c->control);
 if(c->link&&c->link->epoch==c->epoch)cp_iap_eof(c->link,c->epoch);
 cp_csm_stop(&c->stream);c->link=0;c->control=0;c->active=0;c->have_input=c->have_message=c->input_size=c->input_offset=c->message_size=c->tx_size=c->tx_offset=c->tx_token=0;
 csi_zero(c->input,sizeof c->input);csi_zero(c->message,sizeof c->message);csi_zero(c->tx,sizeof c->tx);
 c->route=0;c->tx_owner=0;
}
static uint32_t csi_fail(CP_CSM_IAP*c,uint32_t r){cp_csm_iap_stop(c);c->error=r;return r;}
uint32_t cp_csm_iap_start(CP_CSM_IAP*c,CP_IAP_LINK*link,CP_CONTROL*control,uint32_t epoch){
 if(!c||!link||!control||!epoch||c->active||c->error||c->link||c->control||c->route||c->tx_owner||link->epoch!=epoch||control->epoch!=epoch||link->state!=CP_IAP_NORMAL||!control->active||control->auth==CP_CTRL_AUTH_FAILED)return CP_CSM_INVALID;
 c->epoch=epoch;c->link=link;c->control=control;c->active=1;cp_csm_stream_init(&c->stream,epoch);return 0;
}
uint32_t cp_csm_iap_bind(CP_CSM_IAP*c,const CP_CSM_ROUTE*r){if(!c||!r||!c->active||c->error||c->route||c->have_input||c->have_message||c->tx_token||c->stream.bytes||c->control_messages||c->input_fragments||c->other_events||c->sent_messages||r->control!=c->control||r->epoch!=c->epoch||!r->context||!r->check||!r->message||!r->output||!r->sent||!r->stop)return CP_CSM_INVALID;c->route=r;return 0;}
static uint32_t csi_output(CP_CSM_IAP*c,uint32_t now){uint32_t r,n,k,limit;
 if(!c->tx_token){c->tx_owner=0;r=cp_control_output(c->control,c->tx,sizeof c->tx,&c->tx_size,&c->tx_token);
  if(r==CP_CSM_WAIT&&c->route){r=c->route->output(c->route->context,c->tx,sizeof c->tx,&c->tx_size,&c->tx_token);if(!r)c->tx_owner=1;}
  if(r==CP_CSM_WAIT)return 0;if(r)return csi_fail(c,r);if(!c->tx_token||c->tx_size<6||c->tx_size>sizeof c->tx)return csi_fail(c,CP_CSM_INVALID);c->tx_offset=0;}
 limit=c->link->peer.wire<c->link->config.wire?c->link->peer.wire:c->link->config.wire;
 if(limit<=10||limit>CP_IAP_WIRE)return csi_fail(c,CP_CSM_LIMIT);limit-=10;
 for(k=0;k<4&&c->tx_offset<c->tx_size;k++){n=c->tx_size-c->tx_offset;if(n>limit)n=limit;
  r=cp_iap_send(c->link,c->epoch,10,c->tx+c->tx_offset,n,now);if(r==CP_IAP_WAIT)return CP_CSM_WAIT;if(r)return csi_fail(c,CP_CSM_DEAD);
  c->tx_offset+=n;c->sent_bytes+=n;c->sent_fragments++;
 }
 if(c->tx_offset<c->tx_size)return CP_CSM_WAIT;
 r=c->tx_owner?c->route->sent(c->route->context,c->epoch,c->tx_token):cp_control_sent(c->control,c->epoch,c->tx_token);if(r)return csi_fail(c,r);c->sent_messages++;c->tx_size=c->tx_offset=c->tx_token=c->tx_owner=0;csi_zero(c->tx,sizeof c->tx);return 0;
}
uint32_t cp_csm_iap_step(CP_CSM_IAP*c,uint32_t now){uint32_t r,k,n,used;uint8_t session;
 if(!c)return CP_CSM_INVALID;if(c->error)return c->error;if(!c->active||!c->link||!c->control)return CP_CSM_DEAD;
 if(c->link->epoch!=c->epoch||c->control->epoch!=c->epoch)return csi_fail(c,CP_CSM_STALE);
 if(c->link->state!=CP_IAP_NORMAL)return csi_fail(c,CP_CSM_DEAD);
 r=cp_control_tick(c->control,c->epoch,now);if(r)return csi_fail(c,r);r=cp_csm_tick(&c->stream,c->epoch,now);if(r)return csi_fail(c,r);
 if(c->route){if(c->route->epoch!=c->epoch||c->route->control!=c->control)return csi_fail(c,CP_CSM_STALE);r=c->route->check(c->route->context,c->epoch);if(r)return csi_fail(c,r);}
 r=csi_output(c,now);if(r!=CP_CSM_OK&&r!=CP_CSM_WAIT)return r;
 /* Even while output waits on the peer window, consume failure/ACK-related
  * control input; a retained complete message supplies its own backpressure. */
 for(k=0;k<4;k++){
  if(c->have_message){r=c->route?c->route->message(c->route->context,c->epoch,c->message,c->message_size,now):CP_CSM_ROUTE_PASS;
   if(r==CP_CSM_ROUTE_PASS)r=cp_control_message(c->control,c->epoch,c->message,c->message_size,now);if(r==CP_CSM_WAIT)return r;if(r)return csi_fail(c,r);
   if(c->control->auth==CP_CTRL_AUTH_FAILED)return csi_fail(c,CP_CSM_DEAD);c->control_messages++;c->control_bytes+=c->message_size;c->have_message=c->message_size=0;}
  if(c->stream.ready){r=cp_csm_take(&c->stream,c->message,sizeof c->message,&c->message_size);if(r)return csi_fail(c,r);c->have_message=1;continue;}
  if(c->have_input){
   if(c->input_session!=10)return CP_CSM_WAIT;
   used=0;r=cp_csm_feed(&c->stream,c->epoch,c->input+c->input_offset,c->input_size-c->input_offset,now,&used);c->input_offset+=used;
   if(c->input_offset==c->input_size)c->have_input=c->input_offset=c->input_size=0;
   if(r!=CP_CSM_OK&&r!=CP_CSM_WAIT)return csi_fail(c,r);continue;
  }
  r=cp_iap_event(c->link,&session,c->input,sizeof c->input,&n);if(r==CP_IAP_WAIT)return CP_CSM_WAIT;if(r)return csi_fail(c,CP_CSM_DEAD);
  c->have_input=1;c->input_size=n;c->input_offset=0;c->input_session=session;if(session==10)c->input_fragments++;else c->other_events++;
 }
 return 0;
}
uint32_t cp_csm_iap_other(CP_CSM_IAP*c,uint8_t*session,uint8_t*out,uint32_t cap,uint32_t*n){if(!c||!session||!out||!n)return CP_CSM_INVALID;*n=0;
 if(!c->active||!c->link||!c->control)return CP_CSM_DEAD;
 if(c->link->epoch!=c->epoch||c->control->epoch!=c->epoch)return csi_fail(c,CP_CSM_STALE);
 if(c->link->state!=CP_IAP_NORMAL||!c->control->active)return csi_fail(c,CP_CSM_DEAD);
 if(c->route){uint32_t r;if(c->route->epoch!=c->epoch||c->route->control!=c->control)return csi_fail(c,CP_CSM_STALE);r=c->route->check(c->route->context,c->epoch);if(r)return csi_fail(c,r);}
 if(!c->have_input||c->input_session==10)return CP_CSM_WAIT;if(cap<c->input_size)return CP_CSM_LIMIT;
 csi_copy(out,c->input,c->input_size);*n=c->input_size;*session=(uint8_t)c->input_session;c->have_input=c->input_offset=c->input_size=0;return 0;
}
