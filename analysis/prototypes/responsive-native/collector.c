typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
extern void Sleep(U32);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int ReadFile(H,void*,U32,U32*,void*);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern H FindWindowW(const W*,const W*);
extern int IsWindowVisible(H);
extern U32 SendMessageW(H,U32,U32,U32);
extern int CloseHandle(H);
extern H FindFirstFileW(const W*,void*);
extern int FindNextFileW(H,void*);
extern int FindClose(H);
extern void OutputDebugStringW(const W*);
extern void ExitThread(U32);
extern U32 GetTickCount(void);
static W line[100];static volatile int dummy=1;
static void emit(const char*s,U32 v){int n=0;while(*s)line[n++]=(W)*s++;for(int i=7;i>=0;i--)line[n++]=(W)"0123456789ABCDEF"[(v>>(i*4))&15];line[n++]=13;line[n++]=10;line[n]=0;OutputDebugStringW(line);}
static void exportlogs(void){
 unsigned char fd[600],data[1024];H find=FindFirstFileW(L("\\DiskB\\Azera-menu-runtime-*.txt"),fd);if(find==(H)0xffffffffu){emit("RESP export missing=",1);return;}
 int idx=0;do{
  W *name=(W*)(fd+40),src[320],dst[320];int n=0;
  const W *p=L("\\DiskB\\");while(*p)src[n++]=*p++;for(int k=0;k<260&&name[k];k++)src[n++]=name[k];src[n]=0;
  n=0;p=L("\\DiskA\\__homebrew_test\\responsive-");while(*p)dst[n++]=*p++;for(int k=0;k<260&&name[k];k++)dst[n++]=name[k];dst[n]=0;
  H in=CreateFileW(src,0x80000000u,3,0,3,0x80,0);if(in==(H)0xffffffffu)continue;
  H out=CreateFileW(dst,0x40000000u,1,0,2,0x80,0);if(out==(H)0xffffffffu){CloseHandle(in);continue;}
  U32 total=0,got,wrote;while(total<262144u){got=wrote=0;if(!ReadFile(in,data,1024,&got,0)||!got)break;if(!WriteFile(out,data,got,&wrote,0)||wrote!=got)break;total+=got;}
  emit("RESP exported bytes=",total);emit("RESP export flush=",FlushFileBuffers(out));CloseHandle(out);CloseHandle(in);idx++;
 }while(idx<4&&FindNextFileW(find,fd));FindClose(find);
}
static void tap(H h,U32 x,U32 y){U32 tick=GetTickCount();emit("RESP tap begin=",tick);SendMessageW(h,0x202,0,x|(y<<16));emit("RESP tap duration=",GetTickCount()-tick);}
void CollectorEntry(void){
 H w=0;for(int i=0;i<105;i++){w=FindWindowW(L("AzeraMenuAppWindow"),0);if(w&&IsWindowVisible(w))break;Sleep(1000);}emit("RESP app hwnd=",(U32)w);
 if(w&&IsWindowVisible(w)){tap(w,116,318);Sleep(200);tap(w,320,142);Sleep(200);tap(w,730,100);Sleep(200);tap(w,724,390);Sleep(200);}
 Sleep(1200);exportlogs();emit("RESP complete=",(U32)dummy);ExitThread(0);
}
