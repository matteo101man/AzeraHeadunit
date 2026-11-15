/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "yuv-rgb565.h"
static uint32_t rgb_clip(int32_t x){return x<0?0:x>255?255:(uint32_t)x;}
static uint16_t rgb_pixel(uint8_t value,int32_t ys,int32_t offset,int32_t ra,int32_t ga,int32_t ba){int32_t base=ys*((int32_t)value-offset);uint32_t r=rgb_clip((base+ra+128)>>8),g=rgb_clip((base+ga+128)>>8),b=rgb_clip((base+ba+128)>>8);return (uint16_t)((r>>3)<<11|(g>>2)<<5|(b>>3));}
uint32_t cp_yuv_rgb565(uint8_t*out,uint32_t capacity,const uint8_t*yuv,uint32_t bytes,uint32_t w,uint32_t h,uint32_t full,uint32_t matrix){uint32_t x,y,n,uv=0,at;int32_t ys,rv,gu,gv,bu,u,v,ra,ga,ba,offset=full?0:16;uint16_t*target=(uint16_t*)out;if(!out||!yuv||((uintptr_t)out&1)||!w||!h||(w&1)||(h&1)||w>800||h>480||full>1||capacity<w*h*2||bytes!=w*h*3/2||(matrix!=1&&matrix!=2&&matrix!=5&&matrix!=6))return 2;
 ys=full?256:298;if(matrix==1){rv=full?403:459;gu=full?48:55;gv=full?120:136;bu=full?475:541;}else{rv=full?359:409;gu=full?88:100;gv=full?183:208;bu=full?454:516;}n=w*h;
 /* One chroma sample serves four luma pixels. Compute its contributions once,
  * avoiding repeated chroma loads, index divisions and multiplies per pixel. */
 for(y=0;y<h;y+=2)for(x=0;x<w;x+=2){at=y*w+x;u=(int32_t)yuv[n+uv]-128;v=(int32_t)yuv[n+n/4+uv]-128;uv++;ra=rv*v;ga=-gu*u-gv*v;ba=bu*u;target[at]=rgb_pixel(yuv[at],ys,offset,ra,ga,ba);target[at+1]=rgb_pixel(yuv[at+1],ys,offset,ra,ga,ba);target[at+w]=rgb_pixel(yuv[at+w],ys,offset,ra,ga,ba);target[at+w+1]=rgb_pixel(yuv[at+w+1],ys,offset,ra,ga,ba);}return 0;
}
