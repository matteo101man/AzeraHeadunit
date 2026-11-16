/* Drawing helpers for GMarketSetup's window (plain GDI, no resources). */
#ifndef GM_INSTALL_SETUP_DRAW_H
#define GM_INSTALL_SETUP_DRAW_H
#include "common.h"
extern IA_API H CreateSolidBrush(U32);
extern IA_API H CreatePen(int,int,U32);
extern IA_API H CreateFontIndirectW(const void*);
extern IA_API H SelectObject(H,H);
extern IA_API int DeleteObject(H);
extern IA_API int FillRect(H,const void*,H);
extern IA_API int RoundRect(H,int,int,int,int,int,int);
extern IA_API U32 SetTextColor(H,U32);
extern IA_API int SetBkMode(H,int);
extern IA_API int DrawTextW(H,const W*,int,void*,U32);
#define SD_RGB(r,g,b) ((U32)(r)|((U32)(g)<<8)|((U32)(b)<<16))
#define SD_BG     SD_RGB(14,30,52)
#define SD_TEXT   SD_RGB(235,242,250)
#define SD_DIM    SD_RGB(150,172,196)
#define SD_BTN    SD_RGB(226,236,248)
#define SD_BTN_ON SD_RGB(72,117,171)
#define SD_EDGE   SD_RGB(72,117,171)
#define SD_DANGER SD_RGB(255,222,214)
typedef struct{int l,t,r,b;} SD_RECT;
typedef struct{int h,w,esc,ori,weight;U8 italic,under,strike,charset,outp,clip,quality,pitch;W face[32];} SD_FONT;  /* LOGFONTW */

static H sd_font(int height,int bold){SD_FONT f;ia_mset(&f,0,sizeof f);f.h=-height;f.weight=bold?700:400;f.quality=5;ia_cat(f.face,L"Tahoma");return CreateFontIndirectW(&f);}
static void sd_fill(H dc,int x,int y,int w,int h,U32 color){SD_RECT r;H b=CreateSolidBrush(color);r.l=x;r.t=y;r.r=x+w;r.b=y+h;FillRect(dc,&r,b);DeleteObject(b);}
/* flags: DT_CENTER 1, DT_VCENTER 4, DT_WORDBREAK 0x10, DT_SINGLELINE 0x20 */
static void sd_text(H dc,const W*s,int x,int y,int w,int h,H font,U32 color,U32 flags){SD_RECT r;H old=SelectObject(dc,font);r.l=x;r.t=y;r.r=x+w;r.b=y+h;SetBkMode(dc,1);SetTextColor(dc,color);DrawTextW(dc,s,-1,&r,flags);SelectObject(dc,old);}
static void sd_atext(H dc,const char*s,int x,int y,int w,int h,H font,U32 color,U32 flags){static W t[700];U32 i;for(i=0;s[i]&&i<699;i++)t[i]=(W)(U8)s[i];t[i]=0;sd_text(dc,t,x,y,w,h,font,color,flags);}
static void sd_button(H dc,int x,int y,int w,int h,const W*label,H font,int enabled,U32 face){H pen=CreatePen(0,3,SD_EDGE),brush=CreateSolidBrush(enabled?face:SD_RGB(90,104,122)),op=SelectObject(dc,pen),ob=SelectObject(dc,brush);
 RoundRect(dc,x,y,x+w,y+h,26,26);SelectObject(dc,op);SelectObject(dc,ob);DeleteObject(pen);DeleteObject(brush);
 { int lines=1;const W*q;for(q=label;*q;q++)if(*q=='\n')lines++;     /* CE DrawText won't wrap and v-centre at once: centre by hand */
   sd_text(dc,label,x+6,y+(h-lines*30)/2-2,w-12,lines*34+6,font,enabled?SD_RGB(20,40,70):SD_RGB(160,170,182),1);}}
static int sd_hit(int px,int py,int x,int y,int w,int h){return px>=x&&px<x+w&&py>=y&&py<y+h;}
#endif
