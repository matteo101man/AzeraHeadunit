/* GMarketBoot.exe: what the factory UComH launches as the AV application
 * (systemCfg.xml PATH_Av) once G Market replaces HGaMedia.
 *
 * Every start:
 *   1. \DiskB\AZERA-RESTORE-FACTORY.txt on a USB stick -> factory HGaMedia.
 *   2. Finishes or undoes an interrupted update (power cut while applying).
 *   3. Verifies, stages and applies a signed update (.azup) found in
 *      \DiskA3\GMarketInbox (delivered over Wi-Fi/BLE) or already staged.
 *   4. Verifies the installed files against manifest.txt.
 *   5. Launches GMarket.exe and watches it. G Market deletes boot.pending once
 *      its UI has run for a while; that marks the start as healthy and commits
 *      a trial update.
 *   6. Two unhealthy starts in a row -> roll back a trial update, otherwise
 *      launch the factory HGaMedia.exe, which is never modified or deleted.
 * It has no window of its own. Log: \DiskA3\GMarketRecovery\boot.log.
 *
 * Two seats (see isv.h): as PATH_Av it is HGaMedia's replacement; as the ISV
 * slot (\DiskA3\Isv\MatWindowsCE_ha.exe, started by UComH just after HGaMedia)
 * it waits for HGaMedia to finish starting, closes it, runs G Market as above,
 * and closes HGaMedia again whenever it reappears. "Factory" then means: leave
 * HGaMedia running (or start it again if this launcher already closed it).
 * \DiskA3\GMarket\factory-mode.txt (Setup > Restore factory) = factory, always. */
#include "isv.h"
#include "ops-logs.h"
extern IA_API H CreateMutexW(void*,int,const W*);
extern IA_API U32 GetModuleFileNameW(H,W*,U32);
extern IA_API H OpenProcess(U32,int,U32);
extern IA_API int TerminateProcess(H,U32);
extern IA_API H LoadLibraryW(const W*);
extern IA_API int FreeLibrary(H);
extern IA_API H CreateFileMappingW(H,void*,U32,U32,U32,const W*);
extern IA_API void*MapViewOfFile(H,U32,U32,U32,__SIZE_TYPE__);
extern IA_API H GetForegroundWindow(void);
extern IA_API U32 GetWindowThreadProcessId(H,U32*);   /* SIZE_T: 64-bit in the PC test build */
#ifndef IA_HOST_TEST
extern void*GetProcAddressW(H,const W*);
#endif
extern IA_API int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern IA_API U32 WaitForSingleObject(H,U32);
extern IA_API int GetExitCodeProcess(H,U32*);
extern IA_API W*GetCommandLineW(void);
extern IA_API H FindFirstFileW(const W*,void*);
extern IA_API int FindNextFileW(H,void*);
extern IA_API int FindClose(H);
#ifndef IA_HOST_TEST
extern void ExitThread(U32);
extern IA_API U32 SuspendThread(H);
extern IA_API U32 ResumeThread(H);
extern IA_API int GetThreadContext(H,void*);
extern IA_API int ReadProcessMemory(H,const void*,void*,U32,U32*);
extern IA_API H GetModuleHandleW(const W*);
#endif

#define BOOT_UPDATE_EXIT 0x4155u          /* G Market exit code: "apply update and restart me" */
#define BOOT_HEALTHY_MS  12000u           /* (G Market itself deletes boot.pending after ~10 s) */
#ifdef IA_HOST_TEST
typedef struct{U32 attr;U32 c[2],a[2],w[2];U32 hi,lo;U32 r0,r1;W name[260];W alt[14];U32 pad[4];} IA_FIND;   /* WIN32_FIND_DATAW */
#else
typedef struct{U32 attr;U32 c[2],a[2],w[2];U32 hi,lo;U32 oid;W name[260];} IA_FIND;                    /* CE WIN32_FIND_DATAW */
#endif
static H boot_child_thread;        /* main thread of the last process started (freeze capture) */
/* Start a process; returns its handle (main thread kept in boot_child_thread) or 0. */
static H boot_spawn(const W*exe,W*args){
#ifdef IA_HOST_TEST
 struct{U32 cb;void*r,*d,*t;U32 x,y,w,h,cx,cy,fill,flags;unsigned short show,r2;void*r3,*in,*out,*err;} si={0};struct{H p,t;U32 pid,tid;} pi={0};
 si.cb=sizeof si;if(!CreateProcessW(exe,args,0,0,0,0,0,0,&si,&pi))return 0;CloseHandle(pi.t);return pi.p;
#else
 U32 pi[4]={0,0,0,0};if(!CreateProcessW(exe,args,0,0,0,0,0,0,0,pi))return 0;
 if(boot_child_thread)CloseHandle(boot_child_thread);boot_child_thread=(H)pi[1];   /* main thread = G Market's UI thread (collector.c CollectorEntry) */
 return (H)pi[0];
#endif
}

volatile U32 boot_build_tag=0x47424f54u;   /* keeps a .data section for ce_build.py */
/* Log: \DiskB\GMarketLogs\boot.log on the USB stick only (nothing is written to
 * the head unit's drives). Lines from before the stick is mounted are kept in
 * memory and written as soon as it appears; without a stick they are dropped. */
static W boot_log_path[300];static char boot_log_mem[6144];static U32 boot_log_mem_n;
static int boot_log_defer=1;   /* no USB I/O until HGaMedia is closed: every ms before that counts */
static void boot_log_flush_mem(void){H f;U32 n=0;
 if(!boot_log_mem_n)return;f=CreateFileW(boot_log_path,0x40000000u,1,0,4,0x80,0);if(f==BAD)return;
 SetFilePointer(f,0,0,2);WriteFile(f,boot_log_mem,boot_log_mem_n,&n,0);FlushFileBuffers(f);CloseHandle(f);boot_log_mem_n=0;}
static int boot_log_ready(void){W usb[300],dir[300];
 if(!ia_isdir(ia_path(usb,IA_USB,0)))return 0;ia_mkdir(ia_path(dir,IA_USB,L"GMarketLogs"));return ia_isdir(dir);}
static void blog(const char*a,const char*b){char line[400],*p=line;U32 len;p=ia_scat(p,"t=");p=ia_utoa(p,GetTickCount());p=ia_scat(p," ");p=ia_scat(p,a);if(b){p=ia_scat(p,": ");ia_scat(p,b);}
 if(!boot_log_defer&&boot_log_ready()){boot_log_flush_mem();ia_log(boot_log_path,line);return;}
 len=ia_len_c(line);if(boot_log_mem_n+len+2<=sizeof boot_log_mem){ia_mcpy(boot_log_mem+boot_log_mem_n,line,len);boot_log_mem_n+=len;boot_log_mem[boot_log_mem_n++]='\r';boot_log_mem[boot_log_mem_n++]='\n';}}
static void boot_log_open(void){W old[300];U32 a;H f;
 ia_path(boot_log_path,IA_USB,L"GMarketLogs\\boot.log");
 if(boot_log_defer||!boot_log_ready())return;
 f=CreateFileW(boot_log_path,0x80000000u,1,0,3,0x80,0);
 if(f!=BAD){a=GetFileSize(f,0);CloseHandle(f);if(a!=0xffffffffu&&a>262144u){ia_path(old,IA_USB,L"GMarketLogs\\boot.old.log");ia_delete(old);MoveFileW(boot_log_path,old);}}}

static U32 boot_pending_count(void){W p[300];char t[16];ia_path(p,IA_DIR,L"boot.pending");return ia_read_small(p,t,sizeof t)>0&&t[0]>='0'&&t[0]<='9'?(U32)(t[0]-'0'):0;}
static int boot_pending_present(void){W p[300];return ia_exists(ia_path(p,IA_DIR,L"boot.pending"));}
static void boot_pending_set(U32 n){W p[300];char t[4];t[0]=(char)('0'+(n>9?9:n));t[1]='\r';t[2]='\n';ia_write_verified(ia_path(p,IA_DIR,L"boot.pending"),t,3);}
static void boot_pending_clear(void){W p[300];ia_delete(ia_path(p,IA_DIR,L"boot.pending"));}
static int boot_trial(void){W p[300];return ia_exists(ia_path(p,IA_DIR,L"boot.trial"));}
static void boot_trial_set(int on){W p[300];ia_path(p,IA_DIR,L"boot.trial");if(on)ia_write_verified(p,"trial\r\n",7);else ia_delete(p);}
static void boot_commit_trial(void){W p[300];if(!boot_trial())return;ia_delete(ia_path(p,IA_PREV,L"applied.txt"));boot_trial_set(0);blog("update committed","new version started normally");}
static int boot_rollback(void){char why[96];why[0]=0;if(ia_rollback(why)){boot_trial_set(0);blog("rollback",why);return 1;}blog("rollback failed",why);return 0;}

/* Stage + apply the first verifying bundle in the inbox; rejected bundles are renamed. */
static int boot_take_inbox(void){W pat[300],dir[300],b[300],r[300];IA_FIND fd;H h;IA_MANIFEST m;char why[96],nm[80];U32 i;int applied=0;
 ia_path(dir,IA_INBOX,0);if(!ia_isdir(dir))return 0;ia_path(pat,IA_INBOX,L"*.azup");
 h=FindFirstFileW(pat,&fd);if(h==BAD)return 0;
 do{ia_path(b,IA_INBOX,fd.name);for(i=0;i<79&&fd.name[i];i++)nm[i]=(char)fd.name[i];nm[i]=0;why[0]=0;
  if(ia_bundle_stage(b,&m,why)){blog("bundle verified",nm);why[0]=0;if(ia_apply_update(why)){boot_trial_set(1);blog("applied",m.version);applied=1;}else blog("apply refused",why);ia_delete(b);}
  else{blog("bundle rejected",why);ia_cat(ia_cat(r,b),L".rejected");ia_delete(r);MoveFileW(b,r);}
 }while(!applied&&FindNextFileW(h,&fd));
 FindClose(h);return applied;}

/* One manifest entry. A file that cannot be opened or read (still held by a
 * process that is ending, or a passing flash read error) is retried for ~6 s
 * before it counts as damaged; the first failure logs why (CE error code). */
static int boot_file_ok(const W*p,const IA_ENTRY*e){U32 k;
 for(k=0;k<12;k++){U8 h[32];U32 got=0,err;char m[96],*q;
  if(ia_hash_file(p,h,&got)){if(got==e->size&&!ia_mcmp(h,e->sha,32))return 1;
   if(!k){q=ia_scat(m,"content differs, size ");ia_utoa(q,got);blog(e->name,m);}return 0;}   /* read fine, bytes differ: really damaged */
  err=GetLastError();
  if(!k){q=ia_scat(m,"could not read (in use?), error ");q=ia_utoa(q,err);ia_scat(q,"; retrying");blog(e->name,m);}
  Sleep(500);}
 return 0;}
/* 1 if GMarket.exe and everything listed in manifest.txt verify. */
static int boot_verify_install(void){W man[300],p[300],nm[64];IA_MANIFEST m;U32 i;int app=0;
 ia_path(man,IA_DIR,L"manifest.txt");if(!ia_manifest_load(man,&m)){blog("verify","manifest.txt missing or unreadable");return 0;}
 for(i=0;i<m.count;i++){ia_ascii(nm,m.e[i].name);ia_path(p,IA_DIR,nm);
  if(!boot_file_ok(p,&m.e[i])){blog("verify mismatch",m.e[i].name);if(ia_eq(nm,L"GMarket.exe"))return 0;}
  if(ia_eq(nm,L"GMarket.exe"))app=1;}
 if(!app)blog("verify","GMarket.exe is not in the manifest");return app;}

/* ---- the factory media process (ISV seat) ---- */
#ifdef IA_HOST_TEST
#define BOOT_FACTORY_SETTLE_MS 1500u      /* host tests: same logic, shorter waits */
#define BOOT_FACTORY_WAIT_MS   3000u
int ia_proc_find(const W*exe,U32*pid);    /* tests/boot_host.c (kernel32 toolhelp) */
#else
/* Close HGaMedia AT ONCE: it registers as UComH's Media (id 70) about 0.2-0.5 s
 * after UComH starts it, and UComH 0x17D70 never replaces a registered entry
 * whose window is still recorded (0x182FC returns "complete" but changes
 * nothing), so a G Market registering later would get no car traffic at all.
 * Closed before it registers, the entry stays pending and G Market's own
 * registration becomes the normal StandBy one (initOfAvApp). */
#define BOOT_FACTORY_SETTLE_MS 0u
#define BOOT_FACTORY_WAIT_MS   25000u     /* never appeared: start G Market anyway */
typedef struct{U32 size,usage,pid;void*heap;U32 module,threads,parent;int prio;U32 flags;W exe[260];U32 membase,key;} IA_PROCENTRY;   /* CE PROCESSENTRY32 */
/* Cache toolhelp.dll once instead of LoadLibraryW/FreeLibrary on every poll tick. */
static H ia_th_lib;
static H(*ia_th_snap)(U32,U32);
static int(*ia_th_first)(H,void*),(*ia_th_more)(H,void*),(*ia_th_done)(H);
static int ia_th_ready(void){
 if(ia_th_snap&&ia_th_first&&ia_th_more&&ia_th_done)return 1;
 if(!ia_th_lib)ia_th_lib=LoadLibraryW(L"toolhelp.dll");
 if(!ia_th_lib)return 0;
 ia_th_snap=(H(*)(U32,U32))GetProcAddressW(ia_th_lib,L"CreateToolhelp32Snapshot");
 ia_th_first=(int(*)(H,void*))GetProcAddressW(ia_th_lib,L"Process32First");
 ia_th_more=(int(*)(H,void*))GetProcAddressW(ia_th_lib,L"Process32Next");
 ia_th_done=(int(*)(H))GetProcAddressW(ia_th_lib,L"CloseToolhelp32Snapshot");
 return ia_th_snap&&ia_th_first&&ia_th_more&&ia_th_done;}
/* 1 found (*pid set), 0 not running, -1 the process list is unavailable. */
static int ia_proc_find(const W*exe,U32*pid){H s;IA_PROCENTRY p;int found=0,next;
 if(!ia_th_ready())return -1;
 s=ia_th_snap(2,0);if(!s||s==BAD)return -1;                            /* TH32CS_SNAPPROCESS */
 ia_mset(&p,0,sizeof p);p.size=sizeof p;next=ia_th_first(s,&p);
 while(next){if(ia_eq(p.exe,exe)){*pid=p.pid;found=1;break;}ia_mset(&p,0,sizeof p);p.size=sizeof p;next=ia_th_more(s,&p);}
 ia_th_done(s);return found;}
#endif
#define GM_BT_TAKEOVER
extern IA_API H FindWindowW(const W*,const W*);
#include "bt-bridge.h"
#include "net-bridge.h"
/* The car throws away registry changes at every restart (only \DiskA3 files
 * persist), so Setup's Wi-Fi bridge registration is gone after a reboot.
 * Register it again once per boot, after G Market starts; the ESP32 firmware
 * re-enumerates while no driver talks to it, so a board plugged in since
 * power-on is picked up too. */
static int boot_net_done;
static void boot_net_register(void){char why[160];why[0]=0;if(boot_net_done)return;boot_net_done=1;
 ia_net_install(why);blog("Wi-Fi bridge",why[0]==';'?why+2:why);}
#define BOOT_FACTORY_EXE L"HGaMedia.exe"
static int boot_isv;              /* started from the ISV slot */
static int boot_factory_closed;   /* this launcher closed HGaMedia (so "factory" must start it again) */
static U32 boot_factory_reappeared;
/* Terminate one process and wait until it is gone. */
static int boot_kill(U32 pid){static const U32 access[2]={0,0x1f0fffu};U32 k;   /* CE ignores the access mask; desktop Windows needs one */
 for(k=0;k<2;k++){H h=OpenProcess(access[k],0,pid);int ok;if(!h)continue;
  ok=TerminateProcess(h,0);if(ok)WaitForSingleObject(h,5000);CloseHandle(h);if(ok)return 1;}
 return 0;}
/* Close the factory media app: 1 when it is gone (or never came). */
static int boot_close_factory(void){U32 pid=0,t0=GetTickCount(),seen=0,i;int r;char c[12];
 for(;;){r=ia_proc_find(BOOT_FACTORY_EXE,&pid);
  if(r<0){blog("process list unavailable","leaving the factory media app running");return 0;}
  if(r){if(!seen)seen=GetTickCount();                    /* no logging before the kill: every ms counts */
   if(GetTickCount()-seen>=BOOT_FACTORY_SETTLE_MS)break;}
  else if(GetTickCount()-t0>=BOOT_FACTORY_WAIT_MS){blog("factory media app never started","starting G Market");return 1;}
  Sleep(20);}
 for(i=0;i<4;i++){
  int killed=boot_kill(pid);U32 at=GetTickCount();
  if(!i){char m[64],*q=m;q=ia_scat(q,"seen after ms ");q=ia_utoa(q,seen-t0);q=ia_scat(q,", closed after ms ");ia_utoa(q,at-t0);blog("factory media app",m);}
  if(!killed)blog("could not close the factory media app","retrying");
  Sleep(300);r=ia_proc_find(BOOT_FACTORY_EXE,&pid);
  if(!r){boot_factory_closed=1;blog("factory media app closed",0);return 1;}
  if(r<0)break;}
 blog("factory media app would not close","leaving it running");return 0;}
/* While G Market runs: close HGaMedia again if something restarts it. */
static void boot_guard_factory(void){U32 pid;char c[12];
 if(!boot_isv||ia_proc_find(BOOT_FACTORY_EXE,&pid)<=0)return;
 boot_factory_reappeared++;boot_kill(pid);
 if(boot_factory_reappeared<=5||boot_factory_reappeared%50==0){ia_utoa(c,boot_factory_reappeared);blog("factory media app came back; closed it, times",c);}}

/* ---- automatic diagnostics to the USB stick (\DiskB\GMarketLogs, see ops-logs.h) ----
 * Triggers: G Market stopped unexpectedly, or G Market dropped collect-logs.txt
 * (car link not ready, music player crashed). Never spams: only with a stick
 * present, at most BOOT_LOGS_MAX copies per boot and BOOT_LOGS_GAP_MS apart. */
#ifdef IA_HOST_TEST
#define BOOT_LOGS_GAP_MS 1000u
#else
#define BOOT_LOGS_GAP_MS 120000u
#endif
#define BOOT_LOGS_MAX 3u
static U32 boot_logs_done,boot_logs_at;
/* Cloud upload: the same report staged in \DiskA3\GMarket\logstage (ops-logs.h),
 * which G Market POSTs to /logs when Wi-Fi is online (ui/cloud.c). Only when
 * G Market has made its car key (cloud in use), with the same limits. */
static U32 boot_stage_done,boot_stage_at;
static void boot_stage_logs(const char*reason){W p[300];char why[300];
 if(!ia_exists(ia_path(p,IA_DIR,L"car-key.txt")))return;
 if(boot_stage_done>=BOOT_LOGS_MAX||(boot_stage_done&&GetTickCount()-boot_stage_at<BOOT_LOGS_GAP_MS)){blog("logs not staged (limit)",reason);return;}
 boot_stage_done++;boot_stage_at=GetTickCount();why[0]=0;
 blog(op_collect_logs_stage("GMarketBoot",reason,why)?"logs staged for the cloud upload":"log staging failed",why);}
static void boot_auto_logs(const char*reason){W usb[300];char why[300];
 boot_stage_logs(reason);
 if(!ia_isdir(ia_path(usb,IA_USB,0)))return;
 /* "user: ..." = the driver asked (RAM report, Send logs, a mirroring attempt it ended):
  * up to 20 per boot, no gap. Automatic reasons keep BOOT_LOGS_MAX / BOOT_LOGS_GAP_MS. */
 {static U32 user_done;int user=reason[0]=='u'&&reason[1]=='s'&&reason[2]=='e'&&reason[3]=='r'&&reason[4]==':';
  if(user){if(user_done>=20){blog("logs not copied (limit)",reason);return;}user_done++;}
  else{if(boot_logs_done>=BOOT_LOGS_MAX||(boot_logs_done&&GetTickCount()-boot_logs_at<BOOT_LOGS_GAP_MS)){blog("logs not copied (limit)",reason);return;}
   boot_logs_done++;boot_logs_at=GetTickCount();}}
 why[0]=0;
 blog(op_collect_logs("GMarketBoot",reason,why)?"logs copied to USB":"log copy failed",reason);}
/* Freeze watchdog: G Market bumps a shared-memory counter on every UI tick
 * (ui/boot-health.c gm_heartbeat_poll). Stopped for BOOT_FREEZE_LOG_MS: copy
 * logs; for BOOT_FREEZE_KILL_MS: end G Market so the loop starts it again
 * (a frozen screen in the car is worse than a restart). */
#ifdef IA_HOST_TEST
#define BOOT_FREEZE_LOG_MS  1500u
#define BOOT_FREEZE_KILL_MS 3000u
#else
#define BOOT_FREEZE_LOG_MS  8000u
#define BOOT_FREEZE_KILL_MS 20000u
#endif
#define BOOT_FREEZE_EXIT 0x46525a45u     /* exit code given to a frozen G Market ("FRZE") */
typedef struct{U32 magic,beat,page,tick,step,msg,wparam,msg_tick,spare[8];} BOOT_HEARTBEAT;   /* 64 bytes, ui/boot-health.c */
static BOOT_HEARTBEAT*boot_hb;static U32 boot_hb_beat,boot_hb_at,boot_hb_logged,boot_hb_seen;
static void boot_heartbeat_open(void){H m;if(boot_hb)return;m=CreateFileMappingW(BAD,0,4,0,sizeof(BOOT_HEARTBEAT),L"AzeraGMarket.Heartbeat.v1");
 if(m)boot_hb=(BOOT_HEARTBEAT*)MapViewOfFile(m,2,0,0,sizeof(BOOT_HEARTBEAT));}
static void boot_heartbeat_reset(void){boot_heartbeat_open();boot_hb_at=GetTickCount();boot_hb_logged=0;if(boot_hb){boot_hb->magic=0;boot_hb_beat=boot_hb->beat;}}   /* wait for the new UI's first beat */
static char*boot_hex(char*o,U32 v){static const char h[]="0123456789abcdef";int k;for(k=0;k<8;k++)*o++=h[(v>>(28-4*k))&15];*o=0;return o;}
/* exe name of a process id ("?" if unknown) */
static void boot_proc_name(U32 pid,char*o){
#ifndef IA_HOST_TEST
 H s;IA_PROCENTRY p;int next;
 ia_scat(o,"?");if(!pid||!ia_th_ready())return;
 if(!(s=ia_th_snap(2,0))||s==BAD)return;
 ia_mset(&p,0,sizeof p);p.size=sizeof p;next=ia_th_first(s,&p);
 while(next){if(p.pid==pid){U32 i;for(i=0;p.exe[i]&&i<60;i++)o[i]=(char)p.exe[i];o[i]=0;break;}ia_mset(&p,0,sizeof p);p.size=sizeof p;next=ia_th_more(s,&p);}
 ia_th_done(s);
#else
 (void)pid;ia_scat(o,"host");
#endif
}
/* 1 = G Market was ended because it stayed frozen. */
/* Where the frozen UI thread is. Read-only.
 * - kernel context (CE returns the kernel frame when the thread is blocked in a
 *   system call: a pc 0x8xxxxxxx means "waiting inside CE");
 * - what G Market's message loop was dispatching (ui/boot-health.c spare[]);
 * - a scan of 8 KB of its stack below the message loop for words that look like
 *   return addresses into GMarket.exe (0x0001xxxx-0x001fxxxx) or CE DLLs
 *   (0x40xxxxxx-0x41xxxxxx), listed deepest first as -offset:value. */
static void boot_capture_ui(H child){
#ifndef IA_HOST_TEST
 static U32 ctx[128] __attribute__((aligned(8)));static U32 stk[128];char d[240],*o;U32 i,n,k,top,base,found=0;H t=boot_child_thread;
 if(t&&SuspendThread(t)!=0xffffffffu){ia_mset(ctx,0,sizeof ctx);ctx[0]=0x43u;   /* CONTEXT_FULL (ARM) */
  if(GetThreadContext(t,ctx)){o=ia_scat(d,"pc 0x");o=boot_hex(o,ctx[16]);o=ia_scat(o," lr 0x");o=boot_hex(o,ctx[15]);o=ia_scat(o," sp 0x");boot_hex(o,ctx[14]);blog("freeze regs",d);}
  ResumeThread(t);}
 if(!boot_hb||boot_hb->spare[0]!=0x53544b31u){blog("freeze where","no message-loop record (older G Market)");return;}
 { int(*cls)(H,W*,int)=(void*)GetProcAddressW(GetModuleHandleW(L"coredll.dll"),L"GetClassNameW");W c[40];U32 x;
   o=ia_scat(d,boot_hb->spare[5]?"inside DispatchMessage: msg 0x":"back in GetMessage; last dispatched msg 0x");o=boot_hex(o,boot_hb->spare[2]);o=ia_scat(o," hwnd 0x");o=boot_hex(o,boot_hb->spare[3]);
   c[0]=0;if(cls&&cls((H)boot_hb->spare[3],c,39)>0){o=ia_scat(o," class ");for(x=0;c[x]&&x<39;x++)*o++=(char)c[x];*o=0;}
   o=ia_scat(o,", started ms ago ");o=ia_utoa(o,GetTickCount()-boot_hb->spare[4]);
   o=ia_scat(o,"; controller window ");o=ia_scat(o,(boot_hb->spare[6]&0x80000000u)?"BUSY with msg 0x":"idle, last msg 0x");o=boot_hex(o,boot_hb->spare[6]&0x7fffffffu);
   o=ia_scat(o," ms ago ");ia_utoa(o,GetTickCount()-boot_hb->spare[7]);blog("freeze where",d);}
 top=boot_hb->spare[1]&~3u;base=top-8192u;
 o=ia_scat(d,"loop sp 0x");o=boot_hex(o,top);
 for(k=0;k<8192u/sizeof stk&&found<60;k++){U32 at=base+k*sizeof stk;n=0;
  if(!ReadProcessMemory(child,(const void*)at,stk,sizeof stk,&n)||!n)continue;
  for(i=0;i<n/4&&found<60;i++){U32 v=stk[i];
   if((v>=0x10000u&&v<0x200000u)||(v>=0x40000000u&&v<0x42000000u)){
    if(found%6==0){if(found)blog("freeze stack",d);o=d;*o=0;}
    o=ia_scat(o," -");o=ia_utoa(o,top-(at+i*4));o=ia_scat(o,":");o=boot_hex(o,v);found++;}}}
 if(found)blog("freeze stack",d);else{o=ia_scat(d,"no code addresses read, error ");ia_utoa(o,GetLastError());blog("freeze stack",d);}
#else
 (void)child;
#endif
}
static int boot_watch_heartbeat(H child){U32 now=GetTickCount(),stale;char r[120],*q;
 boot_heartbeat_open();if(!boot_hb||boot_hb->magic!=0x47484231u){boot_hb_at=now;return 0;}   /* UI not up yet */
 if(boot_hb->beat!=boot_hb_beat){if(!boot_hb_seen){boot_hb_seen=1;blog("G Market UI heartbeat","running (freeze watchdog armed)");}boot_hb_beat=boot_hb->beat;boot_hb_at=now;boot_hb_logged=0;return 0;}
 stale=now-boot_hb_at;
 if(stale>=BOOT_FREEZE_LOG_MS&&!boot_hb_logged){boot_hb_logged=1;q=ia_scat(r,"G Market not responding (screen frozen) on page ");q=ia_utoa(q,boot_hb->page);q=ia_scat(q,", step ");q=ia_utoa(q,boot_hb->step);
  { char d[200],*o=d;U32 fpid=0;o=ia_scat(o,"last window message 0x");o=boot_hex(o,boot_hb->msg);o=ia_scat(o," wparam 0x");o=boot_hex(o,boot_hb->wparam);
    o=ia_scat(o,", started ms ago ");o=ia_utoa(o,now-boot_hb->msg_tick);o=ia_scat(o,"; foreground window owner ");
    
#ifndef IA_HOST_TEST
    {H fg=GetForegroundWindow();if(fg)GetWindowThreadProcessId(fg,&fpid);}
#endif
    boot_proc_name(fpid,o);blog("freeze detail",d);}
  boot_capture_ui(child);
  blog("freeze",r);boot_auto_logs(r);}
 if(stale>=BOOT_FREEZE_KILL_MS){boot_capture_ui(child);blog("freeze","ending the frozen G Market so it starts again");TerminateProcess(child,BOOT_FREEZE_EXIT);
  if(WaitForSingleObject(child,30000)!=0)blog("freeze","G Market still has not ended 30 s after TerminateProcess");return 1;}
 return 0;}
/* G Market's request file: one line, the reason. Read, removed, acted on. */
static void boot_take_log_request(void){W p[300];static char t[260];int n=ia_read_small(ia_path(p,IA_DIR,L"collect-logs.txt"),t,sizeof t);
 if(n<0)return;ia_delete(p);if(n==0)ia_scat(t,"requested by G Market");boot_auto_logs(t);}

static W boot_args[512];          /* what UComH passed us: forwarded unchanged to the factory HGaMedia */
static W boot_gm_args[540];       /* "/ucomh-media [args]": G Market runs as UComH's Media endpoint (runtime/ucomh-media.c) */
static void boot_run_factory(const char*reason){W exe[300];H p;
 bt_take_end();
 if(boot_log_defer){boot_log_defer=0;boot_log_open();}   /* the race is over: write the buffered lines */
 if(boot_isv&&!boot_factory_closed){blog("leaving the factory HGaMedia running",reason);return;}   /* UComH started it and it is still there */
 blog("starting factory HGaMedia",reason);BT_SYS(exe,IA_FACTORY_AV,0);   /* real path also in the emulator build */
 p=boot_spawn(exe,!boot_isv&&boot_args[0]?boot_args:0);
 if(!p){blog("factory start FAILED","HGaMedia.exe could not be started");return;}
 if(boot_isv){CloseHandle(p);return;}                 /* nothing to supervise; exit so the ISV file is not held open */
 WaitForSingleObject(p,0xffffffffu);CloseHandle(p);blog("factory HGaMedia exited",0);}

static int boot_maintenance_wait(void){W p[300];U32 i;ia_path(p,IA_DIR,L"maintenance.lock");
 if(!ia_exists(p))return 1;blog("waiting","GMarketSetup maintenance in progress");
 for(i=0;i<1800&&ia_exists(p);i++)Sleep(1000);                /* at most 30 min */
 if(ia_exists(p)){blog("maintenance lock stale","removing it");ia_delete(p);}return 1;}

int boot_main(void){W usb[300],app[300],*cmd;U32 quick_exits=0,quick_start=0,round;H single;
 single=CreateMutexW(0,0,L"GMarketBoot.v1");if(!single||GetLastError()==183)return 1;   /* already running */
 boot_build_tag++;
#ifdef IA_EMULATOR_ROOT
 ia_cat(ia_root,IA_EMULATOR_ROOT);   /* emulator-only build (tests/boot_emulator.c): the emulator's RAM drive is too small for \DiskA3 */
#endif
 boot_log_open();cmd=GetCommandLineW();if(cmd){U32 i;for(i=0;i<511&&cmd[i];i++)boot_args[i]=cmd[i];boot_args[i]=0;}
 { W self[300];U32 n=GetModuleFileNameW(0,self,299),i;if(n&&n<299){self[n]=0;for(i=n;i>0&&self[i-1]!='\\'&&self[i-1]!='/';i--);boot_isv=ia_eq(self+i,IA_ISV_NAME);}}
 { W*p=ia_cat(boot_gm_args,L"/ucomh-media");if(boot_args[0]&&!boot_isv){*p++=' ';ia_cat(p,boot_args);}}
 blog("GMarketBoot start",boot_isv?"ISV slot (after HGaMedia)":"AV slot (instead of HGaMedia)");
 for(round=0;round<20;round++){U32 fails,code=0,started,healthy=0;W pa[300];H child;
  ia_path(usb,IA_USB_FLAG,0);
  if(ia_exists(usb)){boot_run_factory("AZERA-RESTORE-FACTORY.txt on USB");return 0;}
  boot_maintenance_wait();
  if(ia_factory_mode()){boot_run_factory("factory-mode.txt (Setup: Restore factory)");return 0;}
  if(ia_exists(ia_path(pa,IA_PREV,L"applied.txt"))&&!boot_trial()){blog("interrupted update found","undoing it");boot_rollback();}
  fails=boot_pending_count();
  if(fails>=2){
   if(boot_trial()&&boot_rollback()){boot_pending_clear();fails=0;}
   else{boot_run_factory("G Market did not start twice in a row (run GMarketSetup Repair)");return 0;}}
  /* ISV seat: close HGaMedia before it registers with UComH (see BOOT_FACTORY_SETTLE_MS),
   * so before the slower update/verification steps; those fall back to starting it again. */
  if(boot_isv&&!boot_factory_closed&&!boot_close_factory()){boot_log_defer=0;boot_log_open();blog("log","on the USB stick");return 0;}   /* HGaMedia keeps the seat */
  if(boot_log_defer){boot_log_defer=0;boot_log_open();blog("log","on the USB stick");}
  { char why[96];why[0]=0;W um[300];ia_path(um,IA_UPDATE,L"manifest.txt");
    if(ia_exists(um)){if(ia_apply_update(why)){boot_trial_set(1);blog("staged update applied",why);fails=0;}else blog("staged update not applied",why);}
    else if(boot_take_inbox())fails=0; }
  if(!boot_verify_install()){
   if(boot_trial()&&boot_rollback())continue;
   boot_pending_set(2);boot_run_factory("installed G Market failed verification");return 0;}
  boot_pending_set(fails+1);ia_path(app,IA_DIR,L"GMarket.exe");
  if(boot_isv)bt_take_begin();   /* Bluetooth bridge (bt-bridge.h): before UComH starts HGaPcomH */
  child=boot_spawn(app,boot_gm_args);
  if(!child){blog("GMarket.exe start failed",0);continue;}
  started=GetTickCount();blog("GMarket.exe started",0);boot_heartbeat_reset();
  boot_net_register();
  for(;;){U32 r=WaitForSingleObject(child,bt_state==BT_LOCKED?100u:bt_state==BT_STARTED?250u:2000u);
   boot_guard_factory();boot_take_log_request();bt_take_poll();
   if(r!=0&&boot_watch_heartbeat(child))r=0;            /* frozen: ended, handled like an exit */
   if(!healthy&&!boot_pending_present()){healthy=1;boot_commit_trial();blog("G Market healthy",0);}
   if(r==0)break;}
  GetExitCodeProcess(child,&code);CloseHandle(child);
  /* Information > "Open HGaMedia": G Market left open-factory.txt and closed itself. */
  { W of[300];ia_path(of,IA_DIR,L"open-factory.txt");
    if(boot_isv&&ia_exists(of)){ia_delete(of);boot_run_factory("switched from G Market (Information > Open HGaMedia)");return 0;}}
  { char c[16];ia_utoa(c,code);blog(healthy?"G Market exited":"G Market exited before it was healthy",c);}
  boot_take_log_request();
  if((!healthy||code>=0x80000000u)&&code!=BOOT_UPDATE_EXIT){char r[96],h[12],*q=r;U32 k;   /* a CE exception exit code is 0xCxxxxxxx */
   static const char hx[]="0123456789abcdef";for(k=0;k<8;k++)h[k]=hx[(code>>(28-4*k))&15];h[8]=0;
   q=ia_scat(q,healthy?"G Market stopped unexpectedly, exit code 0x":"G Market stopped before it was up, exit code 0x");ia_scat(q,h);boot_auto_logs(r);}
  if(code==BOOT_UPDATE_EXIT){boot_pending_clear();continue;}
  if(healthy){                                   /* ran fine, then quit: restart it, unless it keeps quitting */
   boot_pending_clear();
   if(!quick_exits||(U32)(GetTickCount()-quick_start)>600000u){quick_exits=0;quick_start=GetTickCount();}
   if(++quick_exits>=3){boot_run_factory("G Market exited 3 times in 10 minutes");return 0;}
   continue;}
  (void)started;                                 /* unhealthy: boot.pending stays, loop counts it */
 }
 boot_run_factory("too many restarts");return 0;}   /* boot_run_factory calls bt_take_end */

#ifndef IA_HOST_TEST
/* CE starts the thread with SP 4-aligned; the code below needs 8 for 64-bit locals. */
static void boot_entry(void) __attribute__((noreturn,used));
static void boot_entry(void){ExitThread((U32)boot_main());for(;;);}
__attribute__((naked)) void CollectorEntry(void){__asm__ volatile("bic sp, sp, #15\n\tb boot_entry");}
#endif
