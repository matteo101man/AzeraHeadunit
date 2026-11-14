/* OEM-supported optional MatMessage callback. Never patches OEM code or MSG.
 * GUI is parented to the existing AV application's frame; no controller I/O. */
typedef unsigned int U32;typedef unsigned short W;typedef void *H;
#define L(s) ((const W*)L##s)
extern H GetModuleHandleW(const W*);
extern void *GetProcAddressW(H,const W*);
extern U32 RegisterClassW(const void*);
extern H CreateWindowExW(U32,const W*,const W*,U32,int,int,int,int,H,H,H,void*);
extern int DefWindowProcW(H,U32,U32,U32);
extern int DestroyWindow(H);
extern int IsWindow(H);
extern int IsWindowVisible(H);
extern H GetParent(H);
extern U32 GetWindowThreadProcessId(H,U32*);
extern int GetClientRect(H,void*);
extern int SetWindowPos(H,H,int,int,int,int,U32);
extern H BeginPaint(H,void*);
extern int EndPaint(H,const void*);
extern int DrawTextW(H,const W*,int,void*,U32);
extern int SetBkMode(H,int);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern U32 GetLastError(void);
typedef struct{U32 style;void*proc;int cls,win;H instance,icon,cursor,brush;const W*menu,*name;} WC;
typedef struct{int left,top,right,bottom;} RECT;
typedef struct{H hwnd;U32 msg,wp,lp,time;int x,y;} MSG;
static H instance,button,app,parent;static U32 creating,registered,disabled;
static H logh=(H)0xffffffffu;static U32 triedlog;
static void logline(const W*s){U32 n=0,w;while(s[n])n++;if(logh!=(H)0xffffffffu){WriteFile(logh,s,n*2,&w,0);WriteFile(logh,L("\r\n"),4,&w,0);FlushFileBuffers(logh);}}
static void startlog(void){W p[80];const W*stem=L("\\DiskB\\Azera-menu-runtime-");const W*hex=L("0123456789ABCDEF");U32 n=0,i,j,w;unsigned char bom[2]={255,254};while(stem[n]){p[n]=stem[n];n++;}
 for(i=1;i<1000;i++){for(j=0;j<8;j++)p[n+j]=hex[(i>>(28-j*4))&15];for(j=0;j<5;j++)p[n+8+j]=L(".txt")[j];logh=CreateFileW(p,0x40000000u,1,0,1,0x80,0);if(logh!=(H)0xffffffffu)break;if(GetLastError()!=80&&GetLastError()!=183)break;}
 if(logh!=(H)0xffffffffu){WriteFile(logh,bom,2,&w,0);logline(L("MatM_WndProc invoked by OEM menu loop."));}}
volatile U32 menu_app_version=2;
static int usable(H h,RECT*r,U32 expectedpid){U32 pid=0;return h&&IsWindow(h)&&IsWindowVisible(h)&&GetWindowThreadProcessId(h,&pid)&&pid==expectedpid&&GetClientRect(h,r)&&r->right-r->left>=400&&r->bottom-r->top>=240;}
static H menuframe(const MSG*message,RECT*r){H module,h,best=0;RECT candidate;U32 n,pid=0;H(*getparent)(void);
 /* GetMessage selected this HWND from the OEM thread's own queue. Require
  * the chosen parent to belong to the same process as that queued window. */
 if(!message->hwnd||!IsWindow(message->hwnd)||!GetWindowThreadProcessId(message->hwnd,&pid)||!pid)return 0;
 module=GetModuleHandleW(L("osapi.dll"));
 if(module){getparent=(H(*)(void))GetProcAddressW(module,L("osGetMainFrameWnd"));if(getparent){h=getparent();if(usable(h,r,pid))return h;}}
 /* This OEM message is about to be dispatched. Select only a visible,
  * sufficiently large window in THIS process, never Explorer/other apps. */
 h=message->hwnd;for(n=0;h&&n<16;n++){if(!IsWindow(h))break;if(usable(h,&candidate,pid)){best=h;*r=candidate;}h=GetParent(h);}return best;
}
static U32 current_screen;
static void showapp(U32 screen);
static int appproc(H h,U32 m,U32 w,U32 l){(void)l;
if(m==0x10){DestroyWindow(h);app=0;return 0;}
if(m==2){app=0;return 0;}
if(m==0x111){switch(current_screen){
case 0: switch(w&65535){
case 12:
showapp(1);return 0;
case 13:
DestroyWindow(h);app=0;return 0;
}break;
case 1: switch(w&65535){
case 12:
showapp(0);return 0;
}break;
}}return DefWindowProcW(h,m,w,l);}
static void showapp(U32 screen){if(app&&IsWindow(app)){DestroyWindow(app);app=0;}current_screen=screen;
app=CreateWindowExW(0,L("AzeraMenuAppWindow"),L("Azera Homebrew"),0x50000000,0,0,800,480,parent,0,instance,0);if(!app)return;
logline(L("APP window created from Homebrew button."));switch(screen){
case 0:
CreateWindowExW(0,L("STATIC"),L("Azera Homebrew"),0x50000000,32,30,720,50,app,(H)10,instance,0);
CreateWindowExW(0,L("STATIC"),L("Your app runs here. Edit this project on your computer."),0x50000000,32,100,720,80,app,(H)11,instance,0);
CreateWindowExW(0,L("BUTTON"),L("Open settings"),0x50000000,32,220,350,70,app,(H)12,instance,0);
CreateWindowExW(0,L("BUTTON"),L("Return to Hyundai"),0x50000000,418,220,350,70,app,(H)13,instance,0);
break;
case 1:
CreateWindowExW(0,L("STATIC"),L("Homebrew settings"),0x50000000,32,30,720,50,app,(H)10,instance,0);
CreateWindowExW(0,L("STATIC"),L("This transition is executed by the compiled ARM DLL."),0x50000000,32,100,720,80,app,(H)11,instance,0);
CreateWindowExW(0,L("BUTTON"),L("Back"),0x50000000,32,350,350,70,app,(H)12,instance,0);
break;
}}
static void openapp(void){if(!app||!IsWindow(app))showapp(0);}
static int buttonproc(H h,U32 m,U32 w,U32 l){
 if(m==0x202){openapp();return 0;}
 if(m==0x100&&(w==13||w==32)){openapp();return 0;}
 if(m==0xf){unsigned char ps[64] __attribute__((aligned(8)))={0};RECT r;H dc=BeginPaint(h,ps);if(dc){GetClientRect(h,&r);SetBkMode(dc,1);DrawTextW(dc,L("Homebrew"),-1,&r,0x25);EndPaint(h,ps);}return 0;}
 if(m==2){button=0;return 0;}return DefWindowProcW(h,m,w,l);
}
__attribute__((used)) U32 DllEntry(H h,U32 why,void*reserved){(void)reserved;if(why==1)instance=h;if(why==0&&logh!=(H)0xffffffffu){CloseHandle(logh);logh=(H)0xffffffffu;}return 1;}
__attribute__((used)) int MatM_WndProc(const MSG *message){RECT r;WC c={0};
 if(!message||disabled||creating||button)return 0;
 if(!triedlog){triedlog=1;startlog();}
 parent=menuframe(message,&r);if(!parent)return 0;
 creating=1;
 logline(L("OEM main frame exists and has sufficient size."));
 if(!registered){c.instance=instance;c.brush=(H)16;c.name=L("AzeraMenuAppButton");c.proc=(void*)buttonproc;
  if(!RegisterClassW(&c)){logline(L("ERROR registering menu button class."));disabled=1;creating=0;return 0;}
  c.brush=(H)6;c.name=L("AzeraMenuAppWindow");c.proc=(void*)appproc;
  if(!RegisterClassW(&c)){logline(L("ERROR registering app class."));disabled=1;creating=0;return 0;}registered=1;}
 button=CreateWindowExW(0,L("AzeraMenuAppButton"),L("Homebrew"),0x50810000,r.right-150,r.bottom-52,140,44,parent,0,instance,0);
 if(!button){disabled=1;logline(L("ERROR creating Homebrew button."));}else logline(L("BUTTON child window created on OEM main frame."));creating=0;return 0;
}
