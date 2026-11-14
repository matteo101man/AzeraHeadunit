/* OEM-supported optional MatMessage callback. Never patches OEM code or MSG.
 * GUI is parented to the existing AV application's frame; no controller I/O. */
typedef unsigned int U32;typedef unsigned short W;typedef void *H;
void __aeabi_memclr4(void*p,U32 n){volatile unsigned char*s=p;while(n--)*s++=0;}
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
extern U32 GetFileAttributesW(const W*);
typedef struct{U32 style;void*proc;int cls,win;H instance,icon,cursor,brush;const W*menu,*name;} WC;
typedef struct{int left,top,right,bottom;} RECT;
typedef struct{H hwnd;U32 msg,wp,lp,time;int x,y;} MSG;
extern int ReadFile(H,void*,U32,U32*,void*);
extern H LoadLibraryW(const W*);
extern int FreeLibrary(H);
extern int MessageBoxW(H,const W*,const W*,U32);
extern int PostMessageW(H,U32,U32,U32);
extern int ShowWindow(H,int);
extern int GetClassNameW(H,W*,int);
static H instance,button,parent,module;static U32 disabled,creating,registered;static int(*scene)(const MSG*);
__attribute__((used)) volatile U32 safe_loader_version=1;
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

#include "splash-launcher.c"
static unsigned char verify_buffer[4096] __attribute__((aligned(8)));
#include "scene-identity.h"
static int verified(void){H h;U32 n,total=0,crc=0xffffffffu,i,j;int ok=1;
 h=CreateFileW(L("\\DiskA3\\GMarket-v2\\AzeraScene.dll"),0x80000000u,1,0,3,0x80,0);if(h==(H)0xffffffffu)return 0;
 while(total<=SCENE_SIZE){if(!ReadFile(h,verify_buffer,sizeof verify_buffer,&n,0)){ok=0;break;}if(!n)break;total+=n;
 for(i=0;i<n;i++){crc^=verify_buffer[i];for(j=0;j<8;j++)crc=(crc>>1)^((0u-(crc&1))&0xedb88320u);}}
 if(!CloseHandle(h))ok=0;return ok&&total==SCENE_SIZE&&~crc==SCENE_CRC;
}
static void activate(void){MSG m={0};H child;W cls[64],title[64];U32 n=0;
 if(!scene){if(!verified()){MessageBoxW(button,L("Homebrew app is absent or failed verification. Hyundai stays available. Run GMarketManage from the CE recovery desktop to repair; no file was changed."),L("Homebrew"),0);return;}
 module=LoadLibraryW(L("\\DiskA3\\GMarket-v2\\AzeraScene.dll"));if(!module){MessageBoxW(button,L("Homebrew could not load. Hyundai stays available."),L("Homebrew"),0);return;}
 scene=(void*)GetProcAddressW(module,L("MatM_WndProc"));if(!scene){FreeLibrary(module);module=0;MessageBoxW(button,L("Homebrew entry point is missing. Hyundai stays available."),L("Homebrew"),0);return;}}
 m.hwnd=parent;m.msg=0x8000;scene(&m);
 child=GetWindow(parent,5);while(child&&n++<128){cls[0]=title[0]=0;GetClassNameW(child,cls,64);GetWindowTextW(child,title,64);if(same(cls,L("AzeraMenuAppButton"))&&same(title,L("Homebrew"))){ShowWindow(button,0);PostMessageW(child,0x202,0,0);return;}child=GetWindow(child,2);}
 MessageBoxW(button,L("App loaded but its entry button was not found. Return to Hyundai and try Radio or Sound."),L("Homebrew"),0);
}
static int launcherproc(H h,U32 m,U32 w,U32 l){if(m==0x202||(m==0x100&&(w==13||w==32))){activate();return 0;}
 if(m==0xf){unsigned char paint[64] __attribute__((aligned(8)));RECT r;H dc=BeginPaint(h,paint);GetClientRect(h,&r);SetBkMode(dc,1);DrawTextW(dc,L("Homebrew"),-1,&r,0x25);EndPaint(h,paint);return 0;}
 if(m==2){if(h==button)button=0;return 0;}return DefWindowProcW(h,m,w,l);}
__attribute__((used)) U32 DllEntry(H h,U32 reason,void*unused){(void)unused;if(reason==1)instance=h;return 1;}
__attribute__((used)) int MatM_WndProc(const MSG*m){RECT r;WC c={0};H candidate;
 if(scene){splash_launch_poll();return scene(m);}if(!m||disabled||creating)return 0;
 candidate=menuframe(m,&r);if(!candidate)return 0;splash_launch_poll();if(button&&IsWindow(button)&&candidate==parent)return 0;
 creating=1;if(button&&IsWindow(button))DestroyWindow(button);button=0;parent=candidate;
 if(!registered){c.instance=instance;c.brush=(H)16;c.name=L("AzeraSafeMenuLauncher");c.proc=(void*)launcherproc;
 if(!RegisterClassW(&c)){disabled=1;creating=0;return 0;}registered=1;}
 button=CreateWindowExW(0,c.name?c.name:L("AzeraSafeMenuLauncher"),L("Homebrew"),0x50810000,r.right-248,12,148,48,parent,0,instance,0);
 creating=0;return 0;}
