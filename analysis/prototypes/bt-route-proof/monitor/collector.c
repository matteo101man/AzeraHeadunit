/* Emulator-only diagnostics. No firmware files, source caches or routing writes. */
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
extern void Sleep(U32);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int ReadFile(H,void*,U32,U32*,void*);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern H FindWindowW(const W*,const W*);
extern int IsWindowVisible(H);
extern U32 GetFileAttributesW(const W*);
extern U32 GetWindowThreadProcessId(H,U32*);
extern U32 SendMessageTimeout(H,U32,U32,U32,U32,U32,U32*);
extern U32 SendMessageW(H,U32,U32,U32);
extern H OpenThread(U32,int,U32);
extern U32 SuspendThread(H);
extern U32 ResumeThread(H);
extern int GetThreadContext(H,void*);
extern int CloseHandle(H);
extern U32 GetLastError(void);
extern void OutputDebugStringW(const W*);
extern void ExitThread(U32);
static W line[100];static U32 context[32] __attribute__((aligned(8)))={0x43};
static void emit(const char*s,U32 v){int n=0;while(*s)line[n++]=(W)*s++;for(int i=7;i>=0;i--)line[n++]=(W)"0123456789ABCDEF"[(v>>(i*4))&15];line[n++]=13;line[n++]=10;line[n]=0;OutputDebugStringW(line);}
static void exportlog(void){
 unsigned char data[512];U32 got,wrote,total=0;H in=CreateFileW(L("\\DiskB\\Azera-menu-runtime-00000001.txt"),0x80000000u,3,0,3,0x80,0);
 emit("BT DIAG log source=",(U32)in);if(in==(H)0xffffffffu)return;
 H out=CreateFileW(L("\\DiskA\\__homebrew_test\\bt-diag-native-runtime.txt"),0x40000000u,1,0,2,0x80,0);
 if(out==(H)0xffffffffu){CloseHandle(in);return;}
 while(total<262144u){got=0;if(!ReadFile(in,data,512,&got,0)||!got)break;wrote=0;if(!WriteFile(out,data,got,&wrote,0)||wrote!=got)break;total+=got;}
 FlushFileBuffers(out);CloseHandle(out);CloseHandle(in);emit("BT DIAG exported bytes=",total);
}
void CollectorEntry(void){
 Sleep(1000);
 for(int i=0;i<7;i++){
  /* Host creates this diagnostic-only marker only after viewing Music and
   * checking step0's completed SendMessage. Never advance on a blind timer. */
  if(i==1&&GetFileAttributesW(L("\\DiskA\\__homebrew_test\\bt-native-continue.txt"))==0xffffffffu){Sleep(1000);i--;continue;}
  U32 pid=0,result=0;H w=FindWindowW(L("AzeraMenuAppWindow"),0);
  emit("BT MONITOR hwnd=",(U32)w);
  if(!w||!IsWindowVisible(w)){Sleep(1000);i--;continue;}
  if(w){
   U32 tid=GetWindowThreadProcessId(w,&pid);emit("BT MONITOR tid=",tid);emit("BT MONITOR pid=",pid);
   static const U32 coordinates[7][2]={{116,318},{500,142},{675,142},{350,332},{310,142},{735,100},{700,435}};
   emit("BT DIRECT before step=",(U32)i);
   emit("BT DIRECT SendMessage return=",SendMessageW(w,0x202,0,coordinates[i][0]|(coordinates[i][1]<<16)));
   emit("BT DIRECT after step=",(U32)i);
   H thread=OpenThread(0x1fffffu,0,tid);emit("BT MONITOR threadhandle=",(U32)thread);
   if(thread){U32 suspended=SuspendThread(thread);emit("BT MONITOR suspend=",suspended);
    if(suspended!=0xffffffffu){emit("BT MONITOR contextok=",GetThreadContext(thread,context));for(int k=0;k<19;k++)emit("BT MONITOR contextword=",context[k]);ResumeThread(thread);}CloseHandle(thread);
   }
  }
  Sleep(3000);
 }
 emit("BT DIAG post Return hidden hwnd=",(U32)FindWindowW(L("AzeraBluetoothDiagnostics"),0));
 Sleep(18000);exportlog();
 ExitThread(0);
}
