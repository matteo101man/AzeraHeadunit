/* Private original-ROM adapter: encrypted records cross a shared-file mailbox.
 * This tests actual CE files/GDI/input, not Winsock or physical USB. */
#include "agent.c"
#include "channel.c"
#include "ce-files.c"
typedef void* PH;typedef uint16_t PW;typedef uint32_t PU;
#define PWIDE(s) ((const PW*)L##s)
typedef int32_t(*PPROC)(PH,PU,PU,int32_t);
typedef struct {PU style;PPROC proc;int32_t ce,we;PH instance,icon,cursor,brush;const PW*menu,*name;} PCLASS;
typedef struct {PH hwnd;PU message,wparam;int32_t lparam;PU time;int32_t x,y;} PMSG;
extern PH GetModuleHandleW(const PW*);
extern uint16_t RegisterClassW(const PCLASS*);
extern PH CreateWindowExW(PU,const PW*,const PW*,PU,int,int,int,int,PH,PH,PH,void*);
extern int32_t DefWindowProcW(PH,PU,PU,int32_t);
extern int SetForegroundWindow(PH);
extern PH SetFocus(PH);
extern int DestroyWindow(PH);
extern int UnregisterClassW(const PW*,PH);
extern PH GetStockObject(int);
extern int PeekMessageW(PMSG*,PH,PU,PU,PU);
extern int TranslateMessage(const PMSG*);
extern int32_t DispatchMessageW(const PMSG*);
extern void Sleep(PU);
extern PU GetTickCount(void);
extern void ExitThread(PU);
static AZPC_AGENT ps_agent;static AZPC_CHANNEL ps_channel;
static uint8_t ps_in[AZPC_FRAME_MAX+28],ps_plain[AZPC_FRAME_MAX],ps_reply[AZPC_FRAME_MAX],ps_out[AZPC_FRAME_MAX+28];
static uint32_t ps_result[16]={0x53435a41,1};
static int32_t ps_proc(PH h,PU m,PU w,int32_t l){if(m==0x100)ps_result[8]++;if(m==0x101)ps_result[9]++;if(m==0x201)ps_result[10]++;if(m==0x202)ps_result[11]++;return DefWindowProcW(h,m,w,l);}
static void ps_pump(void){PMSG m;while(PeekMessageW(&m,0,0,0,1)){TranslateMessage(&m);DispatchMessageW(&m);}}
static PU ps_read(const PW*path,void*p,PU capacity){PU n=0;PH f=CreateFileW(path,0x80000000u,1,0,3,0,0);if(f==(PH)0xffffffffu)return 0;if(!ReadFile(f,p,capacity,&n,0))n=0;CloseHandle(f);return n;}
static int ps_save(const PW*path,const void*p,PU bytes){PU n=0;PH f=CreateFileW(path,0x40000000u,0,0,2,0,0);int ok;if(f==(PH)0xffffffffu)return 0;ok=WriteFile(f,p,bytes,&n,0)&&n==bytes&&FlushFileBuffers(f);return CloseHandle(f)&&ok;}
static void ps_name(PW*out,const PW*base,PU number){PU i=0;while(*base)out[i++]=*base++;out[i++]=(PW)('0'+number/1000%10);out[i++]=(PW)('0'+number/100%10);out[i++]=(PW)('0'+number/10%10);out[i++]=(PW)('0'+number%10);out[i++]='.';out[i++]='b';out[i++]='i';out[i++]='n';out[i]=0;}
void CollectorEntry(void){PU n,size,i,start=GetTickCount(),sequence=1;uint8_t key[32],t[72],proof[64];PW path[80];PCLASS wc={0};PH window=0;static const PW done[]=L"\xfeffnative PC session complete";
 if(GetFileAttributesW(PWIDE("\\DiskB\\AZERA-PC-SESSION-LAB.marker"))==0xffffffffu){ExitThread(1);return;}
 for(i=0;i<32;i++){key[i]=(uint8_t)(i*7+1);t[8+i]=(uint8_t)(i*11+3);}pa_copy(t,"AZPC0001",8);ps_save(PWIDE("\\DiskB\\ce-hello.bin"),t,40);
 while(!(n=ps_read(PWIDE("\\DiskB\\host-hello.bin"),ps_in,sizeof ps_in))){if(GetTickCount()-start>60000)goto finish;Sleep(10);}
 if(n!=96)goto finish;pa_copy(t+40,ps_in,32);if(azpc_channel_begin(&ps_channel,key,t,ps_in+32,0)||azpc_proof(proof,key,t,0))goto finish;ps_result[2]=1;ps_save(PWIDE("\\DiskB\\ce-auth.bin"),proof,64);
 wc.proc=ps_proc;wc.instance=GetModuleHandleW(0);wc.name=PWIDE("AzeraPCSessionTest");wc.brush=GetStockObject(0);
 if(RegisterClassW(&wc)){window=CreateWindowExW(8,wc.name,PWIDE("Azera PC session test"),0x90000000u,0,0,800,480,0,0,wc.instance,0);if(window){SetForegroundWindow(window);SetFocus(window);}}
 start=GetTickCount();while(sequence<1000&&GetTickCount()-start<120000){ps_pump();ps_name(path,PWIDE("\\DiskB\\request-"),sequence);n=ps_read(path,ps_in,sizeof ps_in);if(!n){Sleep(5);continue;}
  if(azpc_open(&ps_channel,ps_plain,&size,ps_in,n)||azpc_dispatch(&ps_agent,ps_plain,size,ps_reply,&n)||azpc_seal(&ps_channel,ps_out,&size,ps_reply,n))goto finish;
  ps_name(path,PWIDE("\\DiskB\\reply-"),sequence);if(!ps_save(path,ps_out,size))goto finish;ps_result[3]++;sequence++;ps_pump();if(pa_get(ps_plain)==AZPC_CLOSE){ps_result[4]=1;break;}
 }
finish:ps_pump();ps_result[5]=azpc_agent_close(&ps_agent)==0;ps_result[6]=!ps_agent.buttons;ps_result[7]=1;for(i=0;i<256;i++)if(ps_agent.keys[i])ps_result[7]=0;azpc_channel_stop(&ps_channel);ps_result[12]=!ps_channel.ready;
 if(window)DestroyWindow(window);UnregisterClassW(wc.name,wc.instance);ps_save(PWIDE("\\DiskB\\pc-session-info.bin"),ps_result,sizeof ps_result);ps_save(PWIDE("\\DiskB\\pc-session-result.txt"),done,sizeof done);ExitThread(0);
}
