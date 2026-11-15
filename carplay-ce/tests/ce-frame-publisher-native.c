#include "video-frame.c"
#include "h264-software.h"
#include "yuv-rgb565.h"
typedef void* H;typedef uint16_t W;typedef uint32_t U32;
#define NW(s) ((const W*)L##s)
extern H CreateMutexW(void*,int,const W*);
extern U32 WaitForSingleObject(H,U32);
extern int ReleaseMutex(H);
extern H CreateFileMappingW(H,void*,U32,U32,U32,const W*);
extern void*MapViewOfFile(H,U32,U32,U32,U32);
extern int UnmapViewOfFile(void*);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int ReadFile(H,void*,U32,U32*,void*);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern int GetExitCodeProcess(H,U32*);
extern U32 GetTickCount(void);
extern void Sleep(U32);
extern void ExitThread(U32);
static CP_VIDEO_FRAME_OWNER owner;static CP_VIDEO_FRAME_SHARED*shared;static CP_H264_SOFTWARE decoder;
static uint8_t pool[4*1024*1024] __attribute__((aligned(16))),scratch[1024*1024] __attribute__((aligned(16))),input[1024*1024],rgb[768000] __attribute__((aligned(16)));static U32 record[32]={0x46505a41,1};
static int save(const W*name,const void*p,U32 bytes){U32 n=0;H f=CreateFileW(name,0x40000000u,0,0,2,0,0);int r;if(f==(H)0xffffffffu)return 0;r=WriteFile(f,p,bytes,&n,0)&&n==bytes&&FlushFileBuffers(f);return CloseHandle(f)&&r;}
static U32 load(const W*name){U32 n=0;H f=CreateFileW(name,0x80000000u,1,0,3,0,0);int r;if(f==(H)0xffffffffu)return 0;r=ReadFile(f,input,sizeof input,&n,0);return CloseHandle(f)&&r?n:0;}
static void filename(W*out,const W*prefix,U32 i){while(*prefix)*out++=*prefix++;*out++=(W)('0'+i);*out++='.';*out++='b';*out++='i';*out++='n';*out=0;}
static U32 erased(const void*p,U32 n){U32 i;for(i=0;i<n;i++)if(((const uint8_t*)p)[i])return 0;return 1;}
void CollectorEntry(void){H mutex=0,mapping=0,child[4]={0};CP_VIDEO_GEOMETRY geometry={800,480,80,48,640,384};const uint8_t*picture;U32 i,n,r,t,bytes,token,start,code=259;W path[100];static const W done[]=L"\xfeffnative shared frame complete";
 mutex=CreateMutexW(0,0,CP_VIDEO_FRAME_LOCK);if(!mutex)goto finish;mapping=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(*shared),CP_VIDEO_FRAME_MAP);if(!mapping)goto finish;shared=MapViewOfFile(mapping,2,0,0,sizeof(*shared));if(!shared)goto finish;if(WaitForSingleObject(mutex,0)!=0)goto finish;r=cp_video_frame_begin(&owner,shared,900,71,1,&geometry,GetTickCount());ReleaseMutex(mutex);if(r)goto finish;record[2]=1;
 if(cp_h264_begin(&decoder,71,pool,sizeof pool,scratch,sizeof scratch,800,480))goto finish;n=load(NW("\\DiskB\\config.bin"));if(!n||cp_h264_config(&decoder,71,input,n))goto finish;record[3]=1;
 if(!CreateProcessW(NW("\\DiskB\\AzeraFrameViewer.exe"),0,0,0,0,0,0,0,0,child))goto finish;record[4]=1;record[5]=(U32)(uintptr_t)child[2];
 for(i=1;i<=6;i++){filename(path,NW("\\DiskB\\frame-"),i);n=load(path);if(!n||cp_h264_submit(&decoder,71,input,n))goto finish;for(t=0;t<300;t++){if(cp_h264_step(&decoder,71,GetTickCount())>1)goto finish;if(cp_h264_output(&decoder,71,&picture,&bytes,&token,GetTickCount())==0)break;}if(t==300||bytes!=576000||cp_yuv_rgb565(rgb,sizeof rgb,picture,bytes,800,480,decoder.full_range,decoder.matrix))goto finish;filename(path,NW("\\DiskB\\producer-yuv-"),i);if(!save(path,picture,bytes))goto finish;
  start=GetTickCount();for(;;){r=CP_FRAME_WAIT;if(WaitForSingleObject(mutex,0)==0){r=cp_video_frame_publish(&owner,shared,rgb,sizeof rgb,GetTickCount());ReleaseMutex(mutex);}if(!r)break;if(r!=CP_FRAME_WAIT||GetTickCount()-start>5000)goto finish;Sleep(2);}record[6]++;if(cp_h264_consume(&decoder,71,token,GetTickCount()))goto finish;while(decoder.pending)if(cp_h264_step(&decoder,71,GetTickCount())>1)goto finish;
  filename(path,NW("\\DiskB\\ui-frame-ack-"),i);start=GetTickCount();while(!load(path)){if(GetTickCount()-start>10000)goto finish;if(WaitForSingleObject(mutex,0)==0){cp_video_frame_beat(&owner,shared,GetTickCount());ReleaseMutex(mutex);}Sleep(2);}record[7]++;
 }
 if(!save(NW("\\DiskB\\producer-last-rgb.bin"),rgb,sizeof rgb))goto finish;record[8]=owner.sequence;record[9]=decoder.peak;
finish:if(shared&&mutex&&WaitForSingleObject(mutex,0)==0){cp_video_frame_stop(&owner,shared);record[10]=erased(shared,sizeof(*shared));ReleaseMutex(mutex);}cp_h264_stop(&decoder);record[11]=erased(pool,sizeof pool)&&erased(scratch,sizeof scratch)&&!decoder.active&&!decoder.picture;for(i=0;i<sizeof rgb;i++)rgb[i]=0;record[24]=erased(rgb,sizeof rgb);for(i=0;i<sizeof input;i++)input[i]=0;record[25]=erased(input,sizeof input);
 if(child[0]){start=GetTickCount();while(GetExitCodeProcess(child[0],&code)&&code==259&&GetTickCount()-start<10000)Sleep(2);record[12]=code;record[13]=WaitForSingleObject(child[0],0)==0;record[14]=CloseHandle(child[1])!=0;record[15]=CloseHandle(child[0])!=0;}
 if(shared)record[16]=UnmapViewOfFile(shared)!=0;if(mapping)record[17]=CloseHandle(mapping)!=0;if(mutex)record[18]=CloseHandle(mutex)!=0;record[19]=sizeof(*shared);record[20]=sizeof owner;record[21]=decoder.error;record[22]=decoder.allocator_fault;record[23]=decoder.allocation_errors;save(NW("\\DiskB\\frame-publisher-info.bin"),record,sizeof record);save(NW("\\DiskB\\frame-publisher-result.txt"),done,sizeof done);ExitThread(0);
}
