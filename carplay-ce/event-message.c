/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "event-message.h"
static void msg_zero(void*p,uint32_t n){volatile uint8_t*b=p;while(n--)*b++=0;}
static void msg_copy(void*d,const void*s,uint32_t n){uint8_t*a=d;const uint8_t*b=s;while(n--)*a++=*b++;}
void cp_event_message_stop(CP_EVENT_MESSAGE*c){uint32_t next;if(!c)return;next=c->next_token;msg_zero(c,sizeof(*c));c->next_token=next;}
static uint32_t msg_fail(CP_EVENT_MESSAGE*c,uint32_t r){cp_event_message_stop(c);c->error=r;return r;}
uint32_t cp_event_message_begin(CP_EVENT_MESSAGE*c,uint32_t epoch){if(!c||!epoch||c->active)return CP_MESSAGE_INVALID;cp_event_message_stop(c);if(c->next_token==0xffffffffu)return msg_fail(c,CP_MESSAGE_LIMIT);c->epoch=epoch;c->active=1;return 0;}
uint32_t cp_event_message_tick(CP_EVENT_MESSAGE*c,uint32_t epoch,uint32_t now){if(!c||!epoch)return CP_MESSAGE_INVALID;if(!c->active)return c->error?c->error:CP_MESSAGE_CLOSED;if(c->epoch!=epoch)return CP_MESSAGE_STALE;if(c->ready){if((int32_t)(now-c->deadline)>=0)return msg_fail(c,CP_MESSAGE_TIMEOUT);}else if(c->bytes&&now-c->last_byte>=8000)return msg_fail(c,CP_MESSAGE_TIMEOUT);return 0;}
static uint32_t msg_protocol(const uint8_t*p){static const char*names[]={"RTSP/1.0","HTTP/1.0","HTTP/1.1"};uint32_t i,j;for(i=0;i<3;i++){for(j=0;j<8&&p[j]==(uint8_t)names[i][j];j++);if(j==8)return 1;}return 0;}
static uint32_t msg_header(CP_EVENT_MESSAGE*c){CP_RTSP_VIEW v;uint32_t line=0,status=0,i,response=0,r;
 while(line+1<c->bytes&&!(c->data[line]==13&&c->data[line+1]==10))line++;
 if(line>=8&&msg_protocol(c->data)){
  response=1;if(line>CP_MESSAGE_LINE_MAX)return CP_MESSAGE_LIMIT;if(line<12||c->data[8]!=' '||c->data[9]<'1'||c->data[9]>'5'||c->data[10]<'0'||c->data[10]>'9'||c->data[11]<'0'||c->data[11]>'9'||(line>12&&c->data[12]!=' '))return CP_MESSAGE_INVALID;
  for(i=13;i<line;i++)if(c->data[i]<32||c->data[i]>126)return CP_MESSAGE_INVALID;status=(c->data[9]-'0')*100+(c->data[10]-'0')*10+c->data[11]-'0';msg_copy(c->line,c->data,line);
  /* Reuse the strict common-header parser without publishing a normalized
   * status line. This owned buffer is private during the synchronous parse. */
  c->data[0]='R';c->data[1]=' ';for(i=2;i<line-9;i++)c->data[i]='x';c->data[line-9]=' ';for(i=0;i<8;i++)c->data[line-8+i]=c->line[i];
 }
 r=cp_rtsp_parse(c->data,c->bytes,&v);if(response){msg_copy(c->data,c->line,line);msg_zero(c->line,sizeof c->line);}
 if(r!=CP_RTSP_OK&&r!=CP_RTSP_WAIT)return r==CP_RTSP_LIMIT?CP_MESSAGE_LIMIT:CP_MESSAGE_INVALID;if(!v.header_bytes)return CP_MESSAGE_INVALID;
 c->view.kind=response?CP_MESSAGE_RESPONSE:CP_MESSAGE_REQUEST;c->view.status=status;c->view.bytes=v.bytes;c->view.cseq=v.cseq;c->view.body=v.body;c->view.content_type=v.content_type;if(!response)c->view.request=v;c->need=v.bytes;return 0;
}
static uint32_t msg_ready(CP_EVENT_MESSAGE*c,uint32_t now){if(c->next_token==0xffffffffu)return msg_fail(c,CP_MESSAGE_LIMIT);c->ready=1;c->token=++c->next_token;c->deadline=now+10000;return 0;}
uint32_t cp_event_message_feed(CP_EVENT_MESSAGE*c,uint32_t epoch,const uint8_t*p,uint32_t n,uint32_t*used,uint32_t now){uint32_t r,k;if(used)*used=0;if(!c||!used||(!p&&n))return CP_MESSAGE_INVALID;r=cp_event_message_tick(c,epoch,now);if(r)return r;if(c->ready)return CP_MESSAGE_WAIT;
 while(*used<n){if(c->need){k=c->need-c->bytes;if(k>n-*used)k=n-*used;msg_copy(c->data+c->bytes,p+*used,k);c->bytes+=k;*used+=k;c->last_byte=now;if(c->bytes==c->need)return msg_ready(c,now);}
  else{if(c->bytes==CP_RTSP_HEADER_MAX)return msg_fail(c,CP_MESSAGE_LIMIT);c->data[c->bytes++]=p[(*used)++];c->last_byte=now;if(c->bytes>=4&&c->data[c->bytes-4]==13&&c->data[c->bytes-3]==10&&c->data[c->bytes-2]==13&&c->data[c->bytes-1]==10){r=msg_header(c);if(r)return msg_fail(c,r);if(c->bytes==c->need)return msg_ready(c,now);}}
 }if(!c->need&&c->bytes==CP_RTSP_HEADER_MAX)return msg_fail(c,CP_MESSAGE_LIMIT);return CP_MESSAGE_WAIT;
}
uint32_t cp_event_message_view(CP_EVENT_MESSAGE*c,uint32_t epoch,const uint8_t**p,CP_EVENT_MESSAGE_VIEW*v,uint32_t*t,uint32_t now){uint32_t r;if(p)*p=0;if(v)msg_zero(v,sizeof(*v));if(t)*t=0;if(!p||!v||!t)return CP_MESSAGE_INVALID;r=cp_event_message_tick(c,epoch,now);if(r)return r;if(!c->ready)return CP_MESSAGE_WAIT;*p=c->data;*v=c->view;*t=c->token;return 0;}
uint32_t cp_event_message_consume(CP_EVENT_MESSAGE*c,uint32_t epoch,uint32_t token,uint32_t now){uint32_t r=cp_event_message_tick(c,epoch,now);if(r)return r;if(!token||token!=c->token||!c->ready)return CP_MESSAGE_STALE;msg_zero(c->data,c->bytes);msg_zero(&c->view,sizeof c->view);c->bytes=c->need=c->ready=c->token=c->deadline=c->last_byte=0;return 0;}
uint32_t cp_event_message_eof(CP_EVENT_MESSAGE*c,uint32_t epoch,uint32_t now){uint32_t r=cp_event_message_tick(c,epoch,now);if(r)return r;if(c->ready)return CP_MESSAGE_WAIT;if(c->bytes)return msg_fail(c,CP_MESSAGE_INVALID);return msg_fail(c,CP_MESSAGE_CLOSED);}
