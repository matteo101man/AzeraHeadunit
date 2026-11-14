/* Separate CE helper. Operates only on existing windows; no shell/process start. */
typedef unsigned int U32; typedef unsigned short W; typedef void *H;
#define L(s) ((const W*)L##s)
extern H FindWindowW(const W*,const W*);
extern int IsWindow(H);
extern int IsWindowVisible(H);
extern H GetForegroundWindow(void);
extern H GetParent(H);
extern H GetWindow(H,U32);
extern U32 GetWindowThreadProcessId(H,U32*);
extern int GetWindowTextW(H,W*,int);
extern int ShowWindow(H,int);
extern int SetForegroundWindow(H);
extern H GetModuleHandleW(const W*);
extern U32 RegisterClassW(const void*);
extern H CreateWindowExW(U32,const W*,const W*,U32,int,int,int,int,H,H,H,void*);
extern int DefWindowProcW(H,U32,U32,U32);
extern int DestroyWindow(H);
extern int GetMessageW(void*,H,U32,U32);
extern int TranslateMessage(const void*);
extern int DispatchMessageW(const void*);
extern void PostQuitMessage(int);
extern int MessageBoxW(H,const W*,const W*,U32);
extern W *GetCommandLineW(void);
extern U32 GetFileAttributesW(const W*);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern U32 GetLastError(void);
typedef struct {U32 style;void*proc;int cls,win;H instance,icon,cursor,brush;const W*menu,*name;} WC;
typedef struct {H hwnd;U32 msg,wp,lp,time;int x,y;} MSG;
static H saved_owner,desktop,taskbar,return_window;static U32 saved_pid;static int taskbar_was_visible,desktop_was_visible;
static H logfile=(H)0xffffffffu;
static void note(const W*s){U32 n=0,w;while(s[n])n++;if(logfile!=(H)0xffffffffu){WriteFile(logfile,s,n*2,&w,0);WriteFile(logfile,L("\r\n"),4,&w,0);FlushFileBuffers(logfile);}}
static void openlog(void){W path[100];const W*stem=L("\\DiskB\\Azera-ce-access-runtime-");const W*hex=L("0123456789ABCDEF");U32 n=0,i,j,e,w;unsigned char bom[2]={255,254};
 while(stem[n]){path[n]=stem[n];n++;}for(i=1;i<10000;i++){for(j=0;j<8;j++)path[n+j]=hex[(i>>(28-j*4))&15];for(j=0;j<5;j++)path[n+8+j]=L(".txt")[j];
 if(GetFileAttributesW(path)!=0xffffffffu)continue;logfile=CreateFileW(path,0x40000000u,1,0,1,0x80,0);if(logfile!=(H)0xffffffffu)break;e=GetLastError();if(e!=80&&e!=183&&GetFileAttributesW(path)==0xffffffffu)return;}
 if(logfile!=(H)0xffffffffu){WriteFile(logfile,bom,2,&w,0);note(L("CE desktop helper v1; existing windows only."));}}
static int text_same(const W*a,const W*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static int known_shot(H h){W t[80]={0};GetWindowTextW(h,t,80);return text_same(t,L("IDC_SHOT_HMIRADIO"))||text_same(t,L("IDC_SHOT_HMISOUND"))||text_same(t,L("IDC_SHOT_CHMICLOCKSETUP"));}
static int belongs(H h,U32 pid){U32 p=0;return h&&IsWindow(h)&&GetWindowThreadProcessId(h,&p)&&p==pid;}
static int allowed_tree(H h,U32 pid,U32 depth,U32*budget){H child;
 if(!*budget||depth>12||!belongs(h,pid))return 0;(*budget)--;
 if(known_shot(h))return 1;
 child=GetWindow(h,5);while(child&&*budget){if(allowed_tree(child,pid,depth+1,budget))return 1;child=GetWindow(child,2);}return 0;
}
/* The plugin passes an already identified OEM root HWND and PID. Direct launches
 * infer a root only from a known OEM shot; arbitrary foreground windows refuse. */
static H infer_owner(U32*outpid){H h=GetForegroundWindow(),root;U32 p=0,n;int found=0;
 if(!h||!GetWindowThreadProcessId(h,&p)||!p)return 0;
 root=h;for(n=0;h&&n<16;n++){if(known_shot(h))found=1;root=h;h=GetParent(h);}
 if(!found){h=GetWindow(root,5);for(n=0;h&&n<128;n++,h=GetWindow(h,2))if(belongs(h,p)&&known_shot(h)){found=1;break;}}
 if(!found)return 0;*outpid=p;return root;
}
int desktop_restore(void){H owner=saved_owner;U32 pid=saved_pid;
 if(!belongs(owner,pid))return 0;
 ShowWindow(owner,9);if(!SetForegroundWindow(owner))return 0;
 if(taskbar&&!taskbar_was_visible&&IsWindow(taskbar))ShowWindow(taskbar,0);
 if(desktop&&!desktop_was_visible&&IsWindow(desktop))ShowWindow(desktop,0);
 saved_owner=0;saved_pid=0;note(L("Hyundai window restored."));return 1;
}
/* 1=desktop revealed, 0=unavailable/refused. ShowWindow returns old visibility,
 * not success; never interpret it as a BOOL submission result. */
int desktop_launch(H owner,U32 ownerpid){U32 shellpid=0,budget=256,n;H ancestor;
 if(saved_owner)return 0;
 desktop=FindWindowW(L("DesktopExplorerWindow"),0);
 if(!desktop||!IsWindow(desktop)||!GetWindowThreadProcessId(desktop,&shellpid)||!shellpid)return 0;
 if(!owner){owner=infer_owner(&ownerpid);}
 if(!ownerpid||!belongs(owner,ownerpid)||ownerpid==shellpid||owner==desktop)return 0;
 if(!allowed_tree(owner,ownerpid,0,&budget))return 0;
 for(n=0;n<16;n++){ancestor=GetParent(owner);if(!ancestor)break;if(!belongs(ancestor,ownerpid))return 0;owner=ancestor;}
 if(n==16||!IsWindowVisible(owner))return 0;
 desktop_was_visible=IsWindowVisible(desktop);
 taskbar=FindWindowW(L("HHTaskBar"),0);taskbar_was_visible=taskbar&&IsWindowVisible(taskbar);
 saved_owner=owner;saved_pid=ownerpid;
 ShowWindow(desktop,5);ShowWindow(owner,6);
 if(!SetForegroundWindow(desktop)){desktop_restore();return 0;}
 if(taskbar&&IsWindow(taskbar))ShowWindow(taskbar,5);
 note(L("Existing CE desktop revealed; OEM frame minimized, processes retained."));
 return 1;
}
static int window_proc(H h,U32 msg,U32 wp,U32 lp){
 if(msg==0x111&&(wp&65535)==1){if(desktop_restore())DestroyWindow(h);else MessageBoxW(h,L("Hyundai window is unavailable. The OEM processes were left running."),L("CE desktop"),0);return 0;}
 if(msg==0x10){if(desktop_restore())DestroyWindow(h);return 0;}
 if(msg==2){PostQuitMessage(0);return 0;}return DefWindowProcW(h,msg,wp,lp);
}
static U32 decimal(const W**s){U32 n=0;while(**s>='0'&&**s<='9'){if(n>429496729u||(n==429496729u&&**s>'5'))return 0;n=n*10+(**s-'0');(*s)++;}return n;}
/* Optional command line: --owner <HWND decimal> <PID decimal>. */
static int arguments(H*out,U32*pid){const W*s=GetCommandLineW();if(!s)return 0;
 while(*s){if(s[0]=='-'&&s[1]=='-'&&s[2]=='o'&&s[3]=='w'&&s[4]=='n'&&s[5]=='e'&&s[6]=='r'&&s[7]==' '){s+=8;*out=(H)decimal(&s);if(!*out)return -1;while(*s==' ')s++;*pid=decimal(&s);if(!*pid||(*s&&*s!=' '))return -1;return 1;}s++;}return 0;
}
__attribute__((used)) void DesktopLaunchEntry(void){H owner=0,inst;U32 pid=0;WC wc={0};MSG msg;
 openlog();if(arguments(&owner,&pid)<0){note(L("Invalid owner arguments; no windows changed."));return;}inst=GetModuleHandleW(0);wc.proc=(void*)window_proc;wc.instance=inst;wc.name=L("AzeraCeReturn");
 if(!RegisterClassW(&wc)){MessageBoxW(0,L("Could not create the return control."),L("CE desktop"),0);return;}
 /* Create the return control before minimizing OEM so failures leave OEM visible. */
 return_window=CreateWindowExW(0x88,L("AzeraCeReturn"),L("CE desktop"),0,270,385,260,64,0,0,inst,0);
 if(!return_window)return;
 if(!CreateWindowExW(0,L("BUTTON"),L("Return to Hyundai"),0x50000000,4,4,252,56,return_window,(H)1,inst,0)){DestroyWindow(return_window);return;}
 if(!desktop_launch(owner,pid)){DestroyWindow(return_window);MessageBoxW(0,L("An existing CE desktop and a verified Hyundai window are required. Open this helper from its Hyundai button."),L("CE desktop unavailable"),0);return;}
 ShowWindow(return_window,5);if(!IsWindowVisible(return_window)){desktop_restore();DestroyWindow(return_window);note(L("Return control could not be shown; Hyundai restored."));return;}SetForegroundWindow(return_window);
 while(GetMessageW(&msg,0,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
 desktop_restore();note(L("Helper ended."));if(logfile!=(H)0xffffffffu)CloseHandle(logfile);
}
