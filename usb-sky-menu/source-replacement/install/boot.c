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
 * It has no window of its own. Log: \DiskA3\GMarketRecovery\boot.log. */
#include "update.h"
extern IA_API H CreateMutexW(void*,int,const W*);
extern IA_API int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern IA_API U32 WaitForSingleObject(H,U32);
extern IA_API int GetExitCodeProcess(H,U32*);
extern IA_API W*GetCommandLineW(void);
extern IA_API H FindFirstFileW(const W*,void*);
extern IA_API int FindNextFileW(H,void*);
extern IA_API int FindClose(H);
#ifndef IA_HOST_TEST
extern void ExitThread(U32);
#endif

#define BOOT_UPDATE_EXIT 0x4155u          /* G Market exit code: "apply update and restart me" */
#define BOOT_HEALTHY_MS  12000u           /* (G Market itself deletes boot.pending after ~10 s) */
#ifdef IA_HOST_TEST
typedef struct{U32 attr;U32 c[2],a[2],w[2];U32 hi,lo;U32 r0,r1;W name[260];W alt[14];U32 pad[4];} IA_FIND;   /* WIN32_FIND_DATAW */
#else
typedef struct{U32 attr;U32 c[2],a[2],w[2];U32 hi,lo;U32 oid;W name[260];} IA_FIND;                    /* CE WIN32_FIND_DATAW */
#endif
/* Start a process; returns its handle (thread handle closed) or 0. */
static H boot_spawn(const W*exe,W*args){
#ifdef IA_HOST_TEST
 struct{U32 cb;void*r,*d,*t;U32 x,y,w,h,cx,cy,fill,flags;unsigned short show,r2;void*r3,*in,*out,*err;} si={0};struct{H p,t;U32 pid,tid;} pi={0};
 si.cb=sizeof si;if(!CreateProcessW(exe,args,0,0,0,0,0,0,&si,&pi))return 0;CloseHandle(pi.t);return pi.p;
#else
 U32 pi[4]={0,0,0,0};if(!CreateProcessW(exe,args,0,0,0,0,0,0,0,pi))return 0;CloseHandle((H)pi[1]);return (H)pi[0];
#endif
}

volatile U32 boot_build_tag=0x47424f54u;   /* keeps a .data section for ce_build.py */
static W boot_log_path[300];
static void blog(const char*a,const char*b){char line[400],*p=line;p=ia_scat(p,"t=");p=ia_utoa(p,GetTickCount());p=ia_scat(p," ");p=ia_scat(p,a);if(b){p=ia_scat(p,": ");ia_scat(p,b);}ia_log(boot_log_path,line);}
static void boot_log_open(void){W rec[300],old[300];U32 a;H f;
 ia_path(rec,IA_RECOVERY,0);ia_mkdir(rec);ia_path(boot_log_path,IA_RECOVERY,L"boot.log");
 f=CreateFileW(boot_log_path,0x80000000u,1,0,3,0x80,0);
 if(f!=BAD){a=GetFileSize(f,0);CloseHandle(f);if(a!=0xffffffffu&&a>65536u){ia_path(old,IA_RECOVERY,L"boot.old.log");ia_delete(old);MoveFileW(boot_log_path,old);}}}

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

/* 1 if GMarket.exe and everything listed in manifest.txt verify. */
static int boot_verify_install(void){W man[300],p[300],nm[64];IA_MANIFEST m;U32 i;int app=0;
 ia_path(man,IA_DIR,L"manifest.txt");if(!ia_manifest_load(man,&m)){blog("verify","manifest.txt missing or unreadable");return 0;}
 for(i=0;i<m.count;i++){ia_ascii(nm,m.e[i].name);ia_path(p,IA_DIR,nm);
  if(!ia_file_is(p,m.e[i].sha,m.e[i].size)){blog("verify mismatch",m.e[i].name);if(ia_eq(nm,L"GMarket.exe"))return 0;}
  if(ia_eq(nm,L"GMarket.exe"))app=1;}
 if(!app)blog("verify","GMarket.exe is not in the manifest");return app;}

static W boot_args[512];          /* what UComH passed us: forwarded unchanged to the factory HGaMedia */
static W boot_gm_args[540];       /* "/ucomh-media [args]": G Market runs as UComH's Media endpoint (runtime/ucomh-media.c) */
static void boot_run_factory(const char*reason){W exe[300];H p;
 blog("starting factory HGaMedia",reason);ia_path(exe,IA_FACTORY_AV,0);
 p=boot_spawn(exe,boot_args[0]?boot_args:0);
 if(!p){blog("factory start FAILED","HGaMedia.exe could not be started");return;}
 WaitForSingleObject(p,0xffffffffu);CloseHandle(p);blog("factory HGaMedia exited",0);}

static int boot_maintenance_wait(void){W p[300];U32 i;ia_path(p,IA_DIR,L"maintenance.lock");
 if(!ia_exists(p))return 1;blog("waiting","GMarketSetup maintenance in progress");
 for(i=0;i<1800&&ia_exists(p);i++)Sleep(1000);                /* at most 30 min */
 if(ia_exists(p)){blog("maintenance lock stale","removing it");ia_delete(p);}return 1;}

int boot_main(void){W usb[300],app[300],*cmd;U32 quick_exits=0,quick_start=0,round;H single;
 single=CreateMutexW(0,0,L"GMarketBoot.v1");if(!single||GetLastError()==183)return 1;   /* already running */
 boot_build_tag++;boot_log_open();cmd=GetCommandLineW();if(cmd){U32 i;for(i=0;i<511&&cmd[i];i++)boot_args[i]=cmd[i];boot_args[i]=0;}
 { W*p=ia_cat(boot_gm_args,L"/ucomh-media");if(boot_args[0]){*p++=' ';ia_cat(p,boot_args);}}
 blog("GMarketBoot start",0);
 for(round=0;round<20;round++){U32 fails,code=0,started,healthy=0;W pa[300];H child;
  ia_path(usb,IA_USB_FLAG,0);
  if(ia_exists(usb)){boot_run_factory("AZERA-RESTORE-FACTORY.txt on USB");return 0;}
  boot_maintenance_wait();
  if(ia_exists(ia_path(pa,IA_PREV,L"applied.txt"))&&!boot_trial()){blog("interrupted update found","undoing it");boot_rollback();}
  fails=boot_pending_count();
  if(fails>=2){
   if(boot_trial()&&boot_rollback()){boot_pending_clear();fails=0;}
   else{boot_run_factory("G Market did not start twice in a row (run GMarketSetup Repair)");return 0;}}
  { char why[96];why[0]=0;W um[300];ia_path(um,IA_UPDATE,L"manifest.txt");
    if(ia_exists(um)){if(ia_apply_update(why)){boot_trial_set(1);blog("staged update applied",why);fails=0;}else blog("staged update not applied",why);}
    else if(boot_take_inbox())fails=0; }
  if(!boot_verify_install()){
   if(boot_trial()&&boot_rollback())continue;
   boot_pending_set(2);boot_run_factory("installed G Market failed verification");return 0;}
  boot_pending_set(fails+1);ia_path(app,IA_DIR,L"GMarket.exe");
  child=boot_spawn(app,boot_gm_args);
  if(!child){blog("GMarket.exe start failed",0);continue;}
  started=GetTickCount();blog("GMarket.exe started",0);
  for(;;){U32 r=WaitForSingleObject(child,2000);
   if(!healthy&&!boot_pending_present()){healthy=1;boot_commit_trial();blog("G Market healthy",0);}
   if(r==0)break;}
  GetExitCodeProcess(child,&code);CloseHandle(child);
  { char c[16];ia_utoa(c,code);blog(healthy?"G Market exited":"G Market exited before it was healthy",c);}
  if(code==BOOT_UPDATE_EXIT){boot_pending_clear();continue;}
  if(healthy){                                   /* ran fine, then quit: restart it, unless it keeps quitting */
   boot_pending_clear();
   if(!quick_exits||(U32)(GetTickCount()-quick_start)>600000u){quick_exits=0;quick_start=GetTickCount();}
   if(++quick_exits>=3){boot_run_factory("G Market exited 3 times in 10 minutes");return 0;}
   continue;}
  (void)started;                                 /* unhealthy: boot.pending stays, loop counts it */
 }
 boot_run_factory("too many restarts");return 0;}

#ifndef IA_HOST_TEST
/* CE starts the thread with SP 4-aligned; the code below needs 8 for 64-bit locals. */
static void boot_entry(void) __attribute__((noreturn,used));
static void boot_entry(void){ExitThread((U32)boot_main());for(;;);}
__attribute__((naked)) void CollectorEntry(void){__asm__ volatile("bic sp, sp, #15\n\tb boot_entry");}
#endif
