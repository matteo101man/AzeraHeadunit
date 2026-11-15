#include "video-frame.c"
#include "ce-frame-reader.c"
#include "ce-video-surface.c"
#include "ce-frame-surface.c"
typedef void* H;typedef uint16_t W;typedef uint32_t U32;
#define NW(s) ((const W*)L##s)
typedef int32_t (*PROC)(H,U32,U32,int32_t);
typedef struct {U32 style;PROC proc;int32_t ce,we;H instance,icon,cursor,brush;const W*menu,*name;} WC;
extern H GetModuleHandleW(const W*);
extern uint16_t RegisterClassW(const WC*);
extern H CreateWindowExW(U32,const W*,const W*,U32,int32_t,int32_t,int32_t,int32_t,H,H,H,void*);
extern int32_t DefWindowProcW(H,U32,U32,int32_t);
extern int SetForegroundWindow(H);
extern int SetWindowPos(H,H,int,int,int,int,U32);
extern int DestroyWindow(H);
extern int UnregisterClassW(const W*,H);
extern U32 GetWindowThreadProcessId(H,U32*);
extern H CreateSolidBrush(U32);
extern int FillRect(H,const void*,H);
extern U32 GetPixel(H,int,int);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern U32 GetTickCount(void);
extern void Sleep(U32);
extern void ExitThread(U32);
static CP_CE_FRAME_READER reader;static CP_VIDEO_FRAME_META frame_meta;static CP_CE_VIDEO_SURFACE surface,readback;static uint8_t rgb[768000] __attribute__((aligned(16)));static U32 record[32]={0x46555a41,1};
static int save(const W*name,const void*p,U32 bytes){U32 n=0;H f=CreateFileW(name,0x40000000u,0,0,2,0,0);int r;if(f==(H)0xffffffffu)return 0;r=WriteFile(f,p,bytes,&n,0)&&n==bytes&&FlushFileBuffers(f);return CloseHandle(f)&&r;}
static void filename(W*out,const W*prefix,U32 i){while(*prefix)*out++=*prefix++;*out++=(W)('0'+i);*out++='.';*out++='b';*out++='i';*out++='n';*out=0;}
static U32 erased(const void*p,U32 n){U32 i;for(i=0;i<n;i++)if(((const uint8_t*)p)[i])return 0;return 1;}
static int32_t proc(H h,U32 m,U32 w,int32_t l){return DefWindowProcW(h,m,w,l);}
void CollectorEntry(void){WC wc={0};H window=0,brush=0;U32 start=GetTickCount(),r=1,i,ack;W path[100];int rect[4]={0,0,800,480};
 while((r=cp_ce_frame_open(&reader,900,71,0,GetTickCount()))==CP_FRAME_WAIT&&GetTickCount()-start<15000){if(reader.closing)cp_ce_frame_close(&reader);Sleep(2);}if(r)goto finish;record[2]=1;
 wc.proc=proc;wc.instance=GetModuleHandleW(0);wc.name=NW("AzeraFrameViewerLab");if(!RegisterClassW(&wc))goto finish;window=CreateWindowExW(8,wc.name,NW("Centered CE video"),0x90000000u,0,0,800,480,0,0,wc.instance,0);if(!window)goto finish;record[3]=1;GetWindowThreadProcessId(window,&record[4]);SetForegroundWindow(window);SetWindowPos(window,(H)0xffffffffu,0,0,800,480,0);if(cp_ce_video_open(&surface,window,800,480))goto finish;brush=CreateSolidBrush(229u|(246u<<8)|(255u<<16));if(!brush||!FillRect(surface.dc,rect,brush))goto finish;record[28]=DeleteObject(brush)!=0;brush=0;
 while(GetTickCount()-start<90000){r=cp_ce_frame_read(&reader,rgb,sizeof rgb,&frame_meta,GetTickCount());if(r==CP_FRAME_WAIT){Sleep(2);continue;}if(r==CP_FRAME_STALE){record[13]=1;break;}if(r||frame_meta.sequence!=record[5]+1||cp_ce_frame_present(&surface,rgb,frame_meta.pixel_bytes,&frame_meta))goto finish;record[5]++;record[6]+=frame_meta.sequence;record[7]=frame_meta.session;record[8]=frame_meta.epoch;record[9]=frame_meta.revision;record[10]=frame_meta.left;record[11]=frame_meta.top;record[12]=frame_meta.view_width;
  filename(path,NW("\\DiskB\\ui-frame-"),record[5]);if(!save(path,rgb,frame_meta.pixel_bytes))goto finish;
  if(record[5]==6){if(cp_ce_video_open(&readback,window,640,384)||!BitBlt(readback.memory,0,0,640,384,surface.dc,80,48,0x00cc0020)||!save(NW("\\DiskB\\ui-viewport.bin"),readback.pixels,640*384*2))goto finish;record[14]=1;record[15]=GetPixel(surface.dc,79,200);record[16]=GetPixel(surface.dc,720,200);record[17]=GetPixel(surface.dc,400,47);record[18]=GetPixel(surface.dc,400,432);}
  ack=record[5];filename(path,NW("\\DiskB\\ui-frame-ack-"),ack);if(!save(path,&ack,4))goto finish;
 }
finish:if(brush)DeleteObject(brush);for(i=0;i<100;i++){if(!cp_ce_frame_close(&reader))break;Sleep(2);}record[19]=!reader.active&&!reader.closing&&!reader.view&&!reader.mapping&&!reader.mutex&&!reader.locked;for(i=0;i<sizeof rgb;i++)rgb[i]=0;record[20]=erased(rgb,sizeof rgb);for(i=0;i<100;i++){if(!cp_ce_video_close(&readback))break;Sleep(2);}record[21]=!readback.bitmap&&!readback.memory&&!readback.dc&&!readback.pixels&&!readback.closing;record[22]=surface.frames;for(i=0;i<100;i++){if(!cp_ce_video_close(&surface))break;Sleep(2);}record[23]=!surface.bitmap&&!surface.memory&&!surface.dc&&!surface.pixels&&!surface.closing;if(window)record[24]=DestroyWindow(window)!=0;record[25]=UnregisterClassW(wc.name,wc.instance)!=0;record[26]=sizeof reader;record[27]=sizeof frame_meta;save(NW("\\DiskB\\frame-ui-info.bin"),record,sizeof record);ExitThread(record[5]==6&&record[13]?0:7);
}
