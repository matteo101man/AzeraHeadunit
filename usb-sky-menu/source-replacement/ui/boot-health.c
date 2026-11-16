/* Link to GMarketBoot.exe (install/boot.c) when G Market runs as the AV app.
 *  - After the UI has run for 10 s, delete boot.pending next to GMarket.exe:
 *    that tells the launcher this start was healthy (and commits an update).
 *  - Watch \DiskA3\GMarketInbox for a signed update bundle (*.azup); the Info
 *    page then offers "Restart to install update", which exits with 0x4155 so
 *    the launcher verifies and applies it, then starts G Market again.
 * Does nothing when G Market was not started from an installed folder. */
extern U32 GetModuleFileNameW(H,W*,U32);
extern int DeleteFileW(const W*);
extern U32 GetFileAttributesW(const W*);
extern H FindFirstFileW();   /* prototype comes later from storage.c (its own find-data type) */
extern int FindClose(void*);
extern int ReadFile(H,void*,U32,U32*,void*);
static U32 gm_boot_started,gm_boot_marked,gm_boot_checked,gm_update_ready,gm_exit_code;
static W gm_boot_version[32];
static int gm_boot_sibling(W*out,const W*name){U32 n=GetModuleFileNameW(0,out,260);W*p;if(!n||n>=200)return 0;p=out+n;while(p>out&&p[-1]!='\\')p--;if(p==out)return 0;while(*name)*p++=*name++;*p=0;return 1;}
static void gm_boot_read_version(void){W path[280];H f;char t[128];U32 n=0,i,k=0;
 gm_boot_version[0]=0;if(!gm_boot_sibling(path,L("manifest.txt")))return;
 f=CreateFileW(path,0x80000000u,1,0,3,0x80,0);if(f==(H)0xffffffffu)return;
 if(ReadFile(f,t,sizeof t-1,&n,0)&&n>8&&t[0]=='v'&&t[7]=='='){for(i=8;i<n&&t[i]!='\r'&&t[i]!='\n'&&k<31;i++)gm_boot_version[k++]=(W)(unsigned char)t[i];gm_boot_version[k]=0;}
 CloseHandle(f);}
static void gm_boot_poll(U32 now){W path[280];
 if(!gm_boot_started){gm_boot_started=now|1u;gm_boot_read_version();return;}
 if(!gm_boot_marked&&(U32)(now-gm_boot_started)>=10000u){gm_boot_marked=1;
  if(gm_boot_sibling(path,L("boot.pending"))&&GetFileAttributesW(path)!=0xffffffffu){DeleteFileW(path);logline(L("Boot: start marked healthy for GMarketBoot."));}}
 if((U32)(now-gm_boot_checked)>=5000u){U32 fd[150];void*h;gm_boot_checked=now;
  h=FindFirstFileW(L("\\DiskA3\\GMarketInbox\\*.azup"),fd);
  if(h!=(void*)0xffffffffu){FindClose(h);if(!gm_update_ready)logline(L("Boot: update bundle waiting in GMarketInbox."));gm_update_ready=1;}else gm_update_ready=0;}}
/* Only meaningful under GMarketBoot: otherwise nothing would apply the bundle. */
static int gm_boot_managed(void){W path[280];return gm_boot_sibling(path,L("GMarketBoot.exe"))&&GetFileAttributesW(path)!=0xffffffffu;}
static void gm_boot_restart_for_update(void){gm_exit_code=0x4155u;logline(L("Boot: closing so GMarketBoot can install the update."));if(app)PostMessageW(app,0x10,0,0);}
