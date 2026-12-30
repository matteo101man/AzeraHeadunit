/* 2.0.20: car position from the factory GPS/dead-reckoning process (read only).
 *
 * DrFish.exe runs the GPS chip (COM2, proprietary GN library) and sends a 512-byte
 * "HBM" datagram (type 1001) to the factory navigation over UDP 29000, 5 times a
 * second. It keeps that datagram in a global at fixed VA 0x000A4BF0 (DrFish has no
 * relocations, image base 0x10000). We copy it with ReadProcessMemory, after
 * checking five code words that pin this exact DrFish build, and only accept two
 * identical consecutive copies with type 1001 (no torn reads).
 *
 * Never touched: GPS1: (its GPS_Close stops every gps.dll thread until reboot),
 * COM2:, UDP 29000 (binding it would break the factory navigation), and no write
 * into any OEM process. Source: analysis/navigation/gps/gps-findings.md.
 *
 * Fields (offsets into the datagram; P = proven from code, I = inferred):
 *  0x44/0x48 s32 GPS lon/lat, 1/3,600,000 deg (order I)   0x50 f64 heading deg
 *  0x58 f64 speed m/s   0xA0 u32 satellites used   0xA4 u32 fix 0 none/1 2D/2 3D
 *  0xA8/0xAC s32 fused GPS+DR lon/lat (order I)   0x70.. date, 0x84.. time (UTC I)
 *
 * gps-feed.bin (\DiskB\GMarketLogs when the stick is in, else next to GMarket.exe):
 * the probe's format, so analysis/navigation/gps/decode_hbm.py reads it: 64-byte
 * "#RUN" text lines on every state change, and records u32 'HBMR', u32 tick,
 * u32 flags (bit0 HMA2Navi present, bit1 anchors ok), 512 raw bytes. One record a
 * second for 10 minutes, then one every 10 s; at most GM_GPS_LOG_MAX per run. */
extern H OpenProcess(U32,int,U32);
extern int ReadProcessMemory(H,const void*,void*,U32,U32*);
extern int CreateDirectoryW(const W*,void*);
extern U32 GetFileAttributesW(const W*);
extern U32 SetFilePointer(H,int,int*,U32);
#define GM_GPS_VA 0x000A4BF0u
#define GM_GPS_SIZE 0x200u
#define GM_GPS_LOG_MAX 2400u
typedef struct {U32 size,usage,pid,heap,module,threads,parent;long pri;U32 flags;W exe[260];U32 membase,accesskey;} GM_GPS_PE;
static H gm_gps_process;static U32 gm_gps_pid,gm_gps_state,gm_gps_last_try,gm_gps_last_read,gm_gps_seq=0xffffffffu,gm_gps_seen_at,gm_gps_navi;
static unsigned char gm_gps_msg[GM_GPS_SIZE];static int gm_gps_have;static U32 gm_gps_seq_seen;   /* counts new datagrams (map page) */
/* published for pages, rear-camera dynamic guide lines, and navigation: */
static int gm_gps_fix,gm_gps_sats,gm_gps_lat36,gm_gps_lon36,gm_gps_speed10,gm_gps_heading10;   /* lat/lon in 1/3,600,000 deg; speed m/s x10; heading deg x10 */
static int gm_gps_utc_yr,gm_gps_utc_mo,gm_gps_utc_dy,gm_gps_utc_hr,gm_gps_utc_mn,gm_gps_utc_sc,gm_gps_time_ok;
static U32 gm_gps_time_tick;
static int gm_gps_steer_target;static U32 gm_gps_steer_move_at;   /* -150..+150 px top deflection for rear-camera.c */
static int gm_gps_rev_dist_mm,gm_gps_rev_dyaw_mdeg;              /* accumulated reverse motion for temporal bird's-eye IPM */
static W gm_gps_log_path[260];static U32 gm_gps_log_records,gm_gps_log_last;
enum {GM_GPS_NO_TOOLHELP=1,GM_GPS_NO_DRFISH,GM_GPS_OPEN_FAILED,GM_GPS_WRONG_BUILD,GM_GPS_READ_FAILED,GM_GPS_WAITING,GM_GPS_LIVE};
static int gm_gps_weq(const W*a,const char*b){for(;*a&&*b;a++,b++){W x=*a,y=(W)(unsigned char)*b;if(x>='A'&&x<='Z')x+=32;if(y>='A'&&y<='Z')y+=32;if(x!=y)return 0;}return !*a&&!*b;}
static U32 gm_gps_find(U32*navi){H th=LoadLibraryW(L("toolhelp.dll")),s;GM_GPS_PE e;U32 pid=0;
 H (*snap)(U32,U32);int (*first)(H,GM_GPS_PE*),(*next)(H,GM_GPS_PE*),(*done)(H);
 *navi=0;if(!th){gm_gps_state=GM_GPS_NO_TOOLHELP;return 0;}
 snap=(void*)GetProcAddressW(th,L("CreateToolhelp32Snapshot"));first=(void*)GetProcAddressW(th,L("Process32First"));
 next=(void*)GetProcAddressW(th,L("Process32Next"));done=(void*)GetProcAddressW(th,L("CloseToolhelp32Snapshot"));
 if(!snap||!first||!next){gm_gps_state=GM_GPS_NO_TOOLHELP;return 0;}
 s=snap(2,0);if(!s||s==(H)0xffffffffu){gm_gps_state=GM_GPS_NO_TOOLHELP;return 0;}
 e.size=sizeof e;if(first(s,&e))do{if(gm_gps_weq(e.exe,"drfish.exe"))pid=e.pid;if(gm_gps_weq(e.exe,"hma2navi.exe"))*navi=1;e.size=sizeof e;}while(next(s,&e));
 if(done)done(s);else CloseHandle(s);return pid;}
static int gm_gps_rd(U32 va,void*out,U32 n){U32 got=0;return gm_gps_process&&ReadProcessMemory(gm_gps_process,(const void*)va,out,n,&got)&&got==n;}
/* code words of the analysed DrFish.exe: UDP port 29000, data_type 1001, send length 0x200 */
static int gm_gps_anchors(void){static const U32 at[5]={0x15270,0x15278,0x1574C,0x15750,0x15760},want[5]={0xE3A03C71,0xE3830048,0xE3A02C03,0xE38230E9,0xE3A02C02};U32 w,i;
 for(i=0;i<5;i++)if(!gm_gps_rd(at[i],&w,4)||w!=want[i])return 0;return 1;}
static U32 gm_gps_u32(U32 at){return (U32)gm_gps_msg[at]|(U32)gm_gps_msg[at+1]<<8|(U32)gm_gps_msg[at+2]<<16|(U32)gm_gps_msg[at+3]<<24;}
/* IEEE double at msg+at, times scale (10 or 1000), rounded toward zero, integers only (no FP dependency) */
static int gm_gps_f64_scaled(U32 at,U32 scale){unsigned long long b=(unsigned long long)gm_gps_u32(at)|(unsigned long long)gm_gps_u32(at+4)<<32,m;int e=(int)((b>>52)&0x7ff),neg=(int)(b>>63);
 if(!e||e==0x7ff)return 0;m=(b&0xfffffffffffffull)|0x10000000000000ull;m*=scale;e-=1075;
 if(e>=0)return 0;if(e<-63)return 0;m>>=-e;if(m>0x7fffffffull)return 0;return neg?-(int)m:(int)m;}
static int gm_gps_f64x10(U32 at){return gm_gps_f64_scaled(at,10u);}
static int gm_gps_f64x1000(U32 at){return gm_gps_f64_scaled(at,1000u);}
/* Update rear-camera trajectory curvature from DrFish's 5 Hz gyro + speed sensor tuple.
 * Proven from Georgia car capture (gps-feed.bin):
 *  - 0xD0 f64 D_Heading (deg/epoch, + = CCW body rotation; when reversing, +CCW = rear swings RIGHT +X!)
 *  - 0xC0 f64 DR speed (m/s), 0x58 f64 GPS speed (m/s), 0xF8 u32 epoch_ms (~200 ms)
 *  - 0x108 s32 raw 12-bit gyro_sum (~40724 stationary; -(gyro-bias)*0.5 mdeg/epoch fallback before DR init). */
static void gm_gps_update_steer(U32 now){static int gyro_bias=40724;
 int d_hdg=gm_gps_f64x1000(0xD0),dr_v=gm_gps_f64x1000(0xC0),gps_v=gm_gps_f64x1000(0x58);
 int gyro=(int)gm_gps_u32(0x108),gyro_ok=(int)gm_gps_u32(0x118),ep_ms=(int)gm_gps_u32(0xF8),v,ad;
 if(dr_v<0)dr_v=-dr_v;if(gps_v<0)gps_v=-gps_v;v=dr_v>gps_v?dr_v:gps_v;
 if(gyro_ok&&gyro>20000&&gyro<65000){
  if(v<30&&d_hdg>-40&&d_hdg<40&&(gyro-gyro_bias>-1200&&gyro-gyro_bias<1200))gyro_bias+=(gyro-gyro_bias)/16;
  if(!d_hdg&&(gyro-gyro_bias>700||gyro-gyro_bias<-700))d_hdg=-(gyro-gyro_bias)/2;}
 ad=d_hdg<0?-d_hdg:d_hdg;
 if(ep_ms<50||ep_ms>1000)ep_ms=200;
 if(v>=30){int ds=(v*ep_ms+500)/1000;if(ds>2000)ds=2000;gm_gps_rev_dist_mm+=ds;}
 if(ad>=40){int dy=d_hdg;if(dy>30000)dy=30000;if(dy<-30000)dy=-30000;gm_gps_rev_dyaw_mdeg+=dy;}
 if(ad<80){
  if(v>=220){gm_gps_steer_target=0;gm_gps_steer_move_at=now;}   /* rolling straight -> straighten lines */
  else if(gm_gps_steer_move_at&&(U32)(now-gm_gps_steer_move_at)>4500u)gm_gps_steer_target=gm_gps_steer_target*3/4;
  return;}
 {int omega=d_hdg*1000/ep_ms,veff=v<550?550:v>3500?3500:v,st=omega*10/veff;
  if(st<-150)st=-150;if(st>150)st=150;
  gm_gps_steer_target=st;gm_gps_steer_move_at=now;}}
static int gm_gps_cam_steer_target(void){return gm_gps_state==GM_GPS_LIVE?gm_gps_steer_target:0;}
static void gm_gps_cam_steer_reset(void){gm_gps_steer_target=0;gm_gps_steer_move_at=0;gm_gps_rev_dist_mm=0;gm_gps_rev_dyaw_mdeg=0;}
static int gm_gps_cam_consume_motion(int*dist_mm,int*dyaw_mdeg,int*speed_mm_s){
 int d=gm_gps_rev_dist_mm,y=gm_gps_rev_dyaw_mdeg;
 gm_gps_rev_dist_mm=0;gm_gps_rev_dyaw_mdeg=0;
 if(dist_mm)*dist_mm=d;
 if(dyaw_mdeg)*dyaw_mdeg=y;
 if(speed_mm_s)*speed_mm_s=gm_gps_speed10*100;
 return d!=0||y!=0;
}
static int gm_gps_cam_pose(int*fix,int*lat36,int*lon36,int*hdg10){
 if(fix)*fix=(gm_gps_state==GM_GPS_LIVE)?gm_gps_fix:0;
 if(lat36)*lat36=gm_gps_lat36;
 if(lon36)*lon36=gm_gps_lon36;
 if(hdg10)*hdg10=gm_gps_heading10;
 return gm_gps_state==GM_GPS_LIVE&&gm_gps_fix>=1;
}
static void gm_gps_hex8(char*o,U32 v){int i;for(i=7;i>=0;i--){o[i]="0123456789ABCDEF"[v&15];v>>=4;}}
static void gm_gps_log(const void*a,U32 an,const void*b,U32 bn){H f;U32 n;
 if(!gm_gps_log_path[0]){const W*name=L("gps-feed.bin");U32 i=0,k;
  if(GetFileAttributesW(L("\\DiskB"))!=0xffffffffu){const W*usb=L("\\DiskB\\GMarketLogs\\");CreateDirectoryW(L("\\DiskB\\GMarketLogs"),0);for(;usb[i];i++)gm_gps_log_path[i]=usb[i];}
  else{i=GetModuleFileNameW(0,gm_gps_log_path,220);while(i&&gm_gps_log_path[i-1]!='\\')i--;}
  if(!i)return;for(k=0;name[k];k++)gm_gps_log_path[i+k]=name[k];gm_gps_log_path[i+k]=0;}
 f=CreateFileW(gm_gps_log_path,0x40000000u,1,0,4,0x80,0);if(f==(H)0xffffffffu)return;
 SetFilePointer(f,0,0,2);WriteFile(f,a,an,&n,0);if(b&&bn)WriteFile(f,b,bn,&n,0);CloseHandle(f);}
static void gm_gps_run_line(U32 now){char h[64];int i;
 for(i=0;i<64;i++)h[i]=' ';h[0]='#';h[1]='R';h[2]='U';h[3]='N';gm_gps_hex8(h+5,now);h[14]='P';gm_gps_hex8(h+16,gm_gps_pid);
 h[25]='N';h[27]=(char)('0'+(gm_gps_navi?1:0));h[29]='A';h[31]=(char)('0'+(gm_gps_state>=GM_GPS_WAITING?1:0));h[33]='E';gm_gps_hex8(h+35,gm_gps_state);h[63]='\n';gm_gps_log(h,64,0,0);}
static void gm_gps_drop(void){if(gm_gps_process)CloseHandle(gm_gps_process);gm_gps_process=0;gm_gps_have=0;gm_gps_fix=0;gm_gps_time_ok=0;gm_gps_steer_target=0;}
#ifdef GM_CAM_INCLUDED
#define GM_GPS_READ_GAP (gm_cam.showing?50u:100u)
#else
#define GM_GPS_READ_GAP 100u
#endif
/* called from the UI timer: at most 10-20 reads/s; fast 400 ms attach on cold boot */
static int gm_gps_poll(U32 now){static unsigned char chk[GM_GPS_SIZE];static U32 first_try;U32 i,old=gm_gps_state,seq,gap;int changed=0;
 if(!gm_gps_process){
  if(!first_try)first_try=now|1u;
  gap=(U32)(now-first_try)<30000u?400u:2000u;
  if(gm_gps_last_try&&(U32)(now-gm_gps_last_try)<gap)return 0;gm_gps_last_try=now|1;
  gm_gps_pid=gm_gps_find(&gm_gps_navi);
  if(gm_gps_pid){gm_gps_process=OpenProcess(0x10,0,gm_gps_pid);gm_gps_state=gm_gps_process?GM_GPS_WAITING:GM_GPS_OPEN_FAILED;}
  else if(gm_gps_state!=GM_GPS_NO_TOOLHELP)gm_gps_state=GM_GPS_NO_DRFISH;
  if(gm_gps_process&&!gm_gps_anchors()){gm_gps_drop();gm_gps_state=GM_GPS_WRONG_BUILD;}
  if(gm_gps_state!=old){gm_gps_run_line(now);changed=1;}
  if(!gm_gps_process)return changed;}
 if((U32)(now-gm_gps_last_read)<GM_GPS_READ_GAP)return changed;gm_gps_last_read=now;
 if(!gm_gps_rd(GM_GPS_VA,gm_gps_msg,GM_GPS_SIZE)||!gm_gps_rd(GM_GPS_VA,chk,GM_GPS_SIZE)){gm_gps_drop();gm_gps_state=GM_GPS_READ_FAILED;gm_gps_run_line(now);return 1;}
 for(i=0;i<GM_GPS_SIZE;i++)if(gm_gps_msg[i]!=chk[i])return changed;   /* torn copy: try next tick */
 if(gm_gps_u32(0)!=1001)return changed;
 seq=gm_gps_u32(4);if(seq==gm_gps_seq){if(gm_gps_seen_at&&(U32)(now-gm_gps_seen_at)>5000u&&gm_gps_state==GM_GPS_LIVE){gm_gps_state=GM_GPS_WAITING;gm_gps_run_line(now);return 1;}return changed;}
 gm_gps_seq=seq;gm_gps_seen_at=now;gm_gps_have=1;gm_gps_seq_seen++;
 gm_gps_fix=(int)gm_gps_u32(0xA4);gm_gps_sats=(int)gm_gps_u32(0xA0);
 {int yr=(int)gm_gps_u32(0x70),mo=(int)gm_gps_u32(0x74),dy=(int)gm_gps_u32(0x78);
  int hr=(int)gm_gps_u32(0x84),mn=(int)gm_gps_u32(0x88),sc=(int)gm_gps_u32(0x8C);
  if(gm_gps_fix>=1&&gm_gps_sats>=3&&yr>=1999&&yr<=2099&&mo>=1&&mo<=12&&dy>=1&&dy<=31&&hr>=0&&hr<24&&mn>=0&&mn<60&&sc>=0&&sc<60){
   gm_gps_utc_yr=yr;gm_gps_utc_mo=mo;gm_gps_utc_dy=dy;gm_gps_utc_hr=hr;gm_gps_utc_mn=mn;gm_gps_utc_sc=sc;
   gm_gps_time_tick=now;gm_gps_time_ok=1;
  }else if(gm_gps_fix<1){gm_gps_time_ok=0;}}
 {int dr_lon=(int)gm_gps_u32(0xA8),dr_lat=(int)gm_gps_u32(0xAC);
  gm_gps_lon36=(dr_lon&&dr_lat)?dr_lon:(int)gm_gps_u32(0x44);
  gm_gps_lat36=(dr_lon&&dr_lat)?dr_lat:(int)gm_gps_u32(0x48);}
 gm_gps_speed10=gm_gps_f64x10(0x58);
 /* DrFish heading at 0x50 is CCW from East (0=E, 90=N, 180=W, 270=S); convert to compass CW from North. */
 {int raw_h=gm_gps_f64x10(0x50);gm_gps_heading10=((900-raw_h)%3600+3600)%3600;}
 if(gm_gps_state!=GM_GPS_LIVE){gm_gps_state=GM_GPS_LIVE;gm_gps_run_line(now);}
 gm_gps_update_steer(now);
 if(gm_gps_log_records<GM_GPS_LOG_MAX&&(U32)(now-gm_gps_log_last)>=(gm_gps_log_records<600?1000u:10000u)){U32 r[3];
  r[0]=0x524D4248u;r[1]=now;r[2]=(gm_gps_navi?1u:0u)|2u;gm_gps_log(r,12,gm_gps_msg,GM_GPS_SIZE);gm_gps_log_records++;gm_gps_log_last=now;}
 return 1;}
/* "37.33721" from 1/3,600,000 degrees (5 decimals: value/36 = 1e-5 degree units) */
static W*gm_gps_deg(W*o,int v36){int u=v36/36;U32 a,frac,k;W d[12];int n=0;if(u<0){*o++='-';u=-u;}a=(U32)u/100000u;frac=(U32)u%100000u;
 do{d[n++]=(W)('0'+a%10);a/=10;}while(a);while(n)*o++=d[--n];*o++='.';for(k=10000;k;k/=10){*o++=(W)('0'+frac/k%10);}*o=0;return o;}
static void gm_gps_text(W*t){W*o=t;static const W*why[]={L("starting"),L("no process list"),L("factory GPS service not running"),L("cannot open the GPS service"),L("unknown GPS service version"),L("GPS read failed"),L("waiting for data"),L("")};
 if(gm_gps_state!=GM_GPS_LIVE){o=controller_copy(o,L("GPS: "));controller_copy(o,why[gm_gps_state<8?gm_gps_state:0]);return;}
 o=controller_copy(o,gm_gps_fix>=2?L("GPS 3D, "):gm_gps_fix==1?L("GPS 2D, "):L("GPS no fix, "));o=controller_number(o,gm_gps_sats);o=controller_copy(o,L(" sat"));
 if(gm_gps_fix>=1){o=controller_copy(o,L(", "));o=gm_gps_deg(o,gm_gps_lat36);o=controller_copy(o,L(", "));o=gm_gps_deg(o,gm_gps_lon36);
  o=controller_copy(o,L(", "));o=controller_number(o,(gm_gps_speed10*224+500)/1000);controller_copy(o,L(" mph"));}}   /* m/s x10 -> mph: x2.23694 */
