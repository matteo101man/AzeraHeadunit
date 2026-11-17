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
/* Automatic diagnostics: ask GMarketBoot to copy the logs to the USB stick
 * (\DiskB\GMarketLogs). G Market only drops collect-logs.txt (one line, the
 * reason) next to itself; the launcher does the copying and decides how often
 * (install/boot.c boot_auto_logs: USB present, at most 3 per boot, 2 min apart). */
extern int WriteFile(H,const void*,U32,U32*,void*);
static U32 gm_autolog_last,gm_autolog_link_reported;
static void gm_autolog_request(const char*reason){W path[280];H f;U32 n=0,len=0,now=GetTickCount();
 if(gm_autolog_last&&(U32)(now-gm_autolog_last)<120000u)return;
 if(!gm_boot_sibling(path,L("collect-logs.txt"))||GetFileAttributesW(path)!=0xffffffffu)return;   /* one already waiting */
 f=CreateFileW(path,0x40000000u,0,0,2,0x80,0);if(f==(H)0xffffffffu)return;
 while(reason[len]&&len<240)len++;WriteFile(f,reason,len,&n,0);CloseHandle(f);gm_autolog_last=now|1u;
 logline(L("Diagnostics: asked GMarketBoot to copy logs to the USB stick."));}
static char*gm_autolog_num(char*o,U32 v){char t[12];int k=0;do t[k++]=(char)('0'+v%10);while(v/=10);while(k)*o++=t[--k];*o=0;return o;}
static char*gm_autolog_cat(char*o,const char*s){while(*s)*o++=*s++;*o=0;return o;}
/* 45 s after start in Media mode the car link must be READY; otherwise every
 * car feature shows as unavailable. Reported once per run. */
static void gm_autolog_link_check(U32 now){char r[160],*o;GM_U32 phase;
 if(gm_autolog_link_reported||!gm_media_mode||(U32)(now-gm_boot_started)<45000u)return;
 phase=gm_runtime_media_phase();
 /* READY but nothing ever arrived: HGaMedia registered with UComH before the
  * launcher closed it, so UComH still sends the car's traffic to its window. */
 if(phase==GM_UM_READY&&gm_um.received)return;
 gm_autolog_link_reported=1;o=gm_autolog_cat(r,phase==GM_UM_READY?"car link READY but no car traffic 45 s after start (HGaMedia registered first?): media phase ":"car link not ready 45 s after start: media phase ");o=gm_autolog_num(o,phase);
 o=gm_autolog_cat(o," transport ");o=gm_autolog_num(o,gm_transport);o=gm_autolog_cat(o," error ");gm_autolog_num(o,gm_transport_error);
 gm_autolog_request(r);}
static void gm_boot_poll(U32 now){W path[280];
 if(!gm_boot_started){gm_boot_started=now|1u;gm_boot_read_version();return;}
 gm_autolog_link_check(now);
 if(!gm_boot_marked&&(U32)(now-gm_boot_started)>=10000u){gm_boot_marked=1;
  if(gm_boot_sibling(path,L("boot.pending"))&&GetFileAttributesW(path)!=0xffffffffu){DeleteFileW(path);logline(L("Boot: start marked healthy for GMarketBoot."));}}
 if((U32)(now-gm_boot_checked)>=5000u){U32 fd[150];void*h;gm_boot_checked=now;
  h=FindFirstFileW(L("\\DiskA3\\GMarketInbox\\*.azup"),fd);
  if(h!=(void*)0xffffffffu){FindClose(h);if(!gm_update_ready)logline(L("Boot: update bundle waiting in GMarketInbox."));gm_update_ready=1;}else gm_update_ready=0;}}
/* Only meaningful under GMarketBoot: otherwise nothing would apply the bundle. */
static int gm_boot_managed(void){W path[280];return gm_boot_sibling(path,L("GMarketBoot.exe"))&&GetFileAttributesW(path)!=0xffffffffu;}
static void gm_boot_restart_for_update(void){gm_exit_code=0x4155u;logline(L("Boot: closing so GMarketBoot can install the update."));if(app)PostMessageW(app,0x10,0,0);}
