/* Reverse camera (Media mode): driven through AzeraCamera.exe.
 *
 * Fullscreen 800x480 live rear camera + sleek top-right 184x184 tactical top-down square:
 *  - Live CAM1: video stays native fullscreen 800x480 (colorkey 0xF818, no split resize).
 *  - Curved factory parking guide rails (HGAMedia_lit.gcf rc#0390) with red/yellow
 *    flashing hazard bands + curved dashed centerline across the fullscreen camera.
 *  - Traced INT8 silhouette contours (1 px dark halo + 2 px neon outline, 100% transparent
 *    interior so the live person/vehicle shines through) with box fallback + top-center
 *    distance pills and a compact bottom-center closest-rear HUD pill (within 15 ft).
 *  - Top-right 184x184 square (604,12..788,196) renders dark-asphalt 1 m tactical grid
 *    (Zoom 0) or rotated offline aerial tile (Zoom 1/2), curved rear trajectory, yellow
 *    dashed mirror rails, tracked person/vehicle sprites, and the 2013 Azera sprite
 *    positioned above center for generous rear visibility (zero IPM sub-camera!).
 *  - Tapping inside the top-right square cycles zoom (0 -> 1 -> 2). */
#define GM_CAM_INCLUDED 1
#include "../camera/camera-shared.h"
#include "../assets/rearview-guide.h"
#include "../assets/azera-topdown.h"
#include "../assets/topdown-targets.h"
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
static int gm_gps_cam_steer_target(void);
static void gm_gps_cam_steer_reset(void);
static int gm_gps_cam_pose(int*fix,int*lat36,int*lon36,int*hdg10);
static int gm_gps_cam_consume_motion(int*dist_mm,int*dyaw_mdeg,int*speed_mm_s);
#ifdef GM_CAM_NO_AERIAL
static int gm_aerial_sample_topdown(unsigned short*dst,int dst_stride,int w,int h,int lat_u,int lon_u,int heading_deg,int mm_px,int*pending_out){
 (void)dst;(void)dst_stride;(void)w;(void)h;(void)lat_u;(void)lon_u;(void)heading_deg;(void)mm_px;
 if(pending_out)*pending_out=0;return 0;
}
#else
static int gm_aerial_sample_topdown(unsigned short*dst,int dst_stride,int w,int h,int lat_u,int lon_u,int heading_deg,int mm_px,int*pending_out);
#endif

/* Azera physical half-dimensions (mm): 4.91 m long x 1.86 m body (2.12 m mirrors) */
#define GM_AZERA_HALF_LEN_MM 2455
#define GM_AZERA_HALF_WID_MM 930
/* 2013 Hyundai Azera (HG) trunk-lid camera & rear-axle geometry (mm) */
#define GM_CAM_ZC_MM         222
#define GM_CAM_XC_MM         (-64)
#define GM_CAM_HCAM_MM       850
#define GM_CAM_AXLE_MM       1050
#define GM_ODO_HIST_N        32

/* Fullscreen 800x480 camera + top-right 184x184 square top-down inset */
#define GM_CAM_TD_X    604
#define GM_CAM_TD_Y    12
#define GM_CAM_TD_W    184
#define GM_CAM_TD_H    184
#define GM_CAM_TD_R    (GM_CAM_TD_X + GM_CAM_TD_W)
#define GM_CAM_TD_B    (GM_CAM_TD_Y + GM_CAM_TD_H)
#define GM_CAM_TD_CX   (GM_CAM_TD_X + GM_CAM_TD_W / 2)
#define GM_CAM_TD_CY   (GM_CAM_TD_Y + 66)
#define GM_CAM_TD_HW   92
#define GM_CAM_TD_HH   92

static GM_CAMERA*gm_camc;static U32 gm_cam_started_at,gm_cam_starts;static int gm_cam_showing_view,gm_cam_logged_state=-1;
static struct{int showing;}gm_cam;   /* read by gm_cam_intercept and gm_gps_poll */
static CACHE gm_cam_guide;
static unsigned short*gm_cam_guide_px;
static int gm_cam_steer_fp,gm_cam_steer_px,gm_cam_drawn_steer=0x7fffffff;
static U32 gm_cam_anim_at,gm_cam_td_at;
static int gm_cam_want_split=0,gm_cam_zoom=0,gm_cam_press_zoom=0;
static int gm_cam_td_sat_ok,gm_cam_td_pending;
static int gm_cam_drawn_init=0,gm_cam_drawn_zoom=-1;
static int gm_cam_drawn_lat,gm_cam_drawn_lon,gm_cam_drawn_hdg=-999,gm_cam_drawn_fix=-1;
static U32 gm_cam_beep_at;
/* Distance-zone bumper-line flash state: zone 0=steady, 1=yellow (1.9-4.0ft), 2=red (<=1.8ft) */
static int gm_cam_flash_phase,gm_cam_drawn_flash=-1;
static U32 gm_cam_flash_at;
/* Lock-free snapshot of INT8 person/vehicle detections + contours from AzeraCamera.exe */
static GM_DET_BOX gm_cam_dets[GM_DET_MAX];
static int gm_cam_det_count;
static U32 gm_cam_det_seq,gm_cam_drawn_det_seq,gm_cam_det_is_seg;
/* 1.6-second DrFish wheel-odometry ring buffer (32 x 50 ms) for CNN latency compensation */
typedef struct {
 U32 tick;
 int cum_d_mm;
 int cum_yaw_mdeg;
} GM_ODO_SAMPLE;
static GM_ODO_SAMPLE gm_cam_odo[GM_ODO_HIST_N];
static int gm_cam_odo_head,gm_cam_odo_count,gm_cam_odo_cum_d,gm_cam_odo_cum_yaw;
/* Online pitch auto-calibration slow EMA (Q4 accumulator -> clamped +/-52 mrad = +/-3.0 deg) */
static int gm_cam_pitch_bias_q4,gm_cam_pitch_bias_mrad;
/* 20 Hz Inverse-Depth + Bearing EKF with DrFish odometry + optical expansion (rear + side cars) */
#define GM_TRK_MAX 8
typedef struct {
 unsigned char active;   /* 1 = live track */
 unsigned char cls;      /* GM_DET_PERSON / GM_DET_VEHICLE */
 unsigned char in_fov;   /* 1 = visible in rear camera (has contour/box), 0 = flanking side memory */
 unsigned char hits;     /* consecutive CNN matches */
 int x_mm;               /* lateral ground coord (mm from Azera centerline, +right, -left) */
 int z_mm;               /* longitudinal coord (mm behind rear bumper; <0 = alongside doors!) */
 int rho_q12;            /* inverse depth 1 / (Z_m + 0.222) in Q12 (4096 / m) */
 int var_rho_q24;        /* inverse-depth variance in Q24 */
 int phi_mrad;           /* horizontal bearing (X - X_c) / (Z + Z_c) in milliradians */
 int ref_ang_q12;        /* reference angular span (Q12 rad) for pitch-free optical expansion */
 int ref_phi_mrad;       /* reference horizontal bearing (mrad) for bearing parallax */
 int ref_cum_d_mm;       /* DrFish cumulative reverse travel at reference capture */
 int ref_cum_yaw_mdeg;   /* DrFish cumulative yaw at reference capture */
 int ref_valid;          /* 1 = reference snapshot valid */
 int stat_hits;          /* stationary consistency counter */
 int odo_moved;          /* 1 = advected by DrFish odometry since last CNN update */
 U32 seen_at;            /* GetTickCount() of last CNN observation */
 GM_DET_BOX box;         /* latest CNN box + traced silhouette contour */
} GM_WORLD_TRACK;
static GM_WORLD_TRACK gm_cam_trks[GM_TRK_MAX];
static U32 gm_cam_trk_gen,gm_cam_drawn_trk_gen,gm_cam_now;
/* Cached 92x92 satellite/grid background upsampled 2x -> 184x184 top-right square (<0.3 ms) */
static unsigned short gm_cam_sat_bg[GM_CAM_TD_HW*GM_CAM_TD_HH];
static int gm_cam_sat_valid,gm_cam_sat_zoom=-1,gm_cam_sat_fix=-1,gm_cam_sat_lat,gm_cam_sat_lon,gm_cam_sat_hdg=-999;

/* Fine Q14 cosine/sine for millidegrees (odometry rotation & aerial shift) */
static int gm_cam_cosq_mdeg(int mdeg){
 static const unsigned short q[19]={
  16384,16322,16135,15826,15396,14849,14189,13421,12551,11585,
  10531,9397,8192,6924,5604,4240,2845,1428,0
 };
 int s=1,idx,rem;
 mdeg%=360000;
 if(mdeg<0)mdeg+=360000;
 if(mdeg>270000)mdeg=360000-mdeg;
 else if(mdeg>180000){mdeg-=180000;s=-1;}
 else if(mdeg>90000){mdeg=180000-mdeg;s=-1;}
 idx=mdeg/5000;
 rem=mdeg-idx*5000;
 if(idx>=18)return 0;
 return s*((int)q[idx]-(((int)q[idx]-(int)q[idx+1])*rem)/5000);
}
static int gm_cam_sinq_mdeg(int mdeg){return gm_cam_cosq_mdeg(mdeg-90000);}

/* Explicit field + polygon copy so ARMv4T freestanding build NEVER emits __aeabi_memcpy */
static void gm_cam_copy_det(GM_DET_BOX*d,const GM_DET_BOX*s){
 int k,pn=(int)s->poly_n;
 if(pn>GM_DET_POLY_MAX)pn=GM_DET_POLY_MAX;
 d->x0=s->x0;d->y0=s->y0;d->x1=s->x1;d->y1=s->y1;
 d->cls=s->cls;d->score=s->score;d->dist_cm=s->dist_cm;
 d->lat_cm=s->lat_cm;
 d->sigma_rho_q12=s->sigma_rho_q12;
 d->ang_size_q12=s->ang_size_q12;
 d->contact_u=s->contact_u;d->contact_v=s->contact_v;
 d->flags=s->flags;
 d->poly_n=(unsigned char)pn;
 for(k=0;k<pn;k++){d->poly_x[k]=s->poly_x[k];d->poly_y[k]=s->poly_y[k];}
}

static void gm_cam_odo_reset(void){
 gm_cam_odo_head=0;
 gm_cam_odo_count=0;
 gm_cam_odo_cum_d=0;
 gm_cam_odo_cum_yaw=0;
}

static void gm_cam_odo_push(U32 tick,int d_mm,int dyaw_mdeg){
 if(gm_cam_odo_count==0&&(d_mm!=0||dyaw_mdeg!=0)){
  /* Seed pre-motion origin one 50 ms tick earlier so first-tick lag interpolation is exact */
  gm_cam_odo[0].tick=tick-50u;
  gm_cam_odo[0].cum_d_mm=0;
  gm_cam_odo[0].cum_yaw_mdeg=0;
  gm_cam_odo_head=1;
  gm_cam_odo_count=1;
 }
 gm_cam_odo_cum_d+=d_mm;
 gm_cam_odo_cum_yaw+=dyaw_mdeg;
 if(gm_cam_odo_count>0){
  int last=(gm_cam_odo_head+GM_ODO_HIST_N-1)%GM_ODO_HIST_N;
  if(gm_cam_odo[last].tick==tick){
   gm_cam_odo[last].cum_d_mm=gm_cam_odo_cum_d;
   gm_cam_odo[last].cum_yaw_mdeg=gm_cam_odo_cum_yaw;
   return;
  }
 }
 gm_cam_odo[gm_cam_odo_head].tick=tick;
 gm_cam_odo[gm_cam_odo_head].cum_d_mm=gm_cam_odo_cum_d;
 gm_cam_odo[gm_cam_odo_head].cum_yaw_mdeg=gm_cam_odo_cum_yaw;
 gm_cam_odo_head=(gm_cam_odo_head+1)%GM_ODO_HIST_N;
 if(gm_cam_odo_count<GM_ODO_HIST_N)gm_cam_odo_count++;
}

static int gm_cam_odo_sample(U32 t_query,int*cum_d_out,int*cum_yaw_out){
 int n=gm_cam_odo_count,oldest_i,newest_i,i;
 if(n<=0){
  *cum_d_out=gm_cam_odo_cum_d;
  *cum_yaw_out=gm_cam_odo_cum_yaw;
  return 0;
 }
 oldest_i=(gm_cam_odo_head+GM_ODO_HIST_N-n)%GM_ODO_HIST_N;
 newest_i=(gm_cam_odo_head+GM_ODO_HIST_N-1)%GM_ODO_HIST_N;
 if((int)(t_query-gm_cam_odo[oldest_i].tick)<=0){
  *cum_d_out=gm_cam_odo[oldest_i].cum_d_mm;
  *cum_yaw_out=gm_cam_odo[oldest_i].cum_yaw_mdeg;
  return 1;
 }
 if((int)(t_query-gm_cam_odo[newest_i].tick)>=0){
  *cum_d_out=gm_cam_odo[newest_i].cum_d_mm;
  *cum_yaw_out=gm_cam_odo[newest_i].cum_yaw_mdeg;
  return 1;
 }
 for(i=n-1;i>=1;i--){
  const GM_ODO_SAMPLE*s0=&gm_cam_odo[(oldest_i+i-1)%GM_ODO_HIST_N];
  const GM_ODO_SAMPLE*s1=&gm_cam_odo[(oldest_i+i)%GM_ODO_HIST_N];
  if((int)(t_query-s0->tick)>=0&&(int)(s1->tick-t_query)>=0){
   U32 dt=s1->tick-s0->tick;
   U32 alpha=t_query-s0->tick;
   if(dt==0u){
    *cum_d_out=s1->cum_d_mm;
    *cum_yaw_out=s1->cum_yaw_mdeg;
    return 1;
   }
   while(dt>10000u){dt>>=1;alpha>>=1;}
   if(dt==0u)dt=1u;
   {int dd=s1->cum_d_mm-s0->cum_d_mm;
    int dy=s1->cum_yaw_mdeg-s0->cum_yaw_mdeg;
    int half=(int)(dt>>1);
    *cum_d_out=s0->cum_d_mm+(dd>=0?(dd*(int)alpha+half):(dd*(int)alpha-half))/(int)dt;
    *cum_yaw_out=s0->cum_yaw_mdeg+(dy>=0?(dy*(int)alpha+half):(dy*(int)alpha-half))/(int)dt;
   }
   return 1;
  }
 }
 *cum_d_out=gm_cam_odo[newest_i].cum_d_mm;
 *cum_yaw_out=gm_cam_odo[newest_i].cum_yaw_mdeg;
 return 1;
}

static void gm_cam_trk_reset(void){
 int i;
 for(i=0;i<GM_TRK_MAX;i++){
  gm_cam_trks[i].active=0;
  gm_cam_trks[i].ref_valid=0;
  gm_cam_trks[i].stat_hits=0;
 }
 gm_cam_trk_gen++;
}
static void gm_cam_release_art(void){
 cache_free(&gm_cam_guide);gm_cam_guide_px=0;
 gm_cam_drawn_steer=0x7fffffff;gm_cam_drawn_init=0;gm_cam_drawn_hdg=-999;
 gm_cam_sat_valid=0;gm_cam_sat_zoom=-1;
 gm_cam_det_count=0;gm_cam_det_seq=0;gm_cam_drawn_det_seq=0;gm_cam_det_is_seg=0;
 gm_cam_odo_reset();
 gm_cam_trk_reset();gm_cam_drawn_trk_gen=gm_cam_trk_gen;
}

static unsigned short gm_cam_c565(int r,int g,int b){
 return (unsigned short)(((r&0xf8)<<8)|((g&0xfc)<<3)|(b>>3));
}

static unsigned short gm_cam_blend565(unsigned short dst,unsigned short src,int a){
 U32 ia,r,g,b;
 if(a<=0)return dst;
 if(a>=255)return src;
 ia=(U32)(255-a);
 r=(((src>>11)&31u)*(U32)a+((dst>>11)&31u)*ia+127u)/255u;
 g=(((src>>5)&63u)*(U32)a+((dst>>5)&63u)*ia+127u)/255u;
 b=((src&31u)*(U32)a+(dst&31u)*ia+127u)/255u;
 return (unsigned short)((r<<11)|(g<<5)|b);
}

static void gm_cam_putpx(int x,int y,unsigned short c){
 if((U32)x<800u&&(U32)y<480u)gm_cam_guide_px[y*800+x]=c;
}

static void gm_cam_putpx_a(int x,int y,unsigned short c,int a){
 if((U32)x<800u&&(U32)y<480u){
  unsigned short*p=&gm_cam_guide_px[y*800+x];
  *p=gm_cam_blend565(*p,c,a);
 }
}

static void gm_cam_putpx_clip(int x,int y,unsigned short c,int x0,int y0,int x1,int y1){
 if(x>=x0&&x<x1&&y>=y0&&y<y1)gm_cam_guide_px[y*800+x]=c;
}

static void gm_cam_putpx_a_clip(int x,int y,unsigned short c,int a,int x0,int y0,int x1,int y1){
 if(x>=x0&&x<x1&&y>=y0&&y<y1){
  unsigned short*p=&gm_cam_guide_px[y*800+x];
  *p=gm_cam_blend565(*p,c,a);
 }
}

static void gm_cam_fill_rect(int x,int y,int w,int h,unsigned short c){
 int x0=x<0?0:x,y0=y<0?0:y,x1=x+w>800?800:x+w,y1=y+h>480?480:y+h,yy,xx;
 for(yy=y0;yy<y1;yy++){
  unsigned short*row=gm_cam_guide_px+yy*800;
  for(xx=x0;xx<x1;xx++)row[xx]=c;
 }
}

static void gm_cam_fill_rect_a_clip(int x,int y,int w,int h,unsigned short c,int a,
                                    int cx0,int cy0,int cx1,int cy1){
 int x0=x<cx0?cx0:x,y0=y<cy0?cy0:y,x1=x+w>cx1?cx1:x+w,y1=y+h>cy1?cy1:y+h,yy,xx;
 for(yy=y0;yy<y1;yy++){
  unsigned short*row=gm_cam_guide_px+yy*800;
  for(xx=x0;xx<x1;xx++)row[xx]=gm_cam_blend565(row[xx],c,a);
 }
}

/* Compact 5x7 bitmap glyphs for dynamic distance labels (0-9, '.', 'F', 'T', '<', ' ') */
static unsigned char gm_cam_glyph_row(char ch,int r){
 static const unsigned char g_dig[10][7]={
  {0x0e,0x11,0x13,0x15,0x19,0x11,0x0e},{0x04,0x0c,0x04,0x04,0x04,0x04,0x0e},
  {0x0e,0x11,0x01,0x06,0x08,0x10,0x1f},{0x1e,0x01,0x01,0x0e,0x01,0x01,0x1e},
  {0x02,0x06,0x0a,0x12,0x1f,0x02,0x02},{0x1f,0x10,0x1e,0x01,0x01,0x11,0x0e},
  {0x06,0x08,0x10,0x1e,0x11,0x11,0x0e},{0x1f,0x01,0x02,0x04,0x08,0x08,0x08},
  {0x0e,0x11,0x11,0x0e,0x11,0x11,0x0e},{0x0e,0x11,0x11,0x0f,0x01,0x02,0x0c}
 };
 static const unsigned char g_dot[7]={0x00,0x00,0x00,0x00,0x00,0x0c,0x0c};
 static const unsigned char g_F[7]  ={0x1f,0x10,0x10,0x1e,0x10,0x10,0x10};
 static const unsigned char g_T[7]  ={0x1f,0x04,0x04,0x04,0x04,0x04,0x04};
 static const unsigned char g_lt[7] ={0x02,0x04,0x08,0x10,0x08,0x04,0x02};
 if(r<0||r>=7)return 0;
 if(ch>='0'&&ch<='9')return g_dig[ch-'0'][r];
 if(ch=='.')return g_dot[r];
 if(ch=='F')return g_F[r];
 if(ch=='T')return g_T[r];
 if(ch=='<')return g_lt[r];
 return 0;
}

/* Format calibrated distance in cm as concise US feet string: "<1 FT", "2.4 FT", "12 FT" */
static int gm_cam_fmt_ft(char*dst,int dist_cm){
 int ft10=(dist_cm*100+152)/305; /* tenths of a foot */
 int k=0;
 if(ft10<10){
  dst[k++]='<';dst[k++]='1';
 }else if(ft10<100){
  dst[k++]=(char)('0'+ft10/10);dst[k++]='.';dst[k++]=(char)('0'+ft10%10);
 }else{
  int ft=(ft10+5)/10;
  if(ft>99)ft=99;
  if(ft>=10)dst[k++]=(char)('0'+ft/10);
  dst[k++]=(char)('0'+ft%10);
 }
 dst[k++]=' ';dst[k++]='F';dst[k++]='T';dst[k]=0;
 return k;
}

/* Draw sleek compact dark pill with 1 px colored border & crisp 5x7 text directly into DIB */
static void gm_cam_draw_dist_pill(int x,int y,const char*txt,int len,
                                  unsigned short border_col,unsigned short text_col,
                                  int min_x,int max_x,int min_y,int max_y){
 int pw=len*6+7,ph=13,i,r,c;
 unsigned short bg=gm_cam_c565(12,16,22);
 if(x+pw>max_x)x=max_x-pw;
 if(x<min_x)x=min_x;
 if(y+ph>max_y)y=max_y-ph;
 if(y<min_y)y=min_y;
 gm_cam_fill_rect(x+1,y+1,pw-2,ph-2,bg);
 gm_cam_fill_rect(x,y,pw,1,border_col);
 gm_cam_fill_rect(x,y+ph-1,pw,1,border_col);
 gm_cam_fill_rect(x,y,1,ph,border_col);
 gm_cam_fill_rect(x+pw-1,y,1,ph,border_col);
 for(i=0;i<len;i++){
  int gx=x+4+i*6;
  for(r=0;r<7;r++){
   unsigned char bits=gm_cam_glyph_row(txt[i],r);
   if(!bits)continue;
   for(c=0;c<5;c++)if(bits&(0x10>>c))gm_cam_putpx(gx+c,y+3+r,text_col);
  }
 }
}

/* Draw bold 2x-scaled bottom-center HUD pill for closest rear obstacle (within 15 ft) */
static void gm_cam_draw_hud_pill_2x(int cx,int y,const char*txt,int len,
                                    unsigned short border_col,unsigned short text_col){
 int pw=len*12+16,ph=24,x=cx-pw/2,i,r,c;
 unsigned short bg=gm_cam_c565(10,14,20);
 unsigned short shd=gm_cam_c565(6,8,12);
 if(x<8)x=8;
 if(x+pw>792)x=792-pw;
 gm_cam_fill_rect(x-1,y-1,pw+2,ph+2,shd);
 gm_cam_fill_rect(x+2,y+2,pw-4,ph-4,bg);
 gm_cam_fill_rect(x,y,pw,2,border_col);
 gm_cam_fill_rect(x,y+ph-2,pw,2,border_col);
 gm_cam_fill_rect(x,y,2,ph,border_col);
 gm_cam_fill_rect(x+pw-2,y,2,ph,border_col);
 for(i=0;i<len;i++){
  int gx=x+9+i*12;
  for(r=0;r<7;r++){
   unsigned char bits=gm_cam_glyph_row(txt[i],r);
   if(!bits)continue;
   for(c=0;c<5;c++){
    if(bits&(0x10>>c)){
     gm_cam_fill_rect(gx+c*2,y+5+r*2,2,2,text_col);
    }
   }
  }
 }
}

/* Integer Bresenham thick stroke for traced silhouette contours:
 *  - mode 0 (shadow halo): rounded 4x4 dark brush -> 1 px shadow halo around the 2 px neon stroke
 *  - mode 1 (neon stroke): crisp 2x2 bright brush -> clean 2 px neon outline with transparent interior */
static void gm_cam_draw_poly_edge(int x0,int y0,int x1,int y1,unsigned short col,int mode,
                                  int min_x,int min_y,int max_x,int max_y){
 int dx=x1-x0,dy=y1-y0;
 int sx=dx>=0?1:-1,sy=dy>=0?1:-1;
 int err,e2;
 if(dx<0)dx=-dx;
 if(dy<0)dy=-dy;
 err=dx-dy;
 for(;;){
  if(mode==0){
   /* Rounded 4x4 halo around (x0..x0+1, y0..y0+1) */
   gm_cam_putpx_clip(x0,y0-1,col,min_x,min_y,max_x,max_y);
   gm_cam_putpx_clip(x0+1,y0-1,col,min_x,min_y,max_x,max_y);
   gm_cam_putpx_clip(x0-1,y0,col,min_x,min_y,max_x,max_y);
   gm_cam_putpx_clip(x0+2,y0,col,min_x,min_y,max_x,max_y);
   gm_cam_putpx_clip(x0-1,y0+1,col,min_x,min_y,max_x,max_y);
   gm_cam_putpx_clip(x0+2,y0+1,col,min_x,min_y,max_x,max_y);
   gm_cam_putpx_clip(x0,y0+2,col,min_x,min_y,max_x,max_y);
   gm_cam_putpx_clip(x0+1,y0+2,col,min_x,min_y,max_x,max_y);
  }else{
   /* Crisp 2x2 neon stroke */
   gm_cam_putpx_clip(x0,y0,col,min_x,min_y,max_x,max_y);
   gm_cam_putpx_clip(x0+1,y0,col,min_x,min_y,max_x,max_y);
   gm_cam_putpx_clip(x0,y0+1,col,min_x,min_y,max_x,max_y);
   gm_cam_putpx_clip(x0+1,y0+1,col,min_x,min_y,max_x,max_y);
  }
  if(x0==x1&&y0==y1)break;
  e2=err<<1;
  if(e2>-dy){err-=dy;x0+=sx;}
  if(e2<dx){err+=dx;y0+=sy;}
 }
}

/* Inverse-depth (Q12: 4096 / (Z_m + 0.222)) & bearing (mrad) helpers (pure 32-bit integer) */
static int gm_cam_z_to_rho_q12(int z_mm){
 int zc=z_mm+GM_CAM_ZC_MM;
 if(zc<372)zc=372;
 if(zc>25222)zc=25222;
 return (4096000+(zc>>1))/zc;
}

static int gm_cam_rho_q12_to_z(int rho_q12){
 int z_mm;
 if(rho_q12<162)rho_q12=162;
 if(rho_q12>11011)rho_q12=11011;
 z_mm=(4096000+(rho_q12>>1))/rho_q12-GM_CAM_ZC_MM;
 if(z_mm<150)z_mm=150;
 if(z_mm>25000)z_mm=25000;
 return z_mm;
}

static int gm_cam_pos_to_phi_mrad(int x_mm,int z_mm){
 int zc=z_mm+GM_CAM_ZC_MM;
 int dx=x_mm-GM_CAM_XC_MM;
 int phi;
 if(zc<372)zc=372;
 if(dx>1000000)dx=1000000;
 if(dx<-1000000)dx=-1000000;
 phi=(dx*1000+(dx>=0?(zc>>1):-(zc>>1)))/zc;
 if(phi<-2000)phi=-2000;
 if(phi>2000)phi=2000;
 return phi;
}

/* Advect 2D world point (x_mm, z_mm) by ego reverse motion (d_mm, dyaw_mdeg) around rear axle (+1050 mm) */
static void gm_cam_advect_pt(int*x_mm,int*z_mm,int d_mm,int dyaw_mdeg){
 int x0=*x_mm;
 int y0=*z_mm+GM_CAM_AXLE_MM-d_mm;
 if(dyaw_mdeg!=0){
  int c=gm_cam_cosq_mdeg(dyaw_mdeg);
  int s=gm_cam_sinq_mdeg(dyaw_mdeg);
  *x_mm=(int)(((long long)x0*c-(long long)y0*s+8192LL)>>14);
  *z_mm=(int)(((long long)x0*s+(long long)y0*c+8192LL)>>14)-GM_CAM_AXLE_MM;
 }else{
  *z_mm-=d_mm;
 }
}

/* Optimal scalar Kalman gain K in Q12 (0..4096) without 64-bit division or overflow */
static int gm_cam_kalman_gain_q12(int var_pred,int var_meas){
 int vp=var_pred,vs,k;
 if(vp<1)vp=1;
 if(var_meas<1)var_meas=1;
 vs=vp+var_meas;
 while(vp>500000||vs>500000){vp>>=1;vs>>=1;}
 if(vs<1)return 2048;
 k=(vp*4096+(vs>>1))/vs;
 if(k<1)k=1;
 if(k>4095)k=4095;
 return k;
}

/* Propagate inverse-depth std dev (Q12) across a depth change rho_old -> rho_new by Jacobian (rho_new/rho_old)^2 */
static int gm_cam_scale_sig_rho(int sig_q12,int rho_old_q12,int rho_new_q12){
 int r_q12,r2_q12,out;
 if(rho_old_q12<162)rho_old_q12=162;
 if(rho_new_q12<162)rho_new_q12=162;
 r_q12=(rho_new_q12*4096+(rho_old_q12>>1))/rho_old_q12;
 if(r_q12<2048)r_q12=2048;
 if(r_q12>8192)r_q12=8192;
 r2_q12=(int)(((long long)r_q12*(long long)r_q12+2048LL)>>12);
 out=(int)(((long long)sig_q12*(long long)r2_q12+2048LL)>>12);
 if(out<24)out=24;
 if(out>8192)out=8192;
 return out;
}

/* Scalar inverse-depth EKF update with smooth adaptive IMM variance inflation on 3-sigma outliers.
 * corr_floor_q24 > 0 prevents repeated single-frame ground-plane observations (which share correlated
 * pitch bias) from collapsing variance below the pitch-uncertainty floor, while pitch-free optical
 * expansion / bearing parallax (corr_floor_q24 == 0) can freely tighten var_rho. */
static void gm_cam_rho_fuse_obs(int*rho_io,int*var_io,int rho_obs_q12,int var_obs_q24,
                                int allow_imm,int corr_floor_q24,int*outlier_out,int*k_out){
 int rho_pred=*rho_io;
 int var_pred=*var_io;
 int innov=rho_obs_q12-rho_pred;
 int s_var,k_q12,rho_new,var_new;
 int outlier=0;
 if(var_pred<100)var_pred=100;
 if(var_pred>100000000)var_pred=100000000;
 if(var_obs_q24<400)var_obs_q24=400;
 if(var_obs_q24>100000000)var_obs_q24=100000000;
 /* Prevent filter lock-up over many stationary frames with tiny process floor */
 var_pred+=400;
 s_var=var_pred+var_obs_q24;
 if(allow_imm&&(long long)innov*(long long)innov>9LL*(long long)s_var){
  long long exc=((long long)innov*(long long)innov)>>2;
  if(exc>60000000LL)exc=60000000LL;
  var_pred+=(int)exc;
  if(var_pred>100000000)var_pred=100000000;
  outlier=1;
 }
 k_q12=gm_cam_kalman_gain_q12(var_pred,var_obs_q24);
 rho_new=rho_pred+(int)(((long long)k_q12*(long long)innov+2048LL)>>12);
 if(rho_new<162)rho_new=162;
 if(rho_new>11011)rho_new=11011;
 var_new=(int)(((long long)(4096-k_q12)*(long long)var_pred+2048LL)>>12);
 if(corr_floor_q24>0&&var_pred>=corr_floor_q24&&var_new<corr_floor_q24)var_new=corr_floor_q24;
 if(var_new<100)var_new=100;
 if(var_new>100000000)var_new=100000000;
 *rho_io=rho_new;
 *var_io=var_new;
 if(outlier_out)*outlier_out=outlier;
 if(k_out)*k_out=k_q12;
}

/* Slow online pitch auto-calibration EMA (gain 1/16, clamped +/-52 mrad = +/-3.0 deg) */
static void gm_cam_pitch_bias_update(int dtheta_mrad){
 if(dtheta_mrad>52)dtheta_mrad=52;
 if(dtheta_mrad<-52)dtheta_mrad=-52;
 gm_cam_pitch_bias_q4+=dtheta_mrad;
 if(gm_cam_pitch_bias_q4>52*16)gm_cam_pitch_bias_q4=52*16;
 if(gm_cam_pitch_bias_q4<-52*16)gm_cam_pitch_bias_q4=-52*16;
 gm_cam_pitch_bias_mrad=(gm_cam_pitch_bias_q4+(gm_cam_pitch_bias_q4>=0?8:-8))/16;
 if(gm_cam_pitch_bias_mrad>52)gm_cam_pitch_bias_mrad=52;
 if(gm_cam_pitch_bias_mrad<-52)gm_cam_pitch_bias_mrad=-52;
 if(gm_camc)gm_camc->pitch_bias_mrad=gm_cam_pitch_bias_mrad;
}

/* Calibrated 2013 Hyundai Azera (HG) 2D ground coordinates directly from GM_DET_BOX (OCamCalib + MonoFlex). */
static void gm_cam_det_pos_mm(const GM_DET_BOX*b,int*z_mm_out,int*x_mm_out){
 int z_mm,x_mm;
 if(b->dist_cm>0){
  z_mm=(int)b->dist_cm*10;
  x_mm=(int)b->lat_cm*10;
 }else{
  int cx_n=((int)b->x0+(int)b->x1)>>1;
  int u_c=cx_n,dx,bow=0,dn,du;
  if(b->cls==GM_DET_VEHICLE){
   if(cx_n<380&&b->x1<560)u_c=(cx_n+(int)b->x1)>>1;
   else if(cx_n>620&&b->x0>440)u_c=(cx_n+(int)b->x0)>>1;
  }
  dx=u_c-495;
  if(dx<0)dx=-dx;
  if(b->y1>380)bow=(int)(((long long)dx*(long long)dx*(long long)((int)b->y1-380)*13LL)/25000000LL);
  dn=((int)b->y1+bow)-160;
  if(dn<22)dn=22;
  z_mm=651187/dn-597;
  if(z_mm<150)z_mm=150;
  if(z_mm>25000)z_mm=25000;
  du=u_c-497;
  {long long corr=1000LL+((long long)du*(long long)du*40LL)/250000LL;
   x_mm=(int)(((long long)du*corr*(long long)(z_mm+750))/505400LL)-48;}
 }
 if(z_mm_out)*z_mm_out=z_mm;
 if(x_mm_out)*x_mm_out=x_mm;
}

/* Fuse latency-compensated CNN detections + optical expansion + bearing parallax into inverse-depth EKF tracks */
static void gm_cam_trk_update_cnn(U32 now,U32 lag_ms){
 unsigned char matched[GM_TRK_MAX];
 U32 t_cap=now-lag_ms;
 int cum_d_cap=gm_cam_odo_cum_d,cum_yaw_cap=gm_cam_odo_cum_yaw;
 int d_lag_mm=0,yaw_lag_mdeg=0;
 int i,k;
 if(lag_ms>0u&&gm_cam_odo_count>0){
  gm_cam_odo_sample(t_cap,&cum_d_cap,&cum_yaw_cap);
  d_lag_mm=gm_cam_odo_cum_d-cum_d_cap;
  yaw_lag_mdeg=gm_cam_odo_cum_yaw-cum_yaw_cap;
 }
 for(k=0;k<GM_TRK_MAX;k++)matched[k]=0;
 for(i=0;i<gm_cam_det_count;i++){
  const GM_DET_BOX*b=&gm_cam_dets[i];
  int mz_cap=0,mx_cap=0,mz_now,mx_now;
  int phi_cap,rho_cap_q12,rho_now_q12,sig_cap_q12,sig_now_q12,var_meas_q24;
  int abs_mx_now,best_k=-1,best_d=0x7fffffff;
  int unclipped=((b->flags&(GM_DET_FLAG_CLIP_BOT|GM_DET_FLAG_CLIP_TOP))==0u);
  gm_cam_det_pos_mm(b,&mz_cap,&mx_cap);
  phi_cap=gm_cam_pos_to_phi_mrad(mx_cap,mz_cap);
  rho_cap_q12=gm_cam_z_to_rho_q12(mz_cap);

  /* Advect capture-time (mx_cap, mz_cap) forward across exact CNN inference latency */
  mx_now=mx_cap;mz_now=mz_cap;
  if(d_lag_mm!=0||yaw_lag_mdeg!=0){
   gm_cam_advect_pt(&mx_now,&mz_now,d_lag_mm,yaw_lag_mdeg);
  }
  abs_mx_now=mx_now<0?-mx_now:mx_now;
  if(b->cls==GM_DET_VEHICLE&&abs_mx_now>=1120&&mz_now<150){
   if(mz_now<-4950)mz_now=-4950;
  }else{
   if(mz_now<150)mz_now=150;
   if(mz_now>25000)mz_now=25000;
  }
  rho_now_q12=gm_cam_z_to_rho_q12(mz_now);

  /* Measurement inverse-depth uncertainty (Q12 -> Q24), Jacobian-scaled across lag + lag odo noise */
  if(b->sigma_rho_q12>0u){
   sig_cap_q12=(int)b->sigma_rho_q12;
  }else{
   sig_cap_q12=168+((rho_cap_q12*82)>>10);
   if(!unclipped)sig_cap_q12=(sig_cap_q12*3)>>1;
  }
  if(sig_cap_q12<24)sig_cap_q12=24;
  if(sig_cap_q12>8192)sig_cap_q12=8192;
  sig_now_q12=(d_lag_mm!=0||yaw_lag_mdeg!=0)?gm_cam_scale_sig_rho(sig_cap_q12,rho_cap_q12,rho_now_q12):sig_cap_q12;
  var_meas_q24=sig_now_q12*sig_now_q12;
  if(d_lag_mm!=0||yaw_lag_mdeg!=0){
   int alag=d_lag_mm<0?-d_lag_mm:d_lag_mm;
   int sig_lag_mm=(alag*2)/100+8;
   int rho2_q12=(int)(((long long)rho_now_q12*(long long)rho_now_q12)>>12);
   int sig_lag_rho=(rho2_q12*sig_lag_mm+500)/1000;
   if(sig_lag_rho>2048)sig_lag_rho=2048;
   var_meas_q24+=sig_lag_rho*sig_lag_rho;
  }
  if(var_meas_q24<600)var_meas_q24=600;
  if(var_meas_q24>100000000)var_meas_q24=100000000;

  /* Associate latency-compensated (mx_now, mz_now) against live tracks */
  for(k=0;k<GM_TRK_MAX;k++){
   GM_WORLD_TRACK*t=&gm_cam_trks[k];
   int dx,dz,d;
   if(!t->active||matched[k]||t->cls!=b->cls)continue;
   dx=t->x_mm-mx_now;if(dx<0)dx=-dx;
   dz=t->z_mm-mz_now;if(dz<0)dz=-dz;
   if(dx>1150||dz>1800)continue;
   d=dx+dz;
   if(d<best_d){best_d=d;best_k=k;}
  }

  if(best_k>=0){
   GM_WORLD_TRACK*t=&gm_cam_trks[best_k];
   int outlier=0,k_q12=2048;
   matched[best_k]=1;
   if(mz_now>=150&&t->z_mm>=150){
    int gx;
    gm_cam_rho_fuse_obs(&t->rho_q12,&t->var_rho_q24,rho_now_q12,var_meas_q24,1,var_meas_q24>>1,&outlier,&k_q12);
    t->z_mm=gm_cam_rho_q12_to_z(t->rho_q12);
    gx=k_q12;
    if(gx<1434)gx=1434;
    if(gx>3482)gx=3482;
    t->x_mm=t->x_mm+(int)(((long long)(mx_now-t->x_mm)*(long long)gx+2048LL)>>12);
    t->phi_mrad=gm_cam_pos_to_phi_mrad(t->x_mm,t->z_mm);
   }else{
    t->z_mm=(t->z_mm*4+mz_now*6)/10;
    t->x_mm=(t->x_mm*4+mx_now*6)/10;
    t->rho_q12=gm_cam_z_to_rho_q12(t->z_mm>150?t->z_mm:150);
    t->phi_mrad=gm_cam_pos_to_phi_mrad(t->x_mm,t->z_mm>150?t->z_mm:150);
   }
   if(outlier){
    t->stat_hits=0;
    t->ref_valid=0;
   }else if(t->stat_hits<255){
    t->stat_hits++;
   }

   /* Pitch-free Optical-Expansion (Yang & Ramanan CVPR 2020) & Bearing-Parallax (Civera TRO 2008) */
   if(unclipped&&b->ang_size_q12>60u){
    int s_now=(int)b->ang_size_q12;
    if(s_now>16384)s_now=16384;
    if(!t->ref_valid){
     t->ref_ang_q12=s_now;
     t->ref_phi_mrad=phi_cap;
     t->ref_cum_d_mm=cum_d_cap;
     t->ref_cum_yaw_mdeg=cum_yaw_cap;
     t->ref_valid=1;
    }else{
     int d_acc=cum_d_cap-t->ref_cum_d_mm;
     int dyaw_acc=cum_yaw_cap-t->ref_cum_yaw_mdeg;
     int adyaw_acc=dyaw_acc<0?-dyaw_acc:dyaw_acc;
     if(adyaw_acc>=15000){
      /* Sharp turn invalidates straight-baseline optical-expansion reference */
      t->ref_ang_q12=s_now;
      t->ref_phi_mrad=phi_cap;
      t->ref_cum_d_mm=cum_d_cap;
      t->ref_cum_yaw_mdeg=cum_yaw_cap;
     }else if(d_acc>=350&&!outlier&&t->stat_hits>=1&&t->ref_ang_q12>60&&t->z_mm>=150){
      /* 1) Optical expansion: rho_exp_at_cap = (s_now - s_ref) / (s_ref * d_acc_m) */
      if(s_now>(t->ref_ang_q12*105)/100){
       int ds=s_now-t->ref_ang_q12;
       int ratio_diff_q14=(ds*16384+(t->ref_ang_q12>>1))/t->ref_ang_q12;
       int rho_exp_cap_q12=(ratio_diff_q14*250+(d_acc>>1))/d_acc;
       if(rho_exp_cap_q12>=162&&rho_exp_cap_q12<=11011){
        int z_exp_cap=gm_cam_rho_q12_to_z(rho_exp_cap_q12);
        int dz_exp=z_exp_cap-mz_cap;
        if(dz_exp<0)dz_exp=-dz_exp;
        if(dz_exp<2500){
         int z_exp_now=z_exp_cap-d_lag_mm;
         if(z_exp_now>=150&&z_exp_now<=25000){
          int rho_exp_now_q12=gm_cam_z_to_rho_q12(z_exp_now);
          int sig_exp_q12=184320/d_acc; /* 0.045 / d_acc_m in Q12 */
          int var_exp_q24;
          if(d_lag_mm!=0)sig_exp_q12=gm_cam_scale_sig_rho(sig_exp_q12,rho_exp_cap_q12,rho_exp_now_q12);
          if(sig_exp_q12<32)sig_exp_q12=32;
          if(sig_exp_q12>4096)sig_exp_q12=4096;
          var_exp_q24=sig_exp_q12*sig_exp_q12;
          gm_cam_rho_fuse_obs(&t->rho_q12,&t->var_rho_q24,rho_exp_now_q12,var_exp_q24,0,0,0,0);
          t->z_mm=gm_cam_rho_q12_to_z(t->rho_q12);
          t->phi_mrad=gm_cam_pos_to_phi_mrad(t->x_mm,t->z_mm);
         }
         /* Online pitch auto-calibration from stationary vehicles at 1.2 m .. 4.5 m */
         if(b->cls==GM_DET_VEHICLE&&z_exp_cap>=1200&&z_exp_cap<=4500&&dz_exp<1500){
          int drho=rho_cap_q12-rho_exp_cap_q12;
          int dtheta_mrad=(GM_CAM_HCAM_MM*drho+(drho>=0?2048:-2048))/4096;
          gm_cam_pitch_bias_update(dtheta_mrad);
         }
        }
       }
      }
      /* 2) Horizontal bearing parallax during straight reverse (|dyaw| < 2 deg, off-axis |phi| >= 150 mrad) */
      if(adyaw_acc<2000){
       int ap0=t->ref_phi_mrad<0?-t->ref_phi_mrad:t->ref_phi_mrad;
       int ap1=phi_cap<0?-phi_cap:phi_cap;
       int same_side=((t->ref_phi_mrad>0&&phi_cap>0)||(t->ref_phi_mrad<0&&phi_cap<0));
       if(same_side&&ap0>=150&&ap1>(ap0*108)/100){
        int dp=ap1-ap0;
        int ratio_p_q14=(dp*16384+(ap0>>1))/ap0;
        int rho_par_cap_q12=(ratio_p_q14*250+(d_acc>>1))/d_acc;
        if(rho_par_cap_q12>=162&&rho_par_cap_q12<=11011){
         int z_par_cap=gm_cam_rho_q12_to_z(rho_par_cap_q12);
         int dz_par=z_par_cap-mz_cap;
         if(dz_par<0)dz_par=-dz_par;
         if(dz_par<2000){
          int z_par_now=z_par_cap-d_lag_mm;
          if(z_par_now>=150&&z_par_now<=25000){
           int rho_par_now_q12=gm_cam_z_to_rho_q12(z_par_now);
           int sig_par_q12=327680/d_acc; /* 0.080 / d_acc_m in Q12 */
           int var_par_q24;
           if(d_lag_mm!=0)sig_par_q12=gm_cam_scale_sig_rho(sig_par_q12,rho_par_cap_q12,rho_par_now_q12);
           if(sig_par_q12<48)sig_par_q12=48;
           if(sig_par_q12>4096)sig_par_q12=4096;
           var_par_q24=sig_par_q12*sig_par_q12;
           gm_cam_rho_fuse_obs(&t->rho_q12,&t->var_rho_q24,rho_par_now_q12,var_par_q24,0,0,0,0);
           t->z_mm=gm_cam_rho_q12_to_z(t->rho_q12);
           t->phi_mrad=gm_cam_pos_to_phi_mrad(t->x_mm,t->z_mm);
          }
         }
        }
       }
      }
     }
    }
   }

   t->in_fov=1;
   t->odo_moved=0;
   t->seen_at=now;
   if(t->hits<255)t->hits++;
   gm_cam_copy_det(&t->box,b);
  }else{
   int slot=-1;
   U32 oldest=0xffffffffu;
   for(k=0;k<GM_TRK_MAX;k++){if(!gm_cam_trks[k].active){slot=k;break;}}
   if(slot<0){
    for(k=0;k<GM_TRK_MAX;k++){
     if(!matched[k]&&!gm_cam_trks[k].in_fov&&gm_cam_trks[k].seen_at<oldest){
      oldest=gm_cam_trks[k].seen_at;slot=k;
     }
    }
   }
   if(slot>=0){
    GM_WORLD_TRACK*t=&gm_cam_trks[slot];
    t->active=1;t->cls=b->cls;t->in_fov=1;t->hits=1;
    t->x_mm=mx_now;t->z_mm=mz_now;
    t->rho_q12=rho_now_q12;
    t->var_rho_q24=var_meas_q24;
    t->phi_mrad=gm_cam_pos_to_phi_mrad(mx_now,mz_now>150?mz_now:150);
    t->stat_hits=1;
    t->odo_moved=0;t->seen_at=now;
    if(unclipped&&b->ang_size_q12>60u){
     t->ref_ang_q12=(int)b->ang_size_q12;
     t->ref_phi_mrad=phi_cap;
     t->ref_cum_d_mm=cum_d_cap;
     t->ref_cum_yaw_mdeg=cum_yaw_cap;
     t->ref_valid=1;
    }else{
     t->ref_valid=0;
    }
    gm_cam_copy_det(&t->box,b);
    matched[slot]=1;
   }
  }
 }
 /* Retire unmatched in-FOV tracks unless they are flanking cars entering side memory */
 for(k=0;k<GM_TRK_MAX;k++){
  GM_WORLD_TRACK*t=&gm_cam_trks[k];
  int abs_x,age;
  if(!t->active||matched[k])continue;
  abs_x=t->x_mm<0?-t->x_mm:t->x_mm;
  age=(int)(now-t->seen_at);
  if(!t->in_fov){
   if(t->z_mm<-4950||t->z_mm>3500||abs_x>3800||age>20000)t->active=0;
  }else if(t->cls==GM_DET_VEHICLE&&abs_x>=1120&&t->z_mm<=900&&t->z_mm>=-4950){
   t->in_fov=0; /* smoothly promote to persistent side-door tracking */
  }else if(gm_cam_det_count==0&&t->hits>=2&&t->odo_moved&&age<=2000){
   /* bridge a single dim-light dropout while reversing via DrFish odometry */
  }else{
   t->active=0;
  }
 }
 gm_cam_trk_gen++;
}

/* 20 Hz DrFish odometry ring-buffer recording + EKF prediction + stationary stale-track expiry!
 * Always expires in_fov tracks on age_ms even when odo_moved == 0 so outlines never freeze! */
static int gm_cam_trk_advect(int d_mm,int dyaw_mdeg,U32 now){
 int k,changed=0;
 int ad=d_mm<0?-d_mm:d_mm;
 int ay=dyaw_mdeg<0?-dyaw_mdeg:dyaw_mdeg;
 int sig_odo_mm=(ad*2)/100+12+(ay/200);
 if(now)gm_cam_now=now;
 gm_cam_odo_push(now?now:1000u,d_mm,dyaw_mdeg);
 for(k=0;k<GM_TRK_MAX;k++){
  GM_WORLD_TRACK*t=&gm_cam_trks[k];
  int abs_x,age;
  if(!t->active)continue;
  age=(int)(now-t->seen_at);
  if(!t->in_fov&&age>20000){t->active=0;changed=1;continue;}
  if(t->in_fov&&age>2200){t->active=0;changed=1;continue;}
  if(d_mm!=0||dyaw_mdeg!=0){
   int rho_old=t->rho_q12;
   gm_cam_advect_pt(&t->x_mm,&t->z_mm,d_mm,dyaw_mdeg);
   t->odo_moved=1;
   abs_x=t->x_mm<0?-t->x_mm:t->x_mm;
   if(t->in_fov){
    if(t->cls==GM_DET_VEHICLE&&t->z_mm<450&&abs_x>=1120){
     t->in_fov=0; /* passed camera edge -> now tracked alongside Azera doors! */
    }else if(t->z_mm<150){
     t->z_mm=150;
    }
   }
   if(t->z_mm>=150){
    int rho_new=gm_cam_z_to_rho_q12(t->z_mm);
    int r_q12,r2_q12,r4_q12,rho2_q12,sig_rho_odo,q_var;
    long long vp;
    if(rho_old<162)rho_old=rho_new;
    r_q12=(rho_new*4096+(rho_old>>1))/rho_old;
    if(r_q12<2730)r_q12=2730;
    if(r_q12>6144)r_q12=6144;
    r2_q12=(int)(((long long)r_q12*(long long)r_q12+2048LL)>>12);
    r4_q12=(int)(((long long)r2_q12*(long long)r2_q12+2048LL)>>12);
    rho2_q12=(int)(((long long)rho_new*(long long)rho_new)>>12);
    sig_rho_odo=(rho2_q12*sig_odo_mm+500)/1000;
    if(sig_rho_odo<2)sig_rho_odo=2;
    if(sig_rho_odo>4096)sig_rho_odo=4096;
    q_var=sig_rho_odo*sig_rho_odo;
    vp=(((long long)t->var_rho_q24*(long long)r4_q12+2048LL)>>12)+(long long)q_var;
    if(vp<100LL)vp=100LL;
    if(vp>100000000LL)vp=100000000LL;
    t->rho_q12=rho_new;
    t->var_rho_q24=(int)vp;
    t->phi_mrad=gm_cam_pos_to_phi_mrad(t->x_mm,t->z_mm);
   }
   if(!t->in_fov&&(t->z_mm<-4950||t->z_mm>3500||abs_x>3800)){
    t->active=0;
   }
   changed=1;
  }
 }
 if(changed)gm_cam_trk_gen++;
 return changed;
}

static int gm_cam_trk_any_active(void){
 int k;
 for(k=0;k<GM_TRK_MAX;k++)if(gm_cam_trks[k].active)return 1;
 return 0;
}

/* Snapshot INT8 detections + contours lock-free from AzeraCamera.Control.v1. */
static int gm_cam_det_step(const GM_CAMERA*c){
 U32 s0,s1,cnt,i,cap_tick,det_ms,is_seg,now,lag_ms;
 GM_DET_BOX tmp[GM_DET_MAX];
 if(!c)return 0;
 s0=c->det_seq;
 if((s0&1u)||s0==gm_cam_det_seq)return 0;
 cnt=c->det_count;
 if(cnt>GM_DET_MAX)cnt=GM_DET_MAX;
 cap_tick=c->det_cap_tick;
 det_ms=c->det_ms;
 is_seg=c->det_is_seg;
 for(i=0;i<cnt;i++)gm_cam_copy_det(&tmp[i],&c->dets[i]);
 s1=c->det_seq;
 if(s1!=s0)return 0;
 if(gm_cam_det_seq==0u)gm_cam_trk_reset();
 for(i=0;i<cnt;i++)gm_cam_copy_det(&gm_cam_dets[i],&tmp[i]);
 gm_cam_det_count=(int)cnt;
 gm_cam_det_is_seg=is_seg;
 gm_cam_det_seq=s0;
 now=gm_cam_now?gm_cam_now:1000u;
 lag_ms=(cap_tick&&(U32)(now-cap_tick)<=2000u)?(U32)(now-cap_tick):(det_ms<=2000u?det_ms:0u);
 gm_cam_trk_update_cnn(now,lag_ms);
 return 1;
}

/* Calibrated rear proximity threat for a tracked object: 0=silent, 1=warn (<=4ft), 2=urgent (<=1.8ft). */
static int gm_cam_trk_rear_threat(const GM_WORLD_TRACK*t){
 int abs_x,in_path;
 if(!t||!t->active||t->z_mm<100||t->z_mm>4000)return 0;
 abs_x=t->x_mm<0?-t->x_mm:t->x_mm;
 in_path=(abs_x<=1850)||(t->in_fov&&t->box.x0<=620&&t->box.x1>=380);
 if(t->cls==GM_DET_PERSON){
  if(t->z_mm<=670)return 2;  /* pedestrian <= 2.2 ft -> urgent */
  if(t->z_mm<=1370)return 1; /* pedestrian <= 4.5 ft -> warn */
  return 0;
 }
 if(t->cls==GM_DET_VEHICLE){
  if(!in_path)return 0;
  if(t->z_mm<=550)return 2;  /* vehicle <= 1.8 ft -> urgent */
  if(t->z_mm<=1220)return 1; /* vehicle <= 4.0 ft -> warn */
 }
 return 0;
}

/* Door-to-door clearance (mm) to closest tracked flanking vehicle alongside Azera (side=-1 left, +1 right) */
static int gm_cam_trk_side_clearance_mm(int side){
 int k,best=0;
 for(k=0;k<GM_TRK_MAX;k++){
  const GM_WORLD_TRACK*t=&gm_cam_trks[k];
  int abs_x,gap;
  if(!t->active||t->cls!=GM_DET_VEHICLE)continue;
  if(t->z_mm<-4700||t->z_mm>650)continue;
  if(side<0&&t->x_mm>-1050)continue;
  if(side>0&&t->x_mm<1050)continue;
  abs_x=t->x_mm<0?-t->x_mm:t->x_mm;
  gap=abs_x-GM_AZERA_HALF_WID_MM;
  if(gap<100)gap=100;
  if(gap<=1100&&(best==0||gap<best))best=gap;
 }
 return best;
}

/* Side clearance threat level from tracked flanking cars: 0=clear, 1=warn (<=2.5ft), 2=urgent (<=1.3ft) */
static int gm_cam_trk_side_threat(int side){
 int gap=gm_cam_trk_side_clearance_mm(side);
 if(!gap)return 0;
 if(gap<=400)return 2;
 if(gap<=760)return 1;
 return 0;
}

static int gm_cam_det_max_threat(void){
 int k,mx=0;
 for(k=0;k<GM_TRK_MAX;k++){
  int t=gm_cam_trk_rear_threat(&gm_cam_trks[k]);
  if(t>mx)mx=t;
 }
 return mx;
}

/* Active flashing distance band behind bumper: 0=steady (>4 ft), 1=yellow (1.9-4.0 ft), 2=red (<=1.8 ft) */
static int gm_cam_flash_zone(void){
 return gm_cam_det_max_threat();
}

/* Return closest rear obstacle distance in cm (within 15 ft / 460 cm), or 0 */
static int gm_cam_closest_rear_cm(void){
 int best=0,k;
 for(k=0;k<GM_TRK_MAX;k++){
  const GM_WORLD_TRACK*t=&gm_cam_trks[k];
  int abs_x,cm;
  if(!t->active||t->z_mm<100)continue;
  abs_x=t->x_mm<0?-t->x_mm:t->x_mm;
  if(abs_x>2600&&!(t->in_fov&&t->box.x0<=620&&t->box.x1>=380))continue;
  cm=(t->z_mm+5)/10;
  if(cm>0&&cm<=460&&(best==0||cm<best))best=cm;
 }
 return best;
}

/* Strict outline-only rendering:
 *  - When poly_n >= 3: draw ONLY the 2-pass traced silhouette outline + distance pill (NEVER a box).
 *  - In segmentation mode (det_is_seg || GM_DET_FLAG_IS_SEG): skip if poly_n < 3 so zero stray boxes ever draw!
 *  - Only legacy AZD1 box-only mode draws the cornered box fallback. */
static void gm_cam_draw_det_boxes(int vx,int vy,int vw,int vh){
 unsigned short col_person=gm_cam_c565(0,232,255);
 unsigned short col_veh=gm_cam_c565(255,196,24);
 unsigned short col_close=gm_cam_c565(255,48,48);
 unsigned short col_shd=gm_cam_c565(14,18,24);
 unsigned short col_wht=gm_cam_c565(245,248,252);
 int ord[GM_TRK_MAX],n=0,i,j;
 for(i=0;i<GM_TRK_MAX;i++){
  if(gm_cam_trks[i].active&&gm_cam_trks[i].in_fov)ord[n++]=i;
 }
 /* Sort farthest -> closest so closest track ALWAYS draws cleanly on top */
 for(i=1;i<n;i++){
  int key=ord[i];j=i-1;
  while(j>=0&&gm_cam_trks[ord[j]].z_mm<gm_cam_trks[key].z_mm){ord[j+1]=ord[j];j--;}
  ord[j+1]=key;
 }
 for(i=0;i<n;i++){
  const GM_WORLD_TRACK*t=&gm_cam_trks[ord[i]];
  const GM_DET_BOX*b=&t->box;
  int seg_mode=((gm_camc?(gm_camc->det_is_seg!=0u):(gm_cam_det_is_seg!=0u))||((b->flags&GM_DET_FLAG_IS_SEG)!=0u));
  int thr=gm_cam_trk_rear_threat(t);
  int is_threat=(thr>=2)||(thr>=1&&t->z_mm<=1220);
  int cm=(t->z_mm+5)/10;
  int tlen,pw,pill_x,pill_y;
  char tag[12];
  unsigned short col;
  if(b->poly_n<3&&seg_mode)continue; /* segmentation mode: NEVER draw stray rectangles! */
  if(cm<15)cm=15;
  col=is_threat?col_close:(t->cls==GM_DET_PERSON)?col_person:col_veh;
  tlen=gm_cam_fmt_ft(tag,cm);
  pw=tlen*6+7;

  if(b->poly_n>=3){
   /* Traced silhouette contour ONLY: 1 px dark shadow halo + 2 px bright neon outline, 100% transparent interior! */
   int pn=(int)b->poly_n;
   int px[GM_DET_POLY_MAX],py[GM_DET_POLY_MAX];
   int min_x=vx+vw,max_x=vx,min_y=vy+vh,max_y=vy,k;
   if(pn>GM_DET_POLY_MAX)pn=GM_DET_POLY_MAX;
   for(k=0;k<pn;k++){
    int x=vx+((int)b->poly_x[k]*vw)/1000;
    int y=vy+((int)b->poly_y[k]*vh)/1000;
    if(x<vx+2)x=vx+2;if(x>vx+vw-4)x=vx+vw-4;
    if(y<vy+2)y=vy+2;if(y>vy+vh-4)y=vy+vh-4;
    px[k]=x;py[k]=y;
    if(x<min_x)min_x=x;if(x>max_x)max_x=x;
    if(y<min_y)min_y=y;if(y>max_y)max_y=y;
   }
   if(max_x-min_x<6||max_y-min_y<6)continue;
   /* Pass 1: 1 px dark outer shadow halo along all closed edges */
   for(k=0;k<pn;k++){
    int kn=(k+1==pn)?0:(k+1);
    gm_cam_draw_poly_edge(px[k],py[k],px[kn],py[kn],col_shd,0,vx,vy,vx+vw,vy+vh);
   }
   /* Pass 2: 2 px bright neon silhouette outline along all closed edges */
   for(k=0;k<pn;k++){
    int kn=(k+1==pn)?0:(k+1);
    gm_cam_draw_poly_edge(px[k],py[k],px[kn],py[kn],col,1,vx,vy,vx+vw,vy+vh);
   }
   pill_x=((min_x+max_x)>>1)-(pw>>1);
   pill_y=(min_y>=vy+18)?(min_y-16):(min_y+4);
  }else{
   /* Legacy AZD1 box-only mode fallback (only reachable when !seg_mode && poly_n < 3) */
   int x0=vx+((int)b->x0*vw)/1000,y0=vy+((int)b->y0*vh)/1000;
   int x1=vx+((int)b->x1*vw)/1000,y1=vy+((int)b->y1*vh)/1000;
   int bw,bh,arm;
   if(x0<vx+2)x0=vx+2;if(y0<vy+2)y0=vy+2;
   if(x1>vx+vw-3)x1=vx+vw-3;if(y1>vy+vh-3)y1=vy+vh-3;
   bw=x1-x0;bh=y1-y0;
   if(bw<8||bh<8)continue;
   gm_cam_fill_rect(x0-1,y0-1,bw+3,1,col_shd);
   gm_cam_fill_rect(x0-1,y1+1,bw+3,1,col_shd);
   gm_cam_fill_rect(x0-1,y0,1,bh+1,col_shd);
   gm_cam_fill_rect(x1+1,y0,1,bh+1,col_shd);
   gm_cam_fill_rect(x0,y0,bw+1,2,col);
   gm_cam_fill_rect(x0,y1-1,bw+1,2,col);
   gm_cam_fill_rect(x0,y0,2,bh+1,col);
   gm_cam_fill_rect(x1-1,y0,2,bh+1,col);
   arm=(bw<bh?bw:bh)/4;
   if(arm<7)arm=7;if(arm>16)arm=16;
   if(arm*2>bw-2)arm=(bw-2)/2;
   if(arm*2>bh-2)arm=(bh-2)/2;
   if(arm>=4){
    gm_cam_fill_rect(x0,y0,arm,4,col);         gm_cam_fill_rect(x0,y0,4,arm,col);
    gm_cam_fill_rect(x1-arm+1,y0,arm,4,col);   gm_cam_fill_rect(x1-3,y0,4,arm,col);
    gm_cam_fill_rect(x0,y1-3,arm,4,col);       gm_cam_fill_rect(x0,y1-arm+1,4,arm,col);
    gm_cam_fill_rect(x1-arm+1,y1-3,arm,4,col); gm_cam_fill_rect(x1-3,y1-arm+1,4,arm,col);
   }
   pill_x=((x0+x1)>>1)-(pw>>1);
   pill_y=(y0>=vy+18)?(y0-16):(y0+4);
  }
  /* Keep silhouette pill clear of the top-right square inset */
  if(pill_y<GM_CAM_TD_B+6&&pill_x+pw>GM_CAM_TD_X-6){
   pill_x=GM_CAM_TD_X-6-pw;
  }
  gm_cam_draw_dist_pill(pill_x,pill_y,tag,tlen,col,is_threat?col_wht:col,
                        vx+2,vx+vw-2,vy+2,vy+vh-2);
 }
}

/* Zoom geometry for the 184x184 top-right square:
 *  - Zoom 0: Close (55 mm/px -> 10.1 m wide, ~13 ft rear), Azera LOD 1 (46x96)
 *  - Zoom 1: Medium (95 mm/px -> 17.5 m wide, ~29 ft rear), Azera LOD 2 (26x56)
 *  - Zoom 2: Wide (160 mm/px -> 29.4 m wide, ~50 ft rear), Azera LOD 2 scaled 0.6x (16x34) */
static void gm_cam_td_zoom_spec(int zoom,int*mm_px_out,int*spr_lod_out,int*scale_num_out,int*scale_den_out){
 if(zoom==1){
  *mm_px_out=95;*spr_lod_out=2;*scale_num_out=1;*scale_den_out=1;
 }else if(zoom==2){
  *mm_px_out=160;*spr_lod_out=2;*scale_num_out=3;*scale_den_out=5;
 }else{
  *mm_px_out=55;*spr_lod_out=1;*scale_num_out=1;*scale_den_out=1;
 }
}

/* Alpha-blit a sprite (1:1 or scaled) strictly clipped to [cx0,cx1) x [cy0,cy1) */
static void gm_cam_blit_spr_clip(const unsigned short*srgb,const unsigned char*sa,int sw,int sh,
                                 int dst_x0,int dst_y0,int dw,int dh,
                                 int cx0,int cy0,int cx1,int cy1,
                                 unsigned short tint_col,int tint_a){
 int dy,dx;
 if(dw<=0||dh<=0||sw<=0||sh<=0)return;
 for(dy=0;dy<dh;dy++){
  int y=dst_y0+dy;
  int sy;
  if(y<cy0||y>=cy1)continue;
  sy=(dw==sw&&dh==sh)?dy:((dy*sh)/dh);
  for(dx=0;dx<dw;dx++){
   int x=dst_x0+dx;
   int sx;
   unsigned char a;
   if(x<cx0||x>=cx1)continue;
   sx=(dw==sw&&dh==sh)?dx:((dx*sw)/dw);
   a=sa[sy*sw+sx];
   if(!a)continue;
   {unsigned short c=srgb[sy*sw+sx];
    if(tint_a>0&&a>180)c=gm_cam_blend565(c,tint_col,tint_a);
    gm_cam_putpx_a(x,y,c,(int)a);
   }
  }
 }
}

/* Project ALL 2D tracked targets (rear + flanking side cars) cleanly inside the 184x184 top-right square */
static void gm_cam_draw_topdown_dets(int mm_px,int spr_lod,int snum,int sden,int car_h){
 int cx=GM_CAM_TD_CX,cy=GM_CAM_TD_CY;
 int bumper_y=cy+car_h/2;
 int fon=(gm_cam_flash_zone()>0&&gm_cam_flash_phase!=0);
 unsigned short col_person=gm_cam_c565(0,232,255);
 unsigned short col_veh=gm_cam_c565(255,196,24);
 unsigned short col_close=gm_cam_c565(255,48,48);
 int ord[GM_TRK_MAX],n=0,i,j;
 for(i=0;i<GM_TRK_MAX;i++)if(gm_cam_trks[i].active)ord[n++]=i;
 for(i=1;i<n;i++){
  int key=ord[i];j=i-1;
  while(j>=0&&gm_cam_trks[ord[j]].z_mm<gm_cam_trks[key].z_mm){ord[j+1]=ord[j];j--;}
  ord[j+1]=key;
 }
 for(i=0;i<n;i++){
  const GM_WORLD_TRACK*t=&gm_cam_trks[ord[i]];
  int z_mm=t->z_mm,x_mm=t->x_mm,px,py,thr,is_flank,min_y;
  unsigned short col;
  if(z_mm>18000||z_mm<-5000)continue;
  if(t->cls==GM_DET_PERSON){
   const GM_TD_TARGET_SPRITE*ps=&gm_td_person_spr[spr_lod];
   int dw=((int)ps->w*snum)/sden,dh=((int)ps->h*snum)/sden;
   int bw=((int)ps->body_w*snum)/sden;
   int r=bw/2+2,dy,dx,r_out2=r*r,r_in2=(r-2)*(r-2),ring_a;
   if(dw<10)dw=10;if(dh<8)dh=8;if(r<4)r=4;
   is_flank=(x_mm<=-1200||x_mm>=1200);
   min_y=is_flank?GM_CAM_TD_Y:(bumper_y+2);
   px=cx+x_mm/mm_px;
   py=bumper_y+z_mm/mm_px;
   if(px<GM_CAM_TD_X-dw||px>GM_CAM_TD_R+dw||py<min_y-dh||py>GM_CAM_TD_B+dh)continue;
   thr=gm_cam_trk_rear_threat(t);
   col=(thr>=2)?col_close:col_person;
   ring_a=(thr>=1&&fon)?245:175;
   for(dy=-r;dy<=r;dy++){
    int yy=py+dy;
    if(yy<min_y||yy>=GM_CAM_TD_B)continue;
    for(dx=-r;dx<=r;dx++){
     int d2=dx*dx+dy*dy;
     if(d2<=r_out2&&d2>=r_in2){
      int xx=px+dx;
      if(xx>=GM_CAM_TD_X&&xx<GM_CAM_TD_R)gm_cam_putpx_a(xx,yy,col,ring_a);
     }
    }
   }
   gm_cam_blit_spr_clip(ps->rgb,ps->a,(int)ps->w,(int)ps->h,
                        px-dw/2,py-dh/2,dw,dh,
                        GM_CAM_TD_X,min_y,GM_CAM_TD_R,GM_CAM_TD_B,
                        col,(thr>=2)?55:(thr==1)?24:0);
  }else{
   const GM_TD_TARGET_SPRITE*cs=&gm_td_car_spr[spr_lod];
   int dw=((int)cs->w*snum)/sden,dh=((int)cs->h*snum)/sden;
   int bw=((int)cs->body_w*snum)/sden,bh=((int)cs->body_h*snum)/sden;
   int pad_y=(dh-bh)/2;
   int draw_x=x_mm,sx0,sy0,glow_w;
   if(dw<10)dw=10;if(dh<18)dh=18;
   if(x_mm<=-1120){
    draw_x=x_mm-820;
    if(z_mm<450&&draw_x>-1860)draw_x=-1860;
   }else if(x_mm>=1120){
    draw_x=x_mm+820;
    if(z_mm<450&&draw_x<1860)draw_x=1860;
   }
   is_flank=(draw_x<=-1500||draw_x>=1500||!t->in_fov);
   min_y=is_flank?GM_CAM_TD_Y:(bumper_y+2);
   px=cx+draw_x/mm_px;
   py=bumper_y+z_mm/mm_px;
   if(px<GM_CAM_TD_X-dw||px>GM_CAM_TD_R+dw||py>GM_CAM_TD_B+bh||py+bh<GM_CAM_TD_Y)continue;
   if(!is_flank&&py<bumper_y+2)continue;
   thr=is_flank?((x_mm<0)?gm_cam_trk_side_threat(-1):gm_cam_trk_side_threat(1)):gm_cam_trk_rear_threat(t);
   col=(thr>=2)?col_close:col_veh;
   sx0=px-dw/2;
   sy0=py-pad_y;
   glow_w=(bw*68)/100;if(glow_w<6)glow_w=6;
   if(!is_flank){
    gm_cam_fill_rect_a_clip(px-glow_w/2,py-2,glow_w,3,col,(thr>=2&&fon)?220:(thr>=1)?150:90,
                            GM_CAM_TD_X,min_y,GM_CAM_TD_R,GM_CAM_TD_B);
   }
   gm_cam_blit_spr_clip(cs->rgb,cs->a,(int)cs->w,(int)cs->h,
                        sx0,sy0,dw,dh,
                        GM_CAM_TD_X,min_y,GM_CAM_TD_R,GM_CAM_TD_B,
                        col,(thr>=2)?(fon?75:45):(thr==1)?26:0);
  }
 }
}

/* Compute horizontal pixel shift at scanline dy (0=far top y=161, 225=bumper base y=386) */
static int gm_cam_span_dx(int dy,int steer_px){
 int t=225-dy,hy=106+dy;
 if(!steer_px||t<=0)return 0;
 return (int)((long long)steer_px*106*t*t/((long long)hy*50625));
}

/* Sleek OEM dark-asphalt 1 m tactical radar grid rendered into 92x92 half-res cache */
static void gm_cam_draw_tactical_bg92(unsigned short*dst92,int mm_px_full){
 unsigned short g1=gm_cam_c565(34,42,52),g2=gm_cam_c565(48,60,74);
 int mm_cell=mm_px_full*2;
 int grid_mm=(mm_px_full>=130)?2000:1000;
 int step=mm_cell>0?(grid_mm/mm_cell):9;
 int hcx=GM_CAM_TD_HW/2;
 int hcy=(GM_CAM_TD_CY-GM_CAM_TD_Y)/2;
 int x,y,k;
 if(step<5)step=5;
 for(y=0;y<GM_CAM_TD_HH;y++){
  int dy=y-hcy;
  unsigned short*row=dst92+y*GM_CAM_TD_HW;
  for(x=0;x<GM_CAM_TD_HW;x++){
   int dx=x-hcx;
   int d2=dx*dx+dy*dy;
   int shade=30-(d2/320);
   if(shade<14)shade=14;
   row[x]=gm_cam_c565(shade,shade+5,shade+12);
  }
 }
 for(k=-12;k<=12;k++){
  x=hcx+k*step;
  if(x>=0&&x<GM_CAM_TD_HW){unsigned short c=(k==0)?g2:g1;for(y=0;y<GM_CAM_TD_HH;y++)dst92[y*GM_CAM_TD_HW+x]=c;}
 }
 for(k=-12;k<=16;k++){
  y=hcy+k*step;
  if(y>=0&&y<GM_CAM_TD_HH){unsigned short c=(k==0)?g2:g1;unsigned short*row=dst92+y*GM_CAM_TD_HW;for(x=0;x<GM_CAM_TD_HW;x++)row[x]=c;}
 }
}

/* Fast SWAR RGB565 50/50 pixel average */
static inline unsigned short gm_cam_avg565(unsigned short a,unsigned short b){
 return (unsigned short)((((U32)a&(U32)b)+((((U32)a^(U32)b)&0xf7deu)>>1)));
}

/* Smooth bilinear 92x92 -> 184x184 upsample into top-right corner of DIB (<0.3 ms!) */
static void gm_cam_upsample_td_2x(const unsigned short*src92){
 int y,x;
 for(y=0;y<GM_CAM_TD_HH;y++){
  const unsigned short*s0=src92+y*GM_CAM_TD_HW;
  const unsigned short*s1=src92+(y<GM_CAM_TD_HH-1?y+1:GM_CAM_TD_HH-1)*GM_CAM_TD_HW;
  unsigned short*d0=gm_cam_guide_px+(GM_CAM_TD_Y+y*2)*800+GM_CAM_TD_X;
  unsigned short*d1=gm_cam_guide_px+(GM_CAM_TD_Y+y*2+1)*800+GM_CAM_TD_X;
  for(x=0;x<GM_CAM_TD_HW;x++){
   int x1=(x<GM_CAM_TD_HW-1)?(x+1):(GM_CAM_TD_HW-1);
   unsigned short p00=s0[x],p01=s0[x1],p10=s1[x],p11=s1[x1];
   unsigned short h0=gm_cam_avg565(p00,p01);
   unsigned short v0=gm_cam_avg565(p00,p10);
   unsigned short hv=gm_cam_avg565(h0,gm_cam_avg565(p10,p11));
   d0[x*2]=p00;d0[x*2+1]=h0;
   d1[x*2]=v0; d1[x*2+1]=hv;
  }
 }
}

/* Render the sleek 184x184 top-right square top-down inset (strictly clipped, zero IPM sub-camera!) */
static void gm_cam_render_td_square(int steer_px,int gps_ok,int fix,int lat36,int lon36,int hdg){
 int mm_px,spr_lod,snum,sden;
 const GM_AZERA_SPRITE*sp;
 int car_w,car_h,spr_w,spr_h;
 int cx=GM_CAM_TD_CX,cy=GM_CAM_TD_CY;
 int half_car_h,bumper_y,front_y;
 int dlat=lat36-gm_cam_sat_lat,dlon=lon36-gm_cam_sat_lon,dhdg=hdg-gm_cam_sat_hdg;
 int need_sat=0;
 unsigned short yel=gm_cam_c565(255,224,32),shd=gm_cam_c565(14,18,24);
 unsigned short grn=gm_cam_c565(36,228,88),amb=gm_cam_c565(255,196,24),red=gm_cam_c565(245,48,48);
 int side,y;

 gm_cam_td_zoom_spec(gm_cam_zoom,&mm_px,&spr_lod,&snum,&sden);
 sp=&gm_azera_td[spr_lod];
 spr_w=((int)sp->w*snum)/sden;spr_h=((int)sp->h*snum)/sden;
 car_w=((int)sp->car_w*snum)/sden;car_h=((int)sp->car_h*snum)/sden;
 half_car_h=car_h/2;
 bumper_y=cy+half_car_h;
 front_y=cy-half_car_h;

 if(dlat<0)dlat=-dlat;if(dlon<0)dlon=-dlon;
 if(dhdg>180)dhdg-=360;if(dhdg<-180)dhdg+=360;if(dhdg<0)dhdg=-dhdg;
 if(!gm_cam_sat_valid||gm_cam_sat_zoom!=gm_cam_zoom||gm_cam_sat_fix!=fix||gm_cam_td_pending||
    dlat>=8||dlon>=8||dhdg>=2)need_sat=1;
 if(need_sat){
  int sat_ok=0,pend=0;
  /* Zoom 0: razor-sharp dark-asphalt 1 m tactical grid; Zoom 1/2: rotated offline aerial tile */
  if(gm_cam_zoom>0&&gps_ok&&(lat36||lon36)){
   int lat_u=(int)((long long)lat36*10LL/36LL);
   int lon_u=(int)((long long)lon36*10LL/36LL);
   /* Shift aerial center slightly behind car so car sits cleanly at cy = GM_CAM_TD_Y + 66 */
   int shift_mm=((GM_CAM_TD_Y+GM_CAM_TD_H/2)-GM_CAM_TD_CY)*mm_px;
   int ch=gm_cam_cosq_mdeg(hdg*1000),sh=gm_cam_sinq_mdeg(hdg*1000);
   int dlat_u=-(int)(((long long)shift_mm*ch)/(111LL*16384LL));
   int dlon_u=-(int)(((long long)shift_mm*sh)/(90LL*16384LL));
   sat_ok=gm_aerial_sample_topdown(gm_cam_sat_bg,GM_CAM_TD_HW,GM_CAM_TD_HW,GM_CAM_TD_HH,
                                   lat_u+dlat_u,lon_u+dlon_u,hdg,mm_px*2,&pend);
  }
  if(!sat_ok)gm_cam_draw_tactical_bg92(gm_cam_sat_bg,mm_px);
  gm_cam_td_sat_ok=sat_ok;gm_cam_td_pending=pend;
  gm_cam_sat_valid=1;gm_cam_sat_zoom=gm_cam_zoom;gm_cam_sat_fix=fix;
  gm_cam_sat_lat=lat36;gm_cam_sat_lon=lon36;gm_cam_sat_hdg=hdg;
 }

 /* 1. Upsample cached 92x92 background -> 184x184 top-right square */
 gm_cam_upsample_td_2x(gm_cam_sat_bg);

 /* 2. Curved predicted rear trajectory scaled & clipped to the 184x184 square */
 {int max_d=3800/mm_px,d;
  int track_hw=930/mm_px;
  int fzone=gm_cam_flash_zone(),fon=(fzone>0&&gm_cam_flash_phase!=0);
  unsigned short red_hi=gm_cam_c565(255,112,112),red_dim=gm_cam_c565(135,24,24);
  unsigned short amb_hi=gm_cam_c565(255,248,140),amb_dim=gm_cam_c565(135,100,14);
  if(track_hw<4)track_hw=4;
  if(bumper_y+max_d>GM_CAM_TD_B-3)max_d=(GM_CAM_TD_B-3)-bumper_y;
  if(max_d>8){
   int m1=550/mm_px,m2=1220/mm_px;
   for(d=3;d<max_d;d++){
    int yy=bumper_y+d;
    int dist_mm=d*mm_px;
    int swing=(int)((long long)steer_px*d*d/((long long)max_d*max_d*3));
    int lx=cx-track_hw+swing,rx=cx+track_hw+swing;
    int band=(dist_mm<=550)?2:(dist_mm<=1220)?1:0;
    int is_flash_band=(fzone>0&&band==fzone);
    unsigned short col=(band==2)?red:(band==1)?amb:grn;
    unsigned short rcol=is_flash_band?(fon?((band==2)?red_hi:amb_hi):((band==2)?red_dim:amb_dim)):col;
    int fill_a=(steer_px<-8||steer_px>8)?28:0;
    if(is_flash_band)fill_a=fon?((band==2)?140:110):14;
    if(fill_a>0){
     gm_cam_fill_rect_a_clip(lx+2,yy,(rx-2)-(lx+2),1,col,fill_a,
                             GM_CAM_TD_X,GM_CAM_TD_Y,GM_CAM_TD_R,GM_CAM_TD_B);
    }
    gm_cam_putpx_a_clip(lx-1,yy,shd,140,GM_CAM_TD_X,GM_CAM_TD_Y,GM_CAM_TD_R,GM_CAM_TD_B);
    gm_cam_putpx_a_clip(lx,yy,rcol,235,GM_CAM_TD_X,GM_CAM_TD_Y,GM_CAM_TD_R,GM_CAM_TD_B);
    gm_cam_putpx_a_clip(lx+1,yy,rcol,235,GM_CAM_TD_X,GM_CAM_TD_Y,GM_CAM_TD_R,GM_CAM_TD_B);
    gm_cam_putpx_a_clip(rx-1,yy,rcol,235,GM_CAM_TD_X,GM_CAM_TD_Y,GM_CAM_TD_R,GM_CAM_TD_B);
    gm_cam_putpx_a_clip(rx,yy,rcol,235,GM_CAM_TD_X,GM_CAM_TD_Y,GM_CAM_TD_R,GM_CAM_TD_B);
    gm_cam_putpx_a_clip(rx+1,yy,shd,140,GM_CAM_TD_X,GM_CAM_TD_Y,GM_CAM_TD_R,GM_CAM_TD_B);
    if(d==m1||d==m2){
     int tick_w=(is_flash_band&&fon)?(track_hw*2-4):(track_hw/3);
     if(tick_w<3)tick_w=3;
     if(is_flash_band&&fon){
      gm_cam_fill_rect_a_clip(lx+2,yy,(rx-2)-(lx+2),2,rcol,255,
                              GM_CAM_TD_X,GM_CAM_TD_Y,GM_CAM_TD_R,GM_CAM_TD_B);
     }else{
      gm_cam_fill_rect_a_clip(lx+2,yy,tick_w,2,rcol,210,GM_CAM_TD_X,GM_CAM_TD_Y,GM_CAM_TD_R,GM_CAM_TD_B);
      gm_cam_fill_rect_a_clip(rx-2-tick_w,yy,tick_w,2,rcol,210,GM_CAM_TD_X,GM_CAM_TD_Y,GM_CAM_TD_R,GM_CAM_TD_B);
     }
    }
   }
  }
 }

 /* 3. Yellow dashed mirror-clearance rails (+/- 1.14 m) scaled & clipped to square */
 {int rail_dx=1140/mm_px;
  int rail_top=front_y-(1400/mm_px);
  int rail_bot=bumper_y+(3800/mm_px);
  int dash_len=mm_px<70?8:mm_px<120?6:4;
  int gap_len=mm_px<70?6:mm_px<120?5:4;
  int period=dash_len+gap_len;
  if(rail_dx<car_w/2+2)rail_dx=car_w/2+2;
  if(rail_top<GM_CAM_TD_Y+4)rail_top=GM_CAM_TD_Y+4;
  if(rail_bot>GM_CAM_TD_B-4)rail_bot=GM_CAM_TD_B-4;
  for(side=-1;side<=1;side+=2){
   int rx=cx+side*rail_dx;
   if(rx<GM_CAM_TD_X+2||rx>GM_CAM_TD_R-3)continue;
   for(y=rail_top;y<rail_bot;y++){
    if(((y-rail_top)%period)<dash_len){
     gm_cam_putpx_a_clip(rx-1,y,shd,150,GM_CAM_TD_X,GM_CAM_TD_Y,GM_CAM_TD_R,GM_CAM_TD_B);
     gm_cam_putpx_clip(rx,y,yel,GM_CAM_TD_X,GM_CAM_TD_Y,GM_CAM_TD_R,GM_CAM_TD_B);
     gm_cam_putpx_clip(rx+1,y,yel,GM_CAM_TD_X,GM_CAM_TD_Y,GM_CAM_TD_R,GM_CAM_TD_B);
     gm_cam_putpx_a_clip(rx+2,y,shd,150,GM_CAM_TD_X,GM_CAM_TD_Y,GM_CAM_TD_R,GM_CAM_TD_B);
    }
   }
  }
 }

 /* 4. Flanking side-clearance proximity strips beside Azera doors */
 for(side=-1;side<=1;side+=2){
  int st=gm_cam_trk_side_threat(side);
  if(st>0){
   unsigned short sc=(st>=2)?red:amb;
   int sx=cx+side*(car_w/2+4);
   int sy=cy-car_h/3;
   int sh=(car_h*2)/3;
   gm_cam_fill_rect_a_clip(sx-1,sy,3,sh,sc,(st>=2)?210:155,
                           GM_CAM_TD_X,GM_CAM_TD_Y,GM_CAM_TD_R,GM_CAM_TD_B);
  }
 }

 /* 5. Tracked person/vehicle top-down sprites scaled & clipped to square */
 if(gm_cam_trk_any_active())gm_cam_draw_topdown_dets(mm_px,spr_lod,snum,sden,car_h);

 /* 6. Top-down 2013 Hyundai Azera (HG) sprite centered at (cx, cy) */
 gm_cam_blit_spr_clip(sp->rgb,sp->a,(int)sp->w,(int)sp->h,
                      cx-spr_w/2,cy-spr_h/2,spr_w,spr_h,
                      GM_CAM_TD_X,GM_CAM_TD_Y,GM_CAM_TD_R,GM_CAM_TD_B,0,0);

 /* 7. Crisp rear bumper indicator bar */
 {int bw=(car_w*50)/100;
  int dthr=gm_cam_det_max_threat();
  int fz=gm_cam_flash_zone(),fon=(fz>0&&gm_cam_flash_phase!=0);
  unsigned short bc=(dthr>=2)?(fon?gm_cam_c565(255,150,150):red):
                    (dthr==1||steer_px>95||steer_px<-95)?(fon?gm_cam_c565(255,248,150):amb):grn;
  if(bw<8)bw=8;
  gm_cam_fill_rect_a_clip(cx-bw/2-1,bumper_y,bw+2,fon?5:4,shd,185,
                          GM_CAM_TD_X,GM_CAM_TD_Y,GM_CAM_TD_R,GM_CAM_TD_B);
  gm_cam_fill_rect_a_clip(cx-bw/2,bumper_y+1,bw,fon?3:2,bc,255,
                          GM_CAM_TD_X,GM_CAM_TD_Y,GM_CAM_TD_R,GM_CAM_TD_B);
 }

 /* 8. Sleek 2 px dark outer border + 1 px slate bezel + crisp corner frame around 184x184 square */
 {unsigned short b_dk=gm_cam_c565(12,16,22);
  unsigned short b_in=gm_cam_c565(70,84,102);
  unsigned short b_cr=gm_cam_c565(150,175,205);
  /* 2 px dark outer border */
  gm_cam_fill_rect(GM_CAM_TD_X-2,GM_CAM_TD_Y-2,GM_CAM_TD_W+4,2,b_dk);
  gm_cam_fill_rect(GM_CAM_TD_X-2,GM_CAM_TD_B,GM_CAM_TD_W+4,2,b_dk);
  gm_cam_fill_rect(GM_CAM_TD_X-2,GM_CAM_TD_Y,2,GM_CAM_TD_H,b_dk);
  gm_cam_fill_rect(GM_CAM_TD_R,GM_CAM_TD_Y,2,GM_CAM_TD_H,b_dk);
  /* 1 px inner frame */
  gm_cam_fill_rect(GM_CAM_TD_X,GM_CAM_TD_Y,GM_CAM_TD_W,1,b_in);
  gm_cam_fill_rect(GM_CAM_TD_X,GM_CAM_TD_B-1,GM_CAM_TD_W,1,b_in);
  gm_cam_fill_rect(GM_CAM_TD_X,GM_CAM_TD_Y,1,GM_CAM_TD_H,b_in);
  gm_cam_fill_rect(GM_CAM_TD_R-1,GM_CAM_TD_Y,1,GM_CAM_TD_H,b_in);
  /* Subtle 10 px corner accent ticks */
  gm_cam_fill_rect(GM_CAM_TD_X,GM_CAM_TD_Y,10,2,b_cr);        gm_cam_fill_rect(GM_CAM_TD_X,GM_CAM_TD_Y,2,10,b_cr);
  gm_cam_fill_rect(GM_CAM_TD_R-10,GM_CAM_TD_Y,10,2,b_cr);     gm_cam_fill_rect(GM_CAM_TD_R-2,GM_CAM_TD_Y,2,10,b_cr);
  gm_cam_fill_rect(GM_CAM_TD_X,GM_CAM_TD_B-2,10,2,b_cr);      gm_cam_fill_rect(GM_CAM_TD_X,GM_CAM_TD_B-10,2,10,b_cr);
  gm_cam_fill_rect(GM_CAM_TD_R-10,GM_CAM_TD_B-2,10,2,b_cr);   gm_cam_fill_rect(GM_CAM_TD_R-2,GM_CAM_TD_B-10,2,10,b_cr);
 }
}

/* Render fullscreen 800x480 camera overlay (colorkey + guides + contours + bottom HUD + top-right square) */
static void gm_cam_render_full_dib(int steer_px,int gps_ok,int fix,int lat36,int lon36,int hdg){
 static const unsigned short pal565[3]={0xf800u,0xffc0u,0x07c0u};
 unsigned short ctr_dk=gm_cam_c565(20,24,30),ctr_lt=gm_cam_c565(235,240,245);
 int i,fzone=gm_cam_flash_zone(),fon=(fzone>0&&gm_cam_flash_phase!=0);
 unsigned short red_hi=gm_cam_c565(255,120,120),red_core=gm_cam_c565(255,235,235),red_dim=gm_cam_c565(130,22,22);
 unsigned short yel_hi=gm_cam_c565(255,250,170),yel_dim=gm_cam_c565(130,96,12);

 /* 1. Fast 32-bit colorkey clear of entire 800x480 framebuffer */
 {U32*p32=(U32*)gm_cam_guide_px;
  for(i=0;i<(800*480)/2;i++)p32[i]=0xf818f818u;
 }

 /* 2. Curved factory parking guide spans + red/yellow flashing hazard bands */
 for(i=0;i<GM_REAR_GUIDE_SPANS;i++){
  const GM_REAR_SPAN*s=&gm_rear_guide_spans[i];
  int y=GM_REAR_GUIDE_Y0+(int)s->dy,dx=gm_cam_span_dx((int)s->dy,steer_px);
  int x0=(int)s->x+dx,x1=x0+(int)s->w,x;
  int is_f=((fzone==2&&s->color==0)||(fzone==1&&s->color==1));
  unsigned short c=pal565[s->color],*row;
  if(is_f&&fon){x0-=2;x1+=2;}
  if(x0<0)x0=0;if(x1>800)x1=800;
  if(y<0||y>=480||x1<=x0)continue;
  row=gm_cam_guide_px+y*800;
  if(is_f){
   if(fon){
    unsigned short halo=(s->color==0)?red_hi:yel_hi;
    unsigned short core=(s->color==0)?red_core:yel_hi;
    if(y>0){unsigned short*ru=gm_cam_guide_px+(y-1)*800;for(x=x0;x<x1;x++)ru[x]=halo;}
    if(y<479){unsigned short*rd=gm_cam_guide_px+(y+1)*800;for(x=x0;x<x1;x++)rd[x]=halo;}
    for(x=x0;x<x1;x++)row[x]=(x>x0+1&&x<x1-2)?core:halo;
   }else{
    c=(s->color==0)?red_dim:yel_dim;
    for(x=x0;x<x1;x++)row[x]=c;
   }
  }else{
   for(x=x0;x<x1;x++)row[x]=c;
  }
 }

 /* 3. Curved dashed centerline across fullscreen camera */
 {int sy;
  for(sy=GM_REAR_GUIDE_Y0+8;sy<=GM_REAR_GUIDE_Y0+220;sy++){
   if(((sy-GM_REAR_GUIDE_Y0)%22)<12){
    int dy=sy-GM_REAR_GUIDE_Y0;
    int cx=400+gm_cam_span_dx(dy<0?0:dy>225?225:dy,steer_px);
    if(cx>=2&&cx<798){
     gm_cam_guide_px[sy*800+cx-1]=ctr_dk;
     gm_cam_guide_px[sy*800+cx]=ctr_lt;
     gm_cam_guide_px[sy*800+cx+1]=ctr_dk;
    }
   }
  }
 }

 /* 4. Traced silhouette contours (or box fallback) + top-center distance pills */
 if(gm_cam_trk_any_active())gm_cam_draw_det_boxes(0,0,800,480);

 /* 5. Clean compact bottom-center closest rear distance HUD pill (within 15 ft) */
 {int close_cm=gm_cam_closest_rear_cm();
  if(close_cm>0&&close_cm<=460){
   char dtxt[12];
   int dlen=gm_cam_fmt_ft(dtxt,close_cm);
   unsigned short col_red=gm_cam_c565(255,48,48);
   unsigned short col_amb=gm_cam_c565(255,196,24);
   unsigned short col_cyn=gm_cam_c565(0,232,255);
   unsigned short col_wht=gm_cam_c565(248,250,252);
   unsigned short dc=(close_cm<=56)?((fon&&fzone>=2)?col_wht:col_red):(close_cm<=122)?col_amb:col_cyn;
   unsigned short tc=(close_cm<=56)?col_wht:dc;
   gm_cam_draw_hud_pill_2x(400,444,dtxt,dlen,dc,tc);
  }
 }

 /* 6. Small 184x184 square top-down view in top-right corner (drawn last so it masks cleanly!) */
 gm_cam_render_td_square(steer_px,gps_ok,fix,lat36,lon36,hdg);
}

/* Entry point kept compatible with host tests */
static void gm_cam_render_dib(int steer_px){
 int fix=0,lat36=0,lon36=0,hdg10=0;
 int gps_ok=gm_gps_cam_pose(&fix,&lat36,&lon36,&hdg10);
 int hdg=(hdg10+5)/10;
 gm_cam_render_full_dib(steer_px,gps_ok,fix,lat36,lon36,hdg);
 gm_cam_drawn_init=1;gm_cam_drawn_steer=steer_px;
 gm_cam_drawn_zoom=gm_cam_zoom;gm_cam_drawn_lat=lat36;gm_cam_drawn_lon=lon36;
 gm_cam_drawn_hdg=hdg;gm_cam_drawn_fix=fix;
}

static int gm_cam_prepare_dib(H dc){
 int fix=0,lat36=0,lon36=0,hdg10=0,hdg;
 int gps_ok=gm_gps_cam_pose(&fix,&lat36,&lon36,&hdg10);
 hdg=(hdg10+5)/10;
 if(!gm_cam_guide.dc){
  U32 info[13]={40,800,(U32)(0-480),1u|(16u<<16),3,800*480*2,0,0,0,0,0xf800u,0x07e0u,0x001fu};
  void*bits=0;int i;
  gm_cam_guide.dc=CreateCompatibleDC(dc);if(!gm_cam_guide.dc)return 0;
  gm_cam_guide.bm=CreateDIBSection(dc,info,0,&bits,0,0);
  if(!gm_cam_guide.bm||!bits){DeleteDC(gm_cam_guide.dc);gm_cam_guide.dc=0;return 0;}
  gm_cam_guide.old=SelectObject(gm_cam_guide.dc,gm_cam_guide.bm);
  gm_cam_guide_px=(unsigned short*)bits;
  for(i=0;i<800*480;i++)gm_cam_guide_px[i]=0xf818u;
  gm_cam_drawn_steer=0x7fffffff;gm_cam_drawn_init=0;
 }
 {int det_dirty=(gm_cam_drawn_det_seq!=gm_cam_det_seq||gm_cam_drawn_trk_gen!=gm_cam_trk_gen);
  int fstate=(gm_cam_flash_zone()<<1)|(gm_cam_flash_phase&1);
  int flash_dirty=(gm_cam_drawn_flash!=fstate);
  int cam_dirty=(!gm_cam_drawn_init||gm_cam_drawn_steer!=gm_cam_steer_px||det_dirty||flash_dirty);
  int td_dirty=(gm_cam_drawn_zoom!=gm_cam_zoom||gm_cam_drawn_fix!=fix||gm_cam_drawn_hdg!=hdg||
                gm_cam_drawn_lat!=lat36||gm_cam_drawn_lon!=lon36||gm_cam_td_pending);
  if(cam_dirty){
   gm_cam_render_full_dib(gm_cam_steer_px,gps_ok,fix,lat36,lon36,hdg);
   gm_cam_drawn_init=1;gm_cam_drawn_steer=gm_cam_steer_px;
   gm_cam_drawn_zoom=gm_cam_zoom;gm_cam_drawn_lat=lat36;gm_cam_drawn_lon=lon36;
   gm_cam_drawn_hdg=hdg;gm_cam_drawn_fix=fix;
   gm_cam_drawn_det_seq=gm_cam_det_seq;gm_cam_drawn_trk_gen=gm_cam_trk_gen;
   gm_cam_drawn_flash=fstate;
  }else if(td_dirty){
   gm_cam_render_td_square(gm_cam_steer_px,gps_ok,fix,lat36,lon36,hdg);
   gm_cam_drawn_zoom=gm_cam_zoom;gm_cam_drawn_lat=lat36;gm_cam_drawn_lon=lon36;
   gm_cam_drawn_hdg=hdg;gm_cam_drawn_fix=fix;
  }
 }
 return 1;
}

static void gm_cam_draw_guides_fallback(H dc,int steer_px){int i;U32 pal[3];
 pal[0]=rgb(255,0,0);pal[1]=rgb(255,248,0);pal[2]=rgb(0,248,0);
 shape(dc,0,0,0,800,480,0,rgb(255,0,198),rgb(255,0,198),1);
 for(i=0;i<GM_REAR_GUIDE_SPANS;i++){const GM_REAR_SPAN*s=&gm_rear_guide_spans[i];
  int x0=(int)s->x+gm_cam_span_dx((int)s->dy,steer_px),x1=x0+(int)s->w;
  if(x0<0)x0=0;if(x1>800)x1=800;
  if(x1>x0)shape(dc,0,x0,GM_REAR_GUIDE_Y0+s->dy,x1-x0,1,0,pal[s->color],pal[s->color],1);}}

static int gm_cam_enabled(void){static int known=-1;W p[280];
 if(known<0){known=!(gm_boot_sibling(p,L("camera-disable.txt"))&&GetFileAttributesW(p)!=0xffffffffu)&&gm_boot_sibling(p,L("AzeraCamera.exe"))&&GetFileAttributesW(p)!=0xffffffffu;
  logline(known?L("Camera: on (AzeraCamera.exe, own process)."):L("Camera: off (camera-disable.txt or no AzeraCamera.exe)."));}
 return known;}

/* Proximity parking-sensor beeper: chirps over the car's prompt-audio route when a
 * rear person/vehicle or tracked flanking car is close while reversing. */
static void gm_cam_beep_step(U32 now){
 int lvl=gm_cam_det_max_threat();
 int sl=gm_cam_trk_side_threat(-1),sr=gm_cam_trk_side_threat(1);
 if(sl>lvl)lvl=sl;
 if(sr>lvl)lvl=sr;
 if(!lvl){gm_cam_beep_at=0;return;}
 {U32 gap=(lvl>=2)?320u:700u;
  if(!gm_cam_beep_at||(U32)(now-gm_cam_beep_at)>=gap){
   gm_cam_beep_at=now|1u;
#ifdef GM_SFX_HAS_PARK_BEEP
   gm_ui_sound(lvl>=2?GM_SFX_PARK_CLOSE:GM_SFX_PARK_WARN);
#endif
  }
 }
}

/* Fullscreen colorkey + traced silhouette contours + top-right 184x184 tactical square + beeper */
static void gm_cam_poll(U32 now){int want;
 gm_cam_now=now?now:1u;
 if(!gm_cam_enabled()||!gm_media_mode||!gm_um_ready(&gm_um))return;
 if(!gm_camc){H m=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(GM_CAMERA),GM_CAMERA_NAME);if(m)gm_camc=(GM_CAMERA*)MapViewOfFile(m,2,0,0,sizeof(GM_CAMERA));if(!gm_camc)return;}
 gm_camc->owner=(U32)app;gm_camc->viewer=now|1u;
 gm_camc->pitch_bias_mrad=gm_cam_pitch_bias_mrad;
 want=gm_um.reverse_valid&&gm_um.reverse;gm_camc->want=(U32)want;
 /* Always keep LibVideo.dll overlay fullscreen 800x480 */
 gm_cam_want_split=0;
 gm_camc->want_split=0u;
 gm_camc->split_x=0u;gm_camc->split_y=0u;
 gm_camc->split_w=800u;gm_camc->split_h=480u;
 /* (re)start: once at link-up; if AzeraCamera.exe exits unexpectedly, retry after 3 s (up to 6 starts) */
 if((!gm_camc->alive||(int)(now-gm_camc->alive)>3000)&&gm_cam_starts<6&&(!gm_cam_started_at||now-gm_cam_started_at>=3000u)){W p[280];U32 pi[4]={0,0,0,0};
  gm_cam_started_at=now|1u;gm_cam_starts++;gm_camc->quit=0;gm_camc->alive=now|1u;
  if(gm_boot_sibling(p,L("AzeraCamera.exe"))&&CreateProcessW(p,0,0,0,0,0,0,0,0,pi)){CloseHandle((H)pi[0]);CloseHandle((H)pi[1]);logline(L("Camera: AzeraCamera.exe started."));}
  else logline(L("Camera: AzeraCamera.exe could not be started."));}
 if((int)gm_camc->state!=gm_cam_logged_state){gm_cam_logged_state=(int)gm_camc->state;
  logline(gm_camc->state==GM_CAM_LOADING?L("Camera: loading LibVideo.dll (camera process)."):gm_camc->state==GM_CAM_READY?L("Camera: ready."):
   gm_camc->state==GM_CAM_SHOWING?L("Camera: reverse - rear view shown."):gm_camc->state==GM_CAM_FAILED?L("Camera: LibVideo.dll unavailable (see AzeraCamera.log)."):L("Camera: idle."));}
 {int s=want&&gm_camc->state==GM_CAM_SHOWING;
  if(s!=gm_cam_showing_view){gm_cam_showing_view=s;gm_cam.showing=s;gm_cam_press_zoom=0;gm_cam_beep_at=0;
   gm_cam_det_count=0;gm_cam_det_seq=0;gm_cam_drawn_det_seq=0;gm_cam_det_is_seg=0;
   gm_cam_odo_reset();
   gm_cam_trk_reset();gm_cam_drawn_trk_gen=gm_cam_trk_gen;
   gm_cam_flash_phase=0;gm_cam_flash_at=0;gm_cam_drawn_flash=-1;
   if(s){gm_cam_steer_fp=gm_cam_steer_px=0;gm_cam_drawn_init=0;gm_cam_sat_valid=0;gm_gps_cam_steer_reset();}
   if(app)InvalidateRect(app,0,0);}
  else if(s&&app){
   int need_cam=0,need_td=0,fix=0,lat36=0,lon36=0,hdg10=0,hdg;
   int tgt=gm_gps_cam_steer_target()*16,diff=tgt-gm_cam_steer_fp,step,px,fz;
   int d_mm=0,dyaw=0,spd=0;
   if(diff){step=diff/5;if(!step)step=diff>0?1:-1;gm_cam_steer_fp+=step;}
   px=(gm_cam_steer_fp+(gm_cam_steer_fp>=0?8:-8))/16;
   gm_gps_cam_pose(&fix,&lat36,&lon36,&hdg10);hdg=(hdg10+5)/10;
   gm_gps_cam_consume_motion(&d_mm,&dyaw,&spd);
   /* Advect tracks + push DrFish odometry ring buffer BEFORE CNN fusion so lag compensation aligns exactly at `now` */
   if(gm_cam_trk_advect(d_mm,dyaw,now)){need_cam=1;}
   if(gm_cam_det_step(gm_camc)){need_cam=1;}
   gm_cam_beep_step(now);
   /* Distance-zone bumper-line flash timer: 320 ms in Yellow (<=4 ft), 150 ms in Red (<=1.8 ft) */
   fz=gm_cam_flash_zone();
   if(fz>0){
    U32 fgap=(fz>=2)?150u:320u;
    if(!gm_cam_flash_at||(U32)(now-gm_cam_flash_at)>=fgap){
     gm_cam_flash_at=now|1u;
     gm_cam_flash_phase^=1;
     need_cam=1;
    }
   }else if(gm_cam_flash_phase){
    gm_cam_flash_phase=0;gm_cam_flash_at=0;
    need_cam=1;
   }
   {int dlat=lat36-gm_cam_sat_lat,dlon=lon36-gm_cam_sat_lon,dhdg=hdg-gm_cam_sat_hdg;
    if(dlat<0)dlat=-dlat;if(dlon<0)dlon=-dlon;
    if(dhdg>180)dhdg-=360;if(dhdg<-180)dhdg+=360;if(dhdg<0)dhdg=-dhdg;
    if(gm_cam_zoom!=gm_cam_drawn_zoom||fix!=gm_cam_drawn_fix||gm_cam_td_pending||dlat>=8||dlon>=8||dhdg>=2)need_td=1;
   }
   if(px!=gm_cam_steer_px){gm_cam_steer_px=px;need_cam=1;}
   if(!gm_cam_drawn_init){
    gm_cam_anim_at=now|1u;gm_cam_td_at=now|1u;InvalidateRect(app,0,0);
   }else if(need_cam&&(!gm_cam_anim_at||(U32)(now-gm_cam_anim_at)>=45u)){
    gm_cam_anim_at=now|1u;gm_cam_td_at=now|1u;InvalidateRect(app,0,0);
   }else if(need_td&&(!gm_cam_td_at||(U32)(now-gm_cam_td_at)>=90u)){
    RECT rr={GM_CAM_TD_X-2,GM_CAM_TD_Y-2,GM_CAM_TD_R+2,GM_CAM_TD_B+2};
    gm_cam_td_at=now|1u;InvalidateRect(app,&rr,0);
   }
  }
 }
}
#ifdef AZERA_STANDALONE
static int gm_media_reverse_clear(void){if(!gm_media_mode)return -1;return !(gm_um.reverse_valid&&gm_um.reverse);}
#endif
static void gm_cam_close(void){if(gm_camc){gm_camc->want=0;gm_camc->quit=1;}}

/* Called first in the app window procedure: while the camera is up, paint the
 * fullscreen 800x480 camera HUD + top-right 184x184 square, allow tapping the
 * top-right square to cycle zoom, and swallow all other touches/keys. */
static int gm_cam_intercept(H h,U32 m,U32 l){
 if(!gm_cam.showing)return 0;
 if(m==0xf){unsigned char ps[64] __attribute__((aligned(8)))={0};H dc=BeginPaint(h,ps);
  if(dc){if(gm_cam_prepare_dib(dc)){
    const int*rc=(const int*)(ps+8);
    int bx=rc[0],by=rc[1],bw=rc[2]-rc[0],bh=rc[3]-rc[1];
    if(bw<=0||bh<=0||bx<0||by<0||bx+bw>800||by+bh>480){bx=0;by=0;bw=800;bh=480;}
    BitBlt(dc,bx,by,bw,bh,gm_cam_guide.dc,bx,by,0x00cc0020);
   }else gm_cam_draw_guides_fallback(dc,gm_cam_steer_px);
   EndPaint(h,ps);}return 1;}
 if(m==0x201){
  int x=(short)(l&65535),y=(short)((l>>16)&65535);
  gm_cam_press_zoom=(x>=GM_CAM_TD_X-8&&x<800&&y>=0&&y<=GM_CAM_TD_B+8);
  return 1;
 }
 if(m==0x202){
  int x=(short)(l&65535),y=(short)((l>>16)&65535);
  if(gm_cam_press_zoom&&x>=GM_CAM_TD_X-8&&x<800&&y>=0&&y<=GM_CAM_TD_B+8){
   RECT rr={GM_CAM_TD_X-2,GM_CAM_TD_Y-2,GM_CAM_TD_R+2,GM_CAM_TD_B+2};
   gm_cam_zoom=(gm_cam_zoom+1)%3;
   gm_cam_drawn_zoom=-1;
   InvalidateRect(h,&rr,0);
  }
  gm_cam_press_zoom=0;
  return 1;
 }
 if(m==0x200||m==0x100||m==0x101)return 1;
 return 0;}
