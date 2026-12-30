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
static int gm_boot_in_windows_dir(const W*path){static const W win[]={'\\','w','i','n','d','o','w','s','\\',0};U32 i;
 for(i=0;win[i];i++){W c=path[i];if(c>='A'&&c<='Z')c=(W)(c+32);if(c!=win[i])return 0;}return 1;}
static void gm_boot_join(W*out,const W*dir,const W*name){W*p=out;while(*dir)*p++=*dir++;*p++='\\';while(*name)*p++=*name++;*p=0;}
static int gm_boot_sibling(W*out,const W*name){U32 n=GetModuleFileNameW(0,out,260);W*p;
 if(!n||n>=200)return 0;p=out+n;while(p>out&&p[-1]!='\\')p--;if(p==out)return 0;while(*name)*p++=*name++;*p=0;
 /* ROM-resident \Windows\GMarket.exe: resolve helpers (AzeraCamera, AzeraSTT,
  * audio_probe, manifest) from \DiskA3\GMarket or \DiskB\GMarketSetup, and store
  * persistent settings on \DiskA3\GMarket when available. */
 if(gm_boot_in_windows_dir(out)){W alt[280];
  if(GetFileAttributesW(out)!=0xffffffffu)return 1;
  gm_boot_join(alt,L("\\DiskA3\\GMarket"),name);
  if(GetFileAttributesW(alt)!=0xffffffffu){p=out;for(n=0;alt[n];n++)*p++=alt[n];*p=0;return 1;}
  gm_boot_join(alt,L("\\DiskB\\GMarketSetup"),name);
  if(GetFileAttributesW(alt)!=0xffffffffu){p=out;for(n=0;alt[n];n++)*p++=alt[n];*p=0;return 1;}
  if(GetFileAttributesW(L("\\DiskA3"))!=0xffffffffu){
   CreateDirectoryW(L("\\DiskA3\\GMarket"),0);
   gm_boot_join(out,L("\\DiskA3\\GMarket"),name);
  }
 }
 return 1;}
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
static void gm_autolog_state(const char*reason);static U32 gm_music_failed_view(void);static void gm_cloud_logs_fault(const char*reason);   /* ui/cloud.c */
static void gm_autolog_request(const char*reason){W path[280];H f;U32 n=0,len=0,now=GetTickCount();
 if(gm_autolog_last&&(U32)(now-gm_autolog_last)<120000u)return;
 if(!gm_boot_sibling(path,L("collect-logs.txt"))||GetFileAttributesW(path)!=0xffffffffu)return;   /* one already waiting */
 gm_autolog_state(reason);
 f=CreateFileW(path,0x40000000u,0,0,2,0x80,0);if(f==(H)0xffffffffu)return;
 while(reason[len]&&len<240)len++;WriteFile(f,reason,len,&n,0);CloseHandle(f);gm_autolog_last=now|1u;
 gm_cloud_logs_fault(reason);   /* also to the G Market cloud when Wi-Fi is online (rate-limited there) */
 logline(L("Diagnostics: asked GMarketBoot to copy logs to the USB stick."));}
/* The driver asked for it (RAM report, a mirroring attempt they ended): no 2-minute gate,
 * and "user: " tells GMarketBoot to copy even right after an automatic copy. */
static void gm_autolog_user(const char*reason){W path[280];H f;U32 n=0,len=0;char line[260];const char*pre="user: ";
 if(!gm_boot_sibling(path,L("collect-logs.txt"))||GetFileAttributesW(path)!=0xffffffffu)return;   /* one already waiting */
 gm_autolog_state(reason);
 while(pre[len]){line[len]=pre[len];len++;}{U32 i;for(i=0;reason[i]&&len<250;i++)line[len++]=reason[i];}
 f=CreateFileW(path,0x40000000u,0,0,2,0x80,0);if(f==(H)0xffffffffu)return;
 WriteFile(f,line,len,&n,0);CloseHandle(f);logline(L("Diagnostics: asked GMarketBoot to copy logs to the USB stick."));}
/* UI heartbeat for GMarketBoot's freeze watchdog: shared memory
 * "AzeraGMarket.Heartbeat.v1" = {magic, beat, page, tick}, bumped on every UI
 * timer tick. The launcher copies logs when it stops for 8 s and restarts
 * G Market after 20 s (install/boot.c boot_watch_heartbeat). */
typedef struct{U32 magic,beat,page,tick,step,msg,wparam,msg_tick,spare[8];} GM_HEARTBEAT;   /* 64 bytes; step: what the UI thread is doing (gm_heartbeat_step_set); msg/wparam/msg_tick: the window message it last started handling */
static GM_HEARTBEAT*gm_heartbeat;static H gm_heartbeat_map;
/* 0 idle; 1 camera show, 2 camera hide; 100+page while a tap is handled (scene.c). */
static void gm_heartbeat_step_set(U32 step){if(gm_heartbeat)gm_heartbeat->step=step;}
/* spare[]: 0 'STK1', 1 stack address in the message loop (the launcher scans
 * below it for return addresses on a freeze), 2/3/4 message / hwnd / tick of
 * the message being dispatched, 5 1 while DispatchMessage runs (0 = back in
 * GetMessage), 6 controller-window message (top bit set while inside), 7 its tick. */
static void gm_heartbeat_dispatch(const void*msg,U32 sp,int in){const U32*q=msg;if(!gm_heartbeat)return;gm_heartbeat->spare[0]=0x53544b31u;gm_heartbeat->spare[1]=sp;
 if(in){gm_heartbeat->spare[2]=q[1];gm_heartbeat->spare[3]=q[0];gm_heartbeat->spare[4]=GetTickCount();}gm_heartbeat->spare[5]=(U32)in;}
static void gm_heartbeat_controller(U32 m,int in){if(!gm_heartbeat)return;gm_heartbeat->spare[6]=m|(in?0x80000000u:0);if(in)gm_heartbeat->spare[7]=GetTickCount();}
static void gm_heartbeat_msg(U32 m,U32 w){if(gm_heartbeat){gm_heartbeat->msg=m;gm_heartbeat->wparam=w;gm_heartbeat->msg_tick=GetTickCount();}}
static void gm_heartbeat_poll(U32 now){
 if(!gm_heartbeat){if(!gm_heartbeat_map)gm_heartbeat_map=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(GM_HEARTBEAT),L("AzeraGMarket.Heartbeat.v1"));
  if(gm_heartbeat_map)gm_heartbeat=MapViewOfFile(gm_heartbeat_map,2,0,0,sizeof(GM_HEARTBEAT));if(!gm_heartbeat)return;}
 gm_heartbeat->magic=0x47484231u;gm_heartbeat->page=(U32)gm_page;gm_heartbeat->tick=now;gm_heartbeat->beat++;}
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
/* gmarket-state.txt next to GMarket.exe, written just before a log request so
 * the copied logs show G Market's own view of the car link and its features. */
static void gm_autolog_state(const char*reason){W path[280];H f;char t[1400],*o=t;U32 n=0,now=GetTickCount();const GM_SNAPSHOT*s=&gm_ui_snapshot;
 if(!gm_boot_sibling(path,L("gmarket-state.txt")))return;
 o=gm_autolog_cat(o,"reason: ");o=gm_autolog_cat(o,reason);o=gm_autolog_cat(o,"\r\nuptime ms: ");o=gm_autolog_num(o,now-gm_boot_started);
 o=gm_autolog_cat(o,"\r\npage: ");o=gm_autolog_num(o,(U32)gm_page);
 o=gm_autolog_cat(o,"\r\nmedia mode: ");o=gm_autolog_num(o,gm_media_mode);o=gm_autolog_cat(o,"  phase: ");o=gm_autolog_num(o,gm_runtime_media_phase());
 o=gm_autolog_cat(o,"  ready reason: ");o=gm_autolog_num(o,gm_um.ready_reason);o=gm_autolog_cat(o,"  received: ");o=gm_autolog_num(o,gm_um.received);
 o=gm_autolog_cat(o,"  ignored: ");o=gm_autolog_num(o,gm_um.ignored);o=gm_autolog_cat(o,"  acc_on: ");o=gm_autolog_num(o,gm_um.acc_on);
 o=gm_autolog_cat(o,"  power_on: ");o=gm_autolog_num(o,gm_um.power_on);o=gm_autolog_cat(o,"  dropped: ");o=gm_autolog_num(o,gm_um.dropped);
 o=gm_autolog_cat(o,"\r\ntransport: ");o=gm_autolog_num(o,gm_transport);o=gm_autolog_cat(o,"  error: ");o=gm_autolog_num(o,gm_transport_error);
 o=gm_autolog_cat(o,"\r\nboot phase: ");o=gm_autolog_num(o,gm_core.boot.phase);o=gm_autolog_cat(o,"  init phase: ");o=gm_autolog_num(o,gm_status_init.phase);
 o=gm_autolog_cat(o,"\r\nsnapshot valid: 0x");{U32 v=s->valid,k;for(k=0;k<8;k++){*o++="0123456789abcdef"[(v>>(28-4*k))&15];}*o=0;}
 o=gm_autolog_cat(o,"  volume: ");o=gm_autolog_num(o,(U32)s->volume);o=gm_autolog_cat(o,"  source: ");o=gm_autolog_num(o,(U32)s->source);
 o=gm_autolog_cat(o,"  freq: ");o=gm_autolog_num(o,(U32)s->frequency);
 o=gm_autolog_cat(o,"\r\nsound phase: ");o=gm_autolog_num(o,gm_sound.phase);o=gm_autolog_cat(o,"  exclusive: ");o=gm_autolog_num(o,gm_sound.exclusive);
 o=gm_autolog_cat(o,"  volume valid: ");o=gm_autolog_num(o,gm_sound.volume_valid);o=gm_autolog_cat(o,"  error: ");o=gm_autolog_num(o,gm_sound.error);
 o=gm_autolog_cat(o,"\r\nradio phase: ");o=gm_autolog_num(o,gm_radio.phase);
 o=gm_autolog_cat(o,"\r\nclimate seen: ");o=gm_autolog_num(o,gm_um.datc_valid);o=gm_autolog_cat(o,"  updates: ");o=gm_autolog_num(o,gm_um.datc_seq);
 o=gm_autolog_cat(o,"\r\nmusic: failed ");o=gm_autolog_num(o,gm_music_failed_view());o=gm_autolog_cat(o,"\r\n");
 f=CreateFileW(path,0x40000000u,0,0,2,0x80,0);if(f==(H)0xffffffffu)return;WriteFile(f,t,(U32)(o-t),&n,0);CloseHandle(f);}
/* 60 s after start: if car features are still not usable, copy logs once. */
static U32 gm_autolog_status_reported;
static void gm_autolog_status_check(U32 now){
 if(gm_autolog_status_reported||!gm_media_mode||(U32)(now-gm_boot_started)<60000u)return;gm_autolog_status_reported=1;
 if(gm_runtime_media_phase()==GM_UM_READY&&gm_um.received&&gm_sound.exclusive&&gm_sound.volume_valid&&(gm_ui_snapshot.valid&GM_VALID_SOURCE))return;
 gm_autolog_request("car features still not usable 60 s after start (see gmarket-state.txt)");}
static void gm_boot_poll(U32 now){W path[280];
 gm_heartbeat_poll(now);
 if(!gm_boot_started){gm_boot_started=now|1u;gm_boot_read_version();return;}
 gm_autolog_link_check(now);gm_autolog_status_check(now);
 if(!gm_boot_marked&&(U32)(now-gm_boot_started)>=10000u){gm_boot_marked=1;
  if(gm_boot_sibling(path,L("boot.pending"))&&GetFileAttributesW(path)!=0xffffffffu){DeleteFileW(path);logline(L("Boot: start marked healthy for GMarketBoot."));}}
 if((U32)(now-gm_boot_checked)>=5000u){U32 fd[150];void*h;gm_boot_checked=now;
  h=FindFirstFileW(L("\\DiskA3\\GMarketInbox\\*.azup"),fd);
  if(h!=(void*)0xffffffffu){FindClose(h);if(!gm_update_ready)logline(L("Boot: update bundle waiting in GMarketInbox."));gm_update_ready=1;}else gm_update_ready=0;}}
/* Only meaningful under GMarketBoot: otherwise nothing would apply the bundle. */
static int gm_boot_managed(void){W path[280];return gm_boot_sibling(path,L("GMarketBoot.exe"))&&GetFileAttributesW(path)!=0xffffffffu;}
static void gm_boot_restart_for_update(void){gm_exit_code=0x4155u;logline(L("Boot: closing so GMarketBoot can install the update."));if(app)PostMessageW(app,0x10,0,0);}
