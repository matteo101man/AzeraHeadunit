/* Emulator-only compatibility check. No playback/capture/route requests. */
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
extern H LoadLibraryW(const W*);
extern H GetModuleHandleW(const W*);
extern void*GetProcAddressW(H,const W*);
extern H OpenProcess(U32,int,U32);
extern int ReadProcessMemory(H,const void*,void*,U32,U32*);
extern int CloseHandle(H);
extern U32 RegisterClassW(const void*);
extern H CreateWindowExW(U32,const W*,const W*,U32,int,int,int,int,H,H,H,void*);
extern U32 GetWindowThreadProcessId(H,U32*);
extern int DefWindowProcW(H,U32,U32,U32);
extern int DestroyWindow(H);
extern void OutputDebugStringW(const W*);
extern void ExitThread(U32);
extern U32 GetLastError(void);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
typedef struct{U32 style;void*proc;int cls,win;H instance,icon,cursor,brush;const W*menu,*name;} WC;
#include "codec-anchors.h"
static void number(U32 value){W msg[32]=L"AUDIO PROBE value=00000000";U32 i;
 for(i=0;i<8;i++)msg[18+i]=L("0123456789ABCDEF")[(value>>(28-i*4))&15];OutputDebugStringW(msg);
}
void CollectorEntry(void){H module,process,window,marker;U32 pid=0,got=0,i,j,base=0;int ok=1;unsigned char data[16];
 WC cls={0};cls.proc=DefWindowProcW;cls.name=L("AzeraInternalAudioProbe");RegisterClassW(&cls);
 window=CreateWindowExW(0,cls.name,L("Internal audio probe"),0,0,0,1,1,0,0,0,0);
 GetWindowThreadProcessId(window,&pid);process=pid?OpenProcess(0x10,0,pid):0;
 module=LoadLibraryW(L("\\DiskA\\application\\AV\\LibComm.dll"));
 OutputDebugStringW(L("AUDIO PROBE LibComm/error"));number((U32)module);number(GetLastError());
 module=LoadLibraryW(L("\\DiskA\\application\\AV\\LibMMCodec.dll"));
 OutputDebugStringW(L("AUDIO PROBE window/pid/process/module/error"));number((U32)window);number(pid);number((U32)process);number((U32)module);number(GetLastError());
 if(!module||GetModuleHandleW(L("LibMMCodec.dll"))!=module||!process)ok=0;
 if(ok){base=(U32)GetProcAddressW(module,L("lmmCodecGetImageWidth"))-0x138e0;OutputDebugStringW(L("AUDIO PROBE export-derived base"));number(base);if(!base)ok=0;}
 if(ok){for(i=0;i<sizeof music_anchors/sizeof music_anchors[0];i++){
  got=0;if(!ReadProcessMemory(process,(void*)(base+music_anchors[i].rva),data,16,&got)||got!=16){OutputDebugStringW(L("AUDIO PROBE read failure"));number(i);number(GetLastError());ok=0;break;}
  for(j=0;j<16;j++)if(data[j]!=music_anchors[i].bytes[j]){OutputDebugStringW(L("AUDIO PROBE signature mismatch"));number(i);number(j);ok=0;break;}
 }}
 if(ok){U32 pointer=0,globals[3]={0};got=0;
  if(!ReadProcessMemory(process,(void*)(base+0x16674),&pointer,4,&got)||got!=4||pointer!=base+0x140c78)ok=0;
  got=0;if(!ReadProcessMemory(process,(void*)(base+0x140ca0),globals,12,&got)||got!=12)ok=0;
  OutputDebugStringW(L("AUDIO PROBE relocated state pointer/read"));number(pointer);number(base+0x140c78);number(got);
 }
 if(!GetProcAddressW(GetModuleHandleW(L("coredll.dll")),L("waveOutGetPosition")))ok=0;
 OutputDebugStringW(ok?L("AUDIO PROBE PASS: real CE module base, four original codec anchors, real process read and playback position API"):
 L("AUDIO PROBE FAIL: internal audio ABI compatibility"));
 marker=CreateFileW(L("\\DiskA\\__homebrew_test\\audio-probe.txt"),0x40000000u,0,0,2,0,0);
 if(marker!=(H)-1){const char*text=ok?"AUDIO_PROBE_PASS":"AUDIO_PROBE_FAIL";WriteFile(marker,text,16,&got,0);FlushFileBuffers(marker);CloseHandle(marker);}
 if(process)CloseHandle(process);if(window)DestroyWindow(window);ExitThread(ok?0:1);
}
