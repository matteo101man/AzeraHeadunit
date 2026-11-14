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
extern U32 GetFileSize(H,U32*);
extern int ReadFile(H,void*,U32,U32*,void*);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int CloseHandle(H);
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
static unsigned char buffer[65536],regdata[16384];
static void zero(void *p,U32 n){unsigned char *q=p;while(n--)*q++=0;}
void *memset(void *p,int c,U32 n){unsigned char*q=p;while(n--)*q++=(unsigned char)c;return p;}
void *memcpy(void *p,const void*s,U32 n){unsigned char*q=p;const unsigned char*r=s;while(n--)*q++=*r++;return p;}
static U32 len(const W*s){U32 n=0;while(s[n])n++;return n;}
static int prefix(const W*s,const W*p){while(*p)if(*s++!=*p++)return 0;return 1;}
static int join(W *out,const W*a,const W*b){U32 na=len(a),nb=len(b),i;if(na+nb+2>=260)return 0;for(i=0;i<na;i++)out[i]=a[i];out[na++]=92;for(i=0;i<=nb;i++)out[na+i]=b[i];return 1;}
static void hex(W*out,U32 v){const W*d=LIT("0123456789ABCDEF");U32 i;for(i=0;i<8;i++)out[i]=d[(v>>(28-i*4))&15];out[8]=0;}
static void logw(const W*s){U32 n=len(s)*2,w;if(logh!=BAD&&(!WriteFile(logh,s,n,&w,0)||w!=n))logbad=1;}
static void logn(U32 n){W h[9];hex(h,n);logw(LIT("0x"));logw(h);}
static void line(const W*s){logw(s);logw(LIT("\r\n"));}
static void error(const W*action,const W*path,U32 code){logw(action);logw(LIT(" "));logw(path);logw(LIT(" error="));logn(code);line(LIT(""));}
static int outpath(const W*p){return prefix(p,LIT("\\DiskB\\Azera-touch-results\\Run"))&&prefix(p,run)&&p[len(run)]==92;}
static int eq(const W*a,const W*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static int sourcepath(const W*p){return eq(p,LIT("\\DiskA3\\System\\calib.cgf"))||eq(p,LIT("\\DiskA3\\System\\calib.bak"));}
static H createout(const W*p){if(!outpath(p))return BAD;return CreateFileW(p,0x40000000u,1,0,1,0x80,0);}
static int mkdirout(const W*p){if(!outpath(p))return 0;return CreateDirectoryW(p,0)||GetLastError()==183;}
static int proc(H h,U32 m,U32 w,U32 l){if(m==0x10||(m==0x111&&(w&65535)==1)){stopped=1;return 0;}return DefWindowProcW(h,m,w,l);}
static void pump(const W*p){MSG m;if(statuswin)SetWindowTextW(statuswin,p);while(PeekMessageW(&m,0,0,0,1)){if(m.msg==0x12)stopped=1;TranslateMessage(&m);DispatchMessageW(&m);}}
static void ui(void){WC c;zero(&c,sizeof c);c.proc=(void*)proc;c.instance=GetModuleHandleW(0);c.brush=(H)6;c.name=LIT("AzeraReadOnlyCollector");if(!RegisterClassW(&c))return;
 win=CreateWindowExW(0,c.name,LIT("Azera Touch Read"),0x10c00000,30,45,650,280,0,0,c.instance,0);if(!win)return;
 statuswin=CreateWindowExW(0,LIT("STATIC"),LIT("Collecting system information..."),0x50000000,15,30,610,120,win,0,c.instance,0);
 CreateWindowExW(0,LIT("BUTTON"),LIT("Stop collection"),0x50000000,170,175,260,45,win,(H)1,c.instance,0);ShowWindow(win,5);pump(LIT("Preparing USB output..."));}
static int copyone(const W*s,const W*d){H src,dst;U32 nr,nw,code=0;int ok=1;
 if(!sourcepath(s)){failed++;error(LIT("REFUSED source outside exact calibration files"),s,0);return 0;}
 if(!outpath(d)){failed++;error(LIT("REFUSED destination"),d,0);return 0;}
 src=CreateFileW(s,0x80000000u,3,0,3,0x80,0);if(src==BAD){failed++;error(LIT("OPEN FAILED"),s,GetLastError());return 0;}
 if(GetFileSize(src,0)>4096){CloseHandle(src);failed++;error(LIT("Calibration file exceeds 4096 bytes; not copied"),s,0);return 0;}
 dst=createout(d);if(dst==BAD){code=GetLastError();CloseHandle(src);failed++;error(LIT("CREATE FAILED"),d,code);if(code==112||code==39||code==21||code==1167)stopped=1;return 0;}
 while(!stopped){pump(s);if(stopped)break;if(!ReadFile(src,buffer,sizeof buffer,&nr,0)){ok=0;code=GetLastError();break;}if(!nr)break;if(!WriteFile(dst,buffer,nr,&nw,0)||nw!=nr){ok=0;code=GetLastError();stopped=1;break;}}
 if(stopped)ok=0;CloseHandle(dst);CloseHandle(src);
 if(ok){copied++;logw(LIT("COPIED "));line(s);}else{failed++;error(LIT("INCOMPLETE USB FILE (retain for diagnosis)"),d,code);}return ok;}
static void copytree(const W*s,const W*d,U32 depth){FIND f;W pattern[260],ss[260],dd[260];H h;U32 count=0,code;
 if(stopped||depth>20){if(depth>20)error(LIT("DEPTH LIMIT"),s,0);return;}
 if(!mkdirout(d)){failed++;error(LIT("DIRECTORY FAILED"),d,GetLastError());return;}
 if(!join(pattern,s,LIT("*"))){failed++;error(LIT("PATH TOO LONG"),s,0);return;}
 h=FindFirstFileW(pattern,&f);if(h==BAD){error(LIT("ENUMERATION FAILED OR EMPTY"),s,GetLastError());return;}
 do{pump(s);if(stopped)break;if(f.name[0]==46&&(f.name[1]==0||(f.name[1]==46&&f.name[2]==0)))continue;
 if(!join(ss,s,f.name)||!join(dd,d,f.name)){failed++;error(LIT("PATH TOO LONG"),s,0);continue;}
 if(f.attr&DIR)copytree(ss,dd,depth+1);else copyone(ss,dd);
 if(++count>50000){line(LIT("Enumeration limit reached"));stopped=1;break;}
 }while(FindNextFileW(h,&f));code=GetLastError();FindClose(h);if(!stopped&&code!=18&&code!=0)error(LIT("ENUMERATION INTERRUPTED"),s,code);}
static void *optional(const W*name){return GetProcAddressW(GetModuleHandleW(LIT("coredll.dll")),name);}
static void rawhex(const unsigned char*p,U32 n){W q[3];const W*dig=LIT("0123456789ABCDEF");U32 i;q[2]=0;for(i=0;i<n;i++){q[0]=dig[p[i]>>4];q[1]=dig[p[i]&15];logw(q);}line(LIT(""));}
static void platform(void){unsigned char v[512],mem[64];U64 free,total,avail;U32 i;int (*version)(void*)=optional(LIT("GetVersionExW"));void(*memory)(void*)=optional(LIT("GlobalMemoryStatus"));int(*disk)(const W*,U64*,U64*,U64*)=optional(LIT("GetDiskFreeSpaceExW"));
 const W*vols[]={LIT("\\"),LIT("\\DiskA"),LIT("\\DiskA2"),LIT("\\DiskA3"),LIT("\\DiskB")};
 line(LIT("Azera collector v1 - internal read-only, USB output only. Numbers are hexadecimal."));
 line(LIT("File copying is limited to Windows and Program Files. DiskA2 map files are excluded; volume/storage metadata only."));
 zero(v,sizeof v);*(U32*)v=276;if(version&&version(v)){logw(LIT("OS major="));logn(*(U32*)(v+4));logw(LIT(" minor="));logn(*(U32*)(v+8));logw(LIT(" build="));logn(*(U32*)(v+12));line(LIT(""));}else line(LIT("OS version API unavailable/failed"));
 zero(mem,sizeof mem);*(U32*)mem=32;if(memory){memory(mem);logw(LIT("MEMORYSTATUS raw="));rawhex(mem,32);}
 for(i=0;i<5;i++)if(disk){if(disk(vols[i],&avail,&total,&free)){logw(LIT("VOLUME "));logw(vols[i]);logw(LIT(" total(high:low)="));logn((U32)(total>>32));logw(LIT(":"));logn((U32)total);logw(LIT(" free(high:low)="));logn((U32)(free>>32));logw(LIT(":"));logn((U32)free);line(LIT(""));}else error(LIT("VOLUME INFO FAILED"),vols[i],GetLastError());}
}
static void stores(void){unsigned char s[512],p[512];H find,store,pfind;U32 n=0,k;
 H(*first)(void*)=optional(LIT("FindFirstStore"));int(*next)(H,void*)=optional(LIT("FindNextStore"));int(*finish)(H)=optional(LIT("FindCloseStore"));
 H(*open)(const W*)=optional(LIT("OpenStore"));H(*pfirst)(H,void*)=optional(LIT("FindFirstPartition"));int(*pnext)(H,void*)=optional(LIT("FindNextPartition"));int(*pclose)(H)=optional(LIT("FindClosePartition"));
 if(!first||!next||!finish||!open||!pfirst||!pnext||!pclose){line(LIT("Storage Manager enumeration APIs unavailable; registry and volume information retained."));return;}
 zero(s,sizeof s);*(U32*)s=240;find=first(s);if(find==BAD){error(LIT("FindFirstStore failed"),LIT(""),GetLastError());return;}
 do{pump(LIT("Reading storage layout..."));if(stopped)break;logw(LIT("STOREINFO raw (240 bytes)="));rawhex(s,240);
 store=open((W*)(s+4));if(store!=BAD){zero(p,sizeof p);*(U32*)p=296;pfind=pfirst(store,p);if(pfind!=BAD){k=0;do{logw(LIT("PARTINFO raw (296 bytes)="));rawhex(p,296);*(U32*)p=296;}while(++k<64&&!stopped&&pnext(pfind,p));pclose(pfind);}else error(LIT("Partition enumeration failed"),(W*)(s+4),GetLastError());CloseHandle(store);}else error(LIT("OpenStore failed"),(W*)(s+4),GetLastError());*(U32*)s=240;
 }while(++n<64&&next(find,s));finish(find);
}
typedef int(*RO)(H,const W*,U32,U32,H*);typedef int(*RV)(H,U32,W*,U32*,U32*,U32*,unsigned char*,U32*);typedef int(*RK)(H,U32,W*,U32*,U32*,W*,U32*,void*);typedef int(*RC)(H);
static RO ro;static RV rv;static RK rk;static RC rc;
static void regtree(const W*path,U32 depth){H key;U32 i,n,bytes,type;W name[260],child[260];int r;if(stopped||depth>16)return;r=ro((H)0x80000002u,path,0,0x20019,&key);if(r){error(LIT("REG OPEN FAILED"),path,(U32)r);return;}
 logw(LIT("[HKLM\\"));logw(path);line(LIT("]"));
 for(i=0;i<4096&&!stopped;i++){n=259;bytes=sizeof regdata;type=0;r=rv(key,i,name,&n,0,&type,regdata,&bytes);if(r==259)break;if(r||bytes>sizeof regdata){error(LIT("REG VALUE SKIPPED"),path,(U32)(r?r:234));continue;}name[n<260?n:259]=0;logw(name);logw(LIT(" type="));logn(type);logw(LIT(" data="));rawhex(regdata,bytes);}
 for(i=0;i<4096&&!stopped;i++){n=259;r=rk(key,i,name,&n,0,0,0,0);if(r==259)break;if(r){error(LIT("REG SUBKEY SKIPPED"),path,(U32)r);continue;}name[n<260?n:259]=0;if(join(child,path,name))regtree(child,depth+1);pump(LIT("Reading driver and startup registry..."));}rc(key);
}
static void registry(void){ro=optional(LIT("RegOpenKeyExW"));rv=optional(LIT("RegEnumValueW"));rk=optional(LIT("RegEnumKeyExW"));rc=optional(LIT("RegCloseKey"));if(!ro||!rv||!rk||!rc){line(LIT("Registry read APIs unavailable"));return;}regtree(LIT("HARDWARE\\DEVICEMAP\\TOUCH"),0);regtree(LIT("Drivers\\Active"),0);}
EXPORT void CollectorEntry(void){W exe[260],name[16],path[260];U32 i,attrs,created=0;unsigned char bom[2]={255,254};U32 wrote;
 zero(exe,sizeof exe);if(!GetModuleFileNameW(0,exe,260)||!prefix(exe,LIT("\\DiskB\\"))){MessageBoxW(0,LIT("Copy this collector to the USB (DiskB) and launch it there."),LIT("Azera Touch Read"),0);ExitThread(1);return;}
 attrs=GetFileAttributesW(LIT("\\DiskB"));if(attrs==0xffffffffu||!(attrs&DIR)){MessageBoxW(0,LIT("DiskB is unavailable. No collection performed."),LIT("Azera Touch Read"),0);ExitThread(1);return;}
 if(!CreateDirectoryW(LIT("\\DiskB\\Azera-touch-results"),0)&&GetLastError()!=183){MessageBoxW(0,LIT("Could not create output on USB. Check free space."),LIT("Azera Touch Read"),0);ExitThread(1);return;}
 for(i=1;i<10000;i++){name[0]=82;name[1]=117;name[2]=110;hex(name+3,i);if(!join(run,LIT("\\DiskB\\Azera-touch-results"),name))break;if(CreateDirectoryW(run,0)){created=1;break;}if(GetLastError()!=183)break;}
 if(!created){MessageBoxW(0,LIT("Could not create a new output folder."),LIT("Azera Touch Read"),0);ExitThread(1);return;}
 join(path,run,LIT("report.txt"));logh=createout(path);if(logh==BAD){MessageBoxW(0,LIT("Could not create report on USB."),LIT("Azera Touch Read"),0);ExitThread(1);return;}WriteFile(logh,bom,2,&wrote,0);ui();line(LIT("Read-only touch settings snapshot: registry and exact calibration files only."));line(LIT("No driver/registry/calibration changes. No COM8 access, TouchCalibrate call or raw contact capture."));registry();
 if(!stopped&&join(path,run,LIT("calib.cgf")))copyone(LIT("\\DiskA3\\System\\calib.cgf"),path);
 if(!stopped&&join(path,run,LIT("calib.bak")))copyone(LIT("\\DiskA3\\System\\calib.bak"),path);
 logw(LIT("SUMMARY copied="));logn(copied);logw(LIT(" failed="));logn(failed);logw(LIT(" stopped="));logn(stopped);line(LIT(""));line(LIT("Compare fresh runs before and after calibration; snapshot does not measure missed contacts."));CloseHandle(logh);logh=BAD;if(win)DestroyWindow(win);
 MessageBoxW(0,stopped?LIT("Collection stopped. Partial results are saved on USB in Azera-touch-results. Keep the report and incomplete files."):logbad?LIT("Collection ended, but report writes failed. Check USB free space and keep the partial output."):LIT("Collection finished. Results are on USB in Azera-touch-results. Files that could not be read are listed in report.txt."),LIT("Azera Touch Read"),0);ExitThread(0);
}
