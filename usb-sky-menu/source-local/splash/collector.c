/* Standalone transient USB splash. No OEM modification, controller ownership,
 * window hiding, registry writes or private callbacks. */
typedef unsigned int U32;typedef unsigned short W;typedef void* H;
#define L(s) ((const W*)L##s)
#define BAD ((H)0xffffffffu)
extern H GetModuleHandleW(const W*);
extern H LoadLibraryW(const W*);
extern void* GetProcAddressW(H,const W*);
extern int FreeLibrary(H);
extern U32 GetModuleFileNameW(H,W*,U32);
extern H FindWindowW(const W*,const W*);
extern int GetClassNameW(H,W*,int);
extern int GetWindowTextW(H,W*,int);
extern H GetForegroundWindow(void);
extern U32 GetWindowThreadProcessId(H,U32*);
extern int IsWindow(H);
extern int IsWindowVisible(H);
extern int GetWindowRect(H,void*);
extern H GetWindow(H,U32);
extern H GetParent(H);
extern int IsWindowEnabled(H);
extern U32 GetProcessIdOfThread(H);
extern H OpenProcess(U32,int,U32);
extern int TerminateProcess(H,U32);
extern void ExitThread(U32);
extern U32 GetTickCount(void);
extern H CreateThread(void*,U32,U32(*)(void*),void*,U32,U32*);
extern void Sleep(U32);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern U32 GetFileSize(H,U32*);
extern int ReadFile(H,void*,U32,U32*,void*);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int CloseHandle(H);
extern U32 RegisterClassW(const void*);
extern H CreateWindowExW(U32,const W*,const W*,U32,int,int,int,int,H,H,H,void*);
extern int SetWindowPos(H,H,int,int,int,int,U32);
extern int DestroyWindow(H);
extern int DefWindowProcW(H,U32,U32,U32);
extern U32 SetTimer(H,U32,U32,void*);
extern int KillTimer(H,U32);
extern int InvalidateRect(H,const void*,int);
extern int GetMessageW(void*,H,U32,U32);
extern int TranslateMessage(const void*);
extern int DispatchMessageW(const void*);
extern void PostQuitMessage(int);
extern H BeginPaint(H,void*);
extern int EndPaint(H,const void*);
extern H CreateCompatibleDC(H);
extern H CreateCompatibleBitmap(H,int,int);
extern H SelectObject(H,H);
extern int DeleteObject(H);
extern int DeleteDC(H);
extern int BitBlt(H,int,int,int,int,H,int,int,U32);
extern int StretchDIBits(H,int,int,int,int,int,int,int,int,const void*,const void*,U32,U32);
extern H CreateSolidBrush(U32);
extern H CreatePen(int,int,U32);
extern int FillRect(H,const void*,H);
extern int MoveToEx(H,int,int,void*);
extern int LineTo(H,int,int);
extern int Ellipse(H,int,int,int,int);
extern int PostMessageW(H,U32,U32,U32);
extern void OutputDebugStringW(const W*);
typedef struct{int left,top,right,bottom;} RECT;
typedef struct{H hwnd;U32 msg,wp,lp,time;int x,y;} MSG;
typedef struct{U32 style;void*proc;int cls,win;H instance,icon,cursor,brush;const W*menu,*name;} WC;
typedef struct{U32 size,usage,pid;void*heap;U32 module,threads,parent;int priority;U32 flags;W exe[260];U32 membase,key;} PE;

/* Runtime logging defaults ON with the known CE USB mount, OFF without it.
 * A manual disable marker overrides USB presence. No writes during probing. */
extern U32 GetLastError(void);
static int gm_logging;
static U32(*gm_usb_attr)(const W*);
__attribute__((used,noinline)) static int gm_usb_present(void){U32 a;if(!gm_usb_attr)return 0;a=gm_usb_attr(L("\\DiskB"));return a!=0xffffffffu&&(a&16)!=0;}
static void gm_config(void){
 H c=GetModuleHandleW(L("coredll.dll"));U32 a;gm_logging=0;gm_usb_attr=0;
 if(!c)return;gm_usb_attr=(void*)GetProcAddressW(c,L("GetFileAttributesW"));
 if(!gm_usb_present())return;a=gm_usb_attr(L("\\DiskA3\\GMarket-v2\\Logging.disabled"));if(a==0xffffffffu){U32 e=GetLastError();gm_logging=e==2||e==3;}
}


static H background_dc,background_bitmap,background_old;
static H agree,app,instance,memdc,bitmap,oldbitmap,selfprocess,logh=BAD;
static U32 agree_pid,started,frame,boot_started;static volatile U32 overlay_started;static volatile int overlay_phase;static int finished,asset_ok,accept_sent;
static W folder[260],asset_path[280];
static unsigned char image[2012310] __attribute__((aligned(8)));
static int same(const W*a,const W*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static W*copy(W*out,const W*s){while(*s)*out++=*s++;*out=0;return out;}
static int fold(const W*a,const W*b){W x,y;do{x=*a++;y=*b++;if(x>='A'&&x<='Z')x+=32;if(y>='A'&&y<='Z')y+=32;if(x!=y)return 0;}while(x);return 1;}
static U32 word(const unsigned char*p){return (U32)p[0]|((U32)p[1]<<8)|((U32)p[2]<<16)|((U32)p[3]<<24);}
static void trace(const W*s){if(!gm_logging||!gm_usb_present())return;U32 n=0,wrote;OutputDebugStringW(s);if(logh==BAD)return;while(s[n])n++;WriteFile(logh,s,n*2,&wrote,0);W end[2]={13,10};WriteFile(logh,end,4,&wrote,0);}
static void log_open(void){gm_config();if(!gm_logging)return;W path[280],*p;U32 tick=GetTickCount();int i;p=copy(path,L("\\DiskA3\\GMarket-v2\\Logs\\Azera-splash-runtime-"));for(i=7;i>=0;i--)*p++=L("0123456789ABCDEF")[(tick>>(i*4))&15];copy(p,L(".txt"));logh=CreateFileW(path,0x40000000u,1,0,1,0x80,0);if(logh!=BAD){U32 n;W bom=0xfeff;WriteFile(logh,&bom,2,&n,0);}}
static void ExitProcess(U32 code){if(selfprocess)TerminateProcess(selfprocess,code);ExitThread(code);}
static U32 fuse(void*unused){(void)unused;for(;;){Sleep(100);U32 now=GetTickCount(),shown=overlay_started;if(overlay_phase?now-shown>=8000u:now-boot_started>=30000u){ExitProcess(8);return 0;}}}
static int owner(void){H lib=LoadLibraryW(L("toolhelp.dll")),s;PE p={0};int ok=0,more;H(*snap)(U32,U32);int(*first)(H,void*),(*next)(H,void*),(*close)(H);
 if(!lib)return 0;snap=(void*)GetProcAddressW(lib,L("CreateToolhelp32Snapshot"));first=(void*)GetProcAddressW(lib,L("Process32First"));next=(void*)GetProcAddressW(lib,L("Process32Next"));close=(void*)GetProcAddressW(lib,L("CloseToolhelp32Snapshot"));
 if(!snap||!first||!next||!close){FreeLibrary(lib);return 0;}s=snap(0x40000002u,0);if(!s||s==BAD){FreeLibrary(lib);return 0;}p.size=sizeof p;
 if(first(s,&p))do{const W*name=p.exe,*q=p.exe;p.exe[259]=0;while(*q){if(*q=='\\')name=q+1;q++;}if(p.pid==agree_pid){ok=fold(name,L("HMA2Navi.exe"));break;}p.size=sizeof p;more=next(s,&p);}while(more);
 if(!close(s))ok=0;FreeLibrary(lib);return ok;
}
static int valid(void){W cls[64]={0},title[64]={0};RECT r;U32 pid=0;if(!agree||!IsWindow(agree)||!IsWindowVisible(agree))return 0;
 GetWindowThreadProcessId(agree,&pid);if(pid!=agree_pid||!pid)return 0;GetClassNameW(agree,cls,64);GetWindowTextW(agree,title,64);cls[63]=title[63]=0;
 if(!same(cls,L("DMCONTAINER"))||!same(title,L("CAU_000")))return 0;
 /* Exact title/accept contract is supplied after original navigation proof. */
 if(!GetWindowRect(agree,&r)||r.left!=0||r.top!=0||r.right!=800||r.bottom!=480)return 0;return 1;
}
static H agree_button(void){H h=GetWindow(agree,5),found=0;int n=0;while(h&&n++<128){W cls[64]={0};RECT r;U32 pid=0;
 GetClassNameW(h,cls,64);cls[63]=0;GetWindowThreadProcessId(h,&pid);
 if(GetParent(h)==agree&&pid==agree_pid&&same(cls,L("DMBUTTONEX"))&&IsWindowVisible(h)&&GetWindowRect(h,&r)&&r.right-r.left==179&&r.bottom-r.top==72&&r.left<=704&&r.right>704&&r.top<=430&&r.bottom>430){if(found)return 0;found=h;}
 h=GetWindow(h,2);}return n>=128?0:found;
}
static int load_asset(void){H h;U32 high=0,n=0,pos=0,crc=0xffffffffu,i;int k;
 if(!GetModuleFileNameW(0,folder,260))return 0;folder[259]=0;for(i=0;folder[i];i++){}while(i&&folder[i]!='\\')i--;if(!i)return 0;folder[i+1]=0;copy(copy(asset_path,folder),L("HeronSplash.bmp"));
 h=CreateFileW(asset_path,0x80000000u,3,0,3,0x80,0);if(h==BAD)return 0;if(GetFileSize(h,&high)!=sizeof image||high){CloseHandle(h);return 0;}
 while(pos<sizeof image){U32 want=sizeof image-pos;if(want>16384)want=16384;if(!ReadFile(h,image+pos,want,&n,0)||n!=want){CloseHandle(h);return 0;}pos+=n;}
 if(!CloseHandle(h))return 0;
 if(image[0]!='B'||image[1]!='M'||word(image+10)!=54||word(image+14)!=40||word(image+18)!=1095||word(image+22)!=612||image[26]!=1||image[27]||image[28]!=24||image[29]||word(image+30)!=0)return 0;
 for(i=0;i<sizeof image;i++){crc^=image[i];for(k=0;k<8;k++)crc=(crc>>1)^((0u-(crc&1u))&0xedb88320u);}return ~crc==0xe39e73c4u;
}
static U32 rgb(int r,int g,int b){return (U32)r|((U32)g<<8)|((U32)b<<16);}
static void render(H dc){if(!background_dc){RECT r={0,0,800,480};H brush;
 background_dc=CreateCompatibleDC(dc);background_bitmap=CreateCompatibleBitmap(dc,800,480);
 if(!background_dc||!background_bitmap)return;background_old=SelectObject(background_dc,background_bitmap);
 brush=CreateSolidBrush(rgb(1,7,18));FillRect(background_dc,&r,brush);DeleteObject(brush);
 StretchDIBits(background_dc,0,16,800,447,0,0,1095,612,image+54,image+14,0,0x00cc0020);
 }BitBlt(memdc,0,0,800,480,background_dc,0,0,0x00cc0020);
 /* Trails remain outside the central logo/text band. The image/heron does
  * not translate, scale or rotate with animation. */
 int lane,j;for(lane=0;lane<6;lane++){int x=(int)((frame*12u+lane*137u)%1000u)-140;int y=lane<3?33+lane*32:367+(lane-3)*32;
  for(j=0;j<7;j++){int xx=x-j*13,yy=y+j%2,level=(7-j)*22;if(yy>=60&&yy<=430&&xx+35>=230&&xx<=620)continue;
   H pen=CreatePen(0,j?2:3,rgb(10,level/2+70,level+80)),old=SelectObject(memdc,pen);MoveToEx(memdc,xx,yy,0);LineTo(memdc,xx+35,yy);SelectObject(memdc,old);DeleteObject(pen);}
 }
 BitBlt(dc,0,0,800,480,memdc,0,0,0x00cc0020);
}
static void finish(int accepted){if(finished)return;finished=1;if(app){KillTimer(app,1);DestroyWindow(app);app=0;}
 if(accepted&&valid()&&GetForegroundWindow()==agree){H button=agree_button();
  if(button&&IsWindowEnabled(button)){
   /* Original DMBUTTONEX mouse-down handler applies both native disabled
    * gates before sending its own Agree command. Never forge that command. */
   int down=PostMessageW(button,0x201,1,(36u<<16)|89u);int up=PostMessageW(button,0x202,0,(36u<<16)|89u);accept_sent=down&&up;
   trace(accept_sent?L("Normal OEM Agree mouse down/up queued once; native readiness gate remains authoritative."):L("Normal Agree mouse delivery failed; OEM screen left unchanged."));
   if(accept_sent){U32 wait=GetTickCount();int confirmed=0;while(GetTickCount()-wait<800u){U32 pid=0;H front=GetForegroundWindow();
    if((!IsWindow(agree)||!IsWindowVisible(agree))&&front&&front!=agree){GetWindowThreadProcessId(front,&pid);if(pid==agree_pid){confirmed=1;break;}}
    if(front&&front!=agree){GetWindowThreadProcessId(front,&pid);if(pid!=agree_pid)break;}Sleep(50);
   }trace(confirmed?L("OEM Caution closed and navigation foreground confirmed."):L("OEM did not confirm Agree; no retry, normal screen remains available."));}
  }else trace(L("OEM Agree child unavailable or disabled; normal screen remains available."));
 }else trace(L("Splash closed without OEM acceptance."));PostQuitMessage(0);}
static int proc(H h,U32 m,U32 w,U32 l){(void)w;(void)l;
 if(m==0xf){unsigned char ps[64] __attribute__((aligned(8)));H dc=BeginPaint(h,ps);if(asset_ok&&memdc)render(dc);EndPaint(h,ps);return 0;}
 if(m==0x113){H front=GetForegroundWindow();if(!valid()||(front!=app&&front!=agree)){finish(0);return 0;}if(GetTickCount()-started>=4000){finish(1);return 0;}frame++;InvalidateRect(h,0,0);return 0;}
 if(m==0x2){PostQuitMessage(0);return 0;}return DefWindowProcW(h,m,w,l);
}
void CollectorEntry(void){H thread;WC c={0};MSG message;
 boot_started=GetTickCount();
 thread=CreateThread(0,0,fuse,0,0,0);if(!thread){ExitProcess(1);return;}
 selfprocess=OpenProcess(1,0,GetProcessIdOfThread(thread));CloseHandle(thread);if(!selfprocess){ExitProcess(1);return;}
 log_open();trace(L("Azera USB heron splash: prefetch image, then wait up to30seconds for exact navigation Agree."));
 if(!load_asset()){trace(L("Image missing, changed or unreadable; no overlay shown."));ExitProcess(3);return;}asset_ok=1;
 do{agree=FindWindowW(L("DMCONTAINER"),L("CAU_000"));agree_pid=0;if(agree)GetWindowThreadProcessId(agree,&agree_pid);
  if(valid()&&GetForegroundWindow()==agree&&owner()&&agree_button())break;
  agree=0;if(GetTickCount()-boot_started>=30000u){trace(L("Exact Agree did not become ready; no overlay or action."));ExitProcess(2);return;}Sleep(100);
 }while(1);
 trace(L("Validated foreground HMA2Navi Caution Agree; showing standalone overlay."));
 instance=GetModuleHandleW(0);c.proc=(void*)proc;c.instance=instance;c.name=L("AzeraHeronSplash");if(!RegisterClassW(&c)){ExitProcess(5);return;}
 started=GetTickCount();overlay_started=started;overlay_phase=1;
 app=CreateWindowExW(0,L("AzeraHeronSplash"),L("Heron"),0x90000000u,0,0,800,480,0,0,instance,0);if(!app){ExitProcess(6);return;}
 /* Compatible backing surface is created only for our own overlay. */
 {unsigned char ps[64] __attribute__((aligned(8)));H dc=BeginPaint(app,ps);memdc=CreateCompatibleDC(dc);bitmap=CreateCompatibleBitmap(dc,800,480);if(memdc&&bitmap)oldbitmap=SelectObject(memdc,bitmap);EndPaint(app,ps);}
 if(!memdc||!bitmap){finish(0);ExitProcess(7);return;}SetWindowPos(app,(H)-1,0,0,800,480,0x10);
 if(!SetTimer(app,1,40,0)){finish(0);ExitProcess(7);return;}trace(L("Overlay shown; four-second animation, eight-second hard process fuse."));
 while(GetMessageW(&message,0,0,0)>0){TranslateMessage(&message);DispatchMessageW(&message);}
 if(background_dc){SelectObject(background_dc,background_old);if(background_bitmap)DeleteObject(background_bitmap);DeleteDC(background_dc);}if(memdc){SelectObject(memdc,oldbitmap);DeleteObject(bitmap);DeleteDC(memdc);}if(logh!=BAD)CloseHandle(logh);ExitProcess(0);
}
void __aeabi_memclr4(void*p,U32 n){volatile unsigned char*s=p;while(n--)*s++=0;}
