/* G Market HTTP/1.0 client for the ESP32 gateway (cloud/API.md).
 *
 * The car talks plain HTTP over PPP-over-USB to http://10.77.0.1:8080; the
 * ESP32 forwards to the Firebase backend. This file is pure C: the Winsock
 * calls (ws2.dll, bound at run time by ui/cloud.c) and the file calls arrive
 * through GM_NET_OPS, so validate-net-http.py runs this exact code as ARM
 * against a fixture socket peer.
 *
 * Rules:
 *  - worker thread only (every call here can wait for the network);
 *  - every wait is a select() with a timeout: SO_RCVTIMEO returns
 *    WSAENOPROTOOPT (10042) on this CE image (phone-bridge/network/README.md);
 *  - the socket is non-blocking, connect included, so nothing can hang past
 *    the request's own deadline;
 *  - a body saved to a file goes to "<name>.part" and is renamed only when it
 *    is complete (and its SHA-256 matches, when one is given);
 *  - every request carries X-Car-Key (64 hex chars from car-key.txt). */
#ifndef GM_NET_HTTP_C
#define GM_NET_HTTP_C
typedef unsigned int GN_U32;typedef unsigned short GN_W;typedef unsigned char GN_U8;
#define GN_BAD_SOCKET 0xffffffffu
#define GN_FIONBIO 0x8004667eu
#define GN_WOULDBLOCK 10035
#define GN_INPROGRESS 10036
enum{GN_OK=0,GN_ERR_SOCKET,GN_ERR_CONNECT,GN_ERR_TIMEOUT,GN_ERR_SEND,GN_ERR_RECV,GN_ERR_HEADER,GN_ERR_TOO_BIG,
 GN_ERR_TRUNCATED,GN_ERR_FILE,GN_ERR_ARG,GN_ERR_STOPPED,GN_ERR_NOKEY,GN_ERR_HASH};
typedef struct{GN_U32 count;GN_U32 fd[64];} GN_FDSET;   /* Winsock fd_set */
typedef struct{int sec,usec;} GN_TIMEVAL;
typedef struct{
 void*ctx;
 GN_U32(*socket)(int,int,int);
 int(*connect)(GN_U32,const void*,int);
 int(*ioctl)(GN_U32,long,GN_U32*);
 int(*select)(int,GN_FDSET*,GN_FDSET*,GN_FDSET*,const GN_TIMEVAL*);
 int(*send)(GN_U32,const char*,int,int);
 int(*recv)(GN_U32,char*,int,int);
 int(*close)(GN_U32);
 int(*error)(void);
 GN_U32(*tick)(void);
 int(*stopping)(void*);                       /* the app is closing: give up at the next wait */
 void*(*fopen_write)(void*,const GN_W*);      /* create or truncate; 0 = failed */
 void*(*fopen_read)(void*,const GN_W*,GN_U32*);
 int(*fwrite)(void*,const void*,GN_U32);
 int(*fread)(void*,void*,GN_U32,GN_U32*);
 int(*fclose)(void*,int flush);               /* 1 = closed (and flushed) */
 int(*fdelete)(void*,const GN_W*);
 int(*frename)(void*,const GN_W*,const GN_W*);
} GM_NET_OPS;
typedef struct{
 const char*method;            /* "GET" or "POST" */
 const char*path;              /* "/weather?..." already URL-encoded */
 const char*key;               /* 64 hex chars */
 const void*body;GN_U32 body_len;   /* POST body from memory ... */
 const GN_W*body_file;              /* ... or from a file */
 GN_U8*out;GN_U32 out_cap;          /* response body (and every error body) to memory; kept NUL-terminated */
 const GN_W*out_file;               /* or a 2xx body to this file, through "<out_file>.part" */
 GN_U32 max_bytes;                  /* file mode limit */
 GN_U32 expect_size;const GN_U8*expect_sha;   /* file mode: optional exact size and SHA-256 */
 GN_U32 total_ms,idle_ms;           /* whole-request deadline, and the longest single wait */
 GN_U32 range_from,range_to;        /* range_to>0: ask for bytes range_from..range_to (a 206 piece) */
} GN_REQUEST;
typedef struct{int status,error;GN_U32 bytes,sys,retry_after,content_length;int has_length;} GN_RESULT;

/* ---- small helpers ---- */
static void gn_zero(void*p,GN_U32 n){GN_U8*b=p;while(n--)*b++=0;}
static void gn_copy(void*d,const void*s,GN_U32 n){GN_U8*a=d;const GN_U8*b=s;while(n--)*a++=*b++;}
static GN_U32 gn_len(const char*s){GN_U32 n=0;while(s[n])n++;return n;}
static GN_U32 gn_wlen(const GN_W*s){GN_U32 n=0;while(s[n])n++;return n;}
static char gn_lower(char c){return c>='A'&&c<='Z'?(char)(c+32):c;}
static char*gn_cat(char*o,const char*end,const char*s){while(*s&&o<end)*o++=*s++;*o=0;return o;}
static char*gn_utoa(char*o,const char*end,GN_U32 v){char t[12];int k=0;do t[k++]=(char)('0'+v%10);while(v/=10);while(k&&o<end)*o++=t[--k];*o=0;return o;}
static int gn_hexval(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;}
static GN_U32 gn_atou(const char*s,int*ok){GN_U32 v=0;int any=0;while(*s==' ')s++;while(*s>='0'&&*s<='9'){if(v>429496728u){*ok=0;return 0;}v=v*10+(GN_U32)(*s++-'0');any=1;}*ok=any;return v;}
static int gn_atoi(const char*s,int*ok){int neg=0;GN_U32 v;while(*s==' ')s++;if(*s=='-'){neg=1;s++;}else if(*s=='+')s++;v=gn_atou(s,ok);if(v>0x7fffffffu)*ok=0;return neg?-(int)v:(int)v;}

/* ---- car key: 32 random bytes as 64 lowercase hex chars ---- */
static void gn_key_from_random(const GN_U8 r[32],char out[65]){static const char hx[]="0123456789abcdef";int i;for(i=0;i<32;i++){out[i*2]=hx[r[i]>>4];out[i*2+1]=hx[r[i]&15];}out[64]=0;}
/* 1 when text holds exactly 64 hex chars (trailing CR/LF/space allowed); copies them to out. */
static int gn_key_valid(const char*t,GN_U32 n,char out[65]){GN_U32 i;
 if(n<64)return 0;for(i=0;i<64;i++)if(gn_hexval(t[i])<0)return 0;
 for(i=64;i<n;i++)if(t[i]!='\r'&&t[i]!='\n'&&t[i]!=' ')return 0;
 for(i=0;i<64;i++)out[i]=gn_lower(t[i]);out[64]=0;
 {GN_U32 nz=0;for(i=0;i<64;i++)nz|=(GN_U32)(out[i]!='0');if(!nz)return 0;}   /* all zero: CryptGenRandom never ran */
 return 1;}

/* ---- dotted version compare: 1.10.2 > 1.9.9; -1/0/1 ---- */
static int gn_version_cmp(const char*a,const char*b){   /* numbers only: "1.9" == "1.9.0", separators ignored */
 for(;;){GN_U32 x=0,y=0;int ok;
  while(*a&&!(*a>='0'&&*a<='9'))a++;while(*b&&!(*b>='0'&&*b<='9'))b++;
  if(!*a&&!*b)return 0;
  if(*a)x=gn_atou(a,&ok);if(*b)y=gn_atou(b,&ok);
  if(x!=y)return x<y?-1:1;
  while(*a>='0'&&*a<='9')a++;while(*b>='0'&&*b<='9')b++;}}

/* ---- UTF-8 <-> UTF-16 ---- */
/* Decodes n bytes (malformed sequences become '?'); returns units written (NUL added). */
static GN_U32 gn_utf8_to_w(const char*s,GN_U32 n,GN_W*out,GN_U32 cap){GN_U32 i=0,o=0;const GN_U8*u=(const GN_U8*)s;
 if(!cap)return 0;
 if(n>=3&&u[0]==0xef&&u[1]==0xbb&&u[2]==0xbf)i=3;
 while(i<n&&o+1<cap){GN_U32 c=u[i],need=0,v;
  if(c<0x80){out[o++]=(GN_W)c;i++;continue;}
  if((c&0xe0)==0xc0){need=1;v=c&31;}else if((c&0xf0)==0xe0){need=2;v=c&15;}else if((c&0xf8)==0xf0){need=3;v=c&7;}else{out[o++]='?';i++;continue;}
  {GN_U32 k;for(k=1;k<=need;k++){if(i+k>=n||(u[i+k]&0xc0)!=0x80)break;v=v<<6|(u[i+k]&63);}
   if(k<=need||(need==1&&v<0x80)||(need==2&&v<0x800)||(need==3&&(v<0x10000||v>0x10ffff))||(v>=0xd800&&v<=0xdfff)){out[o++]='?';i++;continue;}
   i+=need+1;}
  if(v>=0x10000){if(o+2>=cap)break;v-=0x10000;out[o++]=(GN_W)(0xd800|(v>>10));out[o++]=(GN_W)(0xdc00|(v&1023));}
  else out[o++]=(GN_W)v;}
 out[o]=0;return o;}
/* Appends s as percent-encoded UTF-8 (unreserved characters stay). */
static char*gn_url_add(char*o,const char*end,const GN_W*s){static const char hx[]="0123456789ABCDEF";GN_U32 i=0;
 while(s[i]&&o<end){GN_U32 c=s[i++];GN_U8 b[4];int n=0,k;
  if(c>=0xd800&&c<0xdc00&&s[i]>=0xdc00&&s[i]<0xe000){c=0x10000+((c-0xd800)<<10)+(s[i]-0xdc00);i++;}
  else if(c>=0xd800&&c<0xe000)c='?';
  if(c<0x80)b[n++]=(GN_U8)c;else if(c<0x800){b[n++]=(GN_U8)(0xc0|c>>6);b[n++]=(GN_U8)(0x80|(c&63));}
  else if(c<0x10000){b[n++]=(GN_U8)(0xe0|c>>12);b[n++]=(GN_U8)(0x80|((c>>6)&63));b[n++]=(GN_U8)(0x80|(c&63));}
  else{b[n++]=(GN_U8)(0xf0|c>>18);b[n++]=(GN_U8)(0x80|((c>>12)&63));b[n++]=(GN_U8)(0x80|((c>>6)&63));b[n++]=(GN_U8)(0x80|(c&63));}
  for(k=0;k<n;k++){GN_U8 x=b[k];
   if((x>='A'&&x<='Z')||(x>='a'&&x<='z')||(x>='0'&&x<='9')||x=='-'||x=='_'||x=='.'||x=='~'){if(o<end)*o++=(char)x;}
   else{if(o+3>end){*o=0;return o;}*o++='%';*o++=hx[x>>4];*o++=hx[x&15];}}}
 *o=0;return o;}

/* ---- "key=value" lines (CRLF or LF) ---- */
/* Value of the next line starting at *pos whose key is key; returns its length
 * (copied NUL-terminated, truncated to cap-1) or -1 when none is left. */
static int gn_kv_next(const char*b,GN_U32 n,GN_U32*pos,const char*key,char*out,GN_U32 cap){GN_U32 kl=gn_len(key),p=*pos;
 while(p<n){GN_U32 e=p,v,k=0;while(e<n&&b[e]!='\n')e++;
  if(e-p>kl&&b[p+kl]=='='){for(k=0;k<kl&&b[p+k]==key[k];k++){}}
  if(k==kl&&kl&&e-p>kl&&b[p+kl]=='='){GN_U32 end=e;if(end>p&&b[end-1]=='\r')end--;v=0;
   for(p=p+kl+1;p<end&&v+1<cap;p++)out[v++]=b[p];if(cap)out[v]=0;*pos=e<n?e+1:n;return (int)v;}
  p=e<n?e+1:n;}
 *pos=n;return -1;}
static int gn_kv(const char*b,GN_U32 n,const char*key,char*out,GN_U32 cap){GN_U32 pos=0;return gn_kv_next(b,n,&pos,key,out,cap);}
/* field i of "a|b|c"; returns its length, -1 if missing */
static int gn_field(const char*s,int i,char*out,GN_U32 cap){GN_U32 n=0;
 while(i&&*s){if(*s=='|')i--;s++;}if(i)return -1;
 while(*s&&*s!='|'){if(n+1<cap)out[n++]=*s;s++;}if(cap)out[n]=0;return (int)n;}

/* ---- SHA-256 ---- */
typedef struct{GN_U32 h[8],n_lo,n_hi,used;GN_U8 buf[64];} GN_SHA;
static const GN_U32 gn_k256[64]={0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,
 0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,
 0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,
 0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,
 0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
#define GN_ROR(x,n) (((x)>>(n))|((x)<<(32-(n))))
static void gn_sha_block(GN_SHA*s,const GN_U8*p){GN_U32 w[64],a,b,c,d,e,f,g,h,t1,t2;int i;
 for(i=0;i<16;i++)w[i]=(GN_U32)p[i*4]<<24|(GN_U32)p[i*4+1]<<16|(GN_U32)p[i*4+2]<<8|p[i*4+3];
 for(i=16;i<64;i++)w[i]=w[i-16]+(GN_ROR(w[i-15],7)^GN_ROR(w[i-15],18)^(w[i-15]>>3))+w[i-7]+(GN_ROR(w[i-2],17)^GN_ROR(w[i-2],19)^(w[i-2]>>10));
 a=s->h[0];b=s->h[1];c=s->h[2];d=s->h[3];e=s->h[4];f=s->h[5];g=s->h[6];h=s->h[7];
 for(i=0;i<64;i++){t1=h+(GN_ROR(e,6)^GN_ROR(e,11)^GN_ROR(e,25))+((e&f)^(~e&g))+gn_k256[i]+w[i];t2=(GN_ROR(a,2)^GN_ROR(a,13)^GN_ROR(a,22))+((a&b)^(a&c)^(b&c));h=g;g=f;f=e;e=d+t1;d=c;c=b;b=a;a=t1+t2;}
 s->h[0]+=a;s->h[1]+=b;s->h[2]+=c;s->h[3]+=d;s->h[4]+=e;s->h[5]+=f;s->h[6]+=g;s->h[7]+=h;}
static void gn_sha_init(GN_SHA*s){static const GN_U32 iv[8]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};gn_copy(s->h,iv,32);s->n_lo=s->n_hi=s->used=0;}
static void gn_sha_add(GN_SHA*s,const void*d,GN_U32 n){const GN_U8*p=d;
 if(s->n_lo+n<s->n_lo)s->n_hi++;s->n_lo+=n;
 while(n){GN_U32 k=64-s->used;if(k>n)k=n;gn_copy(s->buf+s->used,p,k);s->used+=k;p+=k;n-=k;if(s->used==64){gn_sha_block(s,s->buf);s->used=0;}}}
static void gn_sha_done(GN_SHA*s,GN_U8 out[32]){GN_U32 hi=s->n_hi<<3|s->n_lo>>29,lo=s->n_lo<<3;GN_U8 pad=0x80,z=0,len[8];int i;
 gn_sha_add(s,&pad,1);while(s->used!=56)gn_sha_add(s,&z,1);
 for(i=0;i<4;i++){len[i]=(GN_U8)(hi>>(24-8*i));len[4+i]=(GN_U8)(lo>>(24-8*i));}gn_sha_add(s,len,8);
 for(i=0;i<32;i++)out[i]=(GN_U8)(s->h[i/4]>>(24-8*(i%4)));}
static int gn_unhex32(const char*t,GN_U8 out[32]){int i;for(i=0;i<32;i++){int a=gn_hexval(t[i*2]),b=a<0?-1:gn_hexval(t[i*2+1]);if(b<0)return 0;out[i]=(GN_U8)(a<<4|b);}return t[64]==0||t[64]=='\r'||t[64]=='\n'||t[64]==' ';}

/* ---- the request ---- */
static const GN_U8 gn_gateway[16]={2,0,0x1f,0x90,10,77,0,1,0,0,0,0,0,0,0,0};   /* AF_INET, port 8080, 10.77.0.1 */
/* Wait until s is readable (want=0) or writable (want=1); 1 ready, 0 timeout/stop, -1 error. */
static int gn_wait(const GM_NET_OPS*o,GN_U32 s,int want,GN_U32 deadline,GN_U32 idle,GN_RESULT*r){GN_U32 since=o->tick();
 for(;;){GN_FDSET rw,ex;GN_TIMEVAL tv;GN_U32 now=o->tick(),left,quiet,slice;int n;
  if(o->stopping&&o->stopping(o->ctx)){r->error=GN_ERR_STOPPED;return 0;}
  if((int)(deadline-now)<=0||(GN_U32)(now-since)>=idle){r->error=GN_ERR_TIMEOUT;return 0;}
  left=deadline-now;quiet=idle-(now-since);slice=left<quiet?left:quiet;if(slice>500)slice=500;   /* short slices: shutdown is noticed within 0.5 s */
  rw.count=1;rw.fd[0]=s;ex.count=1;ex.fd[0]=s;tv.sec=(int)(slice/1000);tv.usec=(int)(slice%1000*1000);
  n=o->select(0,want?0:&rw,want?&rw:0,&ex,&tv);
  if(n<0){r->sys=(GN_U32)o->error();return -1;}
  if(n>0){if(ex.count&&ex.fd[0]==s){r->sys=(GN_U32)o->error();return -1;}if(rw.count)return 1;}
 }}
static int gn_send_all(const GM_NET_OPS*o,GN_U32 s,const char*d,GN_U32 n,GN_U32 deadline,GN_U32 idle,GN_RESULT*r){
 while(n){int k,w;GN_U32 chunk=n>4096?4096:n;
  w=gn_wait(o,s,1,deadline,idle,r);if(w<=0){if(w<0)r->error=GN_ERR_SEND;return 0;}
  k=o->send(s,d,(int)chunk,0);
  if(k<0){int e=o->error();if(e==GN_WOULDBLOCK)continue;r->sys=(GN_U32)e;r->error=GN_ERR_SEND;return 0;}
  if(k==0||(GN_U32)k>chunk){r->error=GN_ERR_SEND;return 0;}
  d+=k;n-=(GN_U32)k;}
 return 1;}
static int gn_status_ok(int st){return st>=200&&st<300;}
/* Parses "HTTP/1.x NNN ...\r\n" and the headers; returns 0 when malformed. */
static int gn_parse_head(const char*h,GN_U32 n,GN_RESULT*r){GN_U32 p=0;int ok;
 if(n<12||h[0]!='H'||h[1]!='T'||h[2]!='T'||h[3]!='P'||h[4]!='/'||h[5]!='1'||h[6]!='.'||h[8]!=' ')return 0;
 if(h[9]<'1'||h[9]>'5'||h[10]<'0'||h[10]>'9'||h[11]<'0'||h[11]>'9')return 0;
 r->status=(h[9]-'0')*100+(h[10]-'0')*10+(h[11]-'0');
 while(p<n&&h[p]!='\n')p++;p++;
 while(p<n){GN_U32 e=p;char line[128];GN_U32 k=0;while(e<n&&h[e]!='\n')e++;
  while(p<e&&h[p]!='\r'&&k+1<sizeof line)line[k++]=gn_lower(h[p++]);line[k]=0;p=e+1;
  {const char*cl="content-length:",*ra="retry-after:";GN_U32 i;
   for(i=0;cl[i]&&line[i]==cl[i];i++){}
   if(!cl[i]){GN_U32 v=gn_atou(line+i,&ok);if(!ok)return 0;r->content_length=v;r->has_length=1;continue;}
   for(i=0;ra[i]&&line[i]==ra[i];i++){}
   if(!ra[i]){GN_U32 v=gn_atou(line+i,&ok);if(ok)r->retry_after=v;}}}
 return 1;}
/* Appends ".part" to a wide path (cap 300). */
static int gn_part_name(const GN_W*path,GN_W out[300]){GN_U32 n=gn_wlen(path),i;static const char ext[]=".part";
 if(!n||n+6>=300)return 0;for(i=0;i<n;i++)out[i]=path[i];for(i=0;ext[i];i++)out[n+i]=(GN_W)ext[i];out[n+i]=0;return 1;}

static void gn_request(const GM_NET_OPS*o,const GN_REQUEST*q,GN_RESULT*r){
 static char head[2048];GN_U32 s=GN_BAD_SOCKET,start=o->tick(),deadline,idle,hl=0,body_size=0,i;GN_U32 nb=1;
 void*file=0,*src=0;GN_W part[300];int to_file=0,c;GN_SHA sha;
 gn_zero(r,sizeof*r);
 deadline=start+(q->total_ms?q->total_ms:30000);idle=q->idle_ms?q->idle_ms:15000;
 {char kc[65];if(!q->key||!gn_key_valid(q->key,gn_len(q->key),kc)){r->error=GN_ERR_NOKEY;return;}}
 if(!q->path||q->path[0]!='/'||gn_len(q->path)>900||!q->method||(!q->out&&!q->out_file)||(q->out&&q->out_cap<2)){r->error=GN_ERR_ARG;return;}
 for(i=0;q->path[i];i++)if((GN_U8)q->path[i]<=' '||(GN_U8)q->path[i]>=127){r->error=GN_ERR_ARG;return;}
 if(q->body_file){if(!o->fopen_read||!(src=o->fopen_read(o->ctx,q->body_file,&body_size))){r->error=GN_ERR_FILE;return;}}
 else body_size=q->body?q->body_len:0;
 /* request head */
 {char*h=head,*end=head+sizeof head-1;
  h=gn_cat(h,end,q->method);h=gn_cat(h,end," ");h=gn_cat(h,end,q->path);h=gn_cat(h,end," HTTP/1.0\r\nHost: 10.77.0.1:8080\r\nX-Car-Key: ");
  h=gn_cat(h,end,q->key);h=gn_cat(h,end,"\r\nUser-Agent: GMarket\r\nConnection: close\r\n");
  if(q->range_to){h=gn_cat(h,end,"Range: bytes=");h=gn_utoa(h,end,q->range_from);h=gn_cat(h,end,"-");h=gn_utoa(h,end,q->range_to);h=gn_cat(h,end,"\r\n");}
  if(q->body||q->body_file||(q->method[0]=='P')){h=gn_cat(h,end,"Content-Type: application/octet-stream\r\nContent-Length: ");h=gn_utoa(h,end,body_size);h=gn_cat(h,end,"\r\n");}
  h=gn_cat(h,end,"\r\n");hl=(GN_U32)(h-head);if(h>=end){r->error=GN_ERR_ARG;goto out;}}
 s=o->socket(2,1,6);if(s==GN_BAD_SOCKET){r->sys=(GN_U32)o->error();r->error=GN_ERR_SOCKET;goto out;}
 if(o->ioctl(s,(long)GN_FIONBIO,&nb)){r->sys=(GN_U32)o->error();r->error=GN_ERR_SOCKET;goto out;}
 c=o->connect(s,gn_gateway,16);
 if(c){int e=o->error();if(e!=GN_WOULDBLOCK&&e!=GN_INPROGRESS){r->sys=(GN_U32)e;r->error=GN_ERR_CONNECT;goto out;}
  c=gn_wait(o,s,1,deadline,idle,r);if(c<=0){if(c<0||r->error==GN_ERR_TIMEOUT)r->error=r->error==GN_ERR_STOPPED?GN_ERR_STOPPED:GN_ERR_CONNECT;goto out;}}
 if(!gn_send_all(o,s,head,hl,deadline,idle,r))goto out;
 if(src){static char chunk[4096];GN_U32 left=body_size;
  while(left){GN_U32 want=left>sizeof chunk?sizeof chunk:left,got=0;
   if(!o->fread(src,chunk,want,&got)||got!=want){r->error=GN_ERR_FILE;goto out;}
   if(!gn_send_all(o,s,chunk,got,deadline,idle,r))goto out;left-=got;}}
 else if(body_size&&!gn_send_all(o,s,(const char*)q->body,body_size,deadline,idle,r))goto out;
 /* response head */
 {GN_U32 have=0,split=0,extra;
  for(;;){int k,w;
   for(i=0;i+1<have;i++){   /* the whole head each time: the blank line may straddle two chunks */
    if(i+3<have&&head[i]=='\r'&&head[i+1]=='\n'&&head[i+2]=='\r'&&head[i+3]=='\n'){split=i+4;break;}
    if(head[i]=='\n'&&head[i+1]=='\n'){split=i+2;break;}}
   if(split)break;
   if(have>=sizeof head-1){r->error=GN_ERR_HEADER;goto out;}
   w=gn_wait(o,s,0,deadline,idle,r);if(w<=0){if(w<0)r->error=GN_ERR_RECV;goto out;}
   k=o->recv(s,head+have,(int)(sizeof head-1-have),0);
   if(k<0){int e=o->error();if(e==GN_WOULDBLOCK)continue;r->sys=(GN_U32)e;r->error=GN_ERR_RECV;goto out;}
   if(k==0){r->error=GN_ERR_HEADER;goto out;}
   have+=(GN_U32)k;}
  if(!gn_parse_head(head,split,r)){r->error=GN_ERR_HEADER;goto out;}
  to_file=q->out_file&&gn_status_ok(r->status);
  if(to_file){
   if(r->has_length&&r->content_length>q->max_bytes){r->error=GN_ERR_TOO_BIG;goto out;}
   if(q->expect_size&&r->has_length&&r->content_length!=q->expect_size){r->error=GN_ERR_TRUNCATED;goto out;}
   if(!gn_part_name(q->out_file,part)||!(file=o->fopen_write(o->ctx,part))){r->error=GN_ERR_FILE;goto out;}
   gn_sha_init(&sha);}
  extra=have-split;   /* a non-2xx body for a file request goes to out (if any), else it is read and dropped */
  /* body: first the bytes that came with the head, then the rest */
  for(;;){GN_U32 n=extra;const char*d=head+split;int k,w;
   if(n){if(r->has_length&&r->bytes+n>r->content_length)n=r->content_length-r->bytes;
    if(to_file){if(r->bytes+n>q->max_bytes){r->error=GN_ERR_TOO_BIG;goto out;}
     if(!o->fwrite(file,d,n)){r->error=GN_ERR_FILE;goto out;}gn_sha_add(&sha,d,n);}
    else if(q->out){if(r->bytes+n>q->out_cap-1){r->error=GN_ERR_TOO_BIG;goto out;}gn_copy(q->out+r->bytes,d,n);q->out[r->bytes+n]=0;}
    else if(r->bytes+n>65536){r->error=GN_ERR_TOO_BIG;goto out;}
    r->bytes+=n;}
   extra=0;split=0;
   if(r->has_length&&r->bytes>=r->content_length)break;
   w=gn_wait(o,s,0,deadline,idle,r);if(w<=0){if(w<0)r->error=GN_ERR_RECV;goto out;}
   k=o->recv(s,head,(int)(sizeof head-1),0);
   if(k<0){int e=o->error();if(e==GN_WOULDBLOCK)continue;r->sys=(GN_U32)e;r->error=GN_ERR_RECV;goto out;}
   if(k==0)break;   /* HTTP/1.0: the gateway closes after the body */
   extra=(GN_U32)k;}
  if(r->has_length&&r->bytes!=r->content_length){r->error=GN_ERR_TRUNCATED;goto out;}
  if(!to_file&&q->out)q->out[r->bytes]=0;
  if(to_file){GN_U8 h[32];GN_U32 k;
   if(q->expect_size&&r->bytes!=q->expect_size){r->error=GN_ERR_TRUNCATED;goto out;}
   gn_sha_done(&sha,h);if(q->expect_sha){for(k=0;k<32&&h[k]==q->expect_sha[k];k++){}if(k<32){r->error=GN_ERR_HASH;goto out;}}
   c=o->fclose(file,1);file=0;if(!c){r->error=GN_ERR_FILE;goto out;}
   o->fdelete(o->ctx,q->out_file);
   if(!o->frename(o->ctx,part,q->out_file)){r->error=GN_ERR_FILE;goto out;}
   to_file=0;}
  /* errors: kv "retry_after=<seconds>" */
  if(!gn_status_ok(r->status)&&q->out){char v[16];if(gn_kv((const char*)q->out,r->bytes,"retry_after",v,sizeof v)>0){int ok;GN_U32 x=gn_atou(v,&ok);if(ok)r->retry_after=x;}}
 }
out:
 if(file){o->fclose(file,0);o->fdelete(o->ctx,part);}
 else if(to_file&&r->error)o->fdelete(o->ctx,part);
 if(src)o->fclose(src,0);
 if(s!=GN_BAD_SOCKET)o->close(s);}
#endif
