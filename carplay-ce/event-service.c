/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI stack/events.rs by Lasse Heitgres; bounded serialized adaptation. */
#include "event-service.h"
static uint32_t svc_backend(const CP_EVENT_SERVICE*c){return c->event&&c->event->epoch==c->epoch&&c->event->generation==c->generation&&c->event->config.lease==c->lease;}
static uint32_t svc_current(const CP_EVENT_SERVICE*c){return c&&c->active&&svc_backend(c)&&c->lease&&*c->lease==c->generation&&c->event->active&&c->event->committed&&c->event->started&&c->event->control&&c->event->control->active&&c->event->control->epoch==c->epoch;}
void cp_event_service_stop(CP_EVENT_SERVICE*c){if(!c)return;if(svc_backend(c))cp_event_ip6_stop(c->event);cp_event_message_stop(&c->message);cp_crypto_wipe(&c->tx,sizeof c->tx);cp_crypto_wipe(&c->plist,sizeof c->plist);cp_crypto_wipe(c->pending,sizeof c->pending);cp_crypto_wipe(&c->config,sizeof c->config);c->event=0;c->lease=0;c->epoch=c->generation=c->active=c->inflight=c->tx_kind=c->tx_slot=c->tx_deadline=c->delivery_slot=c->delivery_token=c->plain_offset=0;}
static uint32_t svc_fail(CP_EVENT_SERVICE*c,uint32_t r){cp_event_service_stop(c);c->error=r;return r;}
static uint32_t svc_message_error(uint32_t r){return r==CP_MESSAGE_TIMEOUT?CP_EVENT_TIMEOUT:r==CP_MESSAGE_LIMIT?CP_EVENT_LIMIT:CP_EVENT_INVALID;}
static uint32_t svc_overlap(const void*a,uint32_t an,const void*b,uint32_t bn){return (uintptr_t)a<(uintptr_t)b+bn&&(uintptr_t)b<(uintptr_t)a+an;}
uint32_t cp_event_service_begin(CP_EVENT_SERVICE*c,CP_EVENT_IP6*event,const CP_EVENT_SERVICE_CONFIG*cfg){uint32_t r;if(!c||!event||!cfg||c->active||c->event||!event->active||!event->committed||!event->started||!event->control||!event->control->active||event->control->epoch!=event->epoch||!event->config.lease||*event->config.lease!=event->generation||!event->epoch)return CP_EVENT_INVALID;
 if(svc_overlap(c,sizeof(*c),event,sizeof(*event))||svc_overlap(c,sizeof(*c),cfg,sizeof(*cfg))||svc_overlap(c,sizeof(*c),event->config.lease,4))return CP_EVENT_INVALID;
 if(c->next_sequence==0xffffffffu)return CP_EVENT_LIMIT;c->event=event;c->lease=event->config.lease;c->epoch=event->epoch;c->generation=event->generation;c->config=*cfg;c->active=1;c->error=c->commands=c->committed=c->requests=c->responses=c->ignored=c->informational=c->handler_errors=0;
 r=cp_event_message_begin(&c->message,c->epoch);if(r)return svc_fail(c,svc_message_error(r));return 0;
}
static uint32_t svc_append(CP_RTSP_BUILD*b,const uint8_t*p,uint32_t n){uint32_t i;if(n>CP_RTSP_MAX-b->bytes)return CP_EVENT_LIMIT;for(i=0;i<n;i++)b->data[b->bytes+i]=p[i];b->bytes+=n;return 0;}
static void svc_text(CP_RTSP_BUILD*b,const char*s){uint32_t n=0;while(s[n])n++;svc_append(b,(const uint8_t*)s,n);}
static void svc_decimal(CP_RTSP_BUILD*b,uint32_t v){uint8_t digits[10];uint32_t n=0;do{digits[n++]=(uint8_t)('0'+v%10);v/=10;}while(v);while(n)svc_append(b,&digits[--n],1);}
uint32_t cp_event_service_command(CP_EVENT_SERVICE*c,const CP_BP_VALUE*body,uint32_t now,uint32_t*sequence){uint32_t r,i,seq;if(sequence)*sequence=0;if(!c||!body||!sequence||body->type!=CP_BP_DICT)return CP_EVENT_INVALID;if(!svc_current(c)){if(c->active)return svc_fail(c,CP_EVENT_STALE);return CP_EVENT_STALE;}if(c->tx.bytes||c->inflight==CP_EVENT_PENDING)return CP_EVENT_WAIT;if(c->next_sequence==0xffffffffu)return CP_EVENT_LIMIT;
 r=cp_bplist_encode(&c->plist,body);if(r){cp_crypto_wipe(&c->plist,sizeof c->plist);return r==CP_BP_LIMIT?CP_EVENT_LIMIT:CP_EVENT_INVALID;}if(c->plist.bytes>CP_EVENT_COMMAND_MAX){cp_crypto_wipe(&c->plist,sizeof c->plist);return CP_EVENT_LIMIT;}
 for(i=0;i<CP_EVENT_PENDING&&c->pending[i].phase;i++);if(i==CP_EVENT_PENDING){cp_crypto_wipe(&c->plist,sizeof c->plist);return CP_EVENT_INVALID;}seq=c->next_sequence+1;
 svc_text(&c->tx,"POST /command RTSP/1.0\r\nContent-Type: application/x-apple-binary-plist\r\nContent-Length: ");svc_decimal(&c->tx,c->plist.bytes);svc_text(&c->tx,"\r\nCSeq: ");svc_decimal(&c->tx,seq);svc_text(&c->tx,"\r\n\r\n");r=svc_append(&c->tx,c->plist.data,c->plist.bytes);cp_crypto_wipe(&c->plist,sizeof c->plist);if(r||c->tx.bytes>CP_CIPHER_TX_MAX){cp_crypto_wipe(&c->tx,sizeof c->tx);return CP_EVENT_LIMIT;}
 c->next_sequence=seq;c->pending[i]=(CP_EVENT_TRANSACTION){seq,1,now+10000};c->inflight++;c->commands++;c->tx_kind=1;c->tx_slot=i;c->tx_deadline=now+10000;*sequence=seq;return 0;
}
uint32_t cp_event_service_hid(CP_EVENT_SERVICE*c,uint32_t uuid,const uint8_t*report,uint32_t n,uint32_t now,uint32_t*sequence){uint8_t hex[8],reverse[8];uint32_t i,count=0;CP_BP_ENTRY fields[3];CP_BP_VALUE root;if(sequence)*sequence=0;if(!report||!n||n>CP_EVENT_HID_MAX)return CP_EVENT_INVALID;
 do{uint32_t digit=uuid&15;reverse[count++]=(uint8_t)(digit<10?'0'+digit:'a'+digit-10);uuid>>=4;}while(uuid);for(i=0;i<count;i++)hex[i]=reverse[count-i-1];
 fields[0]=(CP_BP_ENTRY){(const uint8_t*)"type",4,{CP_BP_STRING,13,0,"hidSendReport"}};fields[1]=(CP_BP_ENTRY){(const uint8_t*)"uuid",4,{CP_BP_STRING,count,0,hex}};fields[2]=(CP_BP_ENTRY){(const uint8_t*)"hidReport",9,{CP_BP_DATA,n,0,report}};root=(CP_BP_VALUE){CP_BP_DICT,3,0,fields};return cp_event_service_command(c,&root,now,sequence);
}
uint32_t cp_event_service_night(CP_EVENT_SERVICE*c,uint32_t night,uint32_t now,uint32_t*sequence){CP_BP_ENTRY fields[2],param;CP_BP_VALUE root;if(sequence)*sequence=0;if(night>1)return CP_EVENT_INVALID;param=(CP_BP_ENTRY){(const uint8_t*)"nightMode",9,{CP_BP_BOOL,0,night,0}};fields[0]=(CP_BP_ENTRY){(const uint8_t*)"type",4,{CP_BP_STRING,12,0,"setNightMode"}};fields[1]=(CP_BP_ENTRY){(const uint8_t*)"params",6,{CP_BP_DICT,1,0,&param}};root=(CP_BP_VALUE){CP_BP_DICT,2,0,fields};return cp_event_service_command(c,&root,now,sequence);}
static uint32_t svc_sequence(const uint8_t*p,CP_RTSP_SPAN span,uint32_t*out){uint32_t i,v=0,d;if(!span.bytes)return 0;for(i=0;i<span.bytes;i++){d=p[span.offset+i]-'0';if(d>9||v>(0xffffffffu-d)/10)return 0;v=v*10+d;}*out=v;return 1;}
static uint32_t svc_delivery(CP_EVENT_SERVICE*c,uint32_t now){CP_EVENT_TRANSACTION*t;if(!c->delivery_slot)return 0;t=&c->pending[c->delivery_slot-1];if(c->event->cipher.tx_token==c->delivery_token&&c->event->cipher.tx_bytes)return 0;if(c->event->cipher.tx_bytes||c->event->cipher.tx_token)return CP_EVENT_INVALID;t->phase=3;t->deadline=now+8000;c->committed++;c->delivery_slot=c->delivery_token=0;return 0;}
static uint32_t svc_transmit(CP_EVENT_SERVICE*c,uint32_t now){uint32_t r;if(!c->tx.bytes)return 0;if((int32_t)(now-c->tx_deadline)>=0)return CP_EVENT_TIMEOUT;r=cp_event_ip6_send(c->event,c->tx.data,c->tx.bytes,now);if(r==CP_EVENT_WAIT)return r;if(r)return r;
 if(c->tx_kind==1){if(c->delivery_slot)return CP_EVENT_INVALID;c->pending[c->tx_slot].phase=2;c->delivery_slot=c->tx_slot+1;c->delivery_token=c->event->cipher.tx_token;}cp_crypto_wipe(&c->tx,sizeof c->tx);c->tx_kind=c->tx_slot=c->tx_deadline=0;return 0;
}
static uint32_t svc_dispatch(CP_EVENT_SERVICE*c,uint32_t now){CP_EVENT_MESSAGE_VIEW v;const uint8_t*p;uint32_t token,r,status,seq,i;r=cp_event_message_view(&c->message,c->epoch,&p,&v,&token,now);if(r)return r==CP_MESSAGE_WAIT?CP_EVENT_WAIT:svc_message_error(r);
 if(v.kind==CP_MESSAGE_RESPONSE){if(!svc_sequence(p,v.cseq,&seq)){c->ignored++;}else{for(i=0;i<CP_EVENT_PENDING;i++)if(c->pending[i].phase==3&&c->pending[i].sequence==seq)break;if(i==CP_EVENT_PENDING)c->ignored++;else if(v.status<200)c->informational++;else{cp_crypto_wipe(&c->pending[i],sizeof c->pending[i]);c->inflight--;c->responses++;if(c->config.response)c->config.response(c->config.user,c->epoch,seq,v.status,p,&v);}}
 }else{if(c->tx.bytes)return CP_EVENT_WAIT;status=c->config.request?c->config.request(c->config.user,c->epoch,p,&v):404;if(!svc_current(c))return CP_EVENT_STALE;if(status!=200&&status!=400&&status!=404&&status!=470&&status!=500){status=500;c->handler_errors++;}
  r=cp_rtsp_response(&c->tx,p,v.bytes,status,0,0,0,0);if(r)return CP_EVENT_INVALID;c->tx_kind=2;c->tx_deadline=now+10000;c->requests++;
 }if(!svc_current(c))return CP_EVENT_STALE;r=cp_event_message_consume(&c->message,c->epoch,token,now);return r?svc_message_error(r):0;
}
uint32_t cp_event_service_step(CP_EVENT_SERVICE*c,uint32_t now){uint32_t r,i,pass,n,token,used;const uint8_t*p;if(!c||!c->active)return c&&c->error?c->error:CP_EVENT_CLOSED;if(!svc_current(c))return svc_fail(c,CP_EVENT_STALE);
 for(i=0;i<CP_EVENT_PENDING;i++)if(c->pending[i].phase&&(int32_t)(now-c->pending[i].deadline)>=0)return svc_fail(c,CP_EVENT_TIMEOUT);
 r=cp_event_message_tick(&c->message,c->epoch,now);if(r)return svc_fail(c,svc_message_error(r));
 for(pass=0;pass<4;pass++){
  r=svc_delivery(c,now);if(r)return svc_fail(c,r);r=svc_transmit(c,now);if(r!=CP_EVENT_OK&&r!=CP_EVENT_WAIT)return svc_fail(c,r);
  if(c->message.ready){r=svc_dispatch(c,now);if(r!=CP_EVENT_OK&&r!=CP_EVENT_WAIT)return svc_fail(c,r);if(!r)continue;}
  r=cp_event_ip6_step(c->event,now);if(r!=CP_EVENT_OK&&r!=CP_EVENT_WAIT){if(r==CP_EVENT_CLOSED&&c->message.bytes)return svc_fail(c,CP_EVENT_INVALID);return svc_fail(c,r);}
  r=svc_delivery(c,now);if(r)return svc_fail(c,r);if(c->message.ready)continue;
  r=cp_event_ip6_plain(c->event,&p,&n,&token,now);if(r==CP_EVENT_WAIT)return CP_EVENT_WAIT;if(r)return svc_fail(c,r);if(c->plain_offset>n)return svc_fail(c,CP_EVENT_INVALID);
  r=cp_event_message_feed(&c->message,c->epoch,p+c->plain_offset,n-c->plain_offset,&used,now);c->plain_offset+=used;if(r!=CP_MESSAGE_OK&&r!=CP_MESSAGE_WAIT)return svc_fail(c,svc_message_error(r));
  if(c->plain_offset==n){r=cp_event_ip6_consume(c->event,token,now);if(r)return svc_fail(c,r);c->plain_offset=0;}
 }return CP_EVENT_WAIT;
}
