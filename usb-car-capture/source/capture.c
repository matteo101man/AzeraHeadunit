/* AzeraCarCapture: guided in-car capture of the ORIGINAL factory software's own logs.
 * Runs from \DiskB beside the running OEM apps (CE Desktop button). Writes only to \DiskB\Azera-capture-results.
 * Internal changes are transient switches, all restored at Finish and all reset by a reboot:
 *  - dbg_log.dll "DBG1:" IOCTL 0x223C00 start / 0x223C04 stop (factory system-wide debug-output saver;
 *    the driver itself writes \DiskA3\debug_log\debugN_<date>.txt, exactly as the factory menu in HMA2Navi does).
 *  - btNeoP hidden "CEngMode" window, WM_COMMAND 0x408 "Log Output" toggle (raw Parrot module lines, 0x89A98).
 *  - Optional: HGAMedia's LibComm debug table entry 0 "DEBUG ALL" (lCommSetDebugMsgStatus(0) equivalent),
 *    written only after validating LibComm's object at RVA 0x4084 (vtable RVA 0x31D4) and a 49-entry 0/1 table.
 * Never opens COM ports, never writes DiskA/DiskA2/registry, never starts or stops processes.
 */
typedef unsigned int U32;
typedef unsigned short W;
typedef void *H;
typedef unsigned long long U64;
#define BAD ((H)0xffffffffu)
#define DIR 0x10u
#define EXPORT __attribute__((used))
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern U32 GetFileSize(H,U32*);
extern int ReadFile(H,void*,U32,U32*,void*);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern int CreateDirectoryW(const W*,void*);
extern U32 GetFileAttributesW(const W*);
extern U32 GetLastError(void);
extern U32 GetModuleFileNameW(H,W*,U32);
extern H GetModuleHandleW(const W*);
extern H LoadLibraryW(const W*);
extern void *GetProcAddressW(H,const W*);
extern void ExitThread(U32);
extern int DeviceIoControl(H,U32,void*,U32,void*,U32,U32*,void*);
extern H FindWindowW(const W*,const W*);
extern int PostMessageW(H,U32,U32,U32);
extern int SendMessageW(H,U32,U32,U32);
extern void OutputDebugStringW(const W*);
extern U32 GetTickCount(void);
extern void GetLocalTime(W*);
extern void Sleep(U32);
extern H OpenProcess(U32,int,U32);
extern int ReadProcessMemory(H,const void*,void*,U32,U32*);
extern int WriteProcessMemory(H,void*,const void*,U32,U32*);
extern int GetSystemMetrics(int);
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
extern int SetWindowPos(H,H,int,int,int,int,U32);
extern int EnableWindow(H,int);
extern int GetMessageW(MSG*,H,U32,U32);
extern int PeekMessageW(MSG*,H,U32,U32,U32);
extern int TranslateMessage(const MSG*);
extern int DispatchMessageW(const MSG*);
extern void PostQuitMessage(int);
extern U32 SetTimer(H,U32,U32,void*);
extern int KillTimer(H,U32);
extern H CreateFontIndirectW(const void*);
extern H CreateSolidBrush(U32);
#define LIT(s) ((const W*)L##s)
/* Emulator-only build (build.py --test): CERF has one shared folder, mounted as DiskA in OEM-app mode. */
#ifdef CAPTURE_TEST
#define DRIVE L"\\DiskA\\__capture"
#elif defined(CAPTURE_INTERNAL)
#define DRIVE L"\\DiskA3\\GMarketCapture"
#else
#define DRIVE L"\\DiskB"
#endif
#define WD(s) ((const W*)(DRIVE s))

/* ---------- small freestanding helpers ---------- */
void *memset(void *p,int c,U32 n){unsigned char*q=p;while(n--)*q++=(unsigned char)c;return p;}
void *memcpy(void *p,const void*s,U32 n){unsigned char*q=p;const unsigned char*r=s;while(n--)*q++=*r++;return p;}
static void zero(void *p,U32 n){memset(p,0,n);}
static U32 len(const W*s){U32 n=0;while(s[n])n++;return n;}
static int prefix(const W*s,const W*p){while(*p)if(*s++!=*p++)return 0;return 1;}
static W lower(W c){return c>=65&&c<=90?c+32:c;}
static int ieq(const W*a,const W*b){while(*a&&lower(*a)==lower(*b)){a++;b++;}return lower(*a)==lower(*b);}
static int join(W *out,const W*a,const W*b){U32 na=len(a),nb=len(b),i;if(na+nb+2>=260)return 0;for(i=0;i<na;i++)out[i]=a[i];out[na++]=92;for(i=0;i<=nb;i++)out[na+i]=b[i];return 1;}
static void cat(W*out,U32 cap,const W*s){U32 n=len(out);while(*s&&n+1<cap)out[n++]=*s++;out[n]=0;}
static void hex(W*out,U32 v){const W*d=LIT("0123456789ABCDEF");U32 i;for(i=0;i<8;i++)out[i]=d[(v>>(28-i*4))&15];out[8]=0;}
static void dec(W*out,U32 v,U32 width){W t[12];U32 n=0,i;do{t[n++]=(W)(48+v%10);v/=10;}while(v);while(n<width)t[n++]=48;for(i=0;i<n;i++)out[i]=t[n-1-i];out[n]=0;}
static void catn(W*out,U32 cap,U32 v,U32 width){W t[12];dec(t,v,width);cat(out,cap,t);}

/* ---------- report on USB ---------- */
static W run[260];static H logh=BAD;static U32 logbad;
static void logw(const W*s){U32 n=len(s)*2,w;if(logh!=BAD&&(!WriteFile(logh,s,n,&w,0)||w!=n))logbad=1;}
static void logn(U32 n){W h[9];hex(h,n);logw(LIT("0x"));logw(h);}
static void line(const W*s){logw(s);logw(LIT("\r\n"));}
static void error(const W*action,const W*path,U32 code){logw(action);logw(LIT(" "));logw(path);logw(LIT(" error="));logn(code);line(LIT(""));}
static void stamp(W*out,U32 cap){W t[8];GetLocalTime(t);/* year month dow day hour min sec ms */
 out[0]=0;catn(out,cap,t[0],4);cat(out,cap,LIT("-"));catn(out,cap,t[1],2);cat(out,cap,LIT("-"));catn(out,cap,t[3],2);cat(out,cap,LIT(" "));
 catn(out,cap,t[4],2);cat(out,cap,LIT(":"));catn(out,cap,t[5],2);cat(out,cap,LIT(":"));catn(out,cap,t[6],2);cat(out,cap,LIT("."));catn(out,cap,t[7],3);
 cat(out,cap,LIT(" tick="));catn(out,cap,GetTickCount(),1);}
/* Marker goes to BOTH the factory debug log (inline with OEM lines) and our report. */
static void mark(const W*what,const W*detail){W m[600];m[0]=0;cat(m,600,LIT("[AZERA-CAPTURE] "));{W s[64];stamp(s,64);cat(m,600,s);}
 cat(m,600,LIT(" "));cat(m,600,what);if(detail){cat(m,600,LIT(": "));cat(m,600,detail);}cat(m,600,LIT("\r\n"));OutputDebugStringW(m);logw(m);if(logh!=BAD)FlushFileBuffers(logh);}

/* ---------- UI: G Market style (dark panel, large cards, content left of x=740) ---------- */
extern H BeginPaint(H,void*);
extern int EndPaint(H,const void*);
extern int FillRect(H,const void*,H);
extern int DeleteObject(H);
extern H SelectObject(H,H);
extern int SetBkMode(H,int);
extern U32 SetTextColor(H,U32);
extern int DrawTextW(H,const W*,int,void*,U32);
extern int InvalidateRect(H,const void*,int);
extern int GetWindowLongW(H,int);
extern H SetCapture(H);
extern int ReleaseCapture(void);
extern int GetWindowTextW(H,W*,int);
extern int GetClientRect(H,void*);
#define RGB(r,g,b) ((U32)(r)|((U32)(g)<<8)|((U32)(b)<<16))
#define C_BG RGB(9,20,34)
#define C_PANEL RGB(16,31,46)
#define C_CARD RGB(23,40,57)
#define C_PRESSED RGB(34,65,78)
#define C_TEAL RGB(77,224,198)
#define C_RED RGB(242,143,143)
#define C_AMBER RGB(242,190,100)
#define C_BLUE RGB(125,174,195)
#define C_WHITE RGB(239,248,255)
#define C_SOFT RGB(215,232,246)
#define C_MUTED RGB(115,135,151)
#define CW 732 /* content width from x=8: nothing past x=740 (headunit clips the right edge) */
static H win,btn[8],fonts[3],pressed,modalwin;static int busy,stopped,phase,attop=1,sw=800,sh=480;
static W head[96],body[720];
enum{ID_START=10,ID_BASIC,ID_EXIT,ID_DONE=20,ID_SKIP,ID_PROBLEM,ID_MOVE,ID_FINISH};
static void pump(void){MSG m;while(PeekMessageW(&m,0,0,0,1)){if(m.msg==0x12)stopped=1;TranslateMessage(&m);DispatchMessageW(&m);}}
static void copyw(W*out,U32 cap,const W*s){out[0]=0;cat(out,cap,s);}
static void say(const W*s){copyw(body,720,s);if(win)InvalidateRect(win,0,0);pump();}
static void heading(const W*s){copyw(head,96,s);if(win)InvalidateRect(win,0,0);}
static void fill(H dc,int x,int y,int w,int h,U32 c){int r[4];H b=CreateSolidBrush(c);r[0]=x;r[1]=y;r[2]=x+w;r[3]=y+h;if(b){FillRect(dc,r,b);DeleteObject(b);}}
static void text(H dc,const W*s,int x,int y,int w,int h,int f,U32 c,U32 flags){int r[4];H old=fonts[f]?SelectObject(dc,fonts[f]):0;r[0]=x;r[1]=y;r[2]=x+w;r[3]=y+h;SetBkMode(dc,1);SetTextColor(dc,c);DrawTextW(dc,s,-1,r,flags);if(old)SelectObject(dc,old);}
static void makefonts(void){int i,j;const W*face=LIT("HDBa1");for(i=0;i<3;i++)if(!fonts[i]){unsigned char lf[92];zero(lf,sizeof lf);*(int*)lf=-(i==0?34:i==1?23:17);*(int*)(lf+16)=i<2?700:400;lf[26]=4;for(j=0;face[j];j++)((W*)(lf+28))[j]=face[j];fonts[i]=CreateFontIndirectW(lf);}}
static U32 accent(int id){if(id==7||id==ID_FINISH||(id==ID_EXIT&&phase!=2))return C_RED;if(id==ID_PROBLEM||id==ID_BASIC)return C_AMBER;if(id==ID_SKIP||id==ID_MOVE)return C_BLUE;return C_TEAL;}
static int card(H h,U32 m,U32 w,U32 l){int id=GetWindowLongW(h,-12),r[4];
 if(m==0x14)return 1;
 if(m==0x201){pressed=h;SetCapture(h);InvalidateRect(h,0,0);return 0;}
 if(m==0x202){int x=(short)(l&65535),y=(short)(l>>16),was=pressed==h;pressed=0;ReleaseCapture();InvalidateRect(h,0,0);GetClientRect(h,r);
  if(was&&x>=0&&y>=0&&x<r[2]&&y<r[3])PostMessageW(id<10?modalwin:win,0x111,(U32)id,0);return 0;}
 if(m==0xf){unsigned char ps[64] __attribute__((aligned(8)));W t[40];H dc=BeginPaint(h,ps);GetClientRect(h,r);
  fill(dc,0,0,r[2],r[3],pressed==h?C_PRESSED:C_CARD);fill(dc,0,0,6,r[3],accent(id));t[0]=0;GetWindowTextW(h,t,40);
  text(dc,t,6,0,r[2]-6,r[3],r[3]>=80?0:1,busy&&id>=10?C_MUTED:C_WHITE,0x25);EndPaint(h,ps);return 0;}
 return DefWindowProcW(h,m,w,l);}
/* Large-button modal replacing MessageBoxW, placed at x 24..584. Closing or Esc answers No. */
static const W*modaltext;static int modalyesno;static volatile U32 modalresult;
static int modalproc(H h,U32 m,U32 w,U32 l){
 if(m==0x14)return 1;
 if(m==0xf){unsigned char ps[64] __attribute__((aligned(8)));H dc=BeginPaint(h,ps);
  fill(dc,0,0,560,340,C_PANEL);fill(dc,0,0,560,4,C_TEAL);fill(dc,24,22,4,36,C_TEAL);
  text(dc,modalyesno?LIT("Confirm"):LIT("Car Capture"),38,18,500,40,0,C_WHITE,0x20);
  text(dc,modaltext,24,72,512,146,len(modaltext)<120?1:2,C_SOFT,0x10);EndPaint(h,ps);return 0;}
 if(m==0x111){U32 id=w&65535;if(id==1||id==2||id==6||id==7)modalresult=id;return 0;}
 if((m==0x100&&w==27)||m==0x10){modalresult=modalyesno?7:1;return 0;}
 return DefWindowProcW(h,m,w,l);}
static int classes(void){static int done;WC c;if(done==3)return 1;zero(&c,sizeof c);c.instance=GetModuleHandleW(0);
 if(!(done&1)){c.proc=(void*)card;c.name=LIT("AzeraCapCard");if(RegisterClassW(&c))done|=1;}
 if(!(done&2)){c.proc=(void*)modalproc;c.name=LIT("AzeraCapModal");if(RegisterClassW(&c))done|=2;}
 return done==3;}
static H makecard(H parent,const W*t,U32 id,int x,int y,int w,int h){return CreateWindowExW(0,LIT("AzeraCapCard"),t,0x50000000,x,y,w,h,parent,(H)id,GetModuleHandleW(0),0);}
static int ask(const W*s,int yesno){MSG m;U32 r;int quit=0;
 if(modalwin)return yesno?7:1;makefonts();if(!classes())return yesno?7:1;
 modaltext=s;modalyesno=yesno;modalresult=0;pressed=0;
 modalwin=CreateWindowExW(8,LIT("AzeraCapModal"),LIT("Azera Car Capture"),0x90000000,24,70,560,340,0,0,GetModuleHandleW(0),0);
 if(!modalwin)return yesno?7:1;
 if(yesno){makecard(modalwin,LIT("Yes"),6,24,226,248,90);makecard(modalwin,LIT("No"),7,288,226,248,90);}
 else makecard(modalwin,LIT("OK"),1,156,226,248,90);
 while(!modalresult){if(GetMessageW(&m,0,0,0)<=0){quit=1;break;}TranslateMessage(&m);DispatchMessageW(&m);}
 r=modalresult;DestroyWindow(modalwin);modalwin=0;pressed=0;if(quit){stopped=1;PostQuitMessage(0);}
 return yesno?(!quit&&r==6?6:7):1;}

/* ---------- read-only copy DiskA3 -> USB ---------- */
static unsigned char buffer[65536],regdata[16384];static U32 copied,failed,copiedbytes;
static U32 freea3(void);
static int outpath(const W*p){return prefix(p,run)&&p[len(run)]==92;}
static H createout(const W*p){if(!outpath(p))return BAD;return CreateFileW(p,0x40000000u,1,0,1,0x80,0);}
static int mkdirout(const W*p){if(!outpath(p))return 0;return CreateDirectoryW(p,0)||GetLastError()==183;}
static int copyone(const W*s,const W*d){H src,dst;U32 nr,nw,code=0,size;int ok=1;W opaque[260];
 /* Snapshot bytes stay intact, but no captured image/audio keeps a playable
  * extension. Apply this to every file, not an incomplete media allowlist. */
 if(len(d)+6>=260){failed++;error(LIT("OUTPUT PATH TOO LONG"),d,0);return 0;}
 opaque[0]=0;cat(opaque,260,d);cat(opaque,260,LIT(".azcap"));d=opaque;
 if(!prefix(s,LIT("\\DiskA3\\"))){failed++;error(LIT("REFUSED source"),s,0);return 0;}
 src=CreateFileW(s,0x80000000u,3,0,3,0x80,0);if(src==BAD){failed++;error(LIT("OPEN FAILED"),s,GetLastError());return 0;}
 size=GetFileSize(src,0);if(size>32u*1024*1024||copiedbytes+size>256u*1024*1024){CloseHandle(src);failed++;error(LIT("SKIPPED over size cap"),s,size);return 0;}
#ifdef CAPTURE_INTERNAL
 {U32 free=freea3();if(free==0xffffffffu||free<size+8u*1024*1024){CloseHandle(src);failed++;error(LIT("SKIPPED internal storage reserve"),s,free);return 0;}}
#endif
 dst=createout(d);if(dst==BAD){code=GetLastError();CloseHandle(src);failed++;error(LIT("CREATE FAILED"),d,code);if(code==112||code==39||code==21||code==1167)stopped=1;return 0;}
 for(;;){pump();if(!ReadFile(src,buffer,sizeof buffer,&nr,0)){ok=0;code=GetLastError();break;}if(!nr)break;if(!WriteFile(dst,buffer,nr,&nw,0)||nw!=nr){ok=0;code=GetLastError();break;}copiedbytes+=nr;}
 if(ok&&!FlushFileBuffers(dst)){ok=0;code=GetLastError();}CloseHandle(dst);CloseHandle(src);
 if(ok){copied++;logw(LIT("COPIED "));logw(s);logw(LIT(" bytes="));logn(size);line(LIT(""));logw(LIT("SAVED AS "));line(d);}else{failed++;error(LIT("INCOMPLETE OUTPUT FILE (kept)"),d,code);}return ok;}
static void copytree(const W*s,const W*d,U32 depth){FIND f;W pattern[260],ss[260],dd[260];H h;U32 count=0;
 /* Never recurse into the internal recorder or its previous results. */
 if(prefix(s,LIT("\\DiskA3\\GMarketCapture"))&&(s[len(LIT("\\DiskA3\\GMarketCapture"))]==0||s[len(LIT("\\DiskA3\\GMarketCapture"))]==92))return;
 if(stopped||depth>12)return;if(!mkdirout(d)){failed++;error(LIT("DIRECTORY FAILED"),d,GetLastError());return;}
 if(!join(pattern,s,LIT("*")))return;h=FindFirstFileW(pattern,&f);if(h==BAD){error(LIT("EMPTY OR UNREADABLE"),s,GetLastError());return;}
 do{if(f.name[0]==46&&(f.name[1]==0||(f.name[1]==46&&f.name[2]==0)))continue;if(!join(ss,s,f.name)||!join(dd,d,f.name)){failed++;continue;}
  if(f.attr&DIR)copytree(ss,dd,depth+1);else copyone(ss,dd);}while(!stopped&&++count<20000&&FindNextFileW(h,&f));FindClose(h);}
static U32 logsize(void){FIND f;H h=FindFirstFileW(LIT("\\DiskA3\\debug_log\\*"),&f);U32 total=0;if(h==BAD)return 0;do{if(!(f.attr&DIR))total+=f.low;}while(FindNextFileW(h,&f));FindClose(h);return total;}
static void *optional(const W*name){return GetProcAddressW(GetModuleHandleW(LIT("coredll.dll")),name);}
static U32 freea3(void){U64 a=0,t=0,f=0;int(*disk)(const W*,U64*,U64*,U64*)=optional(LIT("GetDiskFreeSpaceExW"));if(!disk||!disk(LIT("\\DiskA3"),&a,&t,&f))return 0xffffffffu;return a>0xffffffffu?0xffffffffu:(U32)a;}

/* ---------- read-only environment snapshot ---------- */
static void rawhex(const unsigned char*p,U32 n){W q[3];const W*dig=LIT("0123456789ABCDEF");U32 i;q[2]=0;for(i=0;i<n;i++){q[0]=dig[p[i]>>4];q[1]=dig[p[i]&15];logw(q);}line(LIT(""));}
typedef int(*RO)(H,const W*,U32,U32,H*);typedef int(*RV)(H,U32,W*,U32*,U32*,U32*,unsigned char*,U32*);typedef int(*RK)(H,U32,W*,U32*,U32*,W*,U32*,void*);typedef int(*RC)(H);
static RO ro;static RV rv;static RK rk;static RC rc;static U32 regkeys;
static void regtree(H root,const W*path,U32 depth){H key;U32 i,n,bytes,type;W name[260],child[260];int r;if(stopped||depth>16||regkeys>20000)return;r=ro(root,path,0,0x20019,&key);if(r){error(LIT("REG OPEN FAILED"),path,(U32)r);return;}
 regkeys++;logw(LIT("["));logw(path);line(LIT("]"));
 for(i=0;i<4096;i++){n=259;bytes=sizeof regdata;type=0;r=rv(key,i,name,&n,0,&type,regdata,&bytes);if(r==259)break;if(r||bytes>sizeof regdata){error(LIT("REG VALUE SKIPPED"),path,(U32)(r?r:234));continue;}name[n<260?n:259]=0;logw(name);logw(LIT(" type="));logn(type);logw(LIT(" data="));rawhex(regdata,bytes);}
 for(i=0;i<4096;i++){n=259;r=rk(key,i,name,&n,0,0,0,0);if(r==259)break;if(r)continue;name[n<260?n:259]=0;if(join(child,path,name))regtree(root,child,depth+1);if(!(regkeys&63))pump();}rc(key);}
static void registry(void){ro=optional(LIT("RegOpenKeyExW"));rv=optional(LIT("RegEnumValueW"));rk=optional(LIT("RegEnumKeyExW"));rc=optional(LIT("RegCloseKey"));if(!ro||!rv||!rk||!rc){line(LIT("Registry read APIs unavailable"));return;}
 line(LIT("== HKLM (read-only) =="));regtree((H)0x80000002u,LIT(""),0);line(LIT("== HKCU (read-only) =="));regtree((H)0x80000001u,LIT(""),0);}
/* Toolhelp (toolhelp.dll): PROCESSENTRY32 564 bytes, MODULEENTRY32 1068 bytes on CE. */
typedef H(*SNAP)(U32,U32);typedef int(*WALK)(H,void*);typedef int(*CLOSESNAP)(H);
static SNAP snap;static WALK pfirst,pnext,mfirst,mnext;static CLOSESNAP closesnap;
static int toolhelp(void){H t=LoadLibraryW(LIT("toolhelp.dll"));if(!t)return 0;snap=GetProcAddressW(t,LIT("CreateToolhelp32Snapshot"));pfirst=GetProcAddressW(t,LIT("Process32First"));pnext=GetProcAddressW(t,LIT("Process32Next"));
 mfirst=GetProcAddressW(t,LIT("Module32First"));mnext=GetProcAddressW(t,LIT("Module32Next"));closesnap=GetProcAddressW(t,LIT("CloseToolhelp32Snapshot"));return snap&&pfirst&&pnext&&mfirst&&mnext&&closesnap;}
static U32 processes(const W*want){unsigned char e[564];H s;U32 found=0;if(!snap)return 0;s=snap(2,0);if(s==BAD)return 0;zero(e,sizeof e);*(U32*)e=564;
 if(pfirst(s,e))do{if(!want){logw(LIT("PROCESS pid="));logn(*(U32*)(e+8));logw(LIT(" "));line((W*)(e+36));}else if(ieq((W*)(e+36),want))found=*(U32*)(e+8);*(U32*)e=564;}while(pnext(s,e));closesnap(s);return found;}
static U32 modulebase(U32 pid,const W*want){unsigned char e[1068];H s;U32 base=0;if(!snap)return 0;s=snap(8,pid);if(s==BAD)return 0;zero(e,sizeof e);*(U32*)e=1068;
 if(mfirst(s,e))do{if(ieq((W*)(e+32),want))base=*(U32*)(e+20);*(U32*)e=1068;}while(!base&&mnext(s,e));closesnap(s);return base;}

/* ---------- transient factory logging switches ---------- */
static H dbg=BAD;static int dbgon,btneoon,mediaon,advanced;static H mediaproc;static U32 mediaflag,mediaorig;static U32 startlog;
static int dbgctl(U32 code){U32 got=0;if(dbg==BAD)dbg=CreateFileW(LIT("DBG1:"),0,0,0,3,0,0);if(dbg==BAD){error(LIT("DBG1: open failed"),LIT(""),GetLastError());return 0;}
 if(!DeviceIoControl(dbg,code,0,0,0,0,&got,0)){error(LIT("DBG1: IOCTL failed"),LIT(""),GetLastError());return 0;}return 1;}
static void btneo(int on){H w=FindWindowW(LIT("CEngMode"),0);if(!w){line(LIT("btNeoP CEngMode window not found: Bluetooth raw module lines unavailable"));return;}
 if(PostMessageW(w,0x111,0x408,0)){btneoon=on;mark(on?LIT("btNeoP Log Output ON (0x408)"):LIT("btNeoP Log Output OFF (0x408)"),0);}else error(LIT("PostMessage CEngMode failed"),LIT(""),GetLastError());}
static void media(int on){U32 pid,base,vt,table,flags[49],n,i,one=1;
 if(!on){if(mediaon&&mediaproc){if(WriteProcessMemory(mediaproc,(void*)mediaflag,&mediaorig,4,&n)&&n==4)mark(LIT("HGAMedia DEBUG ALL restored"),0);else error(LIT("HGAMedia restore FAILED"),LIT(""),GetLastError());}
  if(mediaproc)CloseHandle(mediaproc);mediaproc=0;mediaon=0;return;}
 if(!toolhelp()){line(LIT("toolhelp unavailable: HGAMedia logging not enabled"));return;}
 pid=processes(LIT("HGAMedia.exe"));if(!pid){line(LIT("HGAMedia.exe not running: media logging not enabled"));return;}
 base=modulebase(pid,LIT("LibComm.dll"));if(!base){line(LIT("LibComm.dll not found in HGAMedia: media logging not enabled"));return;}
 mediaproc=OpenProcess(0x1F0FFF,0,pid);if(!mediaproc){error(LIT("OpenProcess HGAMedia failed"),LIT(""),GetLastError());return;}
 if(!ReadProcessMemory(mediaproc,(void*)(base+0x4084),&vt,4,&n)||n!=4||vt!=base+0x31D4){logw(LIT("LibComm object check FAILED vt="));logn(vt);logw(LIT(" base="));logn(base);line(LIT(" (no write)"));media(0);return;}
 if(!ReadProcessMemory(mediaproc,(void*)(base+0x4084+0x5c),&table,4,&n)||n!=4||!table||!ReadProcessMemory(mediaproc,(void*)table,flags,sizeof flags,&n)||n!=sizeof flags){line(LIT("LibComm debug table unreadable (no write)"));media(0);return;}
 for(i=0;i<49;i++)if(flags[i]>1){line(LIT("LibComm debug table has unexpected values (no write)"));media(0);return;}
 logw(LIT("LibComm debug table before:"));for(i=0;i<49;i++){logw(LIT(" "));logn(flags[i]);}line(LIT(""));
 mediaflag=table;mediaorig=flags[0];
 if(!WriteProcessMemory(mediaproc,(void*)mediaflag,&one,4,&n)||n!=4){error(LIT("HGAMedia DEBUG ALL write failed"),LIT(""),GetLastError());media(0);return;}
 if(!ReadProcessMemory(mediaproc,(void*)mediaflag,&vt,4,&n)||vt!=1){line(LIT("HGAMedia DEBUG ALL readback failed"));}
 mediaon=1;mark(LIT("HGAMedia LibComm DEBUG ALL ON (lCommRetailMsg category 0)"),0);}
static void startlogging(void){startlog=logsize();logw(LIT("debug_log bytes before="));logn(startlog);logw(LIT(" DiskA3 free="));logn(freea3());line(LIT(""));
 if(freea3()<16u*1024*1024){line(LIT("DiskA3 free space under 16 MB: factory file logging NOT started"));}
 else if(dbgctl(0x223C00)){dbgon=1;Sleep(1500);mark(LIT("DBG_LOG save START (DBG1: 0x223C00)"),0);}
 btneo(1);if(advanced)media(1);}
static void stoplogging(void){if(mediaon||mediaproc)media(0);if(btneoon)btneo(0);
 if(dbgon){mark(LIT("DBG_LOG save STOP (DBG1: 0x223C04)"),0);Sleep(1500);if(dbgctl(0x223C04))dbgon=0;Sleep(2500);}
 if(dbg!=BAD){CloseHandle(dbg);dbg=BAD;}}

/* ---------- guided steps ---------- */
typedef struct{const W*title,*text;}STEP;
static const STEP steps[]={
 {LIT("Setup"),LIT("PARKED. Internal recorder: unplug the flash drive BEFORE Start. Return from CE to the running car software. Wait 10 seconds.")},
 {LIT("GMarket camera handoff"),LIT("Open GMarket. Foot on brake: R for 5 seconds, then P. Check camera visibility and that GMarket returns. Problem if either fails.")},
 {LIT("GMarket recent calls"),LIT("Open GMarket Calls > Contacts, then Outgoing, Received, Missed. Select an entry: check the dialer number. Do not call yet.")},
 {LIT("Connected call controls"),LIT("Call voicemail from GMarket. WHILE connected: press a keypad digit, mute/unmute, transfer to phone and back, then hang up. Problem if anything fails.")},
 {LIT("Incoming call handoff"),LIT("Have someone call while GMarket is open. Answer using the car, then hang up. Check GMarket returns. Skip if no caller available.")},
 {LIT("Bluetooth without USB"),LIT("Flash drive must be OUT. Select Bluetooth in GMarket. Play/pause, next/previous two tracks. Check the speakers. No song-text test needed.")},
 {LIT("Radio feedback"),LIT("Select FM in GMarket, seek once, then AM. Check frequency and speaker audio. No presets. Skip if already verified in GMarket.")},
 {LIT("Sound and illumination"),LIT("Mute/unmute music, change balance/fader then restore them. Headlights on/off: check screen dimming. Problem for missing feedback.")},
 {LIT("Finish"),LIT("Return to idle and tap Done. Keep the flash drive OUT until Capture complete. Then reinsert it to copy the saved results from internal storage.")},
};
#define NSTEPS (sizeof steps/sizeof steps[0])
static U32 step,done,skipped,problems;
static void showstep(void){W t[96],b[720];t[0]=0;cat(t,96,LIT("STEP "));catn(t,96,step+1,1);cat(t,96,LIT(" OF "));catn(t,96,NSTEPS,1);cat(t,96,LIT("  -  "));cat(t,96,steps[step].title);
 b[0]=0;cat(b,720,steps[step].text);if(!dbgon)cat(b,720,LIT("  (Factory file log is OFF - markers kept in report only.)"));heading(t);copyw(body,720,b);InvalidateRect(win,0,0);mark(LIT("STEP BEGIN"),steps[step].title);}
static void stripmode(void){int i,x=8,h=150,bw=(CW-4*6)/5;SetWindowPos(win,(H)-1,0,attop?0:sh-h,sw,h,0x40);
 for(i=0;i<5;i++){SetWindowPos(btn[3+i],0,x,92,bw,52,0x4);ShowWindow(btn[3+i],5);x+=bw+6;}
 for(i=0;i<3;i++)ShowWindow(btn[i],0);InvalidateRect(win,0,0);}
static void finish(const W*why){int i;if(phase==2)return;phase=2;busy=1;KillTimer(win,1);SetWindowPos(win,(H)-1,0,0,sw,sh,0x40);for(i=0;i<8;i++)ShowWindow(btn[i],0);
 mark(LIT("CAPTURE END"),why);heading(LIT("FINISHING"));say(LIT("Turning factory logging off and saving the final snapshot. Wait for Capture complete..."));
 stoplogging();line(LIT("== AFTER: DiskA3 copy =="));{W d[260];if(join(d,run,LIT("after-DiskA3")))copytree(LIT("\\DiskA3"),d,0);}
 logw(LIT("SUMMARY steps done="));logn(done);logw(LIT(" skipped="));logn(skipped);logw(LIT(" problems="));logn(problems);logw(LIT(" copied="));logn(copied);logw(LIT(" failed="));logn(failed);
 logw(LIT(" dbg_log_still_on="));logn(dbgon);logw(LIT(" debug_log bytes now="));logn(logsize());line(LIT(""));
 heading(logbad||failed||dbgon||btneoon||mediaon?LIT("FINISHED WITH ERRORS"):LIT("CAPTURE COMPLETE"));
 say(logbad||failed||dbgon||btneoon||mediaon?LIT("Some copies, report writes or logging cleanup failed. Keep the results and report. Restart normally to reset logging.\r\nTap Close."):
#ifdef CAPTURE_INTERNAL
 LIT("Results saved in DiskA3 > GMarketCapture > Azera-capture-results. Logging is off. Close, reinsert USB, then COPY that results folder to DiskB. Do not move/delete internal results yet.")
#else
 LIT("Results saved on USB in Azera-capture-results. Logging is off. Close and bring the USB back to the PC.")
#endif
 );
 SetWindowTextW(btn[2],LIT("Close"));SetWindowPos(btn[2],0,250,sh-96,240,70,0x4);ShowWindow(btn[2],5);busy=0;InvalidateRect(btn[2],0,0);}
static void begin(int adv){int i;
#ifdef CAPTURE_INTERNAL
 U32 usb=GetFileAttributesW(LIT("\\DiskB"));if(usb!=0xffffffffu&&(usb&DIR)){ask(LIT("Unplug the flash drive before Start. This internal recorder saves to DiskA3; USB can interrupt Bluetooth."),0);return;}
#endif
 advanced=adv;phase=1;busy=1;for(i=0;i<3;i++)ShowWindow(btn[i],0);
 heading(LIT("WORKING"));say(LIT("Saving registry, processes and internal files. Snapshot files use .azcap so Hyundai cannot treat them as media. This can take a few minutes..."));
 mark(LIT("CAPTURE START"),adv?LIT("advanced"):LIT("basic"));if(toolhelp())processes(0);else line(LIT("toolhelp unavailable: no process list"));registry();
 {W d[260];if(join(d,run,LIT("before-DiskA3")))copytree(LIT("\\DiskA3"),d,0);}
 say(LIT("Turning on factory logging..."));startlogging();SetTimer(win,1,5000,0);busy=0;stripmode();showstep();}
static void next(U32 how){const W*k=how==ID_DONE?LIT("STEP DONE"):how==ID_SKIP?LIT("STEP SKIPPED"):LIT("STEP PROBLEM");
 if(how==ID_DONE)done++;else if(how==ID_SKIP)skipped++;else problems++;mark(k,steps[step].title);if(++step>=NSTEPS)finish(LIT("all steps"));else showstep();}
static void monitor(void){U32 now=logsize(),freeb=freea3();if(!dbgon)return;
 if(now>startlog+48u*1024*1024||freeb<8u*1024*1024){mark(LIT("AUTO STOP: debug log size/free-space limit"),0);if(dbgctl(0x223C04))dbgon=0;showstep();}}
static void paintmain(H dc){
 if(phase==1){int h=150;fill(dc,0,0,sw,h,C_PANEL);fill(dc,0,attop?h-4:0,sw,4,C_TEAL);
  text(dc,head,16,6,CW-8,28,1,C_TEAL,0x20);text(dc,body,16,36,CW-8,54,2,C_SOFT,0x10);return;}
 fill(dc,0,0,sw,sh,C_BG);fill(dc,20,20,4,47,C_TEAL);
 text(dc,LIT("Car Capture"),36,15,420,43,0,C_WHITE,0x20);text(dc,LIT("G MARKET  /  FACTORY LOG RECORDER"),38,59,590,25,2,C_BLUE,0x20);
 fill(dc,20,96,700,sh-96-110,C_PANEL);text(dc,head,35,106,650,23,2,C_TEAL,0x20);
 text(dc,body,35,134,668,sh-134-118,len(body)<160?1:2,C_SOFT,0x10);}
static int proc(H h,U32 m,U32 w,U32 l){
 if(m==0x14)return 1;
 if(m==0xf){unsigned char ps[64] __attribute__((aligned(8)));H dc=BeginPaint(h,ps);paintmain(dc);EndPaint(h,ps);return 0;}
 if(m==0x111&&!busy&&!modalwin){switch(w&65535){
  case ID_START:begin(0);return 0;
  case ID_BASIC:if(ask(LIT("Start + media is UNTESTED. It writes one value inside the running media program (restored at the end). Use it only if asked. Continue?"),1)==6)begin(1);return 0;
  case ID_EXIT:if(phase==1)finish(LIT("closed"));else DestroyWindow(h);return 0;
  case ID_DONE:case ID_SKIP:case ID_PROBLEM:if(phase==1)next(w&65535);return 0;
  case ID_MOVE:attop=!attop;stripmode();return 0;
  case ID_FINISH:if(phase==1&&ask(LIT("Finish now? Logging is switched off and the final snapshot is saved. Unvisited steps remain untested."),1)==6)finish(LIT("user finished early"));return 0;}}
 if(m==0x113&&w==1){monitor();return 0;}
 if(m==0x10){if(phase==1)finish(LIT("window closed"));else if(!busy)DestroyWindow(h);return 0;}
 if(m==0x2){PostQuitMessage(0);return 0;}
 return DefWindowProcW(h,m,w,l);}
static void ui(void){WC c;int i,bw=(700-2*12)/3;zero(&c,sizeof c);c.proc=(void*)proc;c.instance=GetModuleHandleW(0);c.brush=CreateSolidBrush(C_BG);c.name=LIT("AzeraCarCapture");RegisterClassW(&c);
 sw=GetSystemMetrics(0);sh=GetSystemMetrics(1);if(sw<320||sw>4096)sw=800;if(sh<240||sh>4096)sh=480;
 makefonts();classes();
 win=CreateWindowExW(0x8,c.name,LIT("Azera Car Capture"),0x90000000,0,0,sw,sh,0,0,c.instance,0);
 btn[0]=makecard(win,LIT("Start capture"),ID_START,0,0,10,10);btn[1]=makecard(win,LIT("Start + media"),ID_BASIC,0,0,10,10);btn[2]=makecard(win,LIT("Exit"),ID_EXIT,0,0,10,10);
 btn[3]=makecard(win,LIT("Done"),ID_DONE,0,0,10,10);btn[4]=makecard(win,LIT("Skip"),ID_SKIP,0,0,10,10);btn[5]=makecard(win,LIT("Problem"),ID_PROBLEM,0,0,10,10);btn[6]=makecard(win,LIT("Move bar"),ID_MOVE,0,0,10,10);btn[7]=makecard(win,LIT("Finish"),ID_FINISH,0,0,10,10);
 for(i=0;i<3;i++)SetWindowPos(btn[i],0,20+i*(bw+12),sh-100,bw,70,0x4);for(i=3;i<8;i++)ShowWindow(btn[i],0);
 heading(LIT("BEFORE YOU START"));
 copyw(body,720,LIT("Car PARKED. Nine focused checks; already captured factory steps, presets and Bluetooth song text are removed.\r\n"
  "Done is your observation, not automatic proof. Tap Problem for failed audio/display.\r\n"
#ifdef CAPTURE_INTERNAL
  "This recorder runs internally. UNPLUG the flash drive NOW, before Start. Keep it out until Capture complete. Results stay in DiskA3/GMarketCapture.\r\n"
#else
  "USB recorder: do not unplug while running. Bluetooth speaker checks need the separate internal recorder with USB removed.\r\n"
#endif
  "Start capture is recommended. Start + media is optional; discovery can fail and no unchecked memory write is used."));
 ShowWindow(win,5);}

EXPORT void CollectorEntry(void){W exe[260],name[16],path[260];U32 i,attrs,created=0,wrote;unsigned char bom[2]={255,254};MSG m;
 zero(exe,sizeof exe);if(!GetModuleFileNameW(0,exe,260)||!prefix(exe,WD(L"\\"))){ask(LIT("Launch the USB recorder from DiskB, or the InternalRecorder build from DiskA3/GMarketCapture. Wrong location: nothing was done."),0);ExitThread(1);return;}
 attrs=GetFileAttributesW(WD(L""));if(attrs==0xffffffffu||!(attrs&DIR)){ask(LIT("Recorder output folder unavailable. Nothing was done."),0);ExitThread(1);return;}
#ifdef CAPTURE_INTERNAL
 attrs=freea3();if(attrs==0xffffffffu||attrs<48u*1024*1024){ask(LIT("Internal recording requires at least 48 MB confirmed free on DiskA3. Nothing was done."),0);ExitThread(1);return;}
#endif
 if(!CreateDirectoryW(WD(L"\\Azera-capture-results"),0)&&GetLastError()!=183){ask(LIT("Could not create recorder output. Check free space."),0);ExitThread(1);return;}
 for(i=1;i<10000;i++){name[0]=82;name[1]=117;name[2]=110;hex(name+3,i);if(!join(run,WD(L"\\Azera-capture-results"),name))break;if(CreateDirectoryW(run,0)){created=1;break;}if(GetLastError()!=183)break;}
 if(!created){ask(LIT("Could not create a new output folder on USB."),0);ExitThread(1);return;}
 join(path,run,LIT("capture-report.txt"));logh=createout(path);if(logh==BAD){ask(LIT("Could not create report on USB."),0);ExitThread(1);return;}
 WriteFile(logh,bom,2,&wrote,0);line(LIT("AzeraCarCapture v2. Snapshot files have .azcap appended. Numbers are hexadecimal."));
 line(WD(L"\\Azera-capture-results"));
 {W s[64];stamp(s,64);logw(LIT("Started "));line(s);}
 ui();while(GetMessageW(&m,0,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}
 if(dbgon||btneoon||mediaon){stoplogging();line(LIT("Logging switches restored at exit."));}
 CloseHandle(logh);logh=BAD;ExitThread(0);}
