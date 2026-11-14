/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI rtsp.rs by Lasse Heitgres (https://github.com/f-io/LIVI). */
#include "rtsp.h"
static void rt_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
static void rt_copy(void*d,const void*s,uint32_t n){uint8_t*a=d;const uint8_t*b=s;while(n--)*a++=*b++;}
static uint32_t rt_lower(uint32_t c){return c>='A'&&c<='Z'?c+32:c;}
static int rt_equal(const uint8_t*p,uint32_t n,const char*s){uint32_t i;for(i=0;i<n;i++)if(!s[i]||rt_lower(p[i])!=rt_lower((uint8_t)s[i]))return 0;return !s[n];}
static int rt_token(uint32_t c){return (c>='0'&&c<='9')||(c>='A'&&c<='Z')||(c>='a'&&c<='z')||c=='!'||c=='#'||c=='$'||c=='%'||c=='&'||c=='\''||c=='*'||c=='+'||c=='-'||c=='.'||c=='^'||c=='_'||c=='`'||c=='|'||c=='~';}
static uint32_t rt_bad(CP_RTSP_VIEW*v,uint32_t r){rt_zero(v,sizeof *v);return r;}
uint32_t cp_rtsp_parse(const uint8_t*p,uint32_t n,CP_RTSP_VIEW*v){uint32_t i,end=0xffffffffu,line=0,a,b,at,colon,stop,val,seen=0,length=0,bit;
 if(!v)return CP_RTSP_INVALID;rt_zero(v,sizeof *v);if(!p&&n)return CP_RTSP_INVALID;
 for(i=0;i+3<n&&i+3<CP_RTSP_HEADER_MAX;i++)if(p[i]==13&&p[i+1]==10&&p[i+2]==13&&p[i+3]==10){end=i;break;}
 if(end==0xffffffffu)return n>=CP_RTSP_HEADER_MAX?CP_RTSP_LIMIT:CP_RTSP_WAIT;if(!end)return CP_RTSP_INVALID;
 while(line<end+2&&!(p[line]==13&&p[line+1]==10))line++;if(!line)return rt_bad(v,CP_RTSP_INVALID);
 for(a=0;a<line&&p[a]!=' ';a++)if(!rt_token(p[a]))return rt_bad(v,CP_RTSP_INVALID);
 if(!a||a>32||a==line)return rt_bad(v,CP_RTSP_INVALID);
 for(b=a+1;b<line&&p[b]!=' ';b++)if(p[b]<33||p[b]>126)return rt_bad(v,CP_RTSP_INVALID);
 if(b==a+1||b-a-1>2048||b==line)return rt_bad(v,CP_RTSP_INVALID);
 v->method=(CP_RTSP_SPAN){0,a};v->path=(CP_RTSP_SPAN){a+1,b-a-1};v->protocol=(CP_RTSP_SPAN){b+1,line-b-1};
 if(!rt_equal(p+b+1,line-b-1,"RTSP/1.0")&&!rt_equal(p+b+1,line-b-1,"HTTP/1.1")&&!rt_equal(p+b+1,line-b-1,"HTTP/1.0"))return rt_bad(v,CP_RTSP_INVALID);
 at=line+2;while(at<end+2){for(stop=at;stop<end+2&&!(p[stop]==13&&p[stop+1]==10);stop++);if(stop> end||stop==at)return rt_bad(v,CP_RTSP_INVALID);
  for(colon=at;colon<stop&&p[colon]!=':';colon++)if(!rt_token(p[colon]))return rt_bad(v,CP_RTSP_INVALID);
  if(colon==at||colon==stop||colon-at>64)return rt_bad(v,CP_RTSP_INVALID);
  val=colon+1;while(val<stop&&(p[val]==' '||p[val]==9))val++;b=stop;while(b>val&&(p[b-1]==' '||p[b-1]==9))b--;
  for(i=val;i<b;i++)if((p[i]<32&&p[i]!=9)||p[i]>126)return rt_bad(v,CP_RTSP_INVALID);
  if(v->count==CP_RTSP_HEADERS)return rt_bad(v,CP_RTSP_LIMIT);
  v->headers[v->count++]=(CP_RTSP_HEADER){{at,colon-at},{val,b-val}};
  bit=rt_equal(p+at,colon-at,"content-length")?1:rt_equal(p+at,colon-at,"cseq")?2:rt_equal(p+at,colon-at,"content-type")?4:0;
  if(bit&&(seen&bit))return rt_bad(v,CP_RTSP_INVALID);seen|=bit;
  if(bit==1){if(val==b)return rt_bad(v,CP_RTSP_INVALID);for(i=val;i<b;i++){if(p[i]<'0'||p[i]>'9')return rt_bad(v,CP_RTSP_INVALID);if(length>(CP_RTSP_BODY_MAX-(p[i]-'0'))/10)return rt_bad(v,CP_RTSP_LIMIT);length=length*10+p[i]-'0';}}
  else if(bit==2){if(val==b||b-val>32)return rt_bad(v,CP_RTSP_INVALID);for(i=val;i<b;i++)if(p[i]<'0'||p[i]>'9')return rt_bad(v,CP_RTSP_INVALID);v->cseq=(CP_RTSP_SPAN){val,b-val};}
  else if(bit==4)v->content_type=(CP_RTSP_SPAN){val,b-val};at=stop+2;
 }
 v->header_bytes=end+4;v->body=(CP_RTSP_SPAN){end+4,length};v->bytes=end+4+length;return n<v->bytes?CP_RTSP_WAIT:CP_RTSP_OK;
}
void cp_rtsp_stop(CP_RTSP_STREAM*c){if(!c)return;rt_zero(c->data,c->bytes<=CP_RTSP_MAX?c->bytes:CP_RTSP_MAX);rt_zero(&c->view,sizeof c->view);c->active=c->bytes=c->need=c->ready=0;c->error=CP_RTSP_DEAD;}
static uint32_t rt_fail(CP_RTSP_STREAM*c,uint32_t r){cp_rtsp_stop(c);c->error=r;return r;}
uint32_t cp_rtsp_begin(CP_RTSP_STREAM*c,uint32_t epoch){if(!c||!epoch)return CP_RTSP_INVALID;if(c->active)return CP_RTSP_WAIT;rt_zero(c,sizeof *c);c->epoch=epoch;c->active=1;return 0;}
uint32_t cp_rtsp_tick(CP_RTSP_STREAM*c,uint32_t epoch,uint32_t now){if(!c)return CP_RTSP_INVALID;if(c->epoch!=epoch)return CP_RTSP_STALE;if(!c->active||c->error)return c->error?c->error:CP_RTSP_DEAD;if(c->bytes&&!c->ready&&now-c->last_byte>8000)return rt_fail(c,CP_RTSP_DEAD);return 0;}
uint32_t cp_rtsp_feed(CP_RTSP_STREAM*c,uint32_t epoch,const uint8_t*p,uint32_t n,uint32_t now,uint32_t*used){uint32_t r,k;if(!used)return CP_RTSP_INVALID;*used=0;if(!c||(!p&&n))return CP_RTSP_INVALID;r=cp_rtsp_tick(c,epoch,now);if(r)return r;if(c->ready)return CP_RTSP_WAIT;
 while(*used<n){if(c->need){k=c->need-c->bytes;if(k>n-*used)k=n-*used;rt_copy(c->data+c->bytes,p+*used,k);c->bytes+=k;*used+=k;c->last_byte=now;if(c->bytes==c->need){c->ready=1;return 0;}}
  else{if(c->bytes==CP_RTSP_HEADER_MAX)return rt_fail(c,CP_RTSP_LIMIT);c->data[c->bytes++]=p[(*used)++];c->last_byte=now;
   if(c->bytes>=4&&c->data[c->bytes-4]==13&&c->data[c->bytes-3]==10&&c->data[c->bytes-2]==13&&c->data[c->bytes-1]==10){r=cp_rtsp_parse(c->data,c->bytes,&c->view);if(r!=CP_RTSP_OK&&r!=CP_RTSP_WAIT)return rt_fail(c,r);if(!c->view.header_bytes)return rt_fail(c,CP_RTSP_INVALID);c->need=c->view.bytes;if(c->bytes==c->need){c->ready=1;return 0;}}
  }
 }if(!c->need&&c->bytes==CP_RTSP_HEADER_MAX)return rt_fail(c,CP_RTSP_LIMIT);return CP_RTSP_WAIT;
}
uint32_t cp_rtsp_message(CP_RTSP_STREAM*c,uint32_t epoch,const uint8_t**p,CP_RTSP_VIEW*v){uint32_t r;if(!p||!v)return CP_RTSP_INVALID;*p=0;rt_zero(v,sizeof *v);r=cp_rtsp_tick(c,epoch,c?c->last_byte:0);if(r)return r;if(!c->ready)return CP_RTSP_WAIT;*p=c->data;*v=c->view;return 0;}
uint32_t cp_rtsp_consume(CP_RTSP_STREAM*c,uint32_t epoch){uint32_t r=cp_rtsp_tick(c,epoch,c?c->last_byte:0);if(r)return r;if(!c->ready)return CP_RTSP_WAIT;rt_zero(c->data,c->bytes);rt_zero(&c->view,sizeof c->view);c->bytes=c->need=c->ready=c->last_byte=0;return 0;}
static uint32_t rt_append(CP_RTSP_BUILD*b,const void*p,uint32_t n){if(b->error)return b->error;if(n>CP_RTSP_MAX-b->bytes){b->error=CP_RTSP_LIMIT;return b->error;}rt_copy(b->data+b->bytes,p,n);b->bytes+=n;return 0;}
static void rt_literal(CP_RTSP_BUILD*b,const char*p){uint32_t n=0;while(p[n])n++;rt_append(b,p,n);}
static uint32_t rt_build_fail(CP_RTSP_BUILD*b,uint32_t r){rt_zero(b->data,b->bytes<=CP_RTSP_MAX?b->bytes:CP_RTSP_MAX);b->bytes=0;b->error=r;return r;}
static uint32_t rt_field(const char*p,uint32_t cap,uint32_t name,uint32_t*out){uint32_t n=0;if(!p)return CP_RTSP_INVALID;while(n<cap&&p[n]){if(name?!rt_token((uint8_t)p[n]):(((uint8_t)p[n]<32&&p[n]!=9)||(uint8_t)p[n]>126))return CP_RTSP_INVALID;n++;}if(n==cap||(name&&(!n||n>64)))return CP_RTSP_INVALID;*out=n;return 0;}
uint32_t cp_rtsp_response(CP_RTSP_BUILD*b,const uint8_t*request,uint32_t bytes,uint32_t status,const CP_RTSP_FIELD*f,uint32_t count,const uint8_t*body,uint32_t n){CP_RTSP_VIEW v;uint32_t r,i,j,name,value,other,k=0;char digits[11];const char*reason;
 if(!b)return CP_RTSP_INVALID;rt_zero(b->data,b->bytes<=CP_RTSP_MAX?b->bytes:CP_RTSP_MAX);b->bytes=b->error=0;if((!f&&count)||count>CP_RTSP_HEADERS||(!body&&n))return rt_build_fail(b,CP_RTSP_INVALID);if(n>CP_RTSP_BODY_MAX)return rt_build_fail(b,CP_RTSP_LIMIT);r=cp_rtsp_parse(request,bytes,&v);if(r)return rt_build_fail(b,r);
 reason=status==200?"200 OK":status==400?"400 Bad Request":status==404?"404 Not Found":status==470?"470 Connection Authorization Required":status==500?"500 Internal Server Error":0;if(!reason)return rt_build_fail(b,CP_RTSP_INVALID);
 rt_append(b,request+v.protocol.offset,v.protocol.bytes);rt_literal(b," ");rt_literal(b,reason);rt_literal(b,"\r\n");
 for(i=0;i<count;i++){if(rt_field(f[i].name,f[i].name_capacity,1,&name)||rt_field(f[i].value,f[i].value_capacity,0,&value))return rt_build_fail(b,CP_RTSP_INVALID);
  if(rt_equal((const uint8_t*)f[i].name,name,"content-length")||rt_equal((const uint8_t*)f[i].name,name,"cseq"))return rt_build_fail(b,CP_RTSP_INVALID);
  for(j=0;j<i;j++){if(rt_field(f[j].name,f[j].name_capacity,1,&other))return rt_build_fail(b,CP_RTSP_INVALID);if(name==other&&rt_equal((const uint8_t*)f[i].name,name,f[j].name))return rt_build_fail(b,CP_RTSP_INVALID);}
  rt_append(b,f[i].name,name);rt_literal(b,": ");rt_append(b,f[i].value,value);rt_literal(b,"\r\n");
 }
 if(v.cseq.bytes){rt_literal(b,"CSeq: ");rt_append(b,request+v.cseq.offset,v.cseq.bytes);rt_literal(b,"\r\n");}
 rt_literal(b,"Content-Length: ");i=n;do{digits[k++]=(char)('0'+i%10);i/=10;}while(i);while(k)rt_append(b,&digits[--k],1);rt_literal(b,"\r\n\r\n");if(b->error)return rt_build_fail(b,b->error);if(b->bytes>CP_RTSP_HEADER_MAX)return rt_build_fail(b,CP_RTSP_LIMIT);rt_append(b,body,n);if(b->error)return rt_build_fail(b,b->error);return 0;
}
