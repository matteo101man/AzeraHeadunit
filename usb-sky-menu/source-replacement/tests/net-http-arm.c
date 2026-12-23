/* ARM harness for runtime/net-http.c (validate-net-http.py).
 * The socket and file calls go to a fixture peer here: a scripted HTTP
 * response delivered in small chunks, a fake clock that select() advances
 * when nothing is ready, and an in-memory file table. */
#include "../runtime/net-http.c"
void*memset(void*d,int c,unsigned n){unsigned char*p=d;while(n--)*p++=(unsigned char)c;return d;}
void*memcpy(void*d,const void*s,unsigned n){unsigned char*a=d;const unsigned char*b=s;while(n--)*a++=*b++;return d;}
static GN_U32 checks;
#define CHECK(x) do{checks++;if(!(x))return __LINE__;}while(0)
#define WS(s) ((const GN_W*)L##s)
/* ---- fixture peer ---- */
enum{C_NOW,C_PENDING,C_FAIL_EX,C_FAIL_NOW};
static struct{
 const char*resp;GN_U32 len,pos,chunk;int silent,connect_mode,connected,recv_wouldblock,send_short,sockets,closed,ioctl_nb,selects,bad_socket,stop;
 GN_U32 now;char sent[8192];GN_U32 sent_len;GN_U8 addr[16];
} P;
static GN_U32 f_socket(int a,int t,int p){if(P.bad_socket)return GN_BAD_SOCKET;P.sockets++;return (a==2&&t==1&&p==6)?77u:GN_BAD_SOCKET;}
static int last_error;
static int f_connect(GN_U32 s,const void*a,int n){memcpy(P.addr,a,16);(void)s;(void)n;
 if(P.connect_mode==C_NOW){P.connected=1;return 0;}if(P.connect_mode==C_FAIL_NOW){last_error=10061;return -1;}last_error=GN_WOULDBLOCK;return -1;}
static int f_ioctl(GN_U32 s,long c,GN_U32*v){(void)s;if((GN_U32)c==GN_FIONBIO&&v&&*v==1)P.ioctl_nb=1;return 0;}
static int f_select(int n,GN_FDSET*r,GN_FDSET*w,GN_FDSET*e,const GN_TIMEVAL*tv){GN_U32 wait=(GN_U32)tv->sec*1000u+(GN_U32)tv->usec/1000u;(void)n;P.selects++;
 if(w){if(P.connect_mode==C_FAIL_EX&&!P.connected){w->count=0;if(e)e->count=1;last_error=10061;return 1;}P.connected=1;if(e)e->count=0;return 1;}
 if(r){if(!P.silent&&(P.pos<P.len||P.pos==P.len)){if(e)e->count=0;return 1;}
  r->count=0;if(e)e->count=0;P.now+=wait?wait:1;return 0;}
 return 0;}
static int f_send(GN_U32 s,const char*b,int n,int f){int k=n;(void)s;(void)f;if(P.send_short&&k>3)k=3;if(P.sent_len+(GN_U32)k>sizeof P.sent)return -1;memcpy(P.sent+P.sent_len,b,(unsigned)k);P.sent_len+=(GN_U32)k;P.now++;return k;}
static int f_recv(GN_U32 s,char*b,int n,int f){GN_U32 k;(void)s;(void)f;P.now++;
 if(P.recv_wouldblock){P.recv_wouldblock--;last_error=GN_WOULDBLOCK;return -1;}
 k=P.len-P.pos;if(k>P.chunk)k=P.chunk;if(k>(GN_U32)n)k=(GN_U32)n;memcpy(b,P.resp+P.pos,k);P.pos+=k;return (int)k;}
static int f_close(GN_U32 s){(void)s;P.closed++;return 0;}
static int f_error(void){return last_error;}
static GN_U32 f_tick(void){return P.now;}
static int f_stopping(void*c){(void)c;return P.stop;}
/* in-memory files */
typedef struct{GN_W name[64];char data[4096];GN_U32 len,used,pos;int open;} FFILE;
static FFILE F[6];static int fclose_flushed;
static int wsame(const GN_W*a,const GN_W*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static FFILE*ffind(const GN_W*n){int i;for(i=0;i<6;i++)if(F[i].used&&wsame(F[i].name,n))return &F[i];return 0;}
static FFILE*fmake(const GN_W*n){int i,k;FFILE*f=ffind(n);if(f){f->len=0;return f;}for(i=0;i<6;i++)if(!F[i].used){for(k=0;n[k]&&k<63;k++)F[i].name[k]=n[k];F[i].name[k]=0;F[i].used=1;F[i].len=0;return &F[i];}return 0;}
static void*f_openw(void*c,const GN_W*p){FFILE*f=fmake(p);(void)c;if(f){f->open=1;f->pos=0;}return f;}
static void*f_openr(void*c,const GN_W*p,GN_U32*size){FFILE*f=ffind(p);(void)c;if(!f)return 0;f->pos=0;*size=f->len;f->open=1;return f;}
static int f_write(void*h,const void*d,GN_U32 n){FFILE*f=h;if(f->len+n>sizeof f->data)return 0;memcpy(f->data+f->len,d,n);f->len+=n;return 1;}
static int f_read(void*h,void*d,GN_U32 n,GN_U32*got){FFILE*f=h;GN_U32 k=f->len-f->pos;if(k>n)k=n;memcpy(d,f->data+f->pos,k);f->pos+=k;*got=k;return 1;}
static int f_fclose(void*h,int flush){FFILE*f=h;f->open=0;if(flush)fclose_flushed++;return 1;}
static int f_delete(void*c,const GN_W*p){FFILE*f=ffind(p);(void)c;if(!f)return 0;f->used=0;return 1;}
static int f_rename(void*c,const GN_W*a,const GN_W*b){FFILE*f=ffind(a);int k;(void)c;if(!f||ffind(b))return 0;for(k=0;b[k]&&k<63;k++)f->name[k]=b[k];f->name[k]=0;return 1;}
static GM_NET_OPS O={0,f_socket,f_connect,f_ioctl,f_select,f_send,f_recv,f_close,f_error,f_tick,f_stopping,f_openw,f_openr,f_write,f_read,f_fclose,f_delete,f_rename};
static const char KEY[]="0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
static GN_U8 out[512];
static void peer(const char*resp,GN_U32 chunk){unsigned i;for(i=0;i<sizeof P;i++)((char*)&P)[i]=0;P.resp=resp;P.len=gn_len(resp);P.chunk=chunk;P.now=1000;last_error=0;}
static void req(GN_REQUEST*q,const char*m,const char*path){gn_zero(q,sizeof*q);q->method=m;q->path=path;q->key=KEY;q->out=out;q->out_cap=sizeof out;q->total_ms=30000;q->idle_ms=15000;}
static int has(const char*hay,GN_U32 n,const char*needle){GN_U32 i,k,l=gn_len(needle);for(i=0;i+l<=n;i++){for(k=0;k<l&&hay[i+k]==needle[k];k++){}if(k==l)return 1;}return 0;}
static int same(const char*a,const char*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
GN_RESULT dbg;
#undef CHECK
#define CHECK(x) do{checks++;dbg=r;if(!(x))return __LINE__;}while(0)
GN_U32 Run(void){GN_REQUEST q;GN_RESULT r;char v[64];gn_zero(&r,sizeof r);
 /* 1. GET kv body to memory, 7-byte chunks, Content-Length */
 peer("HTTP/1.0 200 OK\r\nContent-Type: text/plain\r\nContent-Length: 30\r\n\r\ncity=Austin\ntemp_f=72\r\ncode=3\n",7);
 req(&q,"GET","/weather");gn_request(&O,&q,&r);
 CHECK(r.error==GN_OK&&r.status==200&&r.bytes==30&&r.has_length&&r.content_length==30);
 CHECK(gn_kv((char*)out,r.bytes,"temp_f",v,sizeof v)==2&&same(v,"72"));CHECK(gn_kv((char*)out,r.bytes,"city",v,sizeof v)==6&&same(v,"Austin"));
 CHECK(gn_kv((char*)out,r.bytes,"code",v,sizeof v)==1&&gn_kv((char*)out,r.bytes,"missing",v,sizeof v)==-1);
 CHECK(has(P.sent,P.sent_len,"GET /weather HTTP/1.0\r\n")&&has(P.sent,P.sent_len,"\r\nHost: 10.77.0.1:8080\r\n")&&has(P.sent,P.sent_len,"\r\nConnection: close\r\n"));
 CHECK(has(P.sent,P.sent_len,"\r\nX-Car-Key: 0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\r\n"));
 CHECK(!has(P.sent,P.sent_len,"Content-Length")&&P.sent[P.sent_len-1]=='\n'&&P.sent[P.sent_len-3]=='\n');
 CHECK(P.ioctl_nb&&P.selects>0&&P.closed==1&&P.sockets==1);
 CHECK(P.addr[0]==2&&P.addr[2]==0x1f&&P.addr[3]==0x90&&P.addr[4]==10&&P.addr[5]==77&&P.addr[6]==0&&P.addr[7]==1);
 /* 2. connect in progress, then writable; recv would-block once; no Content-Length: read to close */
 peer("HTTP/1.0 200 OK\r\n\r\nok=1\nversion=3\n",5);P.connect_mode=C_PENDING;P.recv_wouldblock=1;
 req(&q,"GET","/ping");gn_request(&O,&q,&r);CHECK(r.error==GN_OK&&r.status==200&&r.bytes==15&&!r.has_length&&P.connected);
 /* 3. connect refused (exceptfds) */
 peer("",1);P.connect_mode=C_FAIL_EX;req(&q,"GET","/ping");gn_request(&O,&q,&r);CHECK(r.error==GN_ERR_CONNECT&&r.sys==10061&&P.closed==1&&!P.sent_len);
 peer("",1);P.connect_mode=C_FAIL_NOW;req(&q,"GET","/ping");gn_request(&O,&q,&r);CHECK(r.error==GN_ERR_CONNECT&&P.closed==1);
 /* 4. silent gateway: idle timeout with select() (never SO_RCVTIMEO), within 0.5 s of the limit */
 peer("",1);P.silent=1;req(&q,"GET","/ping");q.idle_ms=4000;q.total_ms=60000;gn_request(&O,&q,&r);
 CHECK(r.error==GN_ERR_TIMEOUT&&P.now-1000>=4000&&P.now-1000<=4600&&P.closed==1);
 peer("",1);P.silent=1;req(&q,"GET","/ping");q.idle_ms=20000;q.total_ms=2500;gn_request(&O,&q,&r);CHECK(r.error==GN_ERR_TIMEOUT&&P.now-1000>=2500&&P.now-1000<=3100);
 /* 5. truncated: promised 100 bytes, sent 4 */
 peer("HTTP/1.0 200 OK\r\nContent-Length: 100\r\n\r\nabcd",64);req(&q,"GET","/time");gn_request(&O,&q,&r);CHECK(r.error==GN_ERR_TRUNCATED);
 /* 6. 429 with retry_after; 503 busy */
 peer("HTTP/1.0 429 Too Many Requests\r\nContent-Length: 27\r\n\r\nerror=rate\nretry_after=120\n",9);req(&q,"GET","/weather");gn_request(&O,&q,&r);
 CHECK(r.error==GN_OK&&r.status==429&&r.retry_after==120);
 peer("HTTP/1.0 503 Service Unavailable\r\nContent-Length: 11\r\n\r\nerror=busy\n",50);req(&q,"GET","/weather");gn_request(&O,&q,&r);CHECK(r.error==GN_OK&&r.status==503&&r.retry_after==0);
 /* 7. body larger than the memory buffer; malformed status line */
 {static char big[700];int i;const char*h="HTTP/1.0 200 OK\r\n\r\n";for(i=0;h[i];i++)big[i]=h[i];for(;i<699;i++)big[i]='x';big[i]=0;
  peer(big,100);req(&q,"GET","/lyrics?a=1");gn_request(&O,&q,&r);CHECK(r.error==GN_ERR_TOO_BIG);}
 peer("HTTX/1.0 200 OK\r\n\r\n",64);req(&q,"GET","/ping");gn_request(&O,&q,&r);CHECK(r.error==GN_ERR_HEADER);
 peer("HTTP/1.0 200 OK\r\nno end",64);req(&q,"GET","/ping");gn_request(&O,&q,&r);CHECK(r.error==GN_ERR_HEADER);
 /* 8. file mode: .part then rename, SHA-256 checked before the rename */
 {static const GN_U8 sha_hello[32]={0x2c,0xf2,0x4d,0xba,0x5f,0xb0,0xa3,0x0e,0x26,0xe8,0x3b,0x2a,0xc5,0xb9,0xe2,0x9e,0x1b,0x16,0x1e,0x5c,0x1f,0xa7,0x42,0x5e,0x73,0x04,0x33,0x62,0x93,0x8b,0x98,0x24};
  GN_U8 bad[32];int i;for(i=0;i<32;i++)bad[i]=sha_hello[i];bad[5]^=1;
  peer("HTTP/1.0 200 OK\r\nContent-Length: 5\r\n\r\nhello",2);req(&q,"GET","/update/file");q.out_file=WS("Inbox\\GMarket-2.azup");q.max_bytes=100;q.expect_size=5;q.expect_sha=sha_hello;
  gn_request(&O,&q,&r);CHECK(r.error==GN_OK&&r.status==200&&r.bytes==5);
  CHECK(ffind(WS("Inbox\\GMarket-2.azup"))&&ffind(WS("Inbox\\GMarket-2.azup"))->len==5&&!ffind(WS("Inbox\\GMarket-2.azup.part"))&&fclose_flushed==1);
  f_delete(0,WS("Inbox\\GMarket-2.azup"));
  peer("HTTP/1.0 200 OK\r\nContent-Length: 5\r\n\r\nhello",2);req(&q,"GET","/update/file");q.out_file=WS("Inbox\\GMarket-3.azup");q.max_bytes=100;q.expect_sha=bad;
  gn_request(&O,&q,&r);CHECK(r.error==GN_ERR_HASH&&!ffind(WS("Inbox\\GMarket-3.azup"))&&!ffind(WS("Inbox\\GMarket-3.azup.part")));
  peer("HTTP/1.0 200 OK\r\nContent-Length: 5\r\n\r\nhel",2);req(&q,"GET","/update/file");q.out_file=WS("Inbox\\G4.azup");q.max_bytes=100;
  gn_request(&O,&q,&r);CHECK(r.error==GN_ERR_TRUNCATED&&!ffind(WS("Inbox\\G4.azup"))&&!ffind(WS("Inbox\\G4.azup.part")));
  peer("HTTP/1.0 200 OK\r\nContent-Length: 500\r\n\r\nhello",2);req(&q,"GET","/podcast/file?id=a");q.out_file=WS("Music\\E.mp3");q.max_bytes=100;
  gn_request(&O,&q,&r);CHECK(r.error==GN_ERR_TOO_BIG&&!ffind(WS("Music\\E.mp3"))&&!ffind(WS("Music\\E.mp3.part")));
  peer("HTTP/1.0 404 Not Found\r\nContent-Length: 15\r\n\r\nerror=notfound\n",64);req(&q,"GET","/music/file?name=a.mp3");q.out_file=WS("Music\\a.mp3");q.max_bytes=100;
  gn_request(&O,&q,&r);CHECK(r.error==GN_OK&&r.status==404&&!ffind(WS("Music\\a.mp3"))&&!ffind(WS("Music\\a.mp3.part"))&&gn_kv((char*)out,r.bytes,"error",v,sizeof v)==8);}
 /* 9. POST from memory (short sends) and from a file */
 peer("HTTP/1.0 200 OK\r\nContent-Length: 5\r\n\r\nok=1\n",64);P.send_short=1;req(&q,"POST","/voice?rate=16000");q.body="hello";q.body_len=5;gn_request(&O,&q,&r);
 CHECK(r.error==GN_OK&&r.status==200&&has(P.sent,P.sent_len,"POST /voice?rate=16000 HTTP/1.0\r\n")&&has(P.sent,P.sent_len,"Content-Type: application/octet-stream\r\nContent-Length: 5\r\n\r\nhello"));
 {FFILE*f=fmake(WS("logupload.tmp"));int i;for(i=0;i<3000;i++)f->data[i]=(char)('a'+i%26);f->len=3000;}
 peer("HTTP/1.0 200 OK\r\nContent-Length: 5\r\n\r\nok=1\n",64);req(&q,"POST","/logs?name=gm.txt");q.body_file=WS("logupload.tmp");gn_request(&O,&q,&r);
 CHECK(r.error==GN_OK&&r.status==200&&has(P.sent,P.sent_len,"Content-Length: 3000\r\n\r\nabcdefghij")&&P.sent[P.sent_len-1]==(char)('a'+2999%26));
 /* 10. no key / bad arguments: nothing is opened */
 peer("",1);req(&q,"GET","/ping");q.key="1234";gn_request(&O,&q,&r);CHECK(r.error==GN_ERR_NOKEY&&!P.sockets);
 peer("",1);req(&q,"GET","/ping");q.key=0;gn_request(&O,&q,&r);CHECK(r.error==GN_ERR_NOKEY&&!P.sockets);
 peer("",1);req(&q,"GET","/a b");gn_request(&O,&q,&r);CHECK(r.error==GN_ERR_ARG&&!P.sockets);
 peer("",1);req(&q,"GET","ping");gn_request(&O,&q,&r);CHECK(r.error==GN_ERR_ARG&&!P.sockets);
 peer("",1);P.bad_socket=1;req(&q,"GET","/ping");gn_request(&O,&q,&r);CHECK(r.error==GN_ERR_SOCKET);
 /* 11. the app closing interrupts a wait */
 peer("",1);P.silent=1;P.stop=1;req(&q,"GET","/ping");gn_request(&O,&q,&r);CHECK(r.error==GN_ERR_STOPPED&&P.closed==1);
 /* 12. helpers */
 {char u[200];gn_url_add(u,u+199,WS("Beyonc\x00e9 & Jay-Z"));CHECK(same(u,"Beyonc%C3%A9%20%26%20Jay-Z"));
  {static const GN_W note[]={0xd83c,0xdfb5,'a',0};gn_url_add(u,u+199,note);CHECK(same(u,"%F0%9F%8E%B5a"));}
  {static const GN_W lone[]={0xd800,'b',0};gn_url_add(u,u+199,lone);CHECK(same(u,"%3Fb"));}}
 {GN_W w[16];CHECK(gn_utf8_to_w("\xef\xbb\xbf" "Caf\xc3\xa9",8,w,16)==4&&w[0]=='C'&&w[3]==0xe9&&w[4]==0);
  CHECK(gn_utf8_to_w("a\xc0\x80z",4,w,16)==4&&w[1]=='?'&&w[2]=='?'&&w[3]=='z');   /* each invalid byte is one '?' */CHECK(gn_utf8_to_w("\xf0\x9f\x8e\xb5",4,w,16)==2&&w[0]==0xd83c&&w[1]==0xdfb5);
  CHECK(gn_utf8_to_w("abc\xe2\x82",5,w,16)==5&&w[3]=='?'&&w[4]=='?');}
 CHECK(gn_version_cmp("1.10.0","1.9.9")==1&&gn_version_cmp("1.9","1.9.0")==0&&gn_version_cmp("1.4.0","1.4.1")==-1&&gn_version_cmp("2","10")==-1&&gn_version_cmp("1.5.0","1.5.0")==0);
 {GN_SHA s;GN_U8 h[32];static const GN_U8 abc[32]={0xba,0x78,0x16,0xbf,0x8f,0x01,0xcf,0xea,0x41,0x41,0x40,0xde,0x5d,0xae,0x22,0x23,0xb0,0x03,0x61,0xa3,0x96,0x17,0x7a,0x9c,0xb4,0x10,0xff,0x61,0xf2,0x00,0x15,0xad};int i,okv=1;
  gn_sha_init(&s);gn_sha_add(&s,"a",1);gn_sha_add(&s,"bc",2);gn_sha_done(&s,h);for(i=0;i<32;i++)if(h[i]!=abc[i])okv=0;CHECK(okv);
  {GN_U8 x[32];CHECK(gn_unhex32("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",x)&&x[0]==0xba&&x[31]==0xad);CHECK(!gn_unhex32("zz7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",x));}}
 {GN_U32 pos=0;const char*b="station=One|http://a/1|Pop\r\nother=x\nstation=Two|http://b/2|Jazz\n";char f[40];int n=0;
  while(gn_kv_next(b,gn_len(b),&pos,"station",v,sizeof v)>=0){n++;if(n==2){CHECK(gn_field(v,0,f,sizeof f)==3&&same(f,"Two")&&gn_field(v,2,f,sizeof f)==4&&same(f,"Jazz")&&gn_field(v,3,f,sizeof f)==-1);}}
  CHECK(n==2);}
 {char k[65];GN_U8 rnd[32];int i;for(i=0;i<32;i++)rnd[i]=(GN_U8)(i*37+1);gn_key_from_random(rnd,k);CHECK(gn_len(k)==64&&k[0]=='0'&&k[1]=='1');
  CHECK(gn_key_valid(k,64,v)&&same(v,k));CHECK(gn_key_valid("ABCDEF0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF0123456789\r\n",66,v)&&v[0]=='a');
  CHECK(!gn_key_valid(k,63,v));CHECK(!gn_key_valid("0000000000000000000000000000000000000000000000000000000000000000",64,v));
  CHECK(!gn_key_valid("g123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",64,v));CHECK(!gn_key_valid("0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdefX",65,v));}
 return 0;}
GN_U32 Count(void){return checks;}
