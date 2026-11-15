/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ce-frame-surface.h"
extern int BitBlt(void*,int,int,int,int,void*,int,int,uint32_t);
extern int StretchBlt(void*,int,int,int,int,void*,int,int,int,int,uint32_t);
uint32_t cp_ce_frame_present(CP_CE_VIDEO_SURFACE*c,const uint8_t*p,uint32_t n,const CP_VIDEO_FRAME_META*m){uint32_t i;if(!c||!c->active||c->closing||!p||!m||m->format!=1||m->width!=c->width||m->height!=c->height||n!=m->width*m->height*2||n!=m->pixel_bytes||m->stride!=m->width*2||m->left<0||m->top<0||m->left>798||m->top>478||m->view_width<2||m->view_height<2||m->view_width>800-(uint32_t)m->left||m->view_height>480-(uint32_t)m->top)return CP_FRAME_INVALID;
 if(!(((uintptr_t)c->pixels|(uintptr_t)p)&3)){for(i=0;i<n/4;i++)((uint32_t*)c->pixels)[i]=((const uint32_t*)p)[i];}else for(i=0;i<n;i++)c->pixels[i]=p[i];
 if(m->view_width==m->width&&m->view_height==m->height){if(!BitBlt(c->dc,m->left,m->top,m->view_width,m->view_height,c->memory,0,0,0x00cc0020))return CP_FRAME_INVALID;}else if(!StretchBlt(c->dc,m->left,m->top,m->view_width,m->view_height,c->memory,0,0,m->width,m->height,0x00cc0020))return CP_FRAME_INVALID;c->frames++;return 0;
}
