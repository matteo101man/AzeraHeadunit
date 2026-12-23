/* GMarketSetup.exe: the installer window. Install/Repair, Restore factory,
 * Uninstall, and USB driver backup/restore; the work is in ops-startup.h and
 * ops-files.h. The window sits at x=0, 700 px wide (the right edge of this
 * screen is clipped), buttons are 216x88, and every action asks first.
 * Log: \DiskB\GMarketSetup-report.txt, on the USB stick only. */
#include "ops-startup.h"
#include "ops-files.h"
#include "ops-manual.h"
#include "ops-logs.h"
#include "bt-bridge.h"
#include "net-bridge.h"   /* ESP32 Wi-Fi bridge USB driver (AzeraBridgeNet.dll) */
#include "setup-draw.h"
extern IA_API U32 GetModuleFileNameW(H,W*,U32);
extern IA_API H GetModuleHandleW(const W*);
extern IA_API U32 RegisterClassW(const void*);
extern IA_API H CreateWindowExW(U32,const W*,const W*,U32,int,int,int,int,H,H,H,void*);
extern IA_API int DefWindowProcW(H,U32,U32,U32);
extern IA_API int GetMessageW(void*,H,U32,U32);
extern IA_API int TranslateMessage(const void*);
extern IA_API int DispatchMessageW(const void*);
extern IA_API void PostQuitMessage(int);
extern IA_API int DestroyWindow(H);
extern IA_API int InvalidateRect(H,const void*,int);
extern IA_API H BeginPaint(H,void*);
extern IA_API int EndPaint(H,const void*);
extern IA_API H CreateThread(void*,U32,U32(*)(void*),void*,U32,U32*);
extern IA_API H CreateMutexW(void*,int,const W*);
extern IA_API W*GetCommandLineW(void);
extern IA_API int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern IA_API U32 WaitForSingleObject(H,U32);
extern void ExitThread(U32);
volatile U32 setup_build_tag=0x53455455u;   /* keeps a .data section for ce_build.py */

enum{A_INSTALL=1,A_FACTORY,A_UNINSTALL,A_DRV_BACKUP,A_DRV_RESTORE,A_LOGS,A_CLOSE};
static H su_win,su_big,su_mid,su_small;static W su_dir[300],su_exe[300],su_log_path[300],su_usb_log[300];
static volatile int su_busy;static int su_confirm;static char su_msg[400]="Choose an action.";
static char su_ver[40];static int su_state,su_pending,su_has_backup,su_installed,su_isv,su_factory_mode;
static int su_manual,su_show_manual;   /* manual steps offered (after a failure) / currently shown */

static void su_log(const char*what,const char*result){char line[720],*p=line;p=ia_scat(p,what);p=ia_scat(p,": ");ia_scat(p,result);
 (void)su_log_path;   /* logs go to the USB stick only, never to the head unit's drives */
 if(ia_isdir(ia_path(su_usb_log,IA_USB,0)))ia_log(ia_path(su_usb_log,IA_USB,L"GMarketSetup-report.txt"),line);}
static void su_refresh(void){W p[300];IA_MANIFEST m;
 su_installed=ia_manifest_load(ia_path(p,IA_DIR,L"manifest.txt"),&m);ia_mset(su_ver,0,sizeof su_ver);if(su_installed)ia_mcpy(su_ver,m.version,31);
 su_state=op_startup_state();su_pending=op_pending(0);su_isv=ia_isv_state();su_factory_mode=ia_factory_mode();
 if(su_pending==SC_GMARKET){op_pending_clear();su_pending=0;}   /* old DiskA route, replaced by the ISV slot */
 { W b[300];ia_path(b,OP_DRV_HOME,0);op_join(b,b,OP_DRIVER);su_has_backup=ia_exists(b);}}

static const W*su_label(int a){switch(a){
 case A_INSTALL:return su_pending?L"Finish after\nrestart":su_installed?L"Repair\nG Market":L"Install\nG Market";
 case A_FACTORY:return L"Restore factory\nHGaMedia";case A_UNINSTALL:return L"Uninstall\nG Market";
 case A_DRV_BACKUP:return L"Back up\nUSB driver";case A_DRV_RESTORE:return L"Restore\nUSB driver";case A_LOGS:return L"Copy logs\nto USB";default:return L"Close";}}
static const char*su_question(int a){switch(a){
 case A_INSTALL:return su_pending?"Finish the startup change now?":"Install G Market from this USB stick and make it start instead of the factory media screen? It starts from \\DiskA3\\Isv; the factory HGaMedia stays on the head unit as a backup.";
 case A_FACTORY:return "Make the factory HGaMedia start at boot again? G Market stays installed.";
 case A_UNINSTALL:return "Restore the factory HGaMedia and remove G Market's files? Backups and logs are kept.";
 case A_DRV_BACKUP:return "Save a copy of the working iPhone USB driver on the head unit (and on the USB stick)?";
 case A_DRV_RESTORE:return "Put the saved iPhone USB driver back? Unplug the iPhone first.";default:return "";}}
static void su_bx(int a,int*x,int*y){int i=a-1;*x=12+(i%3)*228;*y=152+(i/3)*98;}
#define SU_CLOSE_X 520
#define SU_CLOSE_Y 4
#define SU_CLOSE_W 168
#define SU_CLOSE_H 44

static U32 su_worker(void*arg) __attribute__((used));
static U32 su_worker(void*arg){int a=(int)(__SIZE_TYPE__)arg,r,manual=0;char why[640];U32 copied=0;why[0]=0;
 switch(a){
 case A_INSTALL:
  if(su_pending){r=op_startup(su_pending,why);manual=r!=OP_DONE;break;}
  if(!op_quiesce(why)){op_release();manual=1;break;}
  if(op_install_files(su_dir,why,&copied)){char s[300];s[0]=0;
   if(ia_isv_install(s)){char b[160];b[0]=0;if(!ia_bt_install(b))manual=1;ia_hook_install(b);ia_sappend(why,b);   /* bt-bridge.h, isv.h */
    b[0]=0;ia_net_install(b);ia_sappend(why,b);   /* net-bridge.h: never fails the install */
    ia_sappend(why,". G Market starts from \\DiskA3\\Isv at the next restart. Restart the head unit.");}
   else{ia_sappend(why,". ");ia_sappend(why,s);manual=1;}
   { char d[200];d[0]=0;W b[300];ia_path(b,OP_DRV_HOME,0);op_join(b,b,OP_DRIVER);if(ia_absent(b))op_driver_backup(d);}}
  else manual=1;
  op_release();break;
 case A_FACTORY:
  if(!ia_isv_remove(why)){manual=1;break;}
  ia_bt_remove(why);ia_hook_remove(why);ia_net_remove(why);
  if(op_startup_state()==SC_GMARKET){char s[300];s[0]=0;r=op_startup(SC_FACTORY,s);if(why[0])ia_sappend(why,". ");ia_sappend(why,s);if(r!=OP_DONE){manual=1;break;}}
  if(why[0])ia_sappend(why,". ");ia_sappend(why,"The factory HGaMedia starts at the next restart. Restart the head unit.");break;
 case A_UNINSTALL:
  if(!ia_isv_remove(why)){manual=1;break;}
  ia_bt_remove(why);ia_hook_remove(why);ia_net_remove(why);
  if(op_startup_state()==SC_GMARKET){char s[300];s[0]=0;r=op_startup(SC_FACTORY,s);if(why[0])ia_sappend(why,". ");ia_sappend(why,s);
   if(r==OP_RESTART){ia_sappend(why,". Then press Uninstall again.");manual=1;break;}
   if(r!=OP_DONE){manual=1;break;}}
  if(!op_quiesce(why)){op_release();break;}
  { char s[200];s[0]=0;op_uninstall_files(su_exe,s);ia_sappend(why,". ");ia_sappend(why,s);}
  op_release();break;
 case A_DRV_BACKUP:op_driver_backup(why);break;
 case A_DRV_RESTORE:{W b[300];op_join(b,su_dir,"AzeraIPhone-backup");if(!op_driver_restore(b,why))manual=1;}break;
 case A_LOGS:{char v[48];W mp[300],np[300],res[300];IA_MANIFEST m;v[0]=0;op_join(mp,su_dir,"manifest.txt");
  /* Once per head unit: can this CE image run VFP/NEON (FFmpeg, the music and mirror players need it)?
   * The probe logs each step to \DiskA3\neon-probe.txt before trying it; if it faults, CE shows its error box once. */
  op_join(np,su_dir,"neon_probe.exe");
  if(ia_exists(np)&&ia_absent(ia_path(res,L"\\DiskA3\\neon-probe.txt",0))){U32 pi[4]={0,0,0,0};
   if(CreateProcessW(np,0,0,0,0,0,0,0,0,pi)){WaitForSingleObject((H)pi[0],20000);CloseHandle((H)pi[0]);CloseHandle((H)pi[1]);}}
  /* audio_probe.exe is no longer run here: it now loads a kernel-mode driver, so only Information > Audio path test runs it */
  ia_scat(v,"Setup ");if(ia_manifest_load(mp,&m)){ia_mcpy(v+6,m.version,31);v[37]=0;}op_collect_logs(v,"Setup: Copy logs to USB",why);}break;}
 if(manual&&op_manual_prepare()){su_manual=1;ia_sappend(why,". Tap Manual steps to do it by hand.");}
 ia_mcpy(su_msg,why,sizeof su_msg-1);su_msg[sizeof su_msg-1]=0;su_log("action",why);su_refresh();su_busy=0;InvalidateRect(su_win,0,1);return 0;}
__attribute__((naked)) static U32 su_worker_entry(void*arg){__asm__ volatile("bic sp, sp, #15\n\tb su_worker");}

static void su_paint(H dc){int a,x,y;char line[200],*p;
 sd_fill(dc,0,0,700,480,SD_BG);
 if(su_show_manual){   /* full-screen manual steps with copy-paste paths */
  sd_text(dc,L"Manual install",16,8,450,40,su_big,SD_TEXT,0x20);
  sd_button(dc,472,6,216,60,L"Back",su_mid,1,SD_BTN);
  sd_atext(dc,op_manual_screen,16,74,680,400,su_small,SD_TEXT,0x10);return;}
 sd_text(dc,L"G Market Setup",16,8,490,40,su_big,SD_TEXT,0x20);
 sd_button(dc,SU_CLOSE_X,SU_CLOSE_Y,SU_CLOSE_W,SU_CLOSE_H,L"Close",su_mid,!su_busy,SD_BTN);
 p=line;p=ia_scat(p,su_installed?"Installed: version ":"G Market is not installed");if(su_installed)ia_scat(p,su_ver[0]?su_ver:"?");sd_atext(dc,line,16,52,670,30,su_mid,SD_TEXT,0x20);
 p=line;p=ia_scat(p,"Starts at boot: ");ia_scat(p,su_factory_mode?"factory HGaMedia (G Market switched off)":su_isv==IA_ISV_OURS?"G Market (from \\DiskA3\\Isv)":su_state==SC_GMARKET?"G Market (systemCfg)":su_state==SC_FACTORY?"factory HGaMedia":"unknown (systemCfg.xml)");
 if(su_isv==IA_ISV_FOREIGN)ia_sappend(line,"  - another program is in \\DiskA3\\Isv");
 if(su_pending)ia_sappend(line,su_pending==SC_GMARKET?"  - restart, then Finish":"  - restart, then Finish (factory)");sd_atext(dc,line,16,84,670,30,su_mid,SD_TEXT,0x20);
 sd_atext(dc,su_has_backup?"USB driver backup: saved on the head unit":"USB driver backup: none yet",16,116,670,30,su_mid,SD_DIM,0x20);
 if(su_confirm){
  sd_fill(dc,12,150,676,320,SD_RGB(30,52,82));sd_atext(dc,su_question(su_confirm),32,166,636,150,su_mid,SD_TEXT,0x10);
  sd_button(dc,32,352,300,100,L"Yes",su_big,1,SD_BTN);sd_button(dc,368,352,300,100,L"No",su_big,1,SD_BTN);return;}
 for(a=A_INSTALL;a<A_CLOSE;a++){su_bx(a,&x,&y);sd_button(dc,x,y,216,88,su_label(a),su_mid,!su_busy,a==A_UNINSTALL||a==A_FACTORY?SD_DANGER:SD_BTN);}
 if(su_manual&&!su_busy){sd_button(dc,472,354,216,88,L"Manual\nsteps",su_mid,1,SD_RGB(255,238,190));
  sd_atext(dc,su_msg,16,350,446,124,su_small,SD_TEXT,0x10);return;}
 sd_atext(dc,su_busy?"Working. Please wait and keep the head unit on.":su_msg,16,350,670,124,su_mid,su_busy?SD_RGB(255,220,120):SD_TEXT,0x10);}

static void su_start(int act){su_busy=1;su_log("start",(const char*)"");
 if(!CreateThread(0,0,su_worker_entry,(void*)(__SIZE_TYPE__)act,0,0)){su_busy=0;ia_scat(su_msg,"Could not start the worker; nothing changed.");}
 InvalidateRect(su_win,0,1);}
static void su_tap(int px,int py){int a,x,y;
 if(su_busy)return;
 if(su_show_manual){if(sd_hit(px,py,472,6,216,60)){su_show_manual=0;InvalidateRect(su_win,0,1);}return;}
 if(su_manual&&sd_hit(px,py,472,354,216,88)){su_show_manual=1;InvalidateRect(su_win,0,1);return;}
 if(su_confirm){
  if(sd_hit(px,py,32,352,300,100)){int act=su_confirm;su_confirm=0;su_start(act);return;}
  else if(sd_hit(px,py,368,352,300,100)){su_confirm=0;ia_scat(su_msg,"Cancelled. Nothing changed.");}
  InvalidateRect(su_win,0,1);return;}
 if(sd_hit(px,py,SU_CLOSE_X,SU_CLOSE_Y,SU_CLOSE_W,SU_CLOSE_H)){DestroyWindow(su_win);return;}
 for(a=A_INSTALL;a<A_CLOSE;a++){su_bx(a,&x,&y);if(!sd_hit(px,py,x,y,216,88))continue;
  if(a==A_LOGS){su_start(a);return;}                        /* writes only to the USB stick: no question */
  su_confirm=a;InvalidateRect(su_win,0,1);return;}}

static int su_proc(H h,U32 m,U32 w,U32 l){
 if(m==0x0F){U32 ps[16];H dc=BeginPaint(h,ps);su_paint(dc);EndPaint(h,ps);return 0;}
 if(m==0x202){su_tap((int)(l&0xffff),(int)(l>>16));return 0;}
 if(m==0x14)return 1;                                  /* WM_ERASEBKGND: painted in WM_PAINT */
 if(m==0x10){if(!su_busy)DestroyWindow(h);return 0;}
 if(m==2){PostQuitMessage(0);return 0;}
 return DefWindowProcW(h,m,w,l);}

static void su_main(void) __attribute__((used,noreturn));
static void su_main(void){struct{U32 style;void*proc;int cls,win;H inst,icon,cursor,brush;const W*menu,*name;} c;U32 msg[8],n;H inst,single;
 setup_build_tag++;
 single=CreateMutexW(0,0,L"GMarketSetup.v1");if(!single||GetLastError()==183)ExitThread(1);
 n=GetModuleFileNameW(0,su_exe,260);if(!n||n>=260)ExitThread(2);
 ia_cat(su_dir,su_exe);{W*e=su_dir+ia_len(su_dir);while(e>su_dir&&*e!='\\')e--;*e=0;}
 { W r[300];ia_mkdir(ia_path(r,IA_RECOVERY,0));ia_path(su_log_path,IA_RECOVERY,L"setup.log");}
 /* HGaMedia's "Copy logs to USB" button (hgamedia-hook) runs "GMarketSetup.exe /collect-logs": logs only, no window */
 { const W*cl=GetCommandLineW(),*k=L"/collect-logs";U32 i;if(cl)for(;*cl;cl++){for(i=0;k[i]&&cl[i]==k[i];i++);if(!k[i]){char why[300];why[0]=0;op_collect_logs("Setup (HGaMedia button)","HGaMedia: Copy logs to USB",why);ExitThread(0);}}}
 su_refresh();if(su_pending)ia_scat(su_msg,"A startup change is waiting. Press Finish after restart.");
 su_big=sd_font(30,1);su_mid=sd_font(21,1);su_small=sd_font(17,0);
 inst=GetModuleHandleW(0);ia_mset(&c,0,sizeof c);c.proc=(void*)su_proc;c.inst=inst;c.name=L"GMarketSetup";
 if(!RegisterClassW(&c))ExitThread(3);
 su_win=CreateWindowExW(8,c.name,L"G Market Setup",0x90000000,0,0,700,480,0,0,inst,0);   /* topmost popup at x=0 */
 if(!su_win)ExitThread(4);
 while(GetMessageW(msg,0,0,0)>0){TranslateMessage(msg);DispatchMessageW(msg);}
 ExitThread(0);}
__attribute__((naked)) void CollectorEntry(void){__asm__ volatile("bic sp, sp, #15\n\tb su_main");}
