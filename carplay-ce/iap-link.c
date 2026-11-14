/* SPDX-FileCopyrightText: 2025-2026 Lasse Heitgres
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)
 * Bounded CE port of native/crates/iap2-link/src/lib.rs. See LICENSE/NOTICE. */
#include "iap-link.h"
#define IAP_MAGIC 0x32415049u
#define SYN 0x80u
#define ACK 0x40u
#define EAK 0x20u
#define RST 0x10u
enum{T_DETECT,T_NEGOTIATE,T_SEND_ACK,T_EXPECT_ACK};
static const uint8_t marker[6]={0xff,0x55,2,0,0xee,0x10};
static void copy(void*d,const void*s,uint32_t n){uint32_t i;for(i=0;i<n;i++)((uint8_t*)d)[i]=((const uint8_t*)s)[i];}
static void zero(void*d,uint32_t n){uint32_t i;for(i=0;i<n;i++)((uint8_t*)d)[i]=0;}
static uint32_t be16(const uint8_t*p){return (uint32_t)p[0]<<8|p[1];}
static void put16(uint8_t*p,uint32_t n){p[0]=(uint8_t)(n>>8);p[1]=(uint8_t)n;}
static uint8_t checksum(const uint8_t*p,uint32_t n){uint32_t sum=0;while(n--)sum+=*p++;return (uint8_t)(0u-sum);}
static uint32_t distance(uint32_t a,uint32_t b){return (a-b)&255;}
static int due(uint32_t now,uint32_t when){return (int32_t)(now-when)>=0;}
static uint32_t room(const CP_IAP_LINK*c){return CP_IAP_OUT-(c->out_write-c->out_read);}
static uint32_t valid(CP_IAP_LINK*c,uint32_t epoch){return !c||c->magic!=IAP_MAGIC?CP_IAP_INVALID:c->epoch!=epoch?CP_IAP_STALE:c->state==CP_IAP_STOPPED?CP_IAP_DEAD:CP_IAP_OK;}
static void stop(CP_IAP_LINK*c,uint32_t reason){uint32_t i;c->state=CP_IAP_STOPPED;c->reason=reason;for(i=0;i<4;i++)c->timer_on[i]=0;
 c->out_read=c->out_write;c->event_read=c->event_write;c->rx_count=0;}
static void arm(CP_IAP_LINK*c,uint32_t timer,uint32_t delay){c->timer_on[timer]=1;c->deadline[timer]=c->now+delay;}
static void raw(CP_IAP_LINK*c,const uint8_t*p,uint32_t n){CP_IAP_OUTPUT*out=&c->output[c->out_write%CP_IAP_OUT];out->bytes=n;copy(out->data,p,n);c->out_write++;}
static void packet(CP_IAP_LINK*c,uint32_t flags,uint32_t sequence,uint32_t session,const uint8_t*data,uint32_t n,int payload){
 CP_IAP_OUTPUT*out=&c->output[c->out_write%CP_IAP_OUT];uint8_t*p=out->data;uint32_t size=payload?n+10:9;
 p[0]=0xff;p[1]=0x5a;put16(p+2,size);p[4]=(uint8_t)flags;p[5]=(uint8_t)sequence;p[6]=(uint8_t)c->received;p[7]=(uint8_t)session;p[8]=checksum(p,8);
 if(payload){copy(p+9,data,n);p[9+n]=checksum(data,n);}out->bytes=size;c->out_write++;c->cumulative=0;
}
static void send_ack(CP_IAP_LINK*c){packet(c,ACK,c->sent,0,0,0,0);c->last_ack=c->received;c->have_ack=1;c->timer_on[T_SEND_ACK]=0;}
static void send_syn(CP_IAP_LINK*c){uint8_t p[19]={1,0,0,0,0,0,0,0,0,0,10,0,1,11,2,1,12,1,2};
 p[1]=(uint8_t)c->config.window;put16(p+2,c->config.wire);put16(p+4,c->config.retransmit_ms);put16(p+6,c->config.ack_ms);
 p[8]=(uint8_t)c->config.retries;p[9]=(uint8_t)c->config.max_ack;p[12]=(uint8_t)c->config.control_version;
 packet(c,SYN,c->sent,0,p,sizeof p,1);
}
static void negotiate(CP_IAP_LINK*c){c->state=CP_IAP_NEGOTIATE;c->timer_on[T_DETECT]=0;send_syn(c);arm(c,T_NEGOTIATE,500);}
void cp_iap_defaults(CP_IAP_CONFIG*p){if(!p)return;p->window=8;p->wire=CP_IAP_WIRE;p->retransmit_ms=4000;p->ack_ms=500;p->retries=4;p->max_ack=3;p->sequence=99;p->control_version=1;}
uint32_t cp_iap_init(CP_IAP_LINK*c,const CP_IAP_CONFIG*p,uint32_t epoch){
 CP_IAP_CONFIG cfg;
 if(!c||!p||!epoch||p->window<1||p->window>CP_IAP_WINDOW||p->wire<64||p->wire>CP_IAP_WIRE||p->retransmit_ms>65535||p->ack_ms>65535||p->retries>255||p->max_ack>255||p->sequence>255||p->control_version!=1||(!p->retransmit_ms&&p->retries))return CP_IAP_INVALID;
 if(c->magic==IAP_MAGIC&&c->state!=CP_IAP_IDLE&&c->state!=CP_IAP_STOPPED)return CP_IAP_WAIT;
 cfg=*p;zero(c,sizeof(*c));c->magic=IAP_MAGIC;c->epoch=epoch;c->config=cfg;c->state=CP_IAP_IDLE;c->sent=c->acked=cfg.sequence;return CP_IAP_OK;
}
uint32_t cp_iap_start(CP_IAP_LINK*c,uint32_t epoch,int initiate,uint32_t now){uint32_t r=valid(c,epoch);if(r)return r;if(c->state!=CP_IAP_IDLE)return CP_IAP_INVALID;
 c->now=now;c->state=CP_IAP_DETECT;raw(c,marker,6);arm(c,T_DETECT,1000);
 if(initiate){c->rx_mode=1;negotiate(c);}return CP_IAP_OK;
}
static int lsp(const uint8_t*p,uint32_t n,CP_IAP_LSP*out){uint32_t i,j;if(n<13||n>10+CP_IAP_SESSIONS*3||(n-10)%3||p[0]!=1||!p[1]||be16(p+2)<29||(!be16(p+4)&&p[8]))return 0;
 zero(out,sizeof(*out));out->window=p[1];out->wire=be16(p+2);out->retransmit_ms=be16(p+4);out->ack_ms=be16(p+6);out->retries=p[8];out->max_ack=p[9];out->count=(n-10)/3;
 for(i=0;i<out->count;i++){if(!p[10+i*3])return 0;for(j=0;j<i;j++)if(p[10+j*3]==p[10+i*3])return 0;copy(out->sessions[i],p+10+i*3,3);}return 1;
}
static uint32_t window(CP_IAP_LINK*c){return c->peer.window<c->config.window?c->peer.window:c->config.window;}
static void rearm(CP_IAP_LINK*c){uint32_t i;c->timer_on[T_EXPECT_ACK]=0;
 for(i=0;i<c->tx_count;i++){CP_IAP_PACKET*p=&c->tx[(c->tx_head+i)%CP_IAP_WINDOW];
  if(!c->timer_on[T_EXPECT_ACK]||(int32_t)(p->deadline-c->deadline[T_EXPECT_ACK])<0){c->timer_on[T_EXPECT_ACK]=1;c->deadline[T_EXPECT_ACK]=p->deadline;}}
}
static void ack(CP_IAP_LINK*c,uint32_t number){uint32_t n;
 if(c->state==CP_IAP_NEGOTIATE){if(!c->have_syn||number!=c->sent){c->rejected_acks++;return;}c->state=CP_IAP_NORMAL;c->timer_on[T_NEGOTIATE]=0;c->acked=number;return;}
 if(c->state!=CP_IAP_NORMAL)return;n=distance(number,c->acked);if(n>c->tx_count){c->rejected_acks++;return;}
 c->tx_head=(c->tx_head+n)%CP_IAP_WINDOW;c->tx_count-=n;c->acked=number;rearm(c);
}
static void rx_progress(CP_IAP_LINK*c){uint32_t i,changed=0;if(c->state!=CP_IAP_NORMAL)return;
 while(c->event_write-c->event_read<CP_IAP_EVENTS){CP_IAP_PACKET*p=0;CP_IAP_EVENT*event;
  for(i=0;i<CP_IAP_WINDOW;i++)if(c->reorder[i].used&&distance(c->reorder[i].sequence,c->received)==1){p=&c->reorder[i];break;}if(!p)break;
  event=&c->events[c->event_write%CP_IAP_EVENTS];event->session=p->session;event->bytes=p->bytes;copy(event->data,p->data,p->bytes);c->event_write++;
  c->received=p->sequence;p->used=0;changed=1;
 }
 if(changed&&c->peer.max_ack){if(c->have_ack&&distance(c->received,c->last_ack)>=window(c))send_ack(c);else arm(c,T_SEND_ACK,c->peer.ack_ms);}
}
static void data(CP_IAP_LINK*c,uint32_t seq,uint32_t session,const uint8_t*p,uint32_t n){uint32_t d=distance(seq,c->received),i;CP_IAP_PACKET*slot=0;
 if(!d||d>window(c)){c->duplicates++;send_ack(c);return;}
 for(i=0;i<CP_IAP_WINDOW;i++){if(c->reorder[i].used&&c->reorder[i].sequence==seq){c->duplicates++;send_ack(c);return;}if(!c->reorder[i].used&&!slot)slot=&c->reorder[i];}
 if(!slot)return;slot->used=1;slot->sequence=seq;slot->session=session;slot->bytes=n;copy(slot->data,p,n);
 if(d>1){if(d>=window(c)){uint8_t missing[CP_IAP_WINDOW];for(i=0;i<d-1;i++)missing[i]=(uint8_t)(c->received+i+1);packet(c,EAK,c->sent,0,missing,d-1,1);c->timer_on[T_SEND_ACK]=0;}return;}
 rx_progress(c);
}
static void retransmit(CP_IAP_LINK*c,CP_IAP_PACKET*p){p->retries++;if(p->retries>=c->peer.retries){stop(c,CP_IAP_RETRIES);return;}
 packet(c,ACK,p->sequence,p->session,p->data,p->bytes,1);c->last_ack=c->received;c->have_ack=1;c->timer_on[T_SEND_ACK]=0;p->deadline=c->now+c->peer.retransmit_ms;c->retransmissions++;
}
static void process(CP_IAP_LINK*c){uint32_t flags=c->rx_control,n=c->rx_need>9?c->rx_need-10:0,i,j;const uint8_t*p=c->rx+9;CP_IAP_LSP peer;
 if(flags&RST){stop(c,CP_IAP_RESET);return;}
 if(flags&SYN){if(c->rx_need<=9||!lsp(p,n,&peer)){c->bad_frames++;return;}
  if(c->state==CP_IAP_NORMAL){const uint8_t*a=(const uint8_t*)&peer,*b=(const uint8_t*)&c->peer;for(i=0;i<sizeof peer&&a[i]==b[i];i++);
   if(i!=sizeof peer){c->bad_frames++;return;}c->duplicates++;send_ack(c);if(flags&ACK)ack(c,c->rx_ack);return;}
  if(c->state!=CP_IAP_NEGOTIATE)return;c->peer=peer;c->have_syn=1;c->received=c->rx_seq;send_ack(c);}
 if(flags&ACK){c->cumulative++;ack(c,c->rx_ack);}
 if(c->state!=CP_IAP_NORMAL)return;
 if(flags&EAK&&c->rx_need>9){for(i=0;i<c->tx_count;i++){CP_IAP_PACKET*t=&c->tx[(c->tx_head+i)%CP_IAP_WINDOW];for(j=0;j<n&&p[j]!=t->sequence;j++);
   if(j<n){retransmit(c,t);if(c->state==CP_IAP_STOPPED)return;}}rearm(c);}
 if((flags&~ACK)==0&&c->rx_need>9)data(c,c->rx_seq,c->rx_session,p,n);
 if(c->peer.max_ack&&c->cumulative>=c->peer.max_ack)send_ack(c);
}
uint32_t cp_iap_feed(CP_IAP_LINK*c,uint32_t epoch,const uint8_t*bytes,uint32_t n,uint32_t now,uint32_t*consumed){uint32_t r,i=0,need,flags;
 if(!consumed)return CP_IAP_INVALID;*consumed=0;r=valid(c,epoch);if(r)return r;if((!bytes&&n)||c->state==CP_IAP_IDLE)return CP_IAP_INVALID;c->now=now;
 for(;;){
  if(c->rx_mode==0&&c->rx_count==6){uint32_t j;for(j=0;j<6&&c->rx[j]==marker[j];j++);if(j!=6){stop(c,CP_IAP_NO_SUPPORT);*consumed=i;return CP_IAP_DEAD;}
   if(!room(c)){*consumed=i;return CP_IAP_WAIT;}c->rx_count=0;c->rx_mode=1;negotiate(c);}
  if(c->rx_mode==1){
   while(c->rx_count>=2&&(c->rx[0]!=0xff||c->rx[1]!=0x5a)){uint32_t j;for(j=1;j<c->rx_count;j++)c->rx[j-1]=c->rx[j];c->rx_count--;}
   if(c->rx_count==9){need=be16(c->rx+2);flags=c->rx[4];
    if(checksum(c->rx,9)||need<9||need>c->config.wire||(flags&15)){uint32_t j;c->bad_frames++;for(j=1;j<9;j++)c->rx[j-1]=c->rx[j];c->rx_count=8;continue;}
    c->rx_need=need;c->rx_control=flags;c->rx_seq=c->rx[5];c->rx_ack=c->rx[6];c->rx_session=c->rx[7];c->rx_mode=2;
   }
  }
  if(c->rx_mode==2&&c->rx_count==c->rx_need){
   if(c->rx_need>9&&checksum(c->rx+9,c->rx_need-9)){c->bad_frames++;c->rx_count=0;c->rx_mode=1;continue;}
   need=(c->rx_control&RST)?0:((c->rx_control&EAK)?c->tx_count+2:2);
   if(room(c)<need){*consumed=i;return CP_IAP_WAIT;}
   process(c);c->rx_count=0;c->rx_mode=1;if(c->state==CP_IAP_STOPPED){*consumed=i;return CP_IAP_DEAD;}continue;
  }
  if(i==n)break;if(c->rx_count>=c->config.wire){*consumed=i;return CP_IAP_LIMIT;}
  c->rx[c->rx_count++]=bytes[i++];c->last_byte=now;
 }
 *consumed=i;return CP_IAP_OK;
}
uint32_t cp_iap_tick(CP_IAP_LINK*c,uint32_t epoch,uint32_t now){uint32_t r=valid(c,epoch),i;if(r)return r;c->now=now;
 if(c->rx_count&&now-c->last_byte>8000){c->rx_count=0;c->rx_mode=c->state==CP_IAP_DETECT?0:1;c->bad_frames++;}
 if(c->state==CP_IAP_NORMAL){if(room(c)<2)return CP_IAP_WAIT;rx_progress(c);}
 if(c->timer_on[T_DETECT]&&due(now,c->deadline[T_DETECT])){if(!room(c))return CP_IAP_WAIT;raw(c,marker,6);arm(c,T_DETECT,1000);}
 if(c->timer_on[T_NEGOTIATE]&&due(now,c->deadline[T_NEGOTIATE])){if(!room(c))return CP_IAP_WAIT;send_syn(c);arm(c,T_NEGOTIATE,500);}
 if(c->timer_on[T_SEND_ACK]&&due(now,c->deadline[T_SEND_ACK])){if(!room(c))return CP_IAP_WAIT;send_ack(c);}
 for(i=0;i<c->tx_count;i++){CP_IAP_PACKET*p=&c->tx[(c->tx_head+i)%CP_IAP_WINDOW];if(due(now,p->deadline)){if(!room(c))return CP_IAP_WAIT;retransmit(c,p);if(c->state==CP_IAP_STOPPED)return CP_IAP_DEAD;}}
 rearm(c);return CP_IAP_OK;
}
uint32_t cp_iap_writable(const CP_IAP_LINK*c){uint32_t w;if(!c||c->magic!=IAP_MAGIC||c->state!=CP_IAP_NORMAL)return 0;w=c->peer.window<c->config.window?c->peer.window:c->config.window;return c->tx_count<w&&room(c)>0;}
uint32_t cp_iap_send(CP_IAP_LINK*c,uint32_t epoch,uint8_t session,const uint8_t*data,uint32_t n,uint32_t now){uint32_t r=valid(c,epoch),limit;CP_IAP_PACKET*p;if(r)return r;
 if(!session||(!data&&n))return CP_IAP_INVALID;if(c->state!=CP_IAP_NORMAL)return CP_IAP_WAIT;limit=c->peer.wire<c->config.wire?c->peer.wire:c->config.wire;
 if(n>CP_IAP_DATA||n+10>limit)return CP_IAP_LIMIT;if(!cp_iap_writable(c))return CP_IAP_WAIT;
 c->now=now;c->sent=(c->sent+1)&255;packet(c,ACK,c->sent,session,data,n,1);c->last_ack=c->received;c->have_ack=1;c->timer_on[T_SEND_ACK]=0;
 if(c->peer.retries){p=&c->tx[(c->tx_head+c->tx_count)%CP_IAP_WINDOW];p->sequence=c->sent;p->session=session;p->bytes=n;p->retries=0;p->deadline=now+c->peer.retransmit_ms;copy(p->data,data,n);c->tx_count++;rearm(c);}else c->acked=c->sent;
 return CP_IAP_OK;
}
uint32_t cp_iap_output(CP_IAP_LINK*c,uint8_t*out,uint32_t cap,uint32_t*n){CP_IAP_OUTPUT*p;if(!n)return CP_IAP_INVALID;*n=0;if(!c||c->magic!=IAP_MAGIC||!out)return CP_IAP_INVALID;
 if(c->out_read==c->out_write)return CP_IAP_WAIT;p=&c->output[c->out_read%CP_IAP_OUT];if(cap<p->bytes)return CP_IAP_LIMIT;copy(out,p->data,p->bytes);*n=p->bytes;c->out_read++;return CP_IAP_OK;}
uint32_t cp_iap_event(CP_IAP_LINK*c,uint8_t*session,uint8_t*out,uint32_t cap,uint32_t*n){CP_IAP_EVENT*p;if(!n)return CP_IAP_INVALID;*n=0;if(!c||c->magic!=IAP_MAGIC||!session||!out)return CP_IAP_INVALID;
 if(c->event_read==c->event_write)return CP_IAP_WAIT;p=&c->events[c->event_read%CP_IAP_EVENTS];if(cap<p->bytes)return CP_IAP_LIMIT;copy(out,p->data,p->bytes);*n=p->bytes;*session=(uint8_t)p->session;c->event_read++;return CP_IAP_OK;}
void cp_iap_eof(CP_IAP_LINK*c,uint32_t epoch){if(c&&c->magic==IAP_MAGIC&&c->epoch==epoch&&c->state!=CP_IAP_STOPPED)stop(c,CP_IAP_EOF);}
const char*cp_iap_legal_notice(void){return "Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)";}
