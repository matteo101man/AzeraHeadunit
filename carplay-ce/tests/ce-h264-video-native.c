#include "h264-software.h"
#include "ce-video-surface.c"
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
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int ReadFile(H,void*,U32,U32*,void*);
extern int CloseHandle(H);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern U32 GetTickCount(void);
extern void Sleep(U32);
extern void ExitThread(U32);
static CP_H264_SOFTWARE decoder;static CP_CE_VIDEO_SURFACE surface,readback;
static uint8_t pool[4*1024*1024] __attribute__((aligned(16))),scratch[1024*1024] __attribute__((aligned(16))),input[1024*1024];
static U32 record[32]={0x56445a41,1},decode_ms[6],render_ms[6];
static int save(const W*name,const void*p,U32 bytes){U32 n=0;H f=CreateFileW(name,0x40000000u,0,0,2,0,0);int r;if(f==(H)0xffffffffu)return 0;r=WriteFile(f,p,bytes,&n,0)&&n==bytes&&FlushFileBuffers(f);return CloseHandle(f)&&r;}
static U32 load(const W*name){U32 n=0;H f=CreateFileW(name,0x80000000u,1,0,3,0,0);int r;if(f==(H)0xffffffffu)return 0;r=ReadFile(f,input,sizeof input,&n,0);r=CloseHandle(f)&&r;return r?n:0;}
static void filename(W*out,const W*prefix,U32 i){while(*prefix)*out++=*prefix++;*out++=(W)('0'+i);*out++='.';*out++='b';*out++='i';*out++='n';*out=0;}
static U32 erased(const void*p,U32 n){U32 i;for(i=0;i<n;i++)if(((const uint8_t*)p)[i])return 0;return 1;}
static int32_t proc(H h,U32 m,U32 w,int32_t l){return DefWindowProcW(h,m,w,l);}
void CollectorEntry(void){WC wc={0};H window=0;U32 i,n,r,t,start=0,count,bytes,token;const uint8_t*picture;W path[80];static const W done[]=L"\xfeffnative h264 video complete";
 wc.proc=proc;wc.instance=GetModuleHandleW(0);wc.name=NW("AzeraNativeVideoLab");if(!RegisterClassW(&wc))goto finish;window=CreateWindowExW(8,wc.name,NW("Azera native video"),0x90000000u,0,0,800,480,0,0,wc.instance,0);if(!window)goto finish;record[2]=1;SetForegroundWindow(window);SetWindowPos(window,(H)0xffffffffu,0,0,800,480,0);
 record[3]=cp_h264_begin(&decoder,71,pool,sizeof pool,scratch,sizeof scratch,800,480)==0;if(!record[3])goto finish;n=load(NW("\\DiskB\\config.bin"));if(!n||cp_h264_config(&decoder,71,input,n))goto finish;record[4]=1;
 for(i=1;i<=6;i++){filename(path,NW("\\DiskB\\frame-"),i);n=load(path);if(!n||cp_h264_submit(&decoder,71,input,n))goto finish;start=GetTickCount();
  for(count=0;count<300;count++){r=cp_h264_step(&decoder,71,GetTickCount());if(r!=CP_H264_OK&&r!=CP_H264_WAIT){record[25]=r;goto finish;}if(cp_h264_output(&decoder,71,&picture,&bytes,&token,GetTickCount())==0)break;}
  if(count==300||bytes!=576000)goto finish;decode_ms[i-1]=GetTickCount()-start;if(i==1&&cp_ce_video_open(&surface,window,decoder.width,decoder.height))goto finish;
  start=GetTickCount();if(cp_ce_video_present(&surface,picture,bytes,decoder.full_range,decoder.matrix))goto finish;render_ms[i-1]=GetTickCount()-start;filename(path,NW("\\DiskB\\decoded-"),i);if(!save(path,picture,bytes)||cp_h264_consume(&decoder,71,token,GetTickCount()))goto finish;record[5]++;record[6]+=bytes;
  for(count=0;decoder.pending&&count<300;count++)if(cp_h264_step(&decoder,71,GetTickCount())>1)goto finish;if(decoder.pending)goto finish;
 }
 record[7]=surface.frames;record[8]=decoder.peak;record[9]=decoder.full_range;record[10]=decoder.matrix;record[11]=sizeof decoder;record[12]=sizeof surface;
 if(!save(NW("\\DiskB\\last-rgb565.bin"),surface.pixels,800*480*2))goto finish;
 if(cp_ce_video_open(&readback,window,800,480)||!BitBlt(readback.memory,0,0,800,480,surface.dc,0,0,0x00cc0020))goto finish;
 record[13]=1;record[14]=1;for(t=0;t<800*480*2;t++)if(readback.pixels[t]!=surface.pixels[t]){record[14]=0;break;}
 if(!save(NW("\\DiskB\\display-rgb565.bin"),readback.pixels,800*480*2)||!save(NW("\\DiskB\\decode-ms.bin"),decode_ms,sizeof decode_ms)||!save(NW("\\DiskB\\render-ms.bin"),render_ms,sizeof render_ms))goto finish;record[15]=1;
finish:record[26]=decoder.error;record[27]=decoder.allocator_fault;record[28]=decoder.allocation_errors;cp_h264_stop(&decoder);record[16]=erased(pool,sizeof pool)&&erased(scratch,sizeof scratch)&&!decoder.active&&!decoder.decoder&&!decoder.picture;
 for(t=0;t<100;t++){if(!cp_ce_video_close(&readback))break;Sleep(2);}record[17]=!readback.bitmap&&!readback.memory&&!readback.dc&&!readback.pixels&&!readback.closing;
 for(t=0;t<100;t++){if(!cp_ce_video_close(&surface))break;Sleep(2);}record[18]=!surface.bitmap&&!surface.memory&&!surface.dc&&!surface.pixels&&!surface.closing;
 if(window)record[19]=DestroyWindow(window)!=0;record[20]=UnregisterClassW(wc.name,wc.instance)!=0;record[21]=GetTickCount();save(NW("\\DiskB\\h264-video-info.bin"),record,sizeof record);save(NW("\\DiskB\\h264-video-result.txt"),done,sizeof done);ExitThread(0);
}
