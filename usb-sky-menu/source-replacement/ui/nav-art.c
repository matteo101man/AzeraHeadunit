#include "../assets/navigation/packed.h"
#include "../assets/navigation-slim/packed.h"
enum{GM_NAV_ART_MAP,GM_NAV_ART_IN,GM_NAV_ART_OUT,GM_NAV_ART_CENTER,GM_NAV_ART_2D,GM_NAV_ART_3D,GM_NAV_ART_END,GM_NAV_ART_GO};
#ifndef GM_MAP_HOST
static CACHE gm_map_art_cache[4][2][13];
static void gm_map_art(H dc,int id,int x,int y,int size){
 int index=size==40;CACHE*c;void*bits=0;U32 i;
 if(id<0||id>=13||(!gm_map_style&&id>=8)||(size!=32&&size!=40))return;c=&gm_map_art_cache[gm_map_style][index][id];
 if(!c->dc){GM_AERO_DIB dib={40,size,size,1,32,0,0,0,0,0,0};c->dc=CreateCompatibleDC(dc);if(!c->dc)return;
  c->bm=CreateDIBSection(dc,&dib,0,&bits,0,0);if(!c->bm||!bits){if(c->bm)DeleteObject(c->bm);DeleteDC(c->dc);c->dc=c->bm=0;return;}
  for(i=0;i<(U32)(size*size);i++)((U32*)bits)[i]=gm_map_style?gm_slim_pixels[gm_map_style==2][id][(i/(U32)size*32/(U32)size)*32+(i%(U32)size)*32/(U32)size]:gm_nav_art_pixels[index][id][i];c->old=SelectObject(c->dc,c->bm);
 }AlphaBlend(dc,x,y,size,size,c->dc,0,0,size,size,0x01ff0000u);
}
static void gm_map_art_release(void){int i,j,k;for(k=0;k<4;k++)for(i=0;i<2;i++)for(j=0;j<13;j++)cache_free(&gm_map_art_cache[k][i][j]);}
#else
static void gm_map_art(H dc,int id,int x,int y,int size){
 const U32*src=gm_map_style?gm_slim_pixels[gm_map_style==2][id]:gm_nav_art_pixels[size==40][id];int source_size=gm_map_style?32:size;SURF*s=(SURF*)dc;int a,b;
 for(b=0;b<size;b++)for(a=0;a<size;a++){int xx=x+a,yy=y+b;U32 p=src[((size-1-b)*source_size/size)*source_size+a*source_size/size],alpha=p>>24,old,color;int r,g,bl;
  if(xx<0||yy<0||xx>=s->w||yy>=s->h||!alpha)continue;old=s->px[yy*s->w+xx];
  r=((p>>16)&255)+(old&255)*(255-alpha)/255;g=((p>>8)&255)+((old>>8)&255)*(255-alpha)/255;bl=(p&255)+((old>>16)&255)*(255-alpha)/255;color=(U32)(r|(g<<8)|(bl<<16));put(s,xx,yy,color);
 }
}
#endif
