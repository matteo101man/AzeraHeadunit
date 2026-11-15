/* Private original-ROM replay of real iOS capture records; not a USB driver. */
#include "mirror-rgb565.c"
#include "yuv-rgb565.c"
#include "ce-video-surface.c"
typedef void* H;typedef uint16_t W;typedef uint32_t U32;
#define NW(s) ((const W*)L##s)
typedef int32_t(*PROC)(H,U32,U32,int32_t);
typedef struct {U32 style;PROC proc;int32_t ce,we;H instance,icon,cursor,brush;const W*menu,*name;} WC;
extern H GetModuleHandleW(const W*);
extern uint16_t RegisterClassW(const WC*);
extern H CreateWindowExW(U32,const W*,const W*,U32,int,int,int,int,H,H,H,void*);
extern int32_t DefWindowProcW(H,U32,U32,int32_t);
extern int SetForegroundWindow(H);
extern int SetWindowPos(H,H,int,int,int,int,U32);
extern int DestroyWindow(H);
extern int UnregisterClassW(const W*,H);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int ReadFile(H,void*,U32,U32*,void*);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int CloseHandle(H);
extern int FlushFileBuffers(H);
extern U32 GetTickCount(void);
extern void ExitThread(U32);
static CP_MIRROR_RGB565 receiver;static CP_CE_VIDEO_SURFACE surface,readback;
static uint8_t pixels[768000],input[32768];static U32 info[16]={0x524d5a41,1};
static int save(const W*p,const void*b,U32 n){U32 got=0;H f=CreateFileW(p,0x40000000,0,0,2,0,0);int ok;if(f==(H)0xffffffffu)return 0;ok=WriteFile(f,b,n,&got,0)&&got==n&&FlushFileBuffers(f);return CloseHandle(f)&&ok;}
static int read(H f,void*p,U32 n){U32 got=0;return ReadFile(f,p,n,&got,0)&&got==n;}
static int32_t proc(H h,U32 m,U32 w,int32_t l){return DefWindowProcW(h,m,w,l);}
void CollectorEntry(void){WC wc={0};H window=0,file=0;U32 n,i,header[3],frames=0;static const W done[]=L"\xfeffnative iOS RGB565 complete";
 wc.proc=proc;wc.instance=GetModuleHandleW(0);wc.name=NW("AzeraIOSRawMirrorLab");if(!RegisterClassW(&wc))goto finish;
 file=CreateFileW(NW("\\DiskB\\capture-records.bin"),0x80000000,1,0,3,0,0);if(file==(H)0xffffffffu){file=0;goto finish;}
 if(!read(file,header,12)||header[0]>800||header[1]>480||!header[0]||!header[1]||!header[2]||header[2]>6)goto finish;
 window=CreateWindowExW(8,wc.name,NW("iPhone app mirror"),0x90000000,(800-header[0])/2,(480-header[1])/2,header[0],header[1],0,0,wc.instance,0);if(!window)goto finish;
 SetForegroundWindow(window);SetWindowPos(window,(H)0xffffffffu,(800-header[0])/2,(480-header[1])/2,header[0],header[1],0);
 if(cp_mirror_rgb565_begin(&receiver,71,pixels,sizeof pixels)||cp_ce_video_open(&surface,window,header[0],header[1]))goto finish;
 while(frames<header[2]){if(!read(file,&n,4)||n>sizeof input||!read(file,input,n)||cp_mirror_rgb565_feed(&receiver,71,input,n,GetTickCount()))goto finish;info[3]++;
  if(receiver.ready){if(receiver.width!=header[0]||receiver.height!=header[1])goto finish;n=receiver.width*receiver.height*2;for(i=0;i<n;i++)surface.pixels[i]=pixels[i];if(!BitBlt(surface.dc,0,0,header[0],header[1],surface.memory,0,0,0x00cc0020))goto finish;frames++;info[2]=frames;
   if(frames==header[2]){if(cp_ce_video_open(&readback,window,header[0],header[1])||!BitBlt(readback.memory,0,0,header[0],header[1],surface.dc,0,0,0x00cc0020))goto finish;
    for(i=0;i<n;i++)if(readback.pixels[i]!=pixels[i])goto finish;
    if(!save(NW("\\DiskB\\display-rgb565.bin"),readback.pixels,n))goto finish;info[4]=1;info[5]=header[0];info[6]=header[1];}
   if(cp_mirror_rgb565_consume(&receiver,71,GetTickCount()))goto finish;
  }
 }
finish:if(file)CloseHandle(file);cp_mirror_rgb565_stop(&receiver);info[7]=1;for(i=0;i<sizeof pixels;i++)if(pixels[i])info[7]=0;
 info[8]=cp_ce_video_close(&readback)==0;info[9]=cp_ce_video_close(&surface)==0;if(window)info[10]=DestroyWindow(window)!=0;info[11]=UnregisterClassW(wc.name,wc.instance)!=0;
 save(NW("\\DiskB\\mirror-info.bin"),info,sizeof info);save(NW("\\DiskB\\mirror-result.txt"),done,sizeof done);ExitThread(0);
}
