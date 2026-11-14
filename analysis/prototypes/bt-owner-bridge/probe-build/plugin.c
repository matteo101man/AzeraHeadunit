#include "protocol.h"
extern AB_H FindWindowW(const AB_W*,const AB_W*);
extern AB_U32 GetTickCount(void);
extern AB_U32 GetLastError(void);
extern int SendMessageTimeout(AB_H,AB_U32,AB_U32,AB_U32,AB_U32,AB_U32,AB_U32*);
static AB_U32 client_sequence,client_error;
/* 0: no endpoint, 0x80000000: delivery timeout/failure with unknown execution.
 * Neither means remote pause/play succeeded. Do not automatically retry. */
AB_U32 AbClient(AB_U32 operation,AB_U32 argument){AB_H window;AB_REQUEST r;AB_COPY c;AB_U32 result=0,now;
 window=FindWindowW(AB_CLASS,AB_CLASS);if(!window)return 0;
 now=GetTickCount();if(now<=client_sequence)now=client_sequence+1;if(!now)now=1;client_sequence=now;
 r.magic=AB_MAGIC;r.version=AB_VERSION;r.bytes=sizeof(r);r.sequence=now;r.operation=operation;r.argument=argument;
 c.tag=AB_COPYDATA;c.bytes=sizeof(r);c.data=&r;
 /* This CE firmware accepts SMTO_NORMAL only. Caller must be a dedicated
  * background worker with no UI window, not a painting/touch callback. */
 if(!SendMessageTimeout(window,0x4a,0,(AB_U32)&c,0,250,&result)){client_error=GetLastError();return 0x80000000u;}
 return result;
}

#include "protocol.h"
AB_U32 ab_probe_marker=0x41425031u;
extern int CreateProcessW(const AB_W*,AB_W*,void*,void*,int,AB_U32,void*,void*,void*,void*);
extern int CloseHandle(AB_H);
extern void Sleep(AB_U32);
extern void OutputDebugStringW(const AB_W*);
extern AB_U32 GetLastError(void);
static void log_value(const AB_W *prefix,AB_U32 value){AB_W text[160];AB_U32 i=0,j;
 while(prefix[i]&&i<140){text[i]=prefix[i];i++;}
 for(j=0;j<8;j++){AB_U32 n=(value>>((7-j)*4))&15;text[i++]=(AB_W)(n<10?'0'+n:'A'+n-10);}
 text[i++]=13;text[i++]=10;text[i]=0;OutputDebugStringW(text);
}
int MatM_WndProc(void){return 0;}
int DllEntry(void){struct {AB_H process,thread;AB_U32 pid,tid;} pi;AB_U32 n;
 OutputDebugStringW((const AB_W*)L"ABPROBE: starting separate Bluetooth owner candidate\r\n");
 if(!CreateProcessW((const AB_W*)L"\\DiskA\\__btbridge\\btNeoP.exe",0,0,0,0,0,0,0,0,&pi)){
  log_value((const AB_W*)L"ABPROBE: CreateProcess error ",GetLastError());return 1;
 }
 CloseHandle(pi.thread);CloseHandle(pi.process);
 for(n=0;n<25;n++){AB_U32 result;Sleep(500);result=AbClient(AB_PING,0);
  if(result){log_value((const AB_W*)L"ABPROBE: IPC ping ",result);
   if(result==0x80000000u)log_value((const AB_W*)L"ABPROBE: IPC error ",client_error);
   if(result==(AB_VALUE|AB_VERSION)){log_value((const AB_W*)L"ABPROBE: state field0 ",AbClient(AB_STATE,0));break;}
  }
 }
 if(n<25){AB_H window=FindWindowW(AB_CLASS,AB_CLASS);AB_REQUEST bad={0,AB_VERSION,sizeof(AB_REQUEST),99,AB_PING,0};
  AB_COPY copy={AB_COPYDATA,sizeof(bad),&bad};AB_U32 result=0;
  log_value((const AB_W*)L"ABPROBE: unsupported opcode ",AbClient(42,0));
  if(SendMessageTimeout(window,0x4a,0,(AB_U32)&copy,0,250,&result))log_value((const AB_W*)L"ABPROBE: bad magic ",result);
 }
 OutputDebugStringW((const AB_W*)L"ABPROBE: completed; no playback or phone action sent\r\n");return 0;
}
