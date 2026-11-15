/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ce-video-surface.h"
typedef struct {uint32_t size;int32_t width,height;uint16_t planes,bits;uint32_t compression,image_bytes;int32_t xppm,yppm;uint32_t used,important,masks[3];} CP_VIDEO_INFO;
extern void* GetDC(void*);
extern int ReleaseDC(void*,void*);
extern void* CreateCompatibleDC(void*);
extern void* CreateDIBSection(void*,const void*,uint32_t,void**,void*,uint32_t);
extern void* SelectObject(void*,void*);
extern int DeleteObject(void*);
extern int DeleteDC(void*);
extern int BitBlt(void*,int,int,int,int,void*,int,int,uint32_t);
uint32_t cp_ce_video_close(CP_CE_VIDEO_SURFACE*c){uint32_t i;if(!c)return 2;c->active=0;c->closing=1;if(c->selected){if(!SelectObject(c->memory,c->previous))return 1;c->selected=0;c->previous=0;}if(c->pixels){volatile uint8_t*p=c->pixels;for(i=0;i<c->width*c->height*2;i++)p[i]=0;}if(c->bitmap){if(!DeleteObject(c->bitmap))return 1;c->bitmap=0;c->pixels=0;}if(c->memory){if(!DeleteDC(c->memory))return 1;c->memory=0;}if(c->dc){if(!ReleaseDC(c->window,c->dc))return 1;c->dc=0;}c->window=0;c->width=c->height=c->closing=0;return 0;}
uint32_t cp_ce_video_open(CP_CE_VIDEO_SURFACE*c,void*window,uint32_t w,uint32_t h){CP_VIDEO_INFO bi={0};if(!c||!window||!w||!h||(w&1)||(h&1)||w>800||h>480)return 2;if(c->active||c->closing||c->dc||c->memory||c->bitmap)return 1;c->window=window;c->width=w;c->height=h;c->frames=0;bi.size=40;bi.width=(int32_t)w;bi.height=-(int32_t)h;bi.planes=1;bi.bits=16;bi.compression=3;bi.image_bytes=w*h*2;bi.masks[0]=0xf800;bi.masks[1]=0x7e0;bi.masks[2]=0x1f;
 c->dc=GetDC(window);if(!c->dc)goto failed;c->memory=CreateCompatibleDC(c->dc);if(!c->memory)goto failed;c->bitmap=CreateDIBSection(c->dc,&bi,0,(void**)&c->pixels,0,0);if(!c->bitmap||!c->pixels)goto failed;c->previous=SelectObject(c->memory,c->bitmap);if(!c->previous)goto failed;c->selected=1;c->active=1;return 0;
failed:cp_ce_video_close(c);return 2;}
uint32_t cp_ce_video_present(CP_CE_VIDEO_SURFACE*c,const uint8_t*p,uint32_t n,uint32_t full,uint32_t matrix){uint32_t r;if(!c||!c->active||c->closing)return 3;r=cp_yuv_rgb565(c->pixels,c->width*c->height*2,p,n,c->width,c->height,full,matrix);if(r)return r;if(!BitBlt(c->dc,0,0,(int)c->width,(int)c->height,c->memory,0,0,0x00cc0020))return 2;c->frames++;return 0;}
