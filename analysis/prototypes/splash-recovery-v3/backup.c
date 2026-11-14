/* USB diagnostic plus exact known-plugin quarantine. No OEM file writes,
 * registry writes, process termination, raw I/O or flashing. OEM launch is manual and logged. */
typedef unsigned int U32;typedef unsigned short W;typedef unsigned long long U64;typedef void*H;
#define L(s) ((const W*)L##s)
#define BAD ((H)0xffffffffu)
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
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
extern int FreeLibrary(H);
extern void*GetProcAddressW(H,const W*);
extern int MoveFileW(const W*,const W*);
typedef struct {H process,thread;U32 pid,tid;} PI;
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,PI*);
extern int MessageBoxW(H,const W*,const W*,U32);
extern void ExitThread(U32);
extern U32 GetTickCount(void);
extern H GetForegroundWindow(void);
extern H GetWindow(H,U32);
extern H GetParent(H);
extern U32 GetWindowThreadProcessId(H,U32*);
extern int GetWindowTextW(H,W*,int);
extern int GetClassNameW(H,W*,int);
extern int IsWindowVisible(H);
extern int GetClientRect(H,void*);
extern int SetWindowPos(H,H,int,int,int,int,U32);
extern int GetSystemMetrics(int);
extern void GlobalMemoryStatus(void*);
extern int GetDiskFreeSpaceExW(const W*,U64*,U64*,U64*);
typedef struct {U32 attr,time[6],high,low,oid;W name[260];} FIND;
extern H FindFirstFileW(const W*,FIND*);
extern int FindNextFileW(H,FIND*);
extern int FindClose(H);
typedef struct {U32 style;void*proc;int cls,win;H instance,icon,cursor,brush;const W*menu,*name;} WC;
typedef struct {H hwnd;U32 msg,wp,lp,time;int x,y;} MSG;
extern U32 RegisterClassW(const WC*);
extern H CreateWindowExW(U32,const W*,const W*,U32,int,int,int,int,H,H,H,void*);
extern int DefWindowProcW(H,U32,U32,U32);
extern int SetWindowTextW(H,const W*);
extern int ShowWindow(H,int);
extern int DestroyWindow(H);
extern int GetMessageW(MSG*,H,U32,U32);
extern int TranslateMessage(const MSG*);
extern int DispatchMessageW(const MSG*);
extern void PostQuitMessage(int);
extern U32 SetTimer(H,U32,U32,void*);
extern int KillTimer(H,U32);
#include "known.h"
static const W*target=L("\\DiskA3\\Isv\\MatMessage.dll");
static W run[260];static H report=BAD,window,status,toolhelp;static U32 logbad,busy,media_pid,controller_pid,process_ok,window_budget,known_version,monitor_count,launch_pending,launch_wait;
static unsigned char buffer[4096];static U32 capture_bytes,capture_error,capture_complete;
static U32 length(const W*s){U32 n=0;while(n<260&&s[n])n++;return n;}
static int same(const W*a,const W*b){W x,y;do{x=*a++;y=*b++;if(x>='A'&&x<='Z')x+=32;if(y>='A'&&y<='Z')y+=32;if(x!=y)return 0;}while(x);return 1;}
static int prefix(const W*s,const W*p){while(*p)if(*s++!=*p++)return 0;return 1;}
static const W*basename(const W*s){const W*n=s;while(*s){if(*s=='\\'||*s=='/')n=s+1;s++;}return n;}
static int join(W*out,const W*a,const W*b){U32 i,n=length(a),m=length(b);if(n+m+2>260)return 0;for(i=0;i<n;i++)out[i]=a[i];out[n++]='\\';for(i=0;i<=m;i++)out[n+i]=b[i];return 1;}
static void writew(const W*s){U32 aligned[130],i,n=length(s),w=0;W*p=(W*)aligned;for(i=0;i<n;i++)p[i]=s[i];n*=2;if(report==BAD||!WriteFile(report,aligned,n,&w,0)||w!=n)logbad=1;}
static void hex(U32 n){W t[11];const W*d=L("0123456789ABCDEF");U32 i;t[0]='0';t[1]='x';for(i=0;i<8;i++)t[i+2]=d[(n>>(28-i*4))&15];t[10]=0;writew(t);}
static void line(const W*s){writew(s);writew(L("\r\n"));if(report!=BAD&&!FlushFileBuffers(report))logbad=1;}
static void error(const W*s,U32 e){writew(s);writew(L(" error="));hex(e);line(L(""));}
static void number(const W*s,U32 n){writew(s);hex(n);line(L(""));}
static void setstatus(const W*s){if(status)SetWindowTextW(status,s);}
static int openlog(void){W exe[260]={0},base[260],name[12],p[260];U32 n,i,j,w;unsigned char bom[2]={255,254};
 n=GetModuleFileNameW(0,exe,260);if(!n||n>=260||!prefix(exe,L("\\DiskB\\")))return 0;
 while(n&&exe[n-1]!='\\')n--;if(n<7)return 0;exe[n-1]=0;
 if(!join(base,exe,L("Azera-splash-results")))return 0;
 if(GetFileAttributesW(base)==0xffffffffu&&!CreateDirectoryW(base,0))return 0;
 if((GetFileAttributesW(base)&0x410)!=0x10)return 0;
 for(i=1;i<10000;i++){name[0]='R';name[1]='u';name[2]='n';name[11]=0;n=i;for(j=0;j<8;j++){name[10-j]='0'+n%10;n/=10;}if(!join(run,base,name))return 0;if(GetFileAttributesW(run)!=0xffffffffu)continue;if(CreateDirectoryW(run,0))break;return 0;}
 if(i==10000||!join(p,run,L("report.txt")))return 0;
 report=CreateFileW(p,0x40000000u,1,0,1,0x80,0);if(report==BAD)return 0;
 if(!WriteFile(report,bom,2,&w,0)||w!=2||!FlushFileBuffers(report))return 0;
 line(L("Azera splash diagnostic v3; numbers hexadecimal. CE special startup may intentionally omit OEM processes."));writew(L("OUTPUT "));line(run);return !logbad;
}
static void directory(const W*p){FIND f;W pattern[260];H h;U32 n=0,e;writew(L("DIRECTORY "));line(p);if(!join(pattern,p,L("*")))return;h=FindFirstFileW(pattern,&f);if(h==BAD){error(L("DIRECTORY unavailable/empty"),GetLastError());return;}
 do{f.name[259]=0;writew(f.name);writew(L(" attributes="));hex(f.attr);writew(L(" size(high:low)="));hex(f.high);writew(L(":"));hex(f.low);line(L(""));}while(++n<256&&FindNextFileW(h,&f));e=GetLastError();FindClose(h);if(n==256)line(L("DIRECTORY listing capped at 256"));else if(e!=18&&e!=0)error(L("DIRECTORY enumeration"),e);
}
static U32 crcupdate(U32 crc,const unsigned char*p,U32 n){U32 i;while(n--){crc^=*p++;for(i=0;i<8;i++)crc=(crc>>1)^((0u-(crc&1))&0xedb88320u);}return crc;}
static void fingerprint(const BASELINE*b){H h;U32 n=0,total=0,crc=0xffffffffu,good=1,e=0;
 writew(L("FILE "));writew(b->path);writew(L(" attributes="));hex(GetFileAttributesW(b->path));line(L(""));
 h=CreateFileW(b->path,0x80000000u,3,0,3,0x80,0);if(h==BAD){error(L("FILE open"),GetLastError());return;}
 while(total<=b->size){if(!ReadFile(h,buffer,sizeof buffer,&n,0)){e=GetLastError();good=0;break;}if(!n)break;total+=n;crc=crcupdate(crc,buffer,n);}
 if(!CloseHandle(h)){e=GetLastError();good=0;}writew(L("FILE observed_bytes="));hex(total);writew(L(" crc32="));hex(~crc);writew(L(" expected_bytes="));hex(b->size);writew(L(" expected_crc32="));hex(b->crc);line(L(""));
 if(!good)error(L("FILE read/close"),e);else line(total==b->size&&~crc==b->crc?L("MATCHES supplied pre-modification backup (CRC32 diagnostic)"):L("DIFF_FROM_BACKUP: not proof of corruption; preserve report for analysis"));
}
static int exactfile(const W*p,const PLUGIN*k){H h;U32 n=0,at=0,i,want;int ok=1;h=CreateFileW(p,0x80000000u,3,0,3,0x80,0);if(h==BAD)return 0;
 while(at<k->size){want=k->size-at;if(want>sizeof buffer)want=sizeof buffer;if(!ReadFile(h,buffer,want,&n,0)||n!=want){ok=0;break;}for(i=0;i<n;i++)if(buffer[i]!=k->data[at+i]){ok=0;break;}if(!ok)break;at+=n;}
 if(ok&&(!ReadFile(h,buffer,1,&n,0)||n))ok=0;if(!CloseHandle(h))ok=0;return ok;
}
/* Evidence capture accepts unknown contents but never changes the source.
 * A fresh run prevents overwrite; compare both open streams byte-for-byte. */
static int captureequal(const W*p,U32 expected){H a,b;W q[260];unsigned char other[4096];U32 n,m,i,total=0;int ok=1;
 if(!join(q,run,L("MatMessage-installed.dll")))return 0;
 a=CreateFileW(p,0x80000000u,3,0,3,0x80,0);if(a==BAD){error(L("CAPTURE source verify open"),GetLastError());return 0;}
 b=CreateFileW(q,0x80000000u,3,0,3,0x80,0);if(b==BAD){error(L("CAPTURE backup verify open"),GetLastError());CloseHandle(a);return 0;}
 do{if(!ReadFile(a,buffer,sizeof buffer,&n,0)||!ReadFile(b,other,sizeof other,&m,0)){error(L("CAPTURE verification read"),GetLastError());ok=0;break;}
 if(n!=m||n>sizeof buffer){ok=0;break;}for(i=0;i<n;i++)if(buffer[i]!=other[i]){ok=0;break;}total+=n;if(total>1048576)ok=0;
 }while(ok&&n);if(total!=expected)ok=0;if(!CloseHandle(a))ok=0;if(!CloseHandle(b))ok=0;return ok;
}
static void capture(void){W q[260];H a,b;U32 attr,n,w,total=0,crc=0xffffffffu;int ok=1;
 attr=GetFileAttributesW(target);if(attr==0xffffffffu){line(L("CAPTURE skipped: plugin absent"));return;}if(attr&0x410){line(L("CAPTURE refused: special entry"));return;}
 if(!join(q,run,L("MatMessage-installed.dll")))return;
 a=CreateFileW(target,0x80000000u,3,0,3,0x80,0);if(a==BAD){error(L("CAPTURE source open"),GetLastError());return;}
 b=CreateFileW(q,0x40000000u,1,0,1,0x80,0);if(b==BAD){error(L("CAPTURE backup create"),GetLastError());CloseHandle(a);return;}
 while(1){if(!ReadFile(a,buffer,sizeof buffer,&n,0)){capture_error=GetLastError();error(L("CAPTURE source read"),capture_error);ok=0;break;}if(!n)break;
 if(n>sizeof buffer||total+n>1048576){line(L("CAPTURE size limit exceeded (1 MiB); preserve partial copy"));ok=0;break;}
 if(!WriteFile(b,buffer,n,&w,0)||w!=n){error(L("CAPTURE USB write"),GetLastError());ok=0;break;}total+=n;crc=crcupdate(crc,buffer,n);}
 if(!FlushFileBuffers(b)){error(L("CAPTURE USB flush"),GetLastError());ok=0;}if(!CloseHandle(b))ok=0;if(!CloseHandle(a))ok=0;
 capture_bytes=total;number(L("CAPTURE bytes="),total);number(L("CAPTURE crc32="),~crc);
 if(ok&&captureequal(target,total)){capture_complete=1;line(L("CAPTURE VERIFIED: MatMessage-installed.dll matches installed source byte-for-byte; source unchanged"));}
 else line(L("CAPTURE INCOMPLETE OR UNVERIFIED: preserve partial copy; not valid for repair"));
}
static const PLUGIN*identify(void){U32 i,attr=GetFileAttributesW(target);known_version=0;writew(L("PLUGIN "));writew(target);writew(L(" attributes="));hex(attr);line(L(""));if(attr==0xffffffffu){line(L("PLUGIN ABSENT: no active MatMessage.dll at the installed hook path"));return 0;}if(attr&0x410){line(L("PLUGIN REFUSED: directory/special entry"));return 0;}
 for(i=0;i<sizeof plugins/sizeof plugins[0];i++)if(exactfile(target,plugins+i)){known_version=plugins[i].version;number(L("PLUGIN exact known version="),known_version);return plugins+i;}
 line(L("PLUGIN UNKNOWN OR UNREADABLE: no repair permitted"));return 0;
}
typedef struct {U32 size,usage,pid,heap,module,threads,parent,priority,flags;W exe[260];U32 membase,key;} PROC;
static H(*snap)(U32,U32);static int(*pfirst)(H,PROC*),(*pnext)(H,PROC*),(*snapclose)(H);
static void resolve(void){toolhelp=LoadLibraryW(L("toolhelp.dll"));if(!toolhelp){error(L("toolhelp load"),GetLastError());return;}snap=GetProcAddressW(toolhelp,L("CreateToolhelp32Snapshot"));pfirst=GetProcAddressW(toolhelp,L("Process32First"));pnext=GetProcAddressW(toolhelp,L("Process32Next"));snapclose=GetProcAddressW(toolhelp,L("CloseToolhelp32Snapshot"));}
static void processes(void){H h;PROC p={0};U32 n=0,e;media_pid=0;controller_pid=0;process_ok=0;if(!snap||!pfirst||!pnext||!snapclose){line(L("PROCESS APIs unavailable; process-dependent actions refused"));return;}
 h=snap(0x40000002u,0);if(h==BAD||!h){error(L("PROCESS snapshot"),GetLastError());return;}p.size=sizeof p;if(!pfirst(h,&p)){e=GetLastError();snapclose(h);error(L("PROCESS first"),e);return;}
 do{p.exe[259]=0;writew(L("PROCESS "));writew(p.exe);writew(L(" pid="));hex(p.pid);writew(L(" parent="));hex(p.parent);writew(L(" threads="));hex(p.threads);line(L(""));if(same(basename(p.exe),L("HGAMedia.exe")))media_pid=p.pid;if(same(basename(p.exe),L("UComH_New.exe")))controller_pid=p.pid;p.size=sizeof p;}while(++n<256&&pnext(h,&p));e=GetLastError();if(!snapclose(h)){error(L("PROCESS snapshot close"),GetLastError());return;}
 if(n>=256||e!=18&&e!=0){error(L("PROCESS incomplete"),e);return;}process_ok=1;number(L("HGAMedia PID (zero may be normal in special CE boot)="),media_pid);
}
static void windowtree(H h,U32 depth){W title[260]={0},cls[100]={0};U32 pid=0;int r[4]={0};H child;if(!h||depth>8||!window_budget)return;window_budget--;GetWindowTextW(h,title,260);GetClassNameW(h,cls,100);GetWindowThreadProcessId(h,&pid);GetClientRect(h,r);writew(L("WINDOW hwnd="));hex((U32)h);writew(L(" pid="));hex(pid);writew(L(" visible="));hex(IsWindowVisible(h));writew(L(" depth="));hex(depth);writew(L(" client_w="));hex(r[2]-r[0]);writew(L(" h="));hex(r[3]-r[1]);writew(L(" class="));writew(cls);writew(L(" title="));line(title);child=GetWindow(h,5);while(child&&window_budget){windowtree(child,depth+1);child=GetWindow(child,2);}}
static void windows(void){H h=GetForegroundWindow();U32 n=0;number(L("FOREGROUND hwnd="),(U32)h);window_budget=512;if(h)h=GetWindow(h,0);while(h&&window_budget&&n++<128){windowtree(h,0);h=GetWindow(h,2);}if(!window_budget)line(L("WINDOW budget exhausted"));}
typedef int(*RO)(H,const W*,U32,U32,H*);typedef int(*RV)(H,U32,W*,U32*,U32*,U32*,unsigned char*,U32*);typedef int(*RK)(H,U32,W*,U32*,U32*,W*,U32*,void*);typedef int(*RC)(H);
static RO ro;static RV rv;static RK rk;static RC rc;static U32 regbudget;
static void registry(const W*path,U32 depth){H key;W name[260],child[260],text[3];unsigned char data[512];U32 i,n,bytes,type,j;int e;const W*d=L("0123456789ABCDEF");if(!ro||!rv||!rk||!rc||depth>8||!regbudget)return;regbudget--;e=ro((H)0x80000002u,path,0,0x20019,&key);if(e){writew(L("REG "));writew(path);error(L(" open"),e);return;}writew(L("REG HKLM\\"));line(path);
 for(i=0;i<64;i++){n=259;bytes=sizeof data;type=0;e=rv(key,i,name,&n,0,&type,data,&bytes);if(e==259)break;if(e||bytes>sizeof data){error(L("REG value skipped"),e?e:234);continue;}name[n<260?n:259]=0;writew(name);writew(L(" type="));hex(type);writew(L(" data="));text[2]=0;for(j=0;j<bytes;j++){text[0]=d[data[j]>>4];text[1]=d[data[j]&15];writew(text);}line(L(""));}
 for(i=0;i<64&&regbudget;i++){n=259;e=rk(key,i,name,&n,0,0,0,0);if(e==259)break;if(e){error(L("REG key skipped"),e);break;}name[n<260?n:259]=0;if(join(child,path,name))registry(child,depth+1);}rc(key);
}
static void platform(void){U32 mem[8]={32,0,0,0,0,0,0,0},i;U64 avail,total,free;const W*paths[]={L("\\DiskA"),L("\\DiskA2"),L("\\DiskA3"),L("\\DiskB")};GlobalMemoryStatus(mem);number(L("Screen width="),GetSystemMetrics(0));number(L("Screen height="),GetSystemMetrics(1));number(L("Physical memory available="),mem[3]);for(i=0;i<4;i++){writew(L("VOLUME "));writew(paths[i]);writew(L(" attributes="));hex(GetFileAttributesW(paths[i]));line(L(""));if(GetDiskFreeSpaceExW(paths[i],&avail,&total,&free)){writew(L("VOLUME free(high:low)="));hex(free>>32);writew(L(":"));hex(free);writew(L(" total(high:low)="));hex(total>>32);writew(L(":"));hex(total);line(L(""));}else error(L("VOLUME info"),GetLastError());}}
static void snapshot(void){number(L("SNAPSHOT tick="),GetTickCount());processes();windows();}
static void collect(void){U32 i;H core=GetModuleHandleW(L("coredll.dll"));setstatus(L("Collecting startup, process, window and storage evidence..."));platform();snapshot();capture();identify();directory(L("\\DiskA3"));directory(L("\\DiskA3\\Isv"));directory(L("\\DiskA\\application"));
 number(L("DiskA install.a attributes="),GetFileAttributesW(L("\\DiskA\\install.a")));number(L("UComH_New.up attributes="),GetFileAttributesW(L("\\DiskA\\application\\UComH_New.up")));number(L("writable.cgf attributes="),GetFileAttributesW(L("\\DiskA3\\writable.cgf")));number(L("CE helper attributes="),GetFileAttributesW(L("\\DiskA3\\CeAccess\\AzeraDesktop.exe")));
 for(i=0;i<sizeof originals/sizeof originals[0];i++)fingerprint(originals+i);
 ro=GetProcAddressW(core,L("RegOpenKeyExW"));rv=GetProcAddressW(core,L("RegEnumValueW"));rk=GetProcAddressW(core,L("RegEnumKeyExW"));rc=GetProcAddressW(core,L("RegCloseKey"));regbudget=128;
 registry(L("Init"),0);registry(L("Drivers\\Active"),0);registry(L("Drivers\\BuiltIn\\DISPLAY"),0);registry(L("System\\GDI"),0);registry(L("System\\StorageManager\\Profiles"),0);
 line(L("INITIAL COLLECTION COMPLETE"));setstatus(logbad?L("USB logging failed. Repairs are disabled; keep partial results."):known_version?L("Known homebrew DLL is still installed. See log; disable button can quarantine it."):L("Collection saved. No known active homebrew DLL found; see report for startup evidence."));
}
static void quarantine(void){const PLUGIN*k;H h;W backup[260],disabled[260],name[40];U32 at,n,i,j,x;int ok=1;
 processes();if(logbad||!process_ok){line(L("REPAIR REFUSED: logging/process state unavailable"));return;}if(media_pid){line(L("REPAIR REFUSED: HGAMedia is running. Re-enter special CE startup; no process was stopped."));MessageBoxW(window,L("HGAMedia is running. Use the special CE startup and retry. No process was stopped."),L("Disable homebrew"),0);return;}
 k=identify();if(!k){MessageBoxW(window,L("No exact known plugin found. Nothing changed; see report."),L("Disable homebrew"),0);return;}
 if(MessageBoxW(window,L("Back up this exact known homebrew DLL to USB, verify it, then rename it on DiskA3 so it cannot load next boot? OEM files are not changed."),L("Disable homebrew"),4)!=6){line(L("REPAIR cancelled"));return;}
 if(!join(backup,run,L("MatMessage-original.dll")))return;h=CreateFileW(backup,0x40000000u,1,0,1,0x80,0);if(h==BAD){error(L("REPAIR backup create"),GetLastError());return;}
 for(at=0;at<k->size;at+=n){n=k->size-at;if(n>65536)n=65536;if(!WriteFile(h,k->data+at,n,&x,0)||x!=n){ok=0;error(L("REPAIR backup write"),GetLastError());break;}}
 if(!FlushFileBuffers(h))ok=0;if(!CloseHandle(h))ok=0;
 if(!ok||!exactfile(backup,k)||!exactfile(target,k)){line(L("REPAIR REFUSED: backup/source byte verification failed"));return;}
 for(i=1;i<10000;i++){const W*s=L("MatMessage.disabled-");for(j=0;s[j];j++)name[j]=s[j];x=i;name[j+8]=0;for(n=0;n<8;n++){name[j+7-n]='0'+x%10;x/=10;}if(!join(disabled,L("\\DiskA3\\Isv"),name))return;if(GetFileAttributesW(disabled)==0xffffffffu)break;}
 if(i==10000){line(L("REPAIR REFUSED: no fresh quarantine name"));return;}
 writew(L("REPAIR backup verified; renaming to "));line(disabled);if(logbad)return;
 if(!MoveFileW(target,disabled)){error(L("REPAIR rename failed (possibly locked)"),GetLastError());return;}
 if(GetFileAttributesW(target)!=0xffffffffu||!exactfile(disabled,k)){line(L("REPAIR verification failed: preserve files and log; no further actions"));return;}
 line(L("REPAIR PASS: exact known plugin backed up and quarantined; no active MatMessage.dll. Physical display recovery unverified."));setstatus(L("Plugin disabled and backed up. Close this tool, then restart normally and check display/camera."));MessageBoxW(window,L("Known homebrew plugin disabled and backed up. Close this tool and restart normally. Check normal display and reversing camera; repair success is not yet established."),L("Plugin disabled"),0);
}
static void reveal(void){H h;U32 pid=0,n=0,count=0;int r[4];processes();if(logbad||!process_ok||!media_pid){line(L("SHOW OEM REFUSED: no verified running HGAMedia"));setstatus(L("No running HGAMedia found. Special CE startup may bypass it; no OEM process was launched."));return;}
 h=GetForegroundWindow();if(h)h=GetWindow(h,0);while(h&&n++<128){GetWindowThreadProcessId(h,&pid);if(pid==media_pid&&!GetParent(h)&&GetClientRect(h,r)&&r[2]-r[0]>=400&&r[3]-r[1]>=240){number(L("SHOW OEM asynchronous request hwnd="),(U32)h);if(logbad)return;number(L("SetWindowPos submitted="),SetWindowPos(h,0,0,0,0,0,0x4043));count++;}h=GetWindow(h,2);}number(L("SHOW OEM candidate count="),count);setstatus(count?L("Existing OEM window show requested. No process restarted; physical recovery unverified."):L("No suitable existing OEM window found. Saved evidence; nothing changed."));snapshot();
}
static int v7prefix(const W*p){H h;U32 at=0,n,i;int ok=1;h=CreateFileW(p,0x80000000u,3,0,3,0x80,0);if(h==BAD)return 0;
 while(at<24576){if(!ReadFile(h,buffer,sizeof buffer,&n,0)||n!=sizeof buffer){ok=0;break;}for(i=0;i<n;i++)if(buffer[i]!=plugins[0].data[at+i]){ok=0;break;}if(!ok)break;at+=n;}if(!CloseHandle(h))ok=0;return ok;
}
static int v7metadata(const W*p){FIND f;H h;int ok;h=FindFirstFileW(p,&f);if(h==BAD)return 0;ok=!(f.attr&0x410)&&f.high==0&&f.low==plugins[0].size;if(!FindClose(h))ok=0;return ok;}
static void damagedquarantine(void){W backup[260],disabled[260],name[50];U32 i,j,n,x;
 processes();if(logbad||!process_ok||media_pid||controller_pid||launch_pending){line(L("DAMAGED QUARANTINE REFUSED: enter special CE startup with OEM processes stopped"));setstatus(L("Use special CE startup; OEM processes must be absent for quarantine."));return;}
 if(!join(backup,run,L("MatMessage-installed.dll")))return;
 if(capture_complete||capture_error!=38||capture_bytes<24576||capture_bytes>=plugins[0].size||!v7metadata(target)||!v7prefix(target)||!v7prefix(backup)){
 line(L("DAMAGED QUARANTINE REFUSED: requires v7 size, matching 24 KiB source/copy prefix and premature EOF evidence"));setstatus(L("Damaged v7 signature not established. Nothing changed; return the results."));return;}
 if(MessageBoxW(window,L("This file matches the v7 header/code prefix but cannot be fully read. A complete USB backup is NOT available. Rename only this installed hook in the same folder, keeping the damaged original and partial USB copy? No deletion or replacement."),L("Quarantine damaged v7"),4)!=6){line(L("DAMAGED QUARANTINE cancelled"));return;}
 for(i=1;i<10000;i++){const W*s=L("MatMessage.damaged-v7-");for(j=0;s[j];j++)name[j]=s[j];x=i;name[j+8]=0;for(n=0;n<8;n++){name[j+7-n]='0'+x%10;x/=10;}if(!join(disabled,L("\\DiskA3\\Isv"),name))return;if(GetFileAttributesW(disabled)==0xffffffffu)break;}
 if(i==10000||!v7metadata(target)||!v7prefix(target)||!v7prefix(backup)){line(L("DAMAGED QUARANTINE REFUSED: source/evidence changed or no fresh name"));return;}
 writew(L("DAMAGED QUARANTINE partial USB evidence retained; original rename intent: "));line(disabled);if(logbad)return;
 if(!MoveFileW(target,disabled)){error(L("DAMAGED QUARANTINE rename"),GetLastError());setstatus(L("Rename failed. Nothing deleted or replaced; return this report."));return;}
 if(GetFileAttributesW(target)!=0xffffffffu||!v7metadata(disabled)||!v7prefix(disabled)){line(L("DAMAGED QUARANTINE post-rename verification failed; keep files and report"));return;}
 line(L("DAMAGED QUARANTINE RENAMED: original remains under recorded name; complete backup unavailable; physical display recovery unverified"));setstatus(L("Damaged hook renamed and kept. Close tool, restart normally, check display/camera."));
}
static int launchfile(U32 index){const BASELINE*b=originals+index;H h;PI pi={0};U32 n,total=0,crc=0xffffffffu,attr;int ok=1;
 attr=GetFileAttributesW(b->path);if(attr==0xffffffffu||(attr&0x410)){line(L("LAUNCH REFUSED: factory executable absent or special entry"));return 0;}
 h=CreateFileW(b->path,0x80000000u,3,0,3,0x80,0);if(h==BAD){error(L("LAUNCH executable open"),GetLastError());return 0;}
 while(total<=b->size){if(!ReadFile(h,buffer,sizeof buffer,&n,0)){error(L("LAUNCH executable read"),GetLastError());ok=0;break;}if(!n)break;total+=n;crc=crcupdate(crc,buffer,n);}if(!CloseHandle(h))ok=0;
 if(!ok||total!=b->size||~crc!=b->crc){line(L("LAUNCH REFUSED: factory executable does not match supplied backup size/CRC32"));return 0;}
 writew(L("LAUNCH manual factory process: "));line(b->path);if(logbad)return 0;
 if(!CreateProcessW(b->path,0,0,0,0,0,0,0,0,&pi)){error(L("LAUNCH CreateProcess"),GetLastError());return 0;}
 number(L("LAUNCH loader accepted pid="),pi.pid);if(pi.thread&&!CloseHandle(pi.thread))error(L("LAUNCH thread handle close"),GetLastError());if(pi.process&&!CloseHandle(pi.process))error(L("LAUNCH process handle close"),GetLastError());return 1;
}
static void launchfinish(void){KillTimer(window,2);launch_pending=0;launch_wait=0;}
static void launchmedia(void){processes();if(!process_ok||logbad){launchfinish();return;}if(media_pid){line(L("LAUNCH skipped: controller already started HGAMedia; no duplicate launch"));launch_pending=2;launch_wait=0;return;}
 if(GetFileAttributesW(target)!=0xffffffffu){line(L("LAUNCH REFUSED: active plugin remains; disable/quarantine it before OEM launch"));launchfinish();setstatus(L("Active plugin remains. Disable/quarantine it in CE before an OEM launch."));return;}
 if(launchfile(1)){launch_pending=2;launch_wait=0;setstatus(L("HGAMedia launch accepted. Waiting for process/window; visible menu is not yet verified."));}
 else {launchfinish();setstatus(L("Could not launch HGAMedia; see LAUNCH entries in report."));}}
static void startmedia(void){processes();if(logbad||!process_ok){line(L("LAUNCH REFUSED: logging/process enumeration unavailable"));setstatus(L("Launch refused: logging/process state unavailable."));return;}
 if(media_pid){line(L("LAUNCH skipped: HGAMedia already running; showing its existing window"));reveal();return;}
 if(GetFileAttributesW(target)!=0xffffffffu){line(L("LAUNCH REFUSED: active plugin remains; controller could automatically load it"));setstatus(L("Active plugin remains. Disable/quarantine it before starting OEM apps."));return;}
 if(!SetTimer(window,2,1000,0)){error(L("LAUNCH timer"),GetLastError());return;}
 if(controller_pid){line(L("LAUNCH using existing UComH_New controller"));launchmedia();}
 else if(launchfile(0)){launch_pending=1;launch_wait=0;setstatus(L("Controller launch accepted. Waiting before starting HGAMedia; logs remain on USB."));}
 else {launchfinish();setstatus(L("Controller launch failed; HGAMedia was not started. See report."));}
}
static void launchtick(void){processes();launch_wait++;if(!process_ok||logbad){launchfinish();setstatus(L("Launch monitoring stopped: logging/process state unavailable."));return;}
 if(launch_pending==1){if(launch_wait>=3&&controller_pid){line(L("LAUNCH controller process observed; readiness not established"));launchmedia();}
 else if(launch_wait>=12){line(L("LAUNCH controller not observed within 12 seconds; media not started"));launchfinish();setstatus(L("Controller did not remain running. Media was not started; see report."));}}
 else if(launch_pending==2&&launch_wait>=6){line(media_pid?L("LAUNCH HGAMedia process observed; GUI recovery unverified"):L("LAUNCH HGAMedia not running after 6 seconds; preserve report"));launchfinish();if(media_pid)reveal();else setstatus(L("HGAMedia did not remain running; preserve report. Normal startup recovery is unverified."));}
}
static int proc(H h,U32 msg,U32 wp,U32 lp){U32 id=wp&65535;if(msg==0x10){if(!busy)DestroyWindow(h);return 0;}if(msg==2){PostQuitMessage(0);return 0;}
 if(msg==0x113&&wp==2&&!busy&&launch_pending){busy=1;launchtick();busy=0;return 0;}
 if(msg==0x113&&wp==1&&!busy){busy=1;snapshot();busy=0;if(++monitor_count>=18){KillTimer(h,1);line(L("90-second monitoring complete"));setstatus(L("Monitoring complete. Close the tool and return this new results folder."));}return 0;}
 if(msg==0x111&&!busy){busy=1;if(id==1){line(L("USER snapshot"));snapshot();setstatus(L("Snapshot saved."));}else if(id==2){if(!launch_pending)quarantine();else setstatus(L("Wait for the launch attempt to finish before disabling a plugin."));}else if(id==3)reveal();else if(id==4){monitor_count=0;line(L("90-second monitor requested; snapshots every 5 seconds"));if(!SetTimer(h,1,5000,0))error(L("Monitor timer"),GetLastError());else setstatus(L("Monitoring for 90 seconds. OEM buttons can be tried; return results after it completes."));}else if(id==5&&!launch_pending)startmedia();else if(id==6)damagedquarantine();busy=0;return 0;}return DefWindowProcW(h,msg,wp,lp);
}
__attribute__((used)) void CollectorEntry(void){WC c={0};MSG m;H inst;U32 i;const W*labels[]={L("Save snapshot"),L("Disable known homebrew"),L("Show existing Hyundai window"),L("Log for 90 seconds"),L("Start Hyundai media"),L("Quarantine damaged v7")};
 if(!openlog()){if(report!=BAD)CloseHandle(report);MessageBoxW(0,L("USB logging setup failed. Run from DiskB; nothing repaired."),L("Splash diagnostic"),0);ExitThread(1);return;}
 resolve();inst=GetModuleHandleW(0);c.proc=(void*)proc;c.instance=inst;c.brush=(H)6;c.name=L("AzeraSplashCheck");
 if(!RegisterClassW(&c)){error(L("UI class"),GetLastError());goto done;}
 window=CreateWindowExW(0,c.name,L("Azera splash diagnostic v3 / OEM launcher"),0x10c00000,40,20,720,445,0,0,inst,0);if(!window){error(L("UI window"),GetLastError());goto done;}
 status=CreateWindowExW(0,L("STATIC"),L("Preparing diagnostics..."),0x50000000,15,15,680,100,window,0,inst,0);
 for(i=0;i<6;i++)CreateWindowExW(0,L("BUTTON"),labels[i],0x50000000,15+(i%2)*345,125+(i/2)*65,330,55,window,(H)(i+1),inst,0);
 ShowWindow(window,5);collect();while(GetMessageW(&m,0,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}line(L("END; preserve entire results folder including any plugin backup"));
 done:if(toolhelp)FreeLibrary(toolhelp);if(report!=BAD)CloseHandle(report);ExitThread(logbad?1:0);
}
