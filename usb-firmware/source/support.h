/* ARM Windows CE collector. Internal paths are read-only; writes confined to DiskB.
 * Freestanding: no CRT, scripts, registry changes, driver IOCTLs or raw storage I/O.
 */
typedef unsigned int U32;
typedef unsigned short W;
typedef void *H;
typedef unsigned long long U64;
#define BAD ((H)0xffffffffu)
#define DIR 0x10u
#define EXPORT __attribute__((used))
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int ReadFile(H,void*,U32,U32*,void*);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int CloseHandle(H);
extern int FlushFileBuffers(H);
extern int CreateDirectoryW(const W*,void*);
extern U32 GetFileAttributesW(const W*);
extern U32 GetLastError(void);
extern U32 GetModuleFileNameW(H,W*,U32);
extern H GetModuleHandleW(const W*);
extern void *GetProcAddressW(H,const W*);
extern int MessageBoxW(H,const W*,const W*,U32);
extern void ExitThread(U32);
typedef struct {U32 attr,time[6],high,low,oid;W name[260];} FIND;
extern H FindFirstFileW(const W*,FIND*);
extern int FindNextFileW(H,FIND*);
extern int FindClose(H);
typedef struct {U32 style;void *proc;int cls,win;H instance,icon,cursor,brush;const W *menu,*name;} WC;
typedef struct {H hwnd;U32 msg,wp,lp,time;int x,y;} MSG;
extern U32 RegisterClassW(const WC*);
extern H CreateWindowExW(U32,const W*,const W*,U32,int,int,int,int,H,H,H,void*);
extern int DefWindowProcW(H,U32,U32,U32);
extern int ShowWindow(H,int);
extern int DestroyWindow(H);
extern int SetWindowTextW(H,const W*);
extern int PeekMessageW(MSG*,H,U32,U32,U32);
extern int TranslateMessage(const MSG*);
extern int DispatchMessageW(const MSG*);
#define LIT(s) ((const W*)L##s)
static W run[260];static H logh=BAD,win=0,statuswin=0;
static U32 copied,failed,stopped,logbad;
static unsigned char buffer[65536] __attribute__((aligned(32)));
static unsigned char regdata[16384] __attribute__((aligned(32)));
static void zero(void *p,U32 n){unsigned char *q=p;while(n--)*q++=0;}
void *memset(void *p,int c,U32 n){unsigned char*q=p;while(n--)*q++=(unsigned char)c;return p;}
void *memcpy(void *p,const void*s,U32 n){unsigned char*q=p;const unsigned char*r=s;while(n--)*q++=*r++;return p;}
static U32 len(const W*s){U32 n=0;while(s[n])n++;return n;}
static int prefix(const W*s,const W*p){while(*p)if(*s++!=*p++)return 0;return 1;}
static int join(W *out,const W*a,const W*b){U32 na=len(a),nb=len(b),i;if(na+nb+2>=260)return 0;for(i=0;i<na;i++)out[i]=a[i];out[na++]=92;for(i=0;i<=nb;i++)out[na+i]=b[i];return 1;}
static void hex(W*out,U32 v){const W*d=LIT("0123456789ABCDEF");U32 i;for(i=0;i<8;i++)out[i]=d[(v>>(28-i*4))&15];out[8]=0;}
static void logw(const W*s){U32 n=len(s)*2,w;if(logh!=BAD&&(!WriteFile(logh,s,n,&w,0)||w!=n))logbad=1;}
static void logn(U32 n){W h[9];hex(h,n);logw(LIT("0x"));logw(h);}
static void line(const W*s){logw(s);logw(LIT("\r\n"));if(logh!=BAD&&!FlushFileBuffers(logh))logbad=1;}
static void error(const W*action,const W*path,U32 code){logw(action);logw(LIT(" "));logw(path);logw(LIT(" error="));logn(code);line(LIT(""));}
static int outpath(const W*p){return prefix(p,LIT("\\DiskB\\Azera-firmware-backup\\Run"))&&prefix(p,run)&&p[len(run)]==92;}
static int sourcepath(const W*p){return prefix(p,LIT("\\Windows\\"))||prefix(p,LIT("\\Program Files\\"));}
static H createout(const W*p){if(!outpath(p))return BAD;return CreateFileW(p,0x40000000u,1,0,1,0x80000080u,0);}
static int mkdirout(const W*p){if(!outpath(p))return 0;return CreateDirectoryW(p,0)||GetLastError()==183;}
static int proc(H h,U32 m,U32 w,U32 l){if(m==0x10||(m==0x111&&(w&65535)==1)){stopped=1;return 0;}return DefWindowProcW(h,m,w,l);}
static void pump(const W*p){MSG m;if(statuswin)SetWindowTextW(statuswin,p);while(PeekMessageW(&m,0,0,0,1)){if(m.msg==0x12)stopped=1;TranslateMessage(&m);DispatchMessageW(&m);}}
static void ui(void){WC c;zero(&c,sizeof c);c.proc=(void*)proc;c.instance=GetModuleHandleW(0);c.brush=(H)6;c.name=LIT("AzeraReadOnlyCollector");if(!RegisterClassW(&c))return;
 win=CreateWindowExW(0,c.name,LIT("Azera Firmware Reader"),0x10c00000,30,45,650,280,0,0,c.instance,0);if(!win)return;
 statuswin=CreateWindowExW(0,LIT("STATIC"),LIT("Collecting system information..."),0x50000000,15,30,610,120,win,0,c.instance,0);
 CreateWindowExW(0,LIT("BUTTON"),LIT("Stop collection"),0x50000000,170,175,260,45,win,(H)1,c.instance,0);ShowWindow(win,5);pump(LIT("Preparing USB output..."));}
