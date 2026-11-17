/* Matched console artwork, cached once with real alpha over the puffy button. */
#include "../assets/aero-v2/packed.h"
extern H CreateDIBSection(H,const void*,U32,void**,H,U32);
extern int AlphaBlend(H,int,int,int,int,H,int,int,int,int,U32);
typedef struct{U32 size;int width,height;W planes,bits;U32 compression,bytes;int xppm,yppm;U32 used,important;} GM_AERO_DIB;
_Static_assert(sizeof(GM_AERO_DIB)==40,"DIB header ABI");
enum{GM_AERO_HOME,GM_AERO_RADIO,GM_AERO_PHONE,GM_AERO_SETTINGS,GM_AERO_CAR,GM_AERO_MIC,GM_AERO_STORAGE,GM_AERO_SOUND,GM_AERO_CLOCK,GM_AERO_DISPLAY,GM_AERO_INFO,GM_AERO_WIFI,GM_AERO_KARAOKE,GM_AERO_COUNT};
static CACHE gm_aero_cache[2][GM_AERO_COUNT];
static void gm_aero_icon(H dc,int id,int x,int y,int size){int index=size>=56,source_size=index?64:40;CACHE*c;void*bits=0;U32 n;
 if(id<0||id>=GM_AERO_COUNT||(size!=32&&size!=40&&size!=56&&size!=64)||x<0||y<0||x+size>800||y+size>480)return;c=&gm_aero_cache[index][id];
 if(!c->dc){GM_AERO_DIB dib={40,source_size,source_size,1,32,0,0,0,0,0,0};
  c->dc=CreateCompatibleDC(dc);if(!c->dc)return;c->bm=CreateDIBSection(dc,&dib,0,&bits,0,0);
  if(!c->bm||!bits){if(c->bm)DeleteObject(c->bm);DeleteDC(c->dc);c->dc=c->bm=0;return;}
  for(n=0;n<(U32)(source_size*source_size);n++)((U32*)bits)[n]=gm_aero_pixels[index][id][n];
  c->old=SelectObject(c->dc,c->bm);
 }
 AlphaBlend(dc,x,y,size,size,c->dc,0,0,source_size,source_size,0x01ff0000u);
}
static void gm_aero_release(void){int i,j;for(i=0;i<2;i++)for(j=0;j<GM_AERO_COUNT;j++)cache_free(&gm_aero_cache[i][j]);}
static void gm_puffy_button(H dc,int x,int y,int w,int h,int enabled,int selected){int radius=h*2/3;U32 edge=enabled?rgb(72,117,171):rgb(130,157,177),body=!enabled?rgb(219,230,235):selected?rgb(249,232,189):rgb(193,246,246),shine=!enabled?rgb(233,240,242):selected?rgb(255,249,224):rgb(227,255,251);
 gm_key_target(x,y,w,h,enabled);
 shape(dc,1,x+1,y+3,w-2,h-3,radius,rgb(110,160,197),rgb(110,160,197),1);
 shape(dc,1,x,y,w,h-3,radius,body,edge,2);
 shape(dc,1,x+5,y+4,w-10,h/2-4,radius-4,shine,shine,1);
}
static int gm_aero_bounce(int x,int y,int w,int h){static const int offset[8]={0,-2,-4,-3,-1,1,0,0};U32 age;
 if(!tap_active||tap_x<x||tap_y<y||tap_x>=x+w||tap_y>=y+h)return 0;
 age=GetTickCount()-tap_started;return age<320?offset[age/40]:0;
}
