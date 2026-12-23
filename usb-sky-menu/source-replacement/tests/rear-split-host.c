/* Host unit + visual test for the Ford F-150-inspired split-screen reverse camera:
 * exercises real ui/rear-camera.c + ui/gps-feed.c + ui/nav-aerial.c against the actual
 * Fort Gordon AZR2 satellite cache (D:/AzeraMapBuild/out/surfaces/fort-gordon-aerial.azr). */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#define AZERA_STANDALONE 1
#define GM_MAP_HOST 1
typedef uint32_t U32; typedef uint16_t W; typedef void* H;
#define L(s) ((const W*)u##s)
typedef struct{int left,top,right,bottom;} RECT;
typedef struct{long x,y;} POINT;
typedef struct{H dc,bm,old;} CACHE;
typedef struct{U32*px;} SURF;
typedef struct{int clat,clon,span,cosq,level;U32 size;} GM_MAP_VIEW;
typedef struct{int lat,lon,c,s,cosq,height,dist;} GM_MAP_CAM;

#define GM_MAP_W 800
#define GM_MAP_H 424
#define GM_MAP_HORIZON 120
#define GM_MAP_F 520
#define GM_T_SKY_LOW 0

static int gm_media_mode=1;
static struct{U32 reverse_valid,reverse;} gm_um={1,1};
static int gm_um_ready(const void*u){(void)u;return 1;}
static H app=(H)1;
static unsigned short fake_dib[800*480];
static int gm_map_style=3,gm_map_shader=1,gm_aerial_visible=0;
static const unsigned short gm_map_cos[91]={16384,16382,16374,16362,16344,16322,16294,16262,16225,16182,16135,16083,16026,15964,15897,15826,15749,15668,15582,15491,15396,15296,15191,15082,14968,14849,14726,14598,14466,14330,14189,14044,13894,13741,13583,13421,13255,13085,12911,12733,12551,12365,12176,11982,11786,11585,11381,11174,10963,10749,10531,10311,10087,9860,9630,9397,9162,8923,8682,8438,8192,7943,7692,7438,7182,6924,6664,6402,6138,5872,5604,5334,5063,4790,4516,4240,3964,3686,3406,3126,2845,2563,2280,1997,1713,1428,1143,857,572,286,0};
static U32 gm_map_le32(const unsigned char*p){return (U32)p[0]|(U32)p[1]<<8|(U32)p[2]<<16|(U32)p[3]<<24;}
static void*gm_map_alloc(U32 n){return calloc(1,n);}
static int gm_map_lat_of(const GM_MAP_VIEW*v,int sy){(void)v;(void)sy;return 0;}
static int gm_map_lon_of(const GM_MAP_VIEW*v,int sx){(void)v;(void)sx;return 0;}
static U32 gm_theme(int k){(void)k;return 0;}
static U32 GetTickCount(void){return 1000u;}
static U32 GetFileAttributesW(const W*p){(void)p;return 1;}
static int gm_boot_sibling(W*p,const W*n){(void)p;(void)n;return 1;}
static void logline(const W*s){(void)s;}
static W*controller_copy(W*o,const W*s){while(*s)*o++=*s++;*o=0;return o;}
static W*controller_number(W*o,int v){char b[16];int i,n=sprintf(b,"%d",v);for(i=0;i<n;i++)*o++=(W)b[i];*o=0;return o;}
static H CreateFileMappingW(H a,void*b,U32 c,U32 d,U32 e,const W*f){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;return 0;}
static void*MapViewOfFile(H a,U32 b,U32 c,U32 d,U32 e){(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}
static int CreateProcessW(const W*a,W*b,void*c,void*d,int e,U32 f,void*g,const W*h,void*i,void*j){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;(void)h;(void)i;(void)j;return 0;}
static int CloseHandle(H a){(void)a;return 1;}
static int InvalidateRect(H a,const void*b,int c){(void)a;(void)b;(void)c;return 1;}
static H BeginPaint(H a,void*b){(void)a;(void)b;return (H)2;}
static int EndPaint(H a,const void*b){(void)a;(void)b;return 1;}
static H CreateCompatibleDC(H a){(void)a;return (H)3;}
static H CreateDIBSection(H a,const void*b,U32 c,void**bits,H d,U32 e){(void)a;(void)b;(void)c;(void)d;(void)e;*bits=fake_dib;return (H)4;}
static H SelectObject(H a,H b){(void)a;return b;}
static int DeleteObject(H a){(void)a;return 1;}
static int DeleteDC(H a){(void)a;return 1;}
static void cache_free(CACHE*c){c->dc=c->bm=c->old=0;}
static int BitBlt(H a,int x,int y,int w,int h,H b,int sx,int sy,U32 r){(void)a;(void)x;(void)y;(void)w;(void)h;(void)b;(void)sx;(void)sy;(void)r;return 1;}
static U32 rgb(int r,int g,int b){return (U32)(r|(g<<8)|(b<<16));}
static H LoadLibraryW(const W*p){(void)p;return 0;}
static void*GetProcAddressW(H a,const W*b){(void)a;(void)b;return 0;}
static U32 GetModuleFileNameW(H a,W*b,U32 c){(void)a;(void)b;(void)c;return 0;}
static H CreateFileW(const W*a,U32 b,U32 c,void*d,U32 e,U32 f,H g){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;return (H)(intptr_t)-1;}
static int WriteFile(H a,const void*b,U32 c,U32*d,void*e){(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}
static int CreateDirectoryW(const W*a,void*b){(void)a;(void)b;return 1;}
static U32 SetFilePointer(H a,int b,int*c,U32 d){(void)a;(void)b;(void)c;(void)d;return 0;}
static H OpenProcess(U32 a,int b,U32 c){(void)a;(void)b;(void)c;return 0;}
static int ReadProcessMemory(H a,const void*b,void*c,U32 d,U32*e){(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}

/* Rasterize GDI shapes directly into fake_dib so previews show the exact HUD buttons! */
static unsigned short ref_565(U32 c){int r=(int)(c&255),g=(int)((c>>8)&255),b=(int)((c>>16)&255);return (unsigned short)(((r&0xf8)<<8)|((g&0xfc)<<3)|(b>>3));}
static void shape(H a,int k,int x,int y,int w,int h,int rad,U32 c,U32 o,int pw){
 (void)a;(void)pw;
 unsigned short cf=ref_565(c),co=ref_565(o);
 int yy,xx;
 for(yy=y;yy<y+h;yy++){
  if((U32)yy>=480u)continue;
  for(xx=x;xx<x+w;xx++){
   if((U32)xx>=800u)continue;
   if(k==2){
    int cx=x*2+w-1,cy=y*2+h-1,dx=xx*2-cx,dy=yy*2-cy;
    if(dx*dx+dy*dy>w*w)continue;
   }else if(k==1&&rad>0){
    int lx=xx-x,ly=yy-y,rx=x+w-1-xx,ry=y+h-1-yy;
    int mx=lx<rx?lx:rx,my=ly<ry?ly:ry;
    if(mx<rad&&my<rad&&(rad-mx)*(rad-mx)+(rad-my)*(rad-my)>rad*rad)continue;
   }
   int edge=(xx==x||xx==x+w-1||yy==y||yy==y+h-1);
   fake_dib[yy*800+xx]=edge?co:cf;
  }
 }
}
/* Capture HUD label calls so our preview script can render crisp text overlays */
typedef struct{char text[128];int x,y,w,h,sz,bold;U32 col;} CAP_LBL;
static CAP_LBL cap_lbls[32];static int cap_nlbl;
static void label(H a,const W*t,int x,int y,int w,int h,int sz,U32 c,int b){
 (void)a;
 if(cap_nlbl>=32)return;
 CAP_LBL*L=&cap_lbls[cap_nlbl++];
 int i=0;while(t[i]&&i<126){L->text[i]=(char)t[i];i++;}L->text[i]=0;
 L->x=x;L->y=y;L->w=w;L->h=h;L->sz=sz;L->bold=b;L->col=c;
}

#define GM_SFX_HAS_PARK_BEEP 1
enum { GM_SFX_PARK_WARN=11, GM_SFX_PARK_CLOSE=12 };
static int test_beeps_warn,test_beeps_close;
static void gm_ui_sound(U32 id){if(id==GM_SFX_PARK_WARN)test_beeps_warn++;else if(id==GM_SFX_PARK_CLOSE)test_beeps_close++;}

#include "../ui/rear-camera.c"
#include "../ui/gps-feed.c"
#include "../ui/nav-aerial.c"

static void save_ppm(const char*ppm_path,const char*lbl_path){
 FILE*f=fopen(ppm_path,"wb");
 fprintf(f,"P6\n800 480\n255\n");
 for(int i=0;i<800*480;i++){
  unsigned short p=fake_dib[i];
  unsigned char rgb3[3]={
   (unsigned char)(((p>>11)&31)*255/31),
   (unsigned char)(((p>>5)&63)*255/63),
   (unsigned char)((p&31)*255/31)
  };
  fwrite(rgb3,1,3,f);
 }
 fclose(f);
 FILE*lf=fopen(lbl_path,"w");
 for(int i=0;i<cap_nlbl;i++){
  CAP_LBL*L=&cap_lbls[i];
  fprintf(lf,"%d|%d|%d|%d|%d|%d|%u|%u|%u|%s\n",L->x,L->y,L->w,L->h,L->sz,L->bold,
          L->col&255,(L->col>>8)&255,(L->col>>16)&255,L->text);
 }
 fclose(lf);
}

static int bad=0,checks=0;
static void chk(const char*name,int ok){checks++;if(!ok){printf("FAIL: %s\n",name);bad++;}}
static U32 lpt(int x,int y){return (U32)(x&65535)|((U32)(y&65535)<<16);}

int main(int argc,char**argv){
 const char*outdir=(argc>1)?argv[1]:".";
 char p1[260],l1[260],p2[260],l2[260],p3[260],l3[260];
 gm_gps_state=GM_GPS_LIVE;
 gm_gps_fix=2;
 gm_gps_sats=9;
 /* Building 38300 Candlewood Suites Fort Gordon parking lot (33.409615, -82.133438) */
 gm_gps_lat36=(int)(33.409615*3600000.0);
 gm_gps_lon36=(int)(-82.133438*3600000.0);
 gm_gps_heading10=1800; /* facing South */
 gm_cam.showing=1;
 gm_cam_want_split=1;
 gm_cam_zoom=0;
 gm_cam_steer_px=0;

 /* 1. Render Split Close (9m) straight: uses crisp OEM dark-asphalt tactical radar (no pixelated sat) */
 cap_nlbl=0;
 gm_cam_intercept((H)1,0xf,0);
 chk("Close Zoom 0 uses crisp tactical radar (not pixelated 8x sat)",gm_cam_td_sat_ok==0);
 chk("Zero HUD text labels rendered (pure two-frame view)",cap_nlbl==0);
 /* Verify exact colorkey bounds: pure black top/bottom letterbox & right pane have ZERO 0xF818 */
 int leak_bar=0,leak_right=0,key_in_vp=0,nonblack_bar=0;
 for(int y=0;y<480;y++){
  for(int x=0;x<800;x++){
   int is_key=(fake_dib[y*800+x]==0xf818u);
   if(x>=GM_CAM_DIV_X&&is_key)leak_right++;
   if(x<GM_CAM_SP_VW&&(y<GM_CAM_SP_VY||y>=GM_CAM_SP_VY+GM_CAM_SP_VH)){
    if(is_key)leak_bar++;
    if(fake_dib[y*800+x]!=0x0000u)nonblack_bar++;
   }
   if(x<GM_CAM_SP_VW&&y>=GM_CAM_SP_VY&&y<GM_CAM_SP_VY+GM_CAM_SP_VH&&is_key)key_in_vp++;
  }
 }
 chk("Zero colorkey leak into right top-down pane",leak_right==0);
 chk("Zero colorkey leak into top/bottom letterbox bars",leak_bar==0);
 chk("Top/bottom letterbox bars are pure solid black (zero buttons/text)",nonblack_bar==0);
 chk("Colorkey fills split camera viewport (>150k px)",key_in_vp>150000);
 /* Verify satellite pane is genuinely varied (not flat fallback) */
 int uniq_hash=0;
 for(int y=20;y<460;y+=7)for(int x=520;x<780;x+=7)uniq_hash+=(fake_dib[y*800+x]!=fake_dib[20*800+520]);
 chk("Right pane contains textured satellite pixels",uniq_hash>200);
 sprintf(p1,"%s/split-close-straight.ppm",outdir);sprintf(l1,"%s/split-close-straight.txt",outdir);
 save_ppm(p1,l1);

 /* 2. Verify heading rotation actually rotates the satellite imagery */
 unsigned short snap_hdg0[294];
 memcpy(snap_hdg0,&fake_dib[100*800+GM_CAM_TD_X],294*2);
 gm_gps_heading10=450; /* 45 deg NE */
 gm_cam_zoom=1;        /* Medium 16m */
 gm_cam_steer_px=110;  /* Backing right turn */
 cap_nlbl=0;
 gm_cam_intercept((H)1,0xf,0);
 int rot_diff=0;
 for(int i=0;i<294;i++)if(snap_hdg0[i]!=fake_dib[100*800+GM_CAM_TD_X+i])rot_diff++;
 chk("Rotating heading + zoom changes satellite pixels",rot_diff>150);
 chk("Satellite still active at Medium zoom",gm_cam_td_sat_ok==1);
 chk("Zero HUD text labels in Medium turn view",cap_nlbl==0);
 sprintf(p2,"%s/split-med-turn.ppm",outdir);sprintf(l2,"%s/split-med-turn.txt",outdir);
 save_ppm(p2,l2);

 /* 3. Verify tactical grid fallback when GPS fix is unavailable */
 gm_gps_fix=0;
 gm_cam_zoom=0;
 gm_cam_steer_px=-85;
 cap_nlbl=0;
 gm_cam_intercept((H)1,0xf,0);
 chk("No GPS fix falls back cleanly to tactical grid",gm_cam_td_sat_ok==0);
 chk("Zero HUD text labels in grid fallback view",cap_nlbl==0);
 sprintf(p3,"%s/split-grid-fallback.ppm",outdir);sprintf(l3,"%s/split-grid-fallback.txt",outdir);
 save_ppm(p3,l3);

 /* 4. Verify silent right-pane tap zoom cycle & left-pane touch swallowing */
 gm_gps_fix=2;
 gm_cam_zoom=0;
 gm_cam_intercept((H)1,0x201,lpt(650,250));gm_cam_intercept((H)1,0x202,lpt(650,250));
 chk("Tap right pane cycles zoom 0->1",gm_cam_zoom==1);
 gm_cam_intercept((H)1,0x201,lpt(740,450));gm_cam_intercept((H)1,0x202,lpt(740,450));
 chk("Tap right pane cycles zoom 1->2",gm_cam_zoom==2);
 gm_cam_intercept((H)1,0x201,lpt(650,250));gm_cam_intercept((H)1,0x202,lpt(650,250));
 chk("Tap right pane wraps zoom 2->0",gm_cam_zoom==0);
 gm_cam_intercept((H)1,0x201,lpt(60,28));gm_cam_intercept((H)1,0x202,lpt(60,28));
 chk("Left pane taps are cleanly swallowed",gm_cam_want_split==1&&gm_cam_zoom==0);
 gm_cam_intercept((H)1,0x201,lpt(650,250));gm_cam_intercept((H)1,0x202,lpt(300,250));
 chk("Drag off right pane cancels zoom tap",gm_cam_zoom==0);

 /* 5. Verify live-car actual_split safety gate (never crop camera if resize not confirmed) */
 GM_CAMERA mock_shm={0};
 gm_camc=&mock_shm;
 mock_shm.actual_split=0;
 chk("Pending actual_split=0 keeps full-screen safely",gm_cam_split_active()==0);
 mock_shm.actual_split=2;
 chk("Unsupported actual_split=2 keeps full-screen safely",gm_cam_split_active()==0);
 mock_shm.actual_split=1;
 chk("Confirmed actual_split=1 activates split-screen",gm_cam_split_active()==1);

 /* 6. Synthetic reverse-parking maneuver: verify live CAM1: IPM stitching + side/rear car detection! */
 /* World coordinates: stall spans X=[-1280..+1280] mm, Z_world=[0..5200] mm (car backs toward +Z_world) */
 {
  unsigned short asph=gm_cam_c565(78,82,88), line_w=gm_cam_c565(225,228,230);
  unsigned short red_car=gm_cam_c565(188,36,42), silv_car=gm_cam_c565(175,186,200), dark_sh=gm_cam_c565(22,24,28);
  unsigned short curb_c=gm_cam_c565(198,192,175), sky_c=gm_cam_c565(150,180,210);
  /* Helper: render synthetic 175x119 rear camera frame for Azera rear bumper at car_z_mm */
  int step_i;
  gm_ipm_reset();
  mock_shm.frame_ok=1;
  mock_shm.frame_seq=0;

  /* 6a. Empty asphalt stall with painted white stall lines only -> ZERO false alarms! */
  for(int v=0;v<GM_CAM_CAP_H;v++){
   for(int u=0;u<GM_CAM_CAP_W;u++){
    unsigned short c=sky_c;
    if(v>=18){
     int dv=(v*100)-1312;
     int z_mm=(104853*100)/dv - 913;
     int x_mm=((u*100-9012)*(z_mm+913))/10553;
     c=asph;
     if((x_mm>=-1330&&x_mm<=-1230)||(x_mm>=1230&&x_mm<=1330))c=line_w;
    }
    mock_shm.frame[v*GM_CAM_CAP_W+u]=c;
   }
  }
  mock_shm.frame_seq=2;
  gm_ipm_step(&mock_shm);
  chk("Empty stall with white painted lines triggers zero false side/rear alerts",
      gm_ipm_radar.left_side==0&&gm_ipm_radar.right_side==0&&
      gm_ipm_radar.rear_left==0&&gm_ipm_radar.rear_center==0&&gm_ipm_radar.rear_right==0);
  test_beeps_warn=test_beeps_close=0;gm_cam_beep_at=0;
  gm_cam_beep_step(1000u);
  chk("Empty stall stays completely silent (zero beeps)",test_beeps_warn==0&&test_beeps_close==0);

  /* 6b. Back 4.5 m into a stall flanked by a red car on the left & silver car on the right + rear wall! */
  gm_ipm_reset();
  mock_shm.frame_seq=0;
  for(step_i=0;step_i<18;step_i++){
   int car_bumper_world_z = step_i * 250; /* advances 0 -> 4250 mm backward into stall */
   if(step_i>0)gm_gps_rev_dist_mm+=250;    /* feed DrFish 250 mm reverse travel per step */
   for(int v=0;v<GM_CAM_CAP_H;v++){
    for(int u=0;u<GM_CAM_CAP_W;u++){
     unsigned short c=sky_c;
     if(v>=18){
      int dv=(v*100)-1312;
      int z_rel=(104853*100)/dv - 913; /* mm behind rear bumper */
      int x_mm=((u*100-9012)*(z_rel+913))/10553;
      int wz=car_bumper_world_z+z_rel;
      c=asph;
      /* Crisp painted white parking stall lines at X = +/-1.28 m */
      if(wz>=1200&&wz<=5400&&((x_mm>=-1330&&x_mm<=-1230)||(x_mm>=1230&&x_mm<=1330)))c=line_w;
      /* Left parked red SUV: X in [-2500..-1420], world Z in [1800..5200] with dark under-shadow */
      if(wz>=1700&&wz<=5300&&x_mm>=-2550&&x_mm<=-1380){
       if(wz<1950||x_mm>-1500)c=dark_sh;
       else c=((u+v)&3)==0?dark_sh:red_car;
      }
      /* Right parked silver sedan: X in [+1420..+2500], world Z in [1900..5200] */
      if(wz>=1800&&wz<=5300&&x_mm>=1380&&x_mm<=2550){
       if(wz<2050||x_mm<1500)c=dark_sh;
       else c=((u+v)&3)==0?dark_sh:silv_car;
      }
      /* Rear curb / barrier wall at world Z >= 5150 mm (within 0.9 m of bumper at final step!) */
      if(wz>=5150)c=(wz<5320)?dark_sh:curb_c;
     }
     mock_shm.frame[v*GM_CAM_CAP_W+u]=c;
    }
   }
   mock_shm.frame_seq=(U32)((step_i+1)*2);
   gm_ipm_step(&mock_shm);
  }
  printf("  IPM radar after 4.25m reverse park: L_side=%u R_side=%u R_left=%u R_ctr=%u R_right=%u\n",
         gm_ipm_radar.left_side,gm_ipm_radar.right_side,
         gm_ipm_radar.rear_left,gm_ipm_radar.rear_center,gm_ipm_radar.rear_right);
  chk("Temporal memory detects red car alongside LEFT doors",gm_ipm_radar.left_side>=1);
  chk("Temporal memory detects silver car alongside RIGHT doors",gm_ipm_radar.right_side>=1);
  chk("Live CAM1 IPM detects rear barrier directly behind bumper",gm_ipm_radar.rear_center>=1);
  /* Verify proximity beeper cadence when vehicles/obstacles are detected */
  test_beeps_warn=test_beeps_close=0;gm_cam_beep_at=0;
  gm_cam_beep_step(2000u);gm_cam_beep_step(2100u);gm_cam_beep_step(2750u);
  chk("Adjacent/rear vehicle within 4 ft triggers proximity beeps",test_beeps_warn>=1||test_beeps_close>=1);

  /* Render final parked split-screen preview showing live stitched flanking cars + proximity arcs! */
  gm_gps_fix=2;gm_gps_heading10=1800;gm_cam_zoom=0;gm_cam_steer_px=0;
  gm_cam_drawn_split=-1;
  cap_nlbl=0;
  gm_cam_intercept((H)1,0xf,0);
  {
   char p4[260],l4[260];
   sprintf(p4,"%s/split-ipm-parking.ppm",outdir);sprintf(l4,"%s/split-ipm-parking.txt",outdir);
   save_ppm(p4,l4);
  }
  /* Also dump final 175x119 camera frame so the preview script can composite the exact matching camera view! */
  {
   char cf[260];sprintf(cf,"%s/split-ipm-cam.ppm",outdir);
   FILE*f=fopen(cf,"wb");
   fprintf(f,"P6\n%d %d\n255\n",GM_CAM_CAP_W,GM_CAM_CAP_H);
   for(int i=0;i<GM_CAM_CAP_W*GM_CAM_CAP_H;i++){
    unsigned short p=mock_shm.frame[i];
    unsigned char rgb3[3]={(unsigned char)(((p>>11)&31)*255/31),(unsigned char)(((p>>5)&63)*255/63),(unsigned char)((p&31)*255/31)};
    fwrite(rgb3,1,3,f);
   }
   fclose(f);
  }
 /* 7. FastestDet INT8 CV multi-object, calibrated distance pills & non-nuisance beeper */
  {
   gm_ipm_reset();
   /* 7a. Tear-corrupted empty asphalt frame (0x0000 bands like real DMA tear) -> ZERO false beeps! */
   for(int v=0;v<GM_CAM_CAP_H;v++){
    for(int u=0;u<GM_CAM_CAP_W;u++){
     mock_shm.frame[v*GM_CAM_CAP_W+u]=(v==20||v==79||v>=96)?0x0000u:asph;
    }
   }
   mock_shm.frame_seq=200;
   gm_ipm_step(&mock_shm);
   chk("Black 0x0000 DMA tear bands trigger ZERO false IPM alerts",
       gm_ipm_radar.rear_center==0&&gm_ipm_radar.rear_left==0&&gm_ipm_radar.rear_right==0);

   /* 7b. Distant car (15 ft) & 5 ft car (>4 ft) -> drawn with distance pills, ZERO beeps! */
   gm_cam_det_count=0;gm_cam_det_seq=0;gm_cam_drawn_det_seq=0;
   mock_shm.det_loaded=1;
   mock_shm.det_count=2;
   mock_shm.det_ms=520;
   mock_shm.dets[0].x0=340;mock_shm.dets[0].y0=140;mock_shm.dets[0].x1=620;mock_shm.dets[0].y1=280;
   mock_shm.dets[0].cls=GM_DET_VEHICLE;mock_shm.dets[0].score=72;mock_shm.dets[0].dist_cm=460;
   mock_shm.dets[1].x0=320;mock_shm.dets[1].y0=200;mock_shm.dets[1].x1=680;mock_shm.dets[1].y1=450;
   mock_shm.dets[1].cls=GM_DET_VEHICLE;mock_shm.dets[1].score=64;mock_shm.dets[1].dist_cm=155; /* 5.1 ft > 4 ft */
   mock_shm.det_seq=2;
   chk("gm_cam_det_step snapshots multi-object boxes lock-free",gm_cam_det_step(&mock_shm)==1&&gm_cam_det_count==2);
   chk("Vehicles beyond 4 ft stay completely silent (zero beeps)",gm_cam_det_max_threat()==0);

   /* 7c. Multi-object scene: imminent car (1.5ft), close pedestrian (3.5ft), & mid car (8.2ft) */
   mock_shm.det_count=3;
   mock_shm.dets[0].x0=320;mock_shm.dets[0].y0=280;mock_shm.dets[0].x1=760;mock_shm.dets[0].y1=760;
   mock_shm.dets[0].cls=GM_DET_VEHICLE;mock_shm.dets[0].score=82;mock_shm.dets[0].dist_cm=46;   /* 1.5 FT (RED, double-chirp) */
   mock_shm.dets[1].x0=120;mock_shm.dets[1].y0=250;mock_shm.dets[1].x1=270;mock_shm.dets[1].y1=540;
   mock_shm.dets[1].cls=GM_DET_PERSON;mock_shm.dets[1].score=86;mock_shm.dets[1].dist_cm=107;   /* 3.5 FT (CYAN, warn) */
   mock_shm.dets[2].x0=680;mock_shm.dets[2].y0=180;mock_shm.dets[2].x1=950;mock_shm.dets[2].y1=380;
   mock_shm.dets[2].cls=GM_DET_VEHICLE;mock_shm.dets[2].score=68;mock_shm.dets[2].dist_cm=250;  /* 8.2 FT (AMBER, silent) */
   mock_shm.det_seq=4;
   chk("Updated multi-object det_seq updates snapshot",gm_cam_det_step(&mock_shm)==1&&gm_cam_det_count==3);
   chk("Imminent 1.5ft rear car raises threat level to 2 (double-chirp)",gm_cam_det_max_threat()==2);
   chk("Closest rear distance reports 46 cm",gm_cam_closest_rear_cm()==46);
   test_beeps_warn=test_beeps_close=0;gm_cam_beep_at=0;
   gm_cam_beep_step(4000u);gm_cam_beep_step(4350u);
   chk("Imminent <1.8ft obstacle triggers urgent double-chirp beeps",test_beeps_close==2&&test_beeps_warn==0);

   /* Rear car at 3.5 ft (107 cm, <= 4 ft) triggers steady warn beep (level 1), NOT double-chirp */
   mock_shm.det_count=1;
   mock_shm.dets[0].dist_cm=107;
   mock_shm.det_seq=6;
   chk("3.5ft rear car triggers level 1 warn (not double-chirp)",gm_cam_det_step(&mock_shm)==1&&gm_cam_det_max_threat()==1);
   test_beeps_warn=test_beeps_close=0;gm_cam_beep_at=0;
   gm_cam_beep_step(5000u);
   chk("3.5ft rear car triggers steady warn beep",test_beeps_warn==1&&test_beeps_close==0);

   /* Restore 3-object scene and render 4 flash-state frames (Yellow 2.8ft OFF/ON, Red 1.5ft OFF/ON) */
   mock_shm.det_count=3;
   mock_shm.dets[0].dist_cm=86; /* 2.8 ft -> Yellow zone (1) */
   mock_shm.dets[0].y1=580;
   mock_shm.det_seq=8;
   gm_cam_det_step(&mock_shm);
   gm_cam_zoom=0;
   {
    char pf[260],lf[260];
    gm_cam_flash_phase=0;gm_cam_drawn_split=-1;cap_nlbl=0;
    gm_cam_intercept((H)1,0xf,0);
    sprintf(pf,"%s/flash-yel-off.ppm",outdir);sprintf(lf,"%s/flash-yel-off.txt",outdir);save_ppm(pf,lf);
    gm_cam_flash_phase=1;gm_cam_drawn_split=-1;
    gm_cam_intercept((H)1,0xf,0);
    sprintf(pf,"%s/flash-yel-on.ppm",outdir);sprintf(lf,"%s/flash-yel-on.txt",outdir);save_ppm(pf,lf);

    mock_shm.dets[0].dist_cm=46; /* 1.5 ft -> Red imminent zone (2) */
    mock_shm.dets[0].y1=760;
    mock_shm.det_seq=10;
    gm_cam_det_step(&mock_shm);
    gm_cam_flash_phase=0;gm_cam_drawn_split=-1;
    gm_cam_intercept((H)1,0xf,0);
    sprintf(pf,"%s/flash-red-off.ppm",outdir);sprintf(lf,"%s/flash-red-off.txt",outdir);save_ppm(pf,lf);
    gm_cam_flash_phase=1;gm_cam_drawn_split=-1;cap_nlbl=0;
    gm_cam_intercept((H)1,0xf,0);
    sprintf(pf,"%s/flash-red-on.ppm",outdir);sprintf(lf,"%s/flash-red-on.txt",outdir);save_ppm(pf,lf);
    sprintf(pf,"%s/split-cv-boxes.ppm",outdir);sprintf(lf,"%s/split-cv-boxes.txt",outdir);save_ppm(pf,lf);
   }
   chk("Zero GDI HUD text labels even with active CV distance pills & flashing",cap_nlbl==0);
   {
    int bx=GM_CAM_SP_VX+(320*GM_CAM_SP_VW)/1000;
    int by=GM_CAM_SP_VY+(280*GM_CAM_SP_VH)/1000;
    chk("Left frame draws crisp non-colorkey CV bounding box",gm_cam_guide_px[by*800+bx]!=0xf818u);
   }
  }

  /* 8. v2.0.44 accuracy checks: 2D fisheye edge correction, 20 Hz DrFish countdown & persistent side cars */
  {
   /* 8a. 2D fisheye edge correction: center red bar (y1=754) vs bowed left edge (y1=716) both ~50 cm */
   GM_DET_BOX b_ctr={420,420,580,754,GM_DET_VEHICLE,80,0};
   GM_DET_BOX b_edg={40,400,200,716,GM_DET_VEHICLE,80,0};
   int z_ctr=0,x_ctr=0,z_edg=0,x_edg=0;
   gm_cam_det_pos_mm(&b_ctr,&z_ctr,&x_ctr);
   gm_cam_det_pos_mm(&b_edg,&z_edg,&x_edg);
   printf("  2D fisheye red-bar test: ctr=(x=%dmm,z=%dmm) edge=(x=%dmm,z=%dmm)\n",x_ctr,z_ctr,x_edg,z_edg);
   chk("2D fisheye center red bar reports ~0.5m (400..600mm)",z_ctr>=400&&z_ctr<=600);
   chk("2D fisheye bowed edge red bar matches ~0.5m (420..650mm)",z_edg>=420&&z_edg<=650);
   chk("Camera -48mm offset reflected at center u=500",x_ctr>=-100&&x_ctr<=20);

   /* 8b. 20 Hz DrFish odometry countdown between CNN frames (5.2 ft -> 1.6 ft with ZERO new CNN!) */
   gm_ipm_reset();gm_cam_trk_reset();
   gm_cam_det_count=0;gm_cam_det_seq=0;gm_cam_drawn_det_seq=0;
   mock_shm.det_count=1;
   mock_shm.dets[0].x0=330;mock_shm.dets[0].y0=220;mock_shm.dets[0].x1=670;mock_shm.dets[0].y1=455;
   mock_shm.dets[0].cls=GM_DET_VEHICLE;mock_shm.dets[0].score=78;mock_shm.dets[0].dist_cm=160; /* 5.2 ft */
   mock_shm.det_seq=20;
   gm_cam_det_step(&mock_shm);
   chk("Initial 5.2 ft rear car is silent before reversing",gm_cam_det_max_threat()==0&&gm_cam_flash_zone()==0);
   /* Reverse 1100 mm in 11 smooth 100 mm DrFish ticks with NO new CNN frame */
   for(int k=0;k<11;k++)gm_cam_trk_advect(100,0,1100u+(U32)k*50u);
   printf("  20 Hz DrFish countdown after 1.1m reverse: closest=%dcm threat=%d flash=%d\n",
          gm_cam_closest_rear_cm(),gm_cam_det_max_threat(),gm_cam_flash_zone());
   chk("20 Hz DrFish odometry smoothly updates distance to 50 cm (1.6 ft)",gm_cam_closest_rear_cm()==50);
   chk("20 Hz DrFish countdown triggers Red zone (2) & urgent double-chirp",
       gm_cam_det_max_threat()==2&&gm_cam_flash_zone()==2);

   /* 8c. Persistent flanking-car side tracking: 2 adjacent stall cars glide alongside doors as we back in! */
   gm_ipm_reset();gm_cam_trk_reset();
   gm_cam_det_count=0;gm_cam_det_seq=0;gm_cam_drawn_det_seq=0;
   mock_shm.det_count=2;
   /* Left stall car (inner right edge ~ -1.5m at Z=2.4m) & Right stall car (inner left edge ~ +1.5m at Z=2.4m) */
   mock_shm.dets[0].x0=70;mock_shm.dets[0].y0=230;mock_shm.dets[0].x1=330;mock_shm.dets[0].y1=410;
   mock_shm.dets[0].cls=GM_DET_VEHICLE;mock_shm.dets[0].score=75;mock_shm.dets[0].dist_cm=240;
   mock_shm.dets[1].x0=670;mock_shm.dets[1].y0=230;mock_shm.dets[1].x1=930;mock_shm.dets[1].y1=410;
   mock_shm.dets[1].cls=GM_DET_VEHICLE;mock_shm.dets[1].score=75;mock_shm.dets[1].dist_cm=240;
   mock_shm.det_seq=30;
   gm_cam_det_step(&mock_shm);
   /* Back 3.8 m into the stall (both cars exit camera edge and glide alongside left & right doors!) */
   for(int k=0;k<38;k++)gm_cam_trk_advect(100,0,2000u+(U32)k*50u);
   /* Next CNN frame sees a rear car 2.8 ft behind us while flanking cars are out of rear camera FOV */
   mock_shm.det_count=1;
   mock_shm.dets[0].x0=300;mock_shm.dets[0].y0=260;mock_shm.dets[0].x1=700;mock_shm.dets[0].y1=610;
   mock_shm.dets[0].cls=GM_DET_VEHICLE;mock_shm.dets[0].score=82;mock_shm.dets[0].dist_cm=85; /* 2.8 ft rear */
   mock_shm.det_seq=32;
   gm_cam_det_step(&mock_shm);
   {
    int gap_l=gm_cam_trk_side_clearance_mm(-1),gap_r=gm_cam_trk_side_clearance_mm(1);
    int sl=gm_cam_trk_side_threat(-1),sr=gm_cam_trk_side_threat(1);
    printf("  Persistent side-car tracking after 3.8m reverse: L_gap=%dmm(lvl=%d) R_gap=%dmm(lvl=%d)\n",
           gap_l,sl,gap_r,sr);
    chk("Left flanking car persists alongside Azera doors with valid door clearance",gap_l>=250&&gap_l<=950);
    chk("Right flanking car persists alongside Azera doors with valid door clearance",gap_r>=250&&gap_r<=950);
    chk("Flanking cars trigger side proximity warning level (>=1)",sl>=1&&sr>=1);
    /* Render visual preview of Azera nestled between both persistent silver sedans + rear 2.8ft car! */
    gm_cam_zoom=0;gm_cam_steer_px=0;gm_cam_flash_phase=1;gm_cam_drawn_split=-1;cap_nlbl=0;
    gm_cam_intercept((H)1,0xf,0);
    {
     char ps[260],ls[260];
     sprintf(ps,"%s/split-v2044-side-track.ppm",outdir);sprintf(ls,"%s/split-v2044-side-track.txt",outdir);
     save_ppm(ps,ls);
    }
   }
  }
 }
 gm_camc=0;
 gm_ipm_release();

 printf("rear-split-host: %d checks, %d failures\n",checks,bad);
 return bad?1:0;
}
