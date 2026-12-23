/* Bluetooth bridge: the factory Bluetooth service with G Market's control endpoint.
 *
 * The factory chain is UComH -> HGaPcomH.exe (owns COM4 and the Parrot module)
 * -> btNeoP.exe (phones, pairing, calls). HGaPcomH starts btNeoP once, from the
 * fixed path \DiskA\Application\BT\btNeoP.exe (HGaPcomH 0x11E68), never watches
 * it, and accepts only the FIRST btNeoP that registers (0x12538, one-byte 30).
 *
 * The bridge is the car's own btNeoP with three bytes changed (import HMI.dll ->
 * ABH.dll; analysis/prototypes/bt-owner-bridge). ABH.dll forwards every HMI call
 * to \DiskA\Shared\hmi.dll and adds the AzeraBtOwnerBridge1 window that G Market
 * talks to (pairing, saved phones, calls). Everything else is factory code.
 *
 * Setup builds \DiskA3\GMarketBT from the car's own \DiskA\Application\BT
 * (btNeoP patched only if its SHA-256 is the known factory build) plus ABH.dll.
 *
 * At boot (launcher, ISV seat) there is no race to win: before Bluetooth starts
 * the launcher holds the factory btNeoP.exe open with no sharing, so HGaPcomH's
 * own start of it fails (HGaPcomH ignores the result). Once HGaPcomH is up the
 * launcher lets go and starts the bridge copy, which is then the first and only
 * btNeoP to register. Anything unexpected -> the launcher starts the factory
 * btNeoP itself, which is what HGaPcomH would have done: today's behaviour. */
#ifndef GM_INSTALL_BT_BRIDGE_H
#define GM_INSTALL_BT_BRIDGE_H
#define IA_BT_DIR          L"\\DiskA3\\GMarketBT"
#define IA_BT_FACTORY_DIR  L"\\DiskA\\Application\\BT"
#define IA_BT_OFF_MARKER   L"\\DiskA3\\GMarket\\bt-factory.txt"   /* present: leave Bluetooth fully factory */
#define IA_BT_STD_MARKER   L"\\DiskA3\\GMarket\\bt-standard.txt"  /* present: bridge with stock factory timings (btNeoP-std.exe) */
#define IA_BT_NEO_SIZE     687616u
#define IA_BT_NEO_PATCH    610716u                               /* "HMI" of the HMI.dll import name */
/* Verified ARM speed patches (all checked against exact factory bytes + full-file SHA-256;
 * none overlap ABH.dll's 14 32-byte anchors in analysis/prototypes/bt-owner-bridge/anchors.h):
 *   1. VA 0x5E920 (0x4DD20): timer 0xBD post-*PBDADDR delay  4000 ms -> 512 ms
 *   2. VA 0x5E768 (0x4DB68): timer 0xB1/0x91 reconnect wait 30000 ms -> 10000 ms
 *   3. VA 0x72244 (0x61644): Sleep(300) before auto-connect   300 ms -> 20 ms
 *   4. VA 0x72DFC (0x621FC): Sleep(2000) A2DP->AVRCP stall   2000 ms -> 256 ms
 *   5. VA 0x888B0 (0x77CB0): AT queue memset (1024-n)*528 B  ~540 KB -> 528 B (1 slot) */
#define IA_BT_NEO_DELAY    0x4DD20u                              /* VA 0x5E920 */
#define IA_BT_NEO_RECON_TO 0x4DB68u                              /* VA 0x5E768 */
#define IA_BT_NEO_INIT_SLP 0x61644u                              /* VA 0x72244 */
#define IA_BT_NEO_AVRC_SLP 0x621FCu                              /* VA 0x72DFC */
#define IA_BT_NEO_QMEMSET  0x77CB0u                              /* VA 0x888B0 */
static const U8 ia_bt_delay_old[4]={0xFA,0x3E,0xA0,0xE3};        /* mov r3,#0xFA0 (4000 ms) */
static const U8 ia_bt_delay_new[4]={0x02,0x3C,0xA0,0xE3};        /* mov r3,#0x200 (512 ms) */
static const U8 ia_bt_recon_old[8]={0x75,0x3C,0xA0,0xE3,0x30,0x30,0x83,0xE3}; /* mov r3,#0x7500; orr r3,#0x30 (30000 ms) */
static const U8 ia_bt_recon_new[8]={0x27,0x3C,0xA0,0xE3,0x10,0x30,0x83,0xE3}; /* mov r3,#0x2700; orr r3,#0x10 (10000 ms) */
static const U8 ia_bt_initslp_old[4]={0x4B,0x0F,0xA0,0xE3};      /* mov r0,#0x12C (300 ms) */
static const U8 ia_bt_initslp_new[4]={0x14,0x00,0xA0,0xE3};      /* mov r0,#0x14  (20 ms) */
static const U8 ia_bt_avrcslp_old[4]={0x7D,0x0E,0xA0,0xE3};      /* mov r0,#0x7D0 (2000 ms) */
static const U8 ia_bt_avrcslp_new[4]={0x01,0x0C,0xA0,0xE3};      /* mov r0,#0x100 (256 ms) */
static const U8 ia_bt_qmemset_old[4]={0x01,0x2B,0x63,0xE2};      /* rsb r2,r3,#0x400 (~540 KB) */
static const U8 ia_bt_qmemset_new[4]={0x01,0x20,0xA0,0xE3};      /* mov r2,#1        (528 B) */
static const U8 ia_bt_neo_sha[32]={0x86,0x55,0x89,0xbf,0x8d,0x80,0x14,0xdb,0xbd,0xe9,0xc0,0x72,0x53,0xa1,0x25,0xd4,
                                   0xd3,0x68,0x29,0x3c,0x71,0x81,0x97,0xa7,0x0a,0x46,0x60,0x97,0x1d,0x31,0x53,0x6b};
/* copied unchanged from the factory folder (btNeoP loads BTDB.dll and its data files from its own folder) */
static const W*const ia_bt_copies[]={L"BTDB.dll",L"sqlite.dll",L"TIMBRE_PARAM.dat",L"BT_HCS_NA_Helper_English.dat",
 L"BT_HCS_NA_Helper_French.dat",L"BT_HCS_NA_Helper_Spanish.dat",L"french_bt.dat",L"spanish_bt.dat",0};

/* factory files: under the test root in host tests, at their real path in the emulator build */
#ifdef IA_EMULATOR_ROOT
#define BT_SYS(p,a,b) ia_path_raw(p,a,b)     /* emulator: the factory files are at the real path, outside the test root */
static W*ia_path_raw(W*out,const W*a,const W*b){W*p=ia_cat(out,a);if(b){*p++='\\';ia_cat(p,b);}return out;}
#else
#define BT_SYS(p,a,b) ia_path(p,a,b)
#endif
static int ia_bt_installed(void){W p[300],q[300];return ia_exists(ia_path(p,IA_BT_DIR,L"btNeoP.exe"))&&ia_exists(ia_path(q,IA_BT_DIR,L"ABH.dll"));}
static int ia_bt_off(void){W p[300];return ia_exists(ia_path(p,IA_BT_OFF_MARKER,0));}
static int ia_bt_std(void){W p[300];return ia_exists(ia_path(p,IA_BT_STD_MARKER,0));}

/* Setup (Install / Repair). Returns 1 when the bridge is in place or was
 * deliberately skipped (why says which); 0 only on a write failure. */
static U8 ia_bt_buf[IA_BT_NEO_SIZE];
/* hash + verified copy, tried twice (the emulator's shared folder can return
 * different bytes on the first read of a fresh file; harmless on the car) */
static int ia_bt_copy(const W*src,const W*dst){U8 h[32];U32 s,k;for(k=0;k<2;k++)if(ia_hash_file(src,h,&s)&&ia_copy_verified(src,dst,h,s))return 1;return 0;}
/* the factory btNeoP into ia_bt_buf: 1 known build, 0 other version, -1 missing (two reads, as above) */
static int ia_bt_read_neo(const W*src){H f;U32 n,k;U8 h[32];IA_SHA s;
 for(k=0;k<2;k++){f=CreateFileW(src,0x80000000u,1,0,3,0x80,0);if(f==BAD)return -1;n=0;
  if(GetFileSize(f,0)!=IA_BT_NEO_SIZE||!ReadFile(f,ia_bt_buf,IA_BT_NEO_SIZE,&n,0)||n!=IA_BT_NEO_SIZE){CloseHandle(f);return 0;}CloseHandle(f);
  ia_sha_init(&s);ia_sha_add(&s,ia_bt_buf,n);ia_sha_done(&s,h);if(!ia_mcmp(h,ia_bt_neo_sha,32)&&!ia_mcmp(ia_bt_buf+IA_BT_NEO_PATCH,"HMI.dll",7))return 1;}
 return 0;}
static int ia_bt_install(char*why){W src[300],dst[300];U32 i,patched=0;int r;
 r=ia_bt_read_neo(BT_SYS(src,IA_BT_FACTORY_DIR,L"btNeoP.exe"));
 if(r<0){ia_sappend(why,"; Bluetooth bridge skipped (factory btNeoP.exe not found)");return 1;}
 if(!r){ia_sappend(why,"; Bluetooth bridge skipped (this car has a different btNeoP version)");return 1;}
 if(!ia_mkdir(ia_path(dst,IA_BT_DIR,0))){ia_sappend(why,"; could not create \\DiskA3\\GMarketBT");return 0;}
 for(i=0;ia_bt_copies[i];i++){
  BT_SYS(src,IA_BT_FACTORY_DIR,ia_bt_copies[i]);ia_path(dst,IA_BT_DIR,ia_bt_copies[i]);
  if(ia_absent(src))continue;
  if(!ia_bt_copy(src,dst)){ia_sappend(why,"; Bluetooth bridge: copy failed");return 0;}}
 { ia_path(src,IA_DIR,L"ABH.dll");ia_path(dst,IA_BT_DIR,L"ABH.dll");
   if(!ia_bt_copy(src,dst)){ia_sappend(why,"; Bluetooth bridge: ABH.dll copy failed");return 0;}}
 ia_bt_buf[IA_BT_NEO_PATCH]='A';ia_bt_buf[IA_BT_NEO_PATCH+1]='B';ia_bt_buf[IA_BT_NEO_PATCH+2]='H';   /* import name */
 /* Standard-timing bridge copy (HMI->ABH only): lets the driver switch back and forth
  * between Fast and Standard Bluetooth timing at any time without re-running Setup. */
 ia_write_verified(ia_path(dst,IA_BT_DIR,L"btNeoP-std.exe"),ia_bt_buf,IA_BT_NEO_SIZE);
 if(!ia_mcmp(ia_bt_buf+IA_BT_NEO_DELAY,ia_bt_delay_old,4)){ia_mcpy(ia_bt_buf+IA_BT_NEO_DELAY,ia_bt_delay_new,4);patched++;}
 if(!ia_mcmp(ia_bt_buf+IA_BT_NEO_RECON_TO,ia_bt_recon_old,8)){ia_mcpy(ia_bt_buf+IA_BT_NEO_RECON_TO,ia_bt_recon_new,8);patched++;}
 if(!ia_mcmp(ia_bt_buf+IA_BT_NEO_INIT_SLP,ia_bt_initslp_old,4)){ia_mcpy(ia_bt_buf+IA_BT_NEO_INIT_SLP,ia_bt_initslp_new,4);patched++;}
 if(!ia_mcmp(ia_bt_buf+IA_BT_NEO_AVRC_SLP,ia_bt_avrcslp_old,4)){ia_mcpy(ia_bt_buf+IA_BT_NEO_AVRC_SLP,ia_bt_avrcslp_new,4);patched++;}
 if(!ia_mcmp(ia_bt_buf+IA_BT_NEO_QMEMSET,ia_bt_qmemset_old,4)){ia_mcpy(ia_bt_buf+IA_BT_NEO_QMEMSET,ia_bt_qmemset_new,4);patched++;}
 if(patched==5)ia_sappend(why,"; Bluetooth speed patches applied (5/5: 0.5 s startup, 10 s reconnect, 256 ms AVRCP, 528 B queue clear)");
 if(!ia_write_verified(ia_path(dst,IA_BT_DIR,L"btNeoP.exe"),ia_bt_buf,IA_BT_NEO_SIZE)){ia_sappend(why,"; Bluetooth bridge: btNeoP write failed");return 0;}
 ia_sappend(why,"; Bluetooth bridge installed");return 1;}
/* Restore factory / Uninstall: the folder holds only copies, so it all goes. */
static void ia_bt_remove(char*why){W p[300];U32 i;
 ia_delete(ia_path(p,IA_BT_DIR,L"btNeoP.exe"));ia_delete(ia_path(p,IA_BT_DIR,L"btNeoP-std.exe"));ia_delete(ia_path(p,IA_BT_DIR,L"ABH.dll"));
 for(i=0;ia_bt_copies[i];i++)ia_delete(ia_path(p,IA_BT_DIR,ia_bt_copies[i]));
 RemoveDirectoryW(ia_path(p,IA_BT_DIR,0));if(why&&!ia_bt_installed())ia_sappend(why,"; Bluetooth back to factory");}

#ifdef GM_BT_TAKEOVER
/* ---- launcher side (boot.c and tests/bt_take_test.c) ----
 * Needs: blog(), ia_proc_find(), FindWindowW, CreateProcessW. Polled. */
#define BT_PCOM_SETTLE_MS 0u               /* once FindWindow("PComH") succeeds, HGaPcomH's window is already up */
#define BT_LOCK_MAX_MS    1200000u         /* Bluetooth never started (20 min): let go */
#define BT_ENDPOINT_MS    90000u
enum{BT_IDLE,BT_LOCKED,BT_STARTED,BT_DONE};
static H bt_lock=BAD;static U32 bt_state,bt_locked_at,bt_pcom_at,bt_started_at,bt_pid;static int bt_use_std;
static int bt_start(const W*exe){U32 pi[4]={0,0,0,0};if(!CreateProcessW(exe,0,0,0,0,0,0,0,0,pi))return 0;bt_pid=pi[2];CloseHandle((H)pi[0]);CloseHandle((H)pi[1]);return 1;}
static void bt_release(void);
static void bt_start_factory(const char*why){W p[300];bt_release();blog("Bluetooth: starting the factory btNeoP",why);
 if(!bt_start(BT_SYS(p,IA_BT_FACTORY_DIR,L"btNeoP.exe")))blog("Bluetooth: factory btNeoP start FAILED",0);bt_state=BT_DONE;}
static void bt_release(void){if(bt_lock!=BAD){CloseHandle(bt_lock);bt_lock=BAD;}}
/* Before Bluetooth starts (the launcher runs right after HGaMedia; UComH starts
 * HGaPcomH later, after the navigation notice). */
static void bt_take_begin(void){W p[300];U32 pid;
 if(bt_state!=BT_IDLE)return;bt_state=BT_DONE;bt_use_std=0;
 if(ia_bt_off()){blog("Bluetooth","factory (bt-factory.txt)");return;}
 if(ia_exists(ia_path(p,L"\\DiskB\\AZERA-BT-FACTORY.txt",0))){blog("Bluetooth","factory (AZERA-BT-FACTORY.txt on the USB stick)");return;}
 if(!ia_bt_installed())return;
 if(ia_bt_std()||ia_exists(ia_path(p,L"\\DiskB\\AZERA-BT-STANDARD.txt",0)))bt_use_std=1;
 if(ia_proc_find(L"btNeoP.exe",&pid)>0||ia_proc_find(L"HGaPcomH.exe",&pid)>0){blog("Bluetooth","already started; factory Bluetooth this time");return;}
 bt_lock=CreateFileW(BT_SYS(p,IA_BT_FACTORY_DIR,L"btNeoP.exe"),0x80000000u,0,0,3,0x80,0);
 if(bt_lock==BAD){char e[12];ia_utoa(e,GetLastError());blog("Bluetooth: could not hold the factory btNeoP, factory Bluetooth this time; error",e);return;}
 bt_state=BT_LOCKED;bt_locked_at=GetTickCount();blog("Bluetooth",bt_use_std?"waiting for HGaPcomH to start the bridge (standard timing)":"waiting for HGaPcomH to start the bridge (fast)");}
static void bt_take_poll(void){U32 now=GetTickCount(),pid;W p[300];char m[80],*q;
 if(bt_state==BT_LOCKED){
  if(FindWindowW(L"PComH",0)){if(!bt_pcom_at)bt_pcom_at=now|1u;}
  else if(now-bt_locked_at>=BT_LOCK_MAX_MS){bt_release();bt_state=BT_DONE;blog("Bluetooth","HGaPcomH never started; let go of btNeoP");return;}
  if(!bt_pcom_at||now-bt_pcom_at<BT_PCOM_SETTLE_MS)return;
  if(ia_proc_find(L"btNeoP.exe",&pid)>0){bt_release();bt_state=BT_DONE;blog("Bluetooth","the factory btNeoP started anyway; leaving it (factory Bluetooth)");return;}
  /* the factory file stays locked (the bridge is a different file), so HGaPcomH's
   * own start of it fails whenever it happens; released only for a fallback */
  {const W*exe=(bt_use_std&&ia_exists(ia_path(p,IA_BT_DIR,L"btNeoP-std.exe")))?L"btNeoP-std.exe":L"btNeoP.exe";
   if(!bt_start(ia_path(p,IA_BT_DIR,exe))){bt_start_factory("the bridge would not start");return;}
   q=ia_scat(m,bt_use_std?"standard bridge btNeoP started, ms after HGaPcomH ":"bridge btNeoP started, ms after HGaPcomH ");ia_utoa(q,now-bt_pcom_at);blog("Bluetooth",m);}
  bt_state=BT_STARTED;bt_started_at=now;return;}
 if(bt_state==BT_STARTED){
  if(FindWindowW(L"AzeraBtOwnerBridge1",0)){q=ia_scat(m,"G Market control ready after ms ");ia_utoa(q,now-bt_started_at);blog("Bluetooth",m);bt_state=BT_DONE;return;}
  if(ia_proc_find(L"btNeoP.exe",&pid)==0&&ia_proc_find(L"btNeoP-std.exe",&pid)==0){bt_start_factory("the bridge stopped right after starting");return;}
  if(now-bt_started_at>=BT_ENDPOINT_MS){blog("Bluetooth","bridge running but its control window never appeared");bt_state=BT_DONE;}}}
/* The launcher is about to exit (its handles close with it): never leave
 * Bluetooth without a btNeoP. */
static void bt_take_end(void){U32 pid;
 if(bt_state!=BT_LOCKED)return;bt_release();
 if(bt_pcom_at||ia_proc_find(L"HGaPcomH.exe",&pid)>0){if(ia_proc_find(L"btNeoP.exe",&pid)<=0)bt_start_factory("launcher exiting");}
 bt_state=BT_DONE;}
#endif
#endif
