/* EMULATOR ONLY, never on a USB stick: stages an installed G Market into a new
 * RAM \DiskA3 (the emulator mounts only \DiskA), puts GMarketBoot.exe in the
 * factory ISV slot (\DiskA3\Isv\MatWindowsCE_ha.exe), then starts the ORIGINAL
 * \DiskA\application\UComH_New.exe with the factory systemCfg.xml PATH_Isv.
 * It copies boot.log and the process list back to \DiskA\__gmarket_isv and
 * writes isv-result.txt (UTF-16) when done. Refuses to run without the marker. */
#include "../common.h"
extern IA_API int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern IA_API H LoadLibraryW(const W*);
extern IA_API int FreeLibrary(H);
extern void*GetProcAddressW(H,const W*);
extern void ExitThread(U32);
extern void OutputDebugStringW(const W*);
extern H FindWindowW(const W*,const W*);
extern int PostMessageW(H,U32,U32,U32);
volatile U32 stage_build_tag=0x49535653u;
#define SRC L"\\DiskA\\__gmarket_isv"
static void slog(const char*s){W p[300];ia_log(ia_path(p,SRC,L"stage.log"),s);}
/* Read/write copy: the emulator's shared-folder driver does not take CopyFileW (same as menu-preview's stager). */
static int cpf(const W*s,const W*d){H a=CreateFileW(s,0x80000000u,1,0,3,0x80,0),b;U32 n,w;int ok=1;char m[120],*q;
 if(a==BAD){q=ia_scat(m,"open source failed err=");ia_utoa(q,GetLastError());slog(m);return 0;}
 b=CreateFileW(d,0x40000000u,0,0,2,0x80,0);if(b==BAD){q=ia_scat(m,"create target failed err=");ia_utoa(q,GetLastError());slog(m);CloseHandle(a);return 0;}
 for(;;){n=0;if(!ReadFile(a,ia_io,sizeof ia_io,&n,0)){q=ia_scat(m,"read failed err=");ia_utoa(q,GetLastError());slog(m);ok=0;break;}if(!n)break;
  if(!WriteFile(b,ia_io,n,&w,0)||w!=n){q=ia_scat(m,"write failed err=");ia_utoa(q,GetLastError());slog(m);ok=0;break;}}
 CloseHandle(a);CloseHandle(b);return ok;}
static int wfile(const W*d,const void*data,U32 n){H b=CreateFileW(d,0x40000000u,0,0,2,0x80,0);U32 w=0;int ok;if(b==BAD)return 0;ok=WriteFile(b,data,n,&w,0)&&w==n;CloseHandle(b);return ok;}
static int cp(const W*name,const W*dst){W s[300];char m[80];U32 i;ia_path(s,SRC,name);for(i=0;name[i]&&i<70;i++)m[i]=(char)name[i];m[i]=0;slog(m);return cpf(s,dst);}
typedef struct{U32 size,usage,pid;void*heap;U32 module,threads,parent;int prio;U32 flags;W exe[260];U32 membase,key;} PE;
static char text[8192];
static void procs(void){H lib=LoadLibraryW(L"toolhelp.dll"),s;PE p;int next;char*q=text;W out[300];
 H(*snap)(U32,U32);int(*first)(H,void*),(*more)(H,void*),(*done)(H);
 if(!lib)return;snap=(H(*)(U32,U32))GetProcAddressW(lib,L"CreateToolhelp32Snapshot");first=(int(*)(H,void*))GetProcAddressW(lib,L"Process32First");
 more=(int(*)(H,void*))GetProcAddressW(lib,L"Process32Next");done=(int(*)(H))GetProcAddressW(lib,L"CloseToolhelp32Snapshot");
 if(!snap||!first||!more||!done||!(s=snap(2,0))||s==BAD){FreeLibrary(lib);return;}
 ia_mset(&p,0,sizeof p);p.size=sizeof p;next=first(s,&p);
 while(next&&q<text+sizeof text-300){W*e=p.exe;while(*e)*q++=(char)*e++;*q++='\r';*q++='\n';ia_mset(&p,0,sizeof p);p.size=sizeof p;next=more(s,&p);}
 done(s);FreeLibrary(lib);wfile(ia_path(out,SRC,L"processes.txt"),text,(U32)(q-text));}
static void result(const char*s){W p[300],w[128];U32 i=1;w[0]=0xfeff;while(*s&&i<127)w[i++]=(W)(U8)*s++;wfile(ia_path(p,SRC,L"isv-result.txt"),w,i*2);}
static char blog_text[65536];
static void stage_main(void) __attribute__((used,noreturn));
static void stage_main(void){W p[300];U32 t,healthy_at=0,hold,sw;U32 pi[4]={0,0,0,0};
 stage_build_tag++;
 if(!ia_exists(ia_path(p,SRC,L"emulator-only.txt"))){OutputDebugStringW(L"ISV stage refused: emulator marker absent\r\n");ExitThread(1);}
 if(ia_exists(L"\\DiskA3\\Isv")){slog("refused: \\DiskA3\\Isv already exists");ExitThread(1);}
 if(!ia_mkdir(L"\\DiskA3")||!ia_mkdir(L"\\DiskA3\\Isv")){slog("could not create RAM \\DiskA3");result("DONE private isv: no DiskA3");ExitThread(1);}
 /* only the launcher goes into RAM; the install itself lives in SRC\root\DiskA3 (boot_emulator.c) */
 if(!cp(L"GMarketBoot.exe",L"\\DiskA3\\Isv\\MatWindowsCE_ha.exe")){slog("copy failed");result("DONE private isv: copy failed");ExitThread(1);}
 hold=ia_exists(ia_path(p,SRC,L"taps.marker"));sw=ia_exists(ia_path(p,SRC,L"switch.marker"));   /* runner --switch: G Market -> HGaMedia -> G Market */   /* runner --taps: keep running while the scripted taps happen */
 slog("staged; starting the original UComH_New.exe");
 if(!CreateProcessW(L"\\DiskA\\application\\UComH_New.exe",0,0,0,0,0,0,0,0,pi)){slog("UComH start failed");result("DONE private isv: UComH did not start");ExitThread(1);}
 CloseHandle((H)pi[0]);CloseHandle((H)pi[1]);
 for(t=0;t<200;t++){Sleep(1000);
  if(t%3==2){int n;procs();
   n=ia_read_small(L"\\DiskA\\__gmarket_isv\\root\\DiskB\\GMarketLogs\\boot.log",blog_text,sizeof blog_text);
   if(!healthy_at&&n>0){char*s=blog_text;for(;*s;s++)if(!ia_mcmp(s,"G Market healthy",16)){healthy_at=t;slog("launcher reports G Market healthy");break;}}}
  if(healthy_at&&t==healthy_at+20){static const char req[]="emulator test request";   /* the launcher's log-request path, on ARM */
   wfile(L"\\DiskA\\__gmarket_isv\\root\\DiskA3\\GMarket\\collect-logs.txt",req,sizeof req-1);slog("dropped a log request");}
  if(sw&&healthy_at&&t==healthy_at+30){H w;wfile(L"\\DiskA\\__gmarket_isv\\root\\DiskA3\\GMarket\\open-factory.txt","1",1);
   w=FindWindowW(L"AzeraMenuAppWindow",0);if(w)PostMessageW(w,0x10,0,0);slog(w?"switch: asked G Market to open HGaMedia":"switch: G Market window not found");}
  if(sw&&healthy_at&&t==healthy_at+60){U32 q[4]={0,0,0,0};slog(CreateProcessW(L"\\DiskA3\\Isv\\MatWindowsCE_ha.exe",0,0,0,0,0,0,0,0,q)?"switch back: launcher started (as the HGaMedia button would)":"switch back: launcher start failed");}
  if(healthy_at&&t>=healthy_at+(hold?150u:sw?100u:30u))break;}
 procs();
 result(healthy_at?"DONE private isv: healthy":"DONE private isv: not healthy in 200 s");
 ExitThread(0);}
__attribute__((naked)) void CollectorEntry(void){__asm__ volatile("bic sp, sp, #15\n\tb stage_main");}
