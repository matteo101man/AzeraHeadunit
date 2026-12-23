/* EMULATOR ONLY, never on a USB stick (tests/run_bt_native.py): Setup's
 * Bluetooth bridge install plus GMarketBoot's takeover (bt-bridge.h) against the
 * ORIGINAL HGaPcomH.exe / btNeoP.exe and the Parrot COM4 simulator.
 *   1. \DiskA3\GMarket\ABH.dll from the stage, then ia_bt_install() (RAM \DiskA3)
 *   2. bt_take_begin(): lock the factory \DiskA\Application\BT\btNeoP.exe
 *   3. start AbStartupProbe.exe: a UComH stand-in that starts the original
 *      HGaPcomH (as UComH's PATH_Bt would) and probes the bridge endpoint
 *   4. bt_take_poll() every 250 ms for 100 s, then the process list
 * Log: \DiskA\__bttake\bt-take.log (and OutputDebugString). Refuses without the marker. */
#define IA_EMULATOR_ROOT L"\\DiskA\\__bttake\\root"   /* the install goes under the shared folder: RAM \DiskA3 is too small */
#include "../common.h"
extern IA_API int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern IA_API H LoadLibraryW(const W*);
extern IA_API int FreeLibrary(H);
extern void*GetProcAddressW(H,const W*);
extern IA_API H FindWindowW(const W*,const W*);
extern void ExitThread(U32);
extern void OutputDebugStringW(const W*);
#define SRC L"\\DiskA\\__bttake"
static void blog(const char*a,const char*b){char line[400],*p=line;W w[400];U32 i;p=ia_scat(p,"BTTAKE t=");p=ia_utoa(p,GetTickCount());p=ia_scat(p," ");p=ia_scat(p,a);if(b){p=ia_scat(p,": ");ia_scat(p,b);}
 {W lp[300];ia_cat(ia_cat(lp,SRC),L"\\bt-take.log");ia_log(lp,line);}for(i=0;line[i]&&i<396;i++)w[i]=(W)(U8)line[i];w[i++]='\r';w[i++]='\n';w[i]=0;OutputDebugStringW(w);}
typedef struct{U32 size,usage,pid;void*heap;U32 module,threads,parent;int prio;U32 flags;W exe[260];U32 membase,key;} IA_PROCENTRY;
static int ia_proc_find(const W*exe,U32*pid){H lib=LoadLibraryW(L"toolhelp.dll"),s;IA_PROCENTRY p;int found=0,next;
 H(*snap)(U32,U32);int(*first)(H,void*),(*more)(H,void*),(*done)(H);
 if(!lib)return -1;
 snap=(H(*)(U32,U32))GetProcAddressW(lib,L"CreateToolhelp32Snapshot");first=(int(*)(H,void*))GetProcAddressW(lib,L"Process32First");
 more=(int(*)(H,void*))GetProcAddressW(lib,L"Process32Next");done=(int(*)(H))GetProcAddressW(lib,L"CloseToolhelp32Snapshot");
 if(!snap||!first||!more||!done){FreeLibrary(lib);return -1;}
 s=snap(2,0);if(!s||s==BAD){FreeLibrary(lib);return -1;}
 ia_mset(&p,0,sizeof p);p.size=sizeof p;next=first(s,&p);
 while(next){if(ia_eq(p.exe,exe)){*pid=p.pid;found=1;break;}ia_mset(&p,0,sizeof p);p.size=sizeof p;next=more(s,&p);}
 done(s);FreeLibrary(lib);return found;}
static void procs(void){H lib=LoadLibraryW(L"toolhelp.dll"),s;IA_PROCENTRY p;int next;char line[300],*q;
 H(*snap)(U32,U32);int(*first)(H,void*),(*more)(H,void*),(*done)(H);if(!lib)return;
 snap=(H(*)(U32,U32))GetProcAddressW(lib,L"CreateToolhelp32Snapshot");first=(int(*)(H,void*))GetProcAddressW(lib,L"Process32First");
 more=(int(*)(H,void*))GetProcAddressW(lib,L"Process32Next");done=(int(*)(H))GetProcAddressW(lib,L"CloseToolhelp32Snapshot");
 if(!snap||!first||!more||!done||!(s=snap(2,0))||s==BAD){FreeLibrary(lib);return;}
 ia_mset(&p,0,sizeof p);p.size=sizeof p;next=first(s,&p);
 while(next){U32 i;q=ia_scat(line,"process ");for(i=0;p.exe[i]&&i<200;i++)*q++=(char)p.exe[i];*q=0;blog(line,0);ia_mset(&p,0,sizeof p);p.size=sizeof p;next=more(s,&p);}
 done(s);FreeLibrary(lib);}
#define GM_BT_TAKEOVER
#include "../bt-bridge.h"
/* ---- the bridge itself, as G Market uses it (ui/bluetooth-owner-protocol.h) ---- */
#include "../../ui/bluetooth-owner-protocol.h"
extern int SendMessageTimeout(H,U32,U32,U32,U32,U32,U32*);
extern IA_API H CreateFileMappingW(H,void*,U32,U32,U32,const W*);
extern IA_API void*MapViewOfFile(H,U32,U32,U32,U32);
static U32 ab_seq=1000;
static U32 ab_send(H w,U32 op,U32 arg){AB_REQUEST r;AB_COPY c;U32 res=0;r.magic=AB_MAGIC;r.version=AB_VERSION;r.bytes=sizeof r;r.sequence=++ab_seq;r.operation=op;r.argument=arg;
 c.tag=AB_COPYDATA;c.bytes=sizeof r;c.data=&r;if(!SendMessageTimeout(w,0x4a,0,(U32)&c,0,250,&res))return 0x80000000u;return res;}
static void lognum(const char*a,U32 v){char m[80];ia_utoa(ia_scat(m,a),v);blog("check",m);}
static void bridge_checks(void){H w=FindWindowW(L"AzeraBtOwnerBridge1",L"AzeraBtOwnerBridge1");U32 t0,r,i,v;volatile AB_SNAP*s;H m;
 if(!w){blog("check","no bridge window");return;}
 for(i=0;i<60;i++){if((ab_send(w,AB_STATE,0)&0xff)==1)break;Sleep(500);}   /* module up (STATE0 = 1) */
 lognum("module state ",ab_send(w,AB_STATE,0)&0xffffff);
 m=CreateFileMappingW(BAD,0,4,0,sizeof(AB_SNAP),AB_SNAP_NAME);s=m?(volatile AB_SNAP*)MapViewOfFile(m,2,0,0,sizeof(AB_SNAP)):0;
 t0=GetTickCount();r=ab_send(w,AB_SNAPSHOT,0);v=GetTickCount()-t0;
 if(r==(AB_VALUE|1u)&&s&&s->magic==AB_SNAP_MAGIC&&s->sequence==ab_seq&&s->complete==1){char q[160],*o;
  o=ia_scat(q,"snapshot ok ms=");o=ia_utoa(o,v);o=ia_scat(o," module=");o=ia_utoa(o,s->module);o=ia_scat(o," count=");o=ia_utoa(o,s->count);
  o=ia_scat(o," pin_mode=");o=ia_utoa(o,s->pin_mode);o=ia_scat(o," pin=");ia_utoa(o,s->pin);blog("check",q);}
 else lognum("snapshot FAILED result ",r);
 t0=GetTickCount();for(i=0;i<18;i++)ab_send(w,AB_STATE,i<9?i:i==9?9:i==10?16:i==11?18:i<17?i-2:21);lognum("18 single STATE reads ms=",GetTickCount()-t0);
 r=ab_send(w,AB_DISCOVERABLE,0);lognum("add device result ",r);Sleep(3000);
 r=ab_send(w,AB_CANCEL_DISCOVERABLE,0);lognum("cancel result ",r);Sleep(2000);}
static void take_main(void) __attribute__((used,noreturn));
static void take_main(void){W p[300],q[300];char why[300];U32 i,pi[4]={0,0,0,0};
 if(!ia_exists(ia_path(p,SRC,L"emulator-only.txt"))){OutputDebugStringW(L"BTTAKE refused: emulator marker absent\r\n");ExitThread(1);}
 ia_cat(ia_root,IA_EMULATOR_ROOT);ia_mkdir(ia_path(p,L"\\DiskA3",0));ia_mkdir(ia_path(p,IA_DIR,0));
 ia_path_raw(p,SRC,L"ABH.dll");ia_path(q,IA_DIR,L"ABH.dll");if(!ia_bt_copy(p,q)){blog("stage ABH.dll failed",0);ExitThread(1);}
 why[0]=0;i=(U32)ia_bt_install(why);blog(i?"install ok":"install FAILED",why);
 if(ia_exists(ia_path_raw(p,SRC,L"bt-factory.marker"))){ia_write_verified(ia_path(q,IA_BT_OFF_MARKER,0),"off\r\n",5);blog("test","bt-factory.txt set");}
 /* --trace: the bridge's opt-in module trace (BT-TRACE.txt on the "stick"; RAM \DiskB here) */
 if(ia_exists(ia_path_raw(p,SRC,L"bt-trace.marker"))){ia_mkdir(L"\\DiskB");blog(ia_write_verified(L"\\DiskB\\BT-TRACE-1MIN.txt","1\r\n",3)?"trace marker staged":"trace marker FAILED",0);}
 bt_take_begin();
 if(!CreateProcessW(L"\\DiskA\\__bttake\\AbStartupProbe.exe",0,0,0,0,0,0,0,0,pi)){blog("UComH stand-in start failed",0);ExitThread(1);}
 CloseHandle((H)pi[0]);CloseHandle((H)pi[1]);blog("UComH stand-in started (it starts the original HGaPcomH)",0);
 for(i=0;i<160;i++){bt_take_poll();Sleep(250);if(bt_state==BT_DONE&&i>=100)break;}
 bridge_checks();
 if(ia_exists(ia_path_raw(p,SRC,L"bt-trace.marker"))){ia_path_raw(q,SRC,L"bt-module-trace-1.txt");
  for(i=0;i<90&&!ia_bt_copy(L"\\DiskB\\GMarketLogs\\bt-module-trace-1.txt",q);i++)Sleep(1000);   /* open until the bridge closes it (1 min) */
  blog(i<90?"trace copied":"trace file MISSING",0);}
 { char m[40];ia_utoa(ia_scat(m,"state "),bt_state);blog("end",m);}
 procs();blog("DONE",0);
 ExitThread(0);}
__attribute__((naked)) void CollectorEntry(void){__asm__ volatile("bic sp, sp, #15\n\tb take_main");}
