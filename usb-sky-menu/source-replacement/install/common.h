/* Shared install/boot/update helpers for GMarketBoot.exe and GMarketSetup.exe.
 *
 * Freestanding C for CE (coredll imports only). The same code also builds as a
 * native Windows program for unit tests: every path goes through ia_path(),
 * which prefixes ia_root (empty on the head unit, a temp folder in tests).
 *
 * Install layout (all on DiskA3, the only volume proven writable and
 * persistent on the car):
 *   \DiskA3\GMarket\            installed files + manifest.txt + boot state
 *   \DiskA3\GMarket\prev\       files replaced by the last update (rollback)
 *   \DiskA3\GMarket\update\     a verified update waiting to be applied
 *   \DiskA3\GMarketRecovery\    factory systemCfg.xml backup, reports, driver backup
 * The factory HGaMedia.exe, UComH and their DLLs are never modified. */
#ifndef GM_INSTALL_COMMON_H
#define GM_INSTALL_COMMON_H
typedef unsigned int U32;typedef unsigned short W;typedef void *H;typedef unsigned char U8;
typedef unsigned long long U64;
#define BAD ((H)(~(__SIZE_TYPE__)0))       /* INVALID_HANDLE_VALUE on CE (32-bit) and on the PC test build */
#ifdef IA_HOST_TEST
#define IA_API __attribute__((stdcall))
#else
#define IA_API
#endif
extern IA_API H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern IA_API int ReadFile(H,void*,U32,U32*,void*);
extern IA_API int WriteFile(H,const void*,U32,U32*,void*);
extern IA_API int FlushFileBuffers(H);
extern IA_API int CloseHandle(H);
extern IA_API int MoveFileW(const W*,const W*);
extern IA_API int DeleteFileW(const W*);
extern IA_API int CopyFileW(const W*,const W*,int);
extern IA_API int CreateDirectoryW(const W*,void*);
extern IA_API int RemoveDirectoryW(const W*);
extern IA_API U32 GetFileAttributesW(const W*);
extern IA_API int SetFileAttributesW(const W*,U32);
extern IA_API U32 GetFileSize(H,U32*);
extern IA_API U32 GetLastError(void);
extern IA_API U32 GetTickCount(void);
extern IA_API void Sleep(U32);
extern IA_API void SetLastError(U32);
extern IA_API U32 SetFilePointer(H,int,int*,U32);

#define IA_DIR      L"\\DiskA3\\GMarket"
#define IA_PREV     L"\\DiskA3\\GMarket\\prev"
#define IA_UPDATE   L"\\DiskA3\\GMarket\\update"
#define IA_RECOVERY L"\\DiskA3\\GMarketRecovery"
#define IA_INBOX    L"\\DiskA3\\GMarketInbox"
#define IA_SYSCFG   L"\\DiskA\\Application\\systemCfg.xml"
#define IA_FACTORY_AV L"\\DiskA\\Application\\AV\\HGaMedia.exe"
#define IA_BOOT_EXE L"\\DiskA3\\GMarket\\GMarketBoot.exe"
#define IA_WRITABLE L"\\DiskA3\\writable.cgf"
#define IA_USB      L"\\DiskB"
#define IA_USB_FLAG L"\\DiskB\\AZERA-RESTORE-FACTORY.txt"
#define IA_MAX_FILE (24u<<20)            /* largest single installed file */

static W ia_root[160];                   /* "" on the car; test folder on the PC */

static U32 ia_len(const W*s){U32 n=0;while(s[n])n++;return n;}
static U32 ia_len_c(const char*s){U32 n=0;while(s[n])n++;return n;}
static W*ia_cat(W*p,const W*s){while(*s)*p++=*s++;*p=0;return p;}
static W*ia_append(W*p,const W*s){while(*p)p++;return ia_cat(p,s);}   /* p += s */
static int ia_eq(const W*a,const W*b){W x,y;do{x=*a++;y=*b++;if(x>='A'&&x<='Z')x+=32;if(y>='A'&&y<='Z')y+=32;if(x!=y)return 0;}while(x);return 1;}
static void ia_mcpy(void*d,const void*s,U32 n){U8*a=d;const U8*b=s;while(n--)*a++=*b++;}
static void ia_mset(void*d,int v,U32 n){U8*a=d;while(n--)*a++=(U8)v;}
static int ia_mcmp(const void*x,const void*y,U32 n){const U8*a=x,*b=y;U32 i;for(i=0;i<n;i++)if(a[i]!=b[i])return a[i]<b[i]?-1:1;return 0;}
/* out = ia_root + a [+ "\" + b] */
static W*ia_path(W*out,const W*a,const W*b){W*p=ia_cat(ia_cat(out,ia_root),a);if(b){*p++='\\';p=ia_cat(p,b);}return out;}
static void ia_ascii(W*out,const char*s){while(*s)*out++=(W)(U8)*s++;*out=0;}

static int ia_absent(const W*p){U32 a=GetFileAttributesW(p),e=GetLastError();return a==0xffffffffu&&(e==2||e==3);}
static int ia_exists(const W*p){return GetFileAttributesW(p)!=0xffffffffu;}
static int ia_isdir(const W*p){U32 a=GetFileAttributesW(p);return a!=0xffffffffu&&(a&16);}
static int ia_mkdir(const W*p){if(ia_isdir(p))return 1;return CreateDirectoryW(p,0)||ia_isdir(p);}
/* Clears read-only so later replace/delete work; harmless if already clear. */
static void ia_writable(const W*p){U32 a=GetFileAttributesW(p);if(a!=0xffffffffu&&(a&1))SetFileAttributesW(p,a&~1u);}
/* 1 = p is gone. Some CE stores (the emulator's RAM drive) answer GetFileAttributesW
 * for a missing file with another error than 2/3; DeleteFileW's own "not found" counts. */
static int ia_delete(const W*p){U32 e;if(ia_absent(p))return 1;ia_writable(p);
 if(DeleteFileW(p))return GetFileAttributesW(p)==0xffffffffu;e=GetLastError();return (e==2||e==3)&&GetFileAttributesW(p)==0xffffffffu;}

/* ---- SHA-256 ---- */
typedef struct{U32 h[8];U8 buf[64];U64 n;U32 fill;} IA_SHA;
static const U32 ia_k256[64]={
0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
#define IA_ROR(x,n) (((x)>>(n))|((x)<<(32-(n))))
static void ia_sha_block(IA_SHA*s,const U8*p){U32 w[64],a,b,c,d,e,f,g,h,i,t1,t2;
 for(i=0;i<16;i++)w[i]=(U32)p[i*4]<<24|(U32)p[i*4+1]<<16|(U32)p[i*4+2]<<8|p[i*4+3];
 for(i=16;i<64;i++){U32 s0=IA_ROR(w[i-15],7)^IA_ROR(w[i-15],18)^(w[i-15]>>3),s1=IA_ROR(w[i-2],17)^IA_ROR(w[i-2],19)^(w[i-2]>>10);w[i]=w[i-16]+s0+w[i-7]+s1;}
 a=s->h[0];b=s->h[1];c=s->h[2];d=s->h[3];e=s->h[4];f=s->h[5];g=s->h[6];h=s->h[7];
 for(i=0;i<64;i++){t1=h+(IA_ROR(e,6)^IA_ROR(e,11)^IA_ROR(e,25))+((e&f)^(~e&g))+ia_k256[i]+w[i];t2=(IA_ROR(a,2)^IA_ROR(a,13)^IA_ROR(a,22))+((a&b)^(a&c)^(b&c));h=g;g=f;f=e;e=d+t1;d=c;c=b;b=a;a=t1+t2;}
 s->h[0]+=a;s->h[1]+=b;s->h[2]+=c;s->h[3]+=d;s->h[4]+=e;s->h[5]+=f;s->h[6]+=g;s->h[7]+=h;}
static void ia_sha_init(IA_SHA*s){static const U32 iv[8]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};ia_mcpy(s->h,iv,32);s->n=0;s->fill=0;}
static void ia_sha_add(IA_SHA*s,const void*data,U32 n){const U8*p=data;s->n+=n;
 while(n){U32 k=64-s->fill;if(k>n)k=n;ia_mcpy(s->buf+s->fill,p,k);s->fill+=k;p+=k;n-=k;if(s->fill==64){ia_sha_block(s,s->buf);s->fill=0;}}}
static void ia_sha_done(IA_SHA*s,U8 out[32]){U64 bits=s->n*8;U8 pad=0x80,z=0;U8 len[8];U32 i;
 ia_sha_add(s,&pad,1);while(s->fill!=56)ia_sha_add(s,&z,1);
 for(i=0;i<8;i++)len[i]=(U8)(bits>>(56-8*i));ia_sha_add(s,len,8);
 for(i=0;i<8;i++){out[i*4]=(U8)(s->h[i]>>24);out[i*4+1]=(U8)(s->h[i]>>16);out[i*4+2]=(U8)(s->h[i]>>8);out[i*4+3]=(U8)s->h[i];}}

static U8 ia_io[16384] __attribute__((aligned(16)));
/* SHA-256 and size of a file; 0 if unreadable or larger than IA_MAX_FILE. */
static int ia_hash_file(const W*p,U8 out[32],U32*size){IA_SHA s;H f;U32 n,total=0;int ok=1;
 f=CreateFileW(p,0x80000000u,1,0,3,0x80,0);if(f==BAD)return 0;ia_sha_init(&s);
 for(;;){n=0;if(!ReadFile(f,ia_io,sizeof ia_io,&n,0)){ok=0;break;}if(!n)break;total+=n;if(total>IA_MAX_FILE){ok=0;break;}ia_sha_add(&s,ia_io,n);}
 CloseHandle(f);if(!ok)return 0;ia_sha_done(&s,out);if(size)*size=total;return 1;}
static int ia_hexval(int c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;}
static int ia_unhex(const char*s,U8*out,U32 n){U32 i;for(i=0;i<n;i++){int a=ia_hexval(s[2*i]),b=ia_hexval(s[2*i+1]);if(a<0||b<0)return 0;out[i]=(U8)(a<<4|b);}return 1;}
static void ia_tohex(const U8*in,U32 n,char*out){static const char d[]="0123456789abcdef";U32 i;for(i=0;i<n;i++){out[2*i]=d[in[i]>>4];out[2*i+1]=d[in[i]&15];}out[2*n]=0;}

/* Whole small file into buf (NUL-terminated); returns bytes or -1. */
static int ia_read_small(const W*p,char*buf,U32 cap){H f=CreateFileW(p,0x80000000u,1,0,3,0x80,0);U32 n=0,total=0;
 if(f==BAD)return -1;while(total+1<cap&&ReadFile(f,buf+total,cap-1-total,&n,0)&&n)total+=n;
 n=0;if(total+1>=cap&&ReadFile(f,ia_io,1,&n,0)&&n){CloseHandle(f);return -1;}  /* too big */
 CloseHandle(f);buf[total]=0;return (int)total;}
/* Write a new file through "<p>.pending": write, flush, read back, rename. */
static int ia_write_verified(const W*p,const void*data,U32 size){W tmp[300];H f;U32 n=0;int ok;U8 a[32],b[32];IA_SHA s;U32 got;
 ia_cat(ia_cat(tmp,p),L".pending");ia_delete(tmp);
 f=CreateFileW(tmp,0x40000000u,0,0,2,0x80,0);if(f==BAD)return 0;
 ok=WriteFile(f,data,size,&n,0)&&n==size;if(!FlushFileBuffers(f))ok=0;if(!CloseHandle(f))ok=0;
 ia_sha_init(&s);ia_sha_add(&s,data,size);ia_sha_done(&s,a);
 if(!ok||!ia_hash_file(tmp,b,&got)||got!=size||ia_mcmp(a,b,32)){ia_delete(tmp);return 0;}
 if(!ia_delete(p)||!MoveFileW(tmp,p)){ia_delete(tmp);return 0;}
 return ia_hash_file(p,b,&got)&&got==size&&!ia_mcmp(a,b,32);}
/* Plain read/write copy, for file systems without CopyFileW (the emulator's shared folder). */
static int ia_copy_plain(const W*src,const W*dst){H a=CreateFileW(src,0x80000000u,1,0,3,0x80,0),b;U32 n,w;int ok=1;
 if(a==BAD)return 0;b=CreateFileW(dst,0x40000000u,0,0,2,0x80,0);if(b==BAD){CloseHandle(a);return 0;}
 for(;;){n=0;if(!ReadFile(a,ia_io,sizeof ia_io,&n,0)){ok=0;break;}if(!n)break;if(!WriteFile(b,ia_io,n,&w,0)||w!=n){ok=0;break;}}
 if(!FlushFileBuffers(b))ok=0;CloseHandle(a);if(!CloseHandle(b))ok=0;return ok;}
/* Copy src to dst through "<dst>.pending" and check dst has the expected hash. */
static int ia_copy_try(const W*src,const W*dst,const U8 want[32],U32 want_size,int plain){W tmp[300];U8 h[32];U32 got;
 ia_cat(ia_cat(tmp,dst),L".pending");ia_delete(tmp);
 if(!(plain?ia_copy_plain(src,tmp):CopyFileW(src,tmp,0))){ia_delete(tmp);return 0;}ia_writable(tmp);
 if(!ia_hash_file(tmp,h,&got)||got!=want_size||ia_mcmp(h,want,32)){ia_delete(tmp);return 0;}
 if(!ia_delete(dst)||!MoveFileW(tmp,dst)){ia_delete(tmp);return 0;}
 return ia_hash_file(dst,h,&got)&&got==want_size&&!ia_mcmp(h,want,32);}
/* CopyFileW (the path proven on the car), then the same again with a plain
 * read/write copy if any step failed. */
static int ia_copy_verified(const W*src,const W*dst,const U8 want[32],U32 want_size){
 return ia_copy_try(src,dst,want,want_size,0)||ia_copy_try(src,dst,want,want_size,1);}
static int ia_file_is(const W*p,const U8 want[32],U32 want_size){U8 h[32];U32 got;return ia_hash_file(p,h,&got)&&got==want_size&&!ia_mcmp(h,want,32);}

/* ---- manifest.txt: "version=<text>" then "<name> <size> <sha256hex>" lines ----
 * Names are plain file names (no path separators, no "..", <= 47 chars). */
#define IA_MAX_ENTRIES 24
typedef struct{char name[48];U32 size;U8 sha[32];} IA_ENTRY;
typedef struct{char version[32];U32 count;IA_ENTRY e[IA_MAX_ENTRIES];} IA_MANIFEST;
static int ia_name_ok(const char*n){U32 i=0;if(!n[0]||n[0]=='.')return 0;for(;n[i];i++){char c=n[i];if(i>=47||c=='\\'||c=='/'||c==':'||c<33||c>126)return 0;}return 1;}
static int ia_manifest_parse(const char*t,IA_MANIFEST*m){const char*p=t;ia_mset(m,0,sizeof*m);
 while(*p){const char*e=p;U32 i;while(*e&&*e!='\n')e++;
  if(e>p&&!(e-p==1&&*p=='\r')){
   if(!ia_mcmp(p,"version=",8)){for(i=0;p+8+i<e&&p[8+i]!='\r'&&i<31;i++)m->version[i]=p[8+i];}
   else{IA_ENTRY*x;const char*q=p;U32 v=0;if(m->count>=IA_MAX_ENTRIES)return 0;x=&m->e[m->count];
    for(i=0;q<e&&*q!=' ';q++,i++){if(i>=47)return 0;x->name[i]=*q;}x->name[i]=0;if(!ia_name_ok(x->name)||q>=e)return 0;q++;
    if(*q<'0'||*q>'9')return 0;while(q<e&&*q>='0'&&*q<='9'){v=v*10+(U32)(*q-'0');if(v>IA_MAX_FILE)return 0;q++;}x->size=v;
    if(q>=e||*q!=' ')return 0;q++;if(e-q<64||!ia_unhex(q,x->sha,32))return 0;m->count++;}}
  p=*e?e+1:e;}
 return m->count>0;}
static int ia_manifest_load(const W*p,IA_MANIFEST*m){static char t[4096];return ia_read_small(p,t,sizeof t)>0&&ia_manifest_parse(t,m);}
static const IA_ENTRY*ia_manifest_find(const IA_MANIFEST*m,const char*name){U32 i;for(i=0;i<m->count;i++){const char*a=m->e[i].name,*b=name;while(*a&&*a==*b){a++;b++;}if(!*a&&!*b)return &m->e[i];}return 0;}

/* Append one line to a log file (ASCII; no BOM, so it reads anywhere). */
static void ia_log(const W*p,const char*line){H f=CreateFileW(p,0x40000000u,1,0,4,0x80,0);U32 n=0,len=0;
 {char buf[520];while(line[len]&&len<512){buf[len]=line[len];len++;}buf[len++]='\r';buf[len++]='\n';   /* one write per line */
  if(f==BAD)return;SetFilePointer(f,0,0,2);WriteFile(f,buf,len,&n,0);FlushFileBuffers(f);CloseHandle(f);}}
static char*ia_utoa(char*p,U32 v){char t[12];int k=0;do t[k++]=(char)('0'+v%10);while(v/=10);while(k)*p++=t[--k];*p=0;return p;}
static char*ia_scat(char*p,const char*s){while(*s)*p++=*s++;*p=0;return p;}
static char*ia_sappend(char*p,const char*s){while(*p)p++;return ia_scat(p,s);}   /* p += s */
#endif
