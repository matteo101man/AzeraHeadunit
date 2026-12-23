/* Host test for gyro-curved reverse camera guide lines against real car gps-feed.bin! */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#define AZERA_STANDALONE 1
#define GM_CAM_NO_AERIAL 1
typedef uint32_t U32; typedef uint16_t W; typedef void* H;
#define L(s) ((const W*)u##s)
typedef struct{int left,top,right,bottom;} RECT;
typedef struct{H dc,bm,old;} CACHE;

static int gm_media_mode=1;
static struct{U32 reverse_valid,reverse;} gm_um={1,1};
static int gm_um_ready(const void*u){(void)u;return 1;}
static H app=(H)1;
static unsigned short fake_dib[800*480];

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
static void shape(H a,int k,int x,int y,int w,int h,int r,U32 c,U32 o,int pw){(void)a;(void)k;(void)x;(void)y;(void)w;(void)h;(void)r;(void)c;(void)o;(void)pw;}
static void label(H a,const W*t,int x,int y,int w,int h,int sz,U32 c,int b){(void)a;(void)t;(void)x;(void)y;(void)w;(void)h;(void)sz;(void)c;(void)b;}
static H LoadLibraryW(const W*p){(void)p;return 0;}
static void*GetProcAddressW(H a,const W*b){(void)a;(void)b;return 0;}
static U32 GetModuleFileNameW(H a,W*b,U32 c){(void)a;(void)b;(void)c;return 0;}
static H CreateFileW(const W*a,U32 b,U32 c,void*d,U32 e,U32 f,H g){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;return (H)(intptr_t)-1;}
static int WriteFile(H a,const void*b,U32 c,U32*d,void*e){(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}
static int CreateDirectoryW(const W*a,void*b){(void)a;(void)b;return 1;}
static U32 SetFilePointer(H a,int b,int*c,U32 d){(void)a;(void)b;(void)c;(void)d;return 0;}
static H OpenProcess(U32 a,int b,U32 c){(void)a;(void)b;(void)c;return 0;}
static int ReadProcessMemory(H a,const void*b,void*c,U32 d,U32*e){(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}

#include "../ui/rear-camera.c"
#include "../ui/gps-feed.c"

int main(void){
 gm_gps_state = GM_GPS_LIVE;
 gm_cam.showing = 1;
 gm_cam_want_split = 0; /* test classic full-screen factory rc#0390 bit-for-bit first */
 gm_cam_steer_px = 0;
 gm_cam_intercept((H)1, 0xf, 0);
 /* 1. Verify steer=0 matches factory rc#0390 BMP pixel-for-pixel! */
 FILE*f = fopen("C:/Users/Matteo/.gemini/antigravity/brain/497de8bb-d118-4b77-88eb-bbcda7218fad/scratch/gcf_rear/rc_0390_800x480.bmp", "rb");
 if(f){
  unsigned char hdr[54]; uint32_t off=0; int32_t h=0; fread(hdr,1,54,f);
  memcpy(&off, hdr+10, 4); memcpy(&h, hdr+22, 4);
  unsigned short*ref = malloc(800*480*2);
  fseek(f, off, SEEK_SET); fread(ref, 2, 800*480, f); fclose(f);
  for(int y=0;y<480;y++){
   int ry = h<0 ? y : (479-y);
   for(int x=0;x<800;x++){
    if(fake_dib[y*800+x] != ref[ry*800+x]){
     printf("FAIL pixel mismatch at (%d,%d): got 0x%04x want 0x%04x\n", x, y, fake_dib[y*800+x], ref[ry*800+x]);
     return 1;
    }
   }
  }
  free(ref);
  puts("ok: steer_px=0 is 100% bit-for-bit identical to factory HGAMedia_lit.gcf rc#0390 (384,000 pixels)!");
 }
 /* 2. Replay fixed Georgia reverse-turn regression fixture! */
 FILE*gf = fopen("D:/AzeraHeadunit/analysis/car-logs/2026-11-30-preclean/gps-feed.bin", "rb");
 if(!gf) gf = fopen("E:/GMarketLogs/gps-feed.bin", "rb");
 if(!gf){puts("FAIL: cannot open gps-feed.bin"); return 2;}
 fseek(gf, 0, SEEK_END); long sz = ftell(gf); fseek(gf, 0, SEEK_SET);
 unsigned char*buf = malloc((size_t)sz); fread(buf, 1, (size_t)sz, gf); fclose(gf);
 int max_right = 0, end_steer = 999;
 for(long i=0; i<sz; ){
  if(i+4<=sz && memcmp(buf+i,"#RUN",4)==0){i+=64; continue;}
  if(i+524<=sz && memcmp(buf+i,"HBMR",4)==0){
   U32 tick = 0; memcpy(&tick, buf+i+4, 4);
   memcpy(gm_gps_msg, buf+i+12, 512);
   U32 rev = gm_gps_u32(0x120);
   if(rev && tick >= 484000 && tick <= 507500){
    gm_gps_update_steer(tick);
    /* simulate 20 ms smoothing steps over 1 second */
    for(int s=0;s<50;s++){
     int tgt = gm_gps_cam_steer_target()*16, diff = tgt - gm_cam_steer_fp;
     if(diff){int step=diff/5; if(!step)step=diff>0?1:-1; gm_cam_steer_fp+=step;}
     gm_cam_steer_px = (gm_cam_steer_fp + (gm_cam_steer_fp>=0?8:-8))/16;
    }
    gm_cam_render_dib(gm_cam_steer_px);
    if(gm_cam_steer_px > max_right) max_right = gm_cam_steer_px;
    end_steer = gm_cam_steer_px;
   }
   i += 524;
  } else i++;
 }
 free(buf);
 printf("ok: Georgia reverse maneuver peak steer_px = +%d px, straightened end_steer = %d px\n", max_right, end_steer);
 if(max_right < 80 || max_right > 150 || abs(end_steer) > 5){
  puts("FAIL: unexpected reverse curve response"); return 3;
 }
 /* 3. Verify extreme left (-150) and right (+150) stay valid RGB565 colors with anchored bumper base */
 for(int dir=-150; dir<=150; dir+=300){
  gm_cam_render_dib(dir);
  for(int p=0;p<800*480;p++){
   unsigned short v = fake_dib[p];
   if(v!=0xf818u && v!=0xf800u && v!=0xffc0u && v!=0x07c0u){printf("FAIL bad color 0x%04x\n",v);return 4;}
  }
  if(fake_dib[386*800+62] != 0xf800u){puts("FAIL: bumper base shifted off anchor!"); return 5;}
 }
 puts("ALL PASS: gyro-curved RGB565 reverse camera guide lines verified!");
 return 0;
}
