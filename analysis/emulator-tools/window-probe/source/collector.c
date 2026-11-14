typedef unsigned long D; typedef int I; typedef unsigned short W; typedef void* H;
typedef struct {I left,top,right,bottom;} R;
extern H GetForegroundWindow(void);
extern H GetWindow(H,D);
extern I GetWindowRect(H,R*);
extern I GetWindowLongW(H,I);
extern D GetWindowThreadProcessId(H,D*);
extern I IsWindowVisible(H);
extern I GetWindowTextW(H,W*,I);
extern void OutputDebugStringW(const W*);
extern void Sleep(D);
extern void ExitThread(D);
static W line[200];
static void emit(const char*s,D v){I n=0;while(*s)line[n++]=(W)*s++;for(I i=7;i>=0;--i)line[n++]=(W)"0123456789ABCDEF"[(v>>(i*4))&15];line[n++]=13;line[n++]=10;line[n]=0;OutputDebugStringW(line);}
void CollectorEntry(void){
 Sleep(2000);
 for(I pass=0;pass<3;++pass){
  H w=GetForegroundWindow();if(w)w=GetWindow(w,0);
  emit("AZERA WINDOW PROBE pass=",(D)pass);
  for(I count=0;w&&count<64;++count,w=GetWindow(w,2)){
   R r={0};D pid=0;W title[128]={0};
   GetWindowThreadProcessId(w,&pid);GetWindowRect(w,&r);
   emit("window hwnd=",(D)w);emit("pid=",pid);emit("visible=",IsWindowVisible(w));
   emit("style=",GetWindowLongW(w,-16));emit("exstyle=",GetWindowLongW(w,-20));
   emit("left=",r.left);emit("top=",r.top);emit("right=",r.right);emit("bottom=",r.bottom);
   GetWindowTextW(w,title,127);OutputDebugStringW(title);
  }
  Sleep(3000);
 }
 ExitThread(0);
}
