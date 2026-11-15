/* Separate native CE UI process; production client has no transport dependency. */
#include "projection-input.c"
#include "ce-projection-client.c"
typedef void* H;typedef uint16_t W;typedef uint32_t U32;
#define NW(s) ((const W*)L##s)
typedef int32_t (*PROC)(H,U32,U32,int32_t);
typedef struct {U32 style;PROC proc;int32_t ce,we;H instance,icon,cursor,brush;const W*menu,*name;} WC;
extern H GetModuleHandleW(const W*);
extern uint16_t RegisterClassW(const WC*);
extern H CreateWindowExW(U32,const W*,const W*,U32,int32_t,int32_t,int32_t,int32_t,H,H,H,void*);
extern int32_t DefWindowProcW(H,U32,U32,int32_t);
extern int32_t SendMessageW(H,U32,U32,int32_t);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int ReadFile(H,void*,U32,U32*,void*);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern U32 GetTickCount(void);
extern U32 GetWindowThreadProcessId(H,U32*);
extern void Sleep(U32);
extern void ExitThread(U32);
static CP_CE_PROJECTION_CLIENT client;static U32 record[32]={0x43555a41,1},stage=0xffffffffu,pending_close,closed,reopened;static H window;
static int load(const W*name,void*p,U32 bytes){U32 n=0;H f=CreateFileW(name,0x80000000u,1,0,3,0,0);int r;if(f==(H)0xffffffffu)return 0;r=ReadFile(f,p,bytes,&n,0)&&n==bytes;return CloseHandle(f)&&r;}
static int save(void){U32 n=0;H f=CreateFileW(NW("\\DiskB\\cross-ui-info.bin"),0x40000000u,0,0,2,0,0);int r;if(f==(H)0xffffffffu)return 0;r=WriteFile(f,record,sizeof record,&n,0)&&n==sizeof record&&FlushFileBuffers(f);return CloseHandle(f)&&r;}
static int32_t proc(H h,U32 msg,U32 w,int32_t l){if(client.active&&(msg==0x201||msg==0x200||msg==0x202||msg==8||msg==0x1f||msg==0x215)){record[7]++;return (int32_t)cp_ce_projection_message(&client,msg,w,(U32)l,GetTickCount());}return DefWindowProcW(h,msg,w,l);}
void CollectorEntry(void){WC wc={0};U32 start=GetTickCount(),next=0,r,last=0;
 while((r=cp_ce_projection_open(&client,77,GetTickCount()))==CP_PI_WAIT&&GetTickCount()-start<10000){if(client.closing)cp_ce_projection_close(&client,GetTickCount());Sleep(10);}if(r)goto failed;
 record[4]=client.session;record[5]=client.epoch;record[6]=client.revision;wc.proc=proc;wc.instance=GetModuleHandleW(0);wc.name=NW("AzeraCrossProcessInputLab");if(!RegisterClassW(&wc))goto failed;window=CreateWindowExW(0,wc.name,NW("CarPlay UI process"),0,0,0,800,480,0,0,wc.instance,0);if(!window)goto failed;record[25]=record[26]=1;GetWindowThreadProcessId(window,&record[3]);
 while(GetTickCount()-start<180000){
  if(!closed&&client.active){r=cp_ce_projection_refresh(&client,GetTickCount());if(r!=0&&r!=CP_PI_WAIT)goto failed;}
  if(!load(NW("\\DiskB\\cross-input-stage.bin"),&next,4)){Sleep(2);continue;}
  if(next!=stage){
   if(next==0){if(SendMessageW(window,0x201,0,100|(40<<16)))goto failed;stage=0;}
   else if(next==1&&stage==0){if(SendMessageW(window,0x202,0,699|(399<<16)))goto failed;pending_close=1;stage=1;}
   else if(next==2&&stage==1&&closed){r=cp_ce_projection_open(&client,88,GetTickCount());if(r==CP_PI_WAIT){if(client.closing)cp_ce_projection_close(&client,GetTickCount());Sleep(2);continue;}if(r)goto failed;reopened=record[11]=1;if(SendMessageW(window,0x201,0,400|(220<<16)))goto failed;stage=2;}
  }
  if(client.view&&!client.closing&&WaitForSingleObject(client.mutex,0)==0){last=client.view->last_sequence;ReleaseMutex(client.mutex);}
  if(pending_close&&last>=2){record[8]=client.submitted;r=cp_ce_projection_close(&client,GetTickCount());if(r==CP_PI_WAIT){Sleep(2);continue;}if(r)goto failed;record[9]=client.cancellations;record[10]=!client.view&&!client.mapping&&!client.mutex&&!client.active&&!client.closing;record[23]=r;closed=1;pending_close=0;}
  if(reopened&&last==3){record[2]=1;record[12]=client.submitted;record[13]=client.active;record[14]=1;record[15]=client.client;record[16]=last;record[18]=sizeof client;record[19]=client.view!=0;record[20]=client.mapping!=0;record[21]=client.mutex!=0;record[22]=1;if(WaitForSingleObject(client.mutex,0)!=0)goto failed;record[17]=client.view->cancel_serial;record[24]=client.view->client_heartbeat;ReleaseMutex(client.mutex);if(!save())goto failed;
   /* Deliberate vanished-window case: no client close, leave or pen-up. */
   client.active=0;ExitThread(0);return;
  }Sleep(2);
 }
failed:record[2]=0;save();ExitThread(7);
}
