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
extern int GetWindowTextW(H,W*,int);
extern H GetForegroundWindow(void);
extern H GetWindow(H,U32);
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
static int same(const W*a,const W*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static int entryshot(H h,RECT*r,U32 pid){W title[64]={0};
 if(!usable(h,r,pid))return 0;
 GetWindowTextW(h,title,64);
 return same(title,L("IDC_SHOT_HMIRADIO"))||same(title,L("IDC_SHOT_HMISOUND"))||same(title,L("IDC_SHOT_CHMICLOCKSETUP"));
}
static H menuframe(const MSG*message,RECT*r){H h,best=0;RECT candidate;U32 n,pid=0;
 if(!message->hwnd||!IsWindow(message->hwnd)||!GetWindowThreadProcessId(message->hwnd,&pid)||!pid)return 0;
 /* Only inspect windows in the media process, on the OEM callback thread.
  * Prefer the active shot; never parent to Navigation/Explorer/another app. */
 h=message->hwnd;for(n=0;h&&n<16;n++){if(!IsWindow(h))break;if(entryshot(h,r,pid))return h;h=GetParent(h);}
 h=GetForegroundWindow();if(entryshot(h,r,pid))return h;
 if(h)h=GetWindow(h,0);
 for(n=0;h&&n<64;n++,h=GetWindow(h,2))if(entryshot(h,r,pid))return h;
 /* Keep the existing verified fallback for initial Agree/main-frame access. */
 {H module=GetModuleHandleW(L("osapi.dll"));H(*getframe)(void);
  if(module){getframe=(H(*)(void))GetProcAddressW(module,L("osGetMainFrameWnd"));if(getframe){h=getframe();if(usable(h,r,pid))return h;}}}
 h=message->hwnd;for(n=0;h&&n<16;n++){if(!IsWindow(h))break;if(usable(h,&candidate,pid)){best=h;*r=candidate;}h=GetParent(h);}return best;
}
static int appproc(H h,U32 m,U32 w,U32 l){
 if(m==0x10||(m==0x111&&(w&65535)==1)){DestroyWindow(h);app=0;logline(L("APP closed; returned to Hyundai."));return 0;}
 if(m==2){app=0;return 0;}return DefWindowProcW(h,m,w,l);
}
static void openapp(void){H b;if(app&&IsWindow(app)){SetWindowPos(app,(H)0,0,0,0,0,0x43);return;}
 app=CreateWindowExW(0,L("AzeraMenuAppWindow"),L("Azera Homebrew App"),0x10c00000,80,65,640,340,parent,0,instance,0);if(!app)return;
 logline(L("APP window created from Homebrew button."));
 CreateWindowExW(0,L("STATIC"),L("Homebrew app launched from the Hyundai menu.\r\n\r\nThis window is supplied by our optional menu plugin.\r\nThe Hyundai radio and navigation files are unchanged.\r\n\r\nClose returns to the original menu."),0x50000000,20,35,580,160,app,0,instance,0);
 b=CreateWindowExW(0,L("BUTTON"),L("Return to Hyundai"),0x50000000,180,225,250,45,app,(H)1,instance,0);(void)b;
}
static int buttonproc(H h,U32 m,U32 w,U32 l){
 if(m==0x202){openapp();return 0;}
 if(m==0x100&&(w==13||w==32)){openapp();return 0;}
 if(m==0xf){unsigned char ps[64] __attribute__((aligned(8)))={0};RECT r;H dc=BeginPaint(h,ps);if(dc){GetClientRect(h,&r);
  shape(dc,1,0,0,r.right,r.bottom,10,rgb(1,13,27),rgb(0,175,246),2);
  shape(dc,1,3,3,r.right-6,r.bottom-6,8,rgb(1,13,27),rgb(24,72,109),1);
  {FONT f={0};H face,old;const W*name=L("HDBa1");int i;f.height=-26;f.weight=400;f.quality=4;for(i=0;name[i]&&i<31;i++)f.face[i]=name[i];face=CreateFontIndirectW(&f);old=face?SelectObject(dc,face):0;SetBkMode(dc,1);SetTextColor(dc,rgb(229,229,244));DrawTextW(dc,L("Homebrew"),-1,&r,0x25);if(face){SelectObject(dc,old);DeleteObject(face);}}
  EndPaint(h,ps);}return 0;}
 if(m==2){button=0;return 0;}return DefWindowProcW(h,m,w,l);
}
__attribute__((used)) U32 DllEntry(H h,U32 why,void*reserved){(void)reserved;if(why==1)instance=h;if(why==0&&logh!=(H)0xffffffffu){CloseHandle(logh);logh=(H)0xffffffffu;}return 1;}
__attribute__((used)) int MatM_WndProc(const MSG *message){RECT r;WC c={0};
 if(!message||disabled||creating||(app&&IsWindow(app)))return 0;
 if(!triedlog){triedlog=1;startlog();}
 {H candidate=menuframe(message,&r);if(!candidate)return 0;
  if(button&&IsWindow(button)&&candidate==parent)return 0;
  if(button&&IsWindow(button))DestroyWindow(button);button=0;parent=candidate;}
 creating=1;
 logline(L("OEM main frame exists and has sufficient size."));
 if(!registered){c.instance=instance;c.brush=(H)16;c.name=L("AzeraMenuAppButton");c.proc=(void*)buttonproc;
  if(!RegisterClassW(&c)){logline(L("ERROR registering menu button class."));disabled=1;creating=0;return 0;}
  c.brush=(H)6;c.name=L("AzeraMenuAppWindow");c.proc=(void*)appproc;
  if(!RegisterClassW(&c)){logline(L("ERROR registering app class."));disabled=1;creating=0;return 0;}registered=1;}
 button=CreateWindowExW(0,L("AzeraMenuAppButton"),L("Homebrew"),0x50810000,r.right-248,12,148,48,parent,0,instance,0);
 if(!button){disabled=1;logline(L("ERROR creating Homebrew button."));}else logline(L("BUTTON child window created on OEM main frame."));creating=0;return 0;
}
