
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
typedef struct{H hwnd;U32 msg,wp,lp,time;int x,y;} MSG;
typedef struct{U32 style;void*proc;int cls,win;H instance,icon,cursor,brush;const W*menu,*name;} WC;
extern H LoadLibraryW(const W*);
extern void*GetProcAddressW(H,const W*);
extern H GetModuleHandleW(const W*);
extern int RegisterClassW(const void*);
extern H CreateWindowExW(U32,const W*,const W*,U32,int,int,int,int,H,H,H,void*);
extern H GetWindow(H,U32);
extern int SendMessageW(H,U32,U32,U32);
extern int GetMessageW(MSG*,H,U32,U32);
extern int TranslateMessage(const MSG*);
extern int DispatchMessageW(const MSG*);
extern int DefWindowProcW(H,U32,U32,U32);
extern void PostQuitMessage(int);
extern void OutputDebugStringW(const W*);
extern void ExitThread(U32);
static int hostproc(H h,U32 m,U32 w,U32 l){if(m==2)PostQuitMessage(0);return DefWindowProcW(h,m,w,l);}
void CollectorEntry(void){WC c={0};MSG message={0};H host,scene,button;int(*callback)(const MSG*);
 c.instance=GetModuleHandleW(0);c.brush=(H)6;c.name=L("GMarketPreviewHost");c.proc=(void*)hostproc;
 if(!RegisterClassW(&c)){ExitThread(1);return;}
 host=CreateWindowExW(0,c.name,L("IDC_SHOT_HMIRADIO"),0x90000000,0,0,800,480,0,0,c.instance,0);
 scene=LoadLibraryW(L("\\DiskA\\__homebrew_test\\AzeraScene.dll"));
 callback=scene?(void*)GetProcAddressW(scene,L("MatM_WndProc")):0;
 if(!host||!callback){OutputDebugStringW(L("GM PREVIEW: exact scene load failed"));ExitThread(2);return;}
 message.hwnd=host;callback(&message);button=GetWindow(host,5);
 if(!button){OutputDebugStringW(L("GM PREVIEW: Homebrew entry missing"));ExitThread(3);return;}
 SendMessageW(button,0x202,0,0);OutputDebugStringW(L("GM PREVIEW: exact packaged scene opened; no phone fixture"));
 while(GetMessageW(&message,0,0,0)>0){callback(&message);TranslateMessage(&message);DispatchMessageW(&message);}
 ExitThread(0);
}
