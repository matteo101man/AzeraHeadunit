/* CE desktop helper v2. Normal car boot never starts the CE shell (Init Launch50 is empty),
 * so when no DesktopExplorerWindow exists the helper starts \Windows\explorer.exe once and
 * keeps it hidden after Return. It never terminates or restarts Hyundai processes. */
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
extern W *GetCommandLineW(void);
extern U32 GetFileAttributesW(const W*);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern U32 GetLastError(void);
extern void OutputDebugStringW(const W*);
extern U32 SetTimer(H,U32,U32,void*);
extern int KillTimer(H,U32);
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern void Sleep(U32);
extern H BeginPaint(H,void*);
extern int EndPaint(H,const void*);
extern int FillRect(H,const void*,H);
extern H CreateSolidBrush(U32);
extern int DeleteObject(H);
extern H SelectObject(H,H);
extern int SetBkMode(H,int);
extern U32 SetTextColor(H,U32);
extern int DrawTextW(H,const W*,int,void*,U32);
extern H CreateFontIndirectW(const void*);
extern int InvalidateRect(H,const void*,int);
extern int GetClientRect(H,void*);
extern H SetCapture(H);
extern int ReleaseCapture(void);
extern int PostMessageW(H,U32,U32,U32);
extern int TerminateProcess(H,U32);
typedef struct {U32 style;void*proc;int cls,win;H instance,icon,cursor,brush;const W*menu,*name;} WC;
typedef struct {H hwnd;U32 msg,wp,lp,time;int x,y;} MSG;
static H saved_owner,desktop,taskbar,return_window;static U32 saved_pid;static int taskbar_was_visible,desktop_was_visible;
static H requested_owner;static U32 requested_pid,transition_pending;
static H logfile=(H)0xffffffffu;static int shell_started;static H shell_process;static H fonts[2];
static void note(const W*s){U32 n=0,w;OutputDebugStringW(s);OutputDebugStringW(L("\r\n"));while(s[n])n++;if(logfile!=(H)0xffffffffu){WriteFile(logfile,s,n*2,&w,0);WriteFile(logfile,L("\r\n"),4,&w,0);FlushFileBuffers(logfile);}}
static void openlog(void){W path[100];const W*stem=L("\\DiskB\\Azera-ce-access-runtime-");const W*hex=L("0123456789ABCDEF");U32 n=0,i,j,e,w;unsigned char bom[2]={255,254};
 while(stem[n]){path[n]=stem[n];n++;}for(i=1;i<10000;i++){for(j=0;j<8;j++)path[n+j]=hex[(i>>(28-j*4))&15];for(j=0;j<5;j++)path[n+8+j]=L(".txt")[j];
 if(GetFileAttributesW(path)!=0xffffffffu)continue;logfile=CreateFileW(path,0x40000000u,1,0,1,0x80,0);if(logfile!=(H)0xffffffffu)break;e=GetLastError();if(e!=80&&e!=183&&GetFileAttributesW(path)==0xffffffffu)return;}
 if(logfile!=(H)0xffffffffu){WriteFile(logfile,bom,2,&w,0);note(L("CE desktop helper v2; starts explorer.exe only if no CE shell exists."));}}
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
 note(L("PHASE restore owner begin."));
 ShowWindow(owner,5);if(!IsWindowVisible(owner)||!SetForegroundWindow(owner))return 0;
 if(taskbar&&!taskbar_was_visible&&IsWindow(taskbar))ShowWindow(taskbar,0);
 if(desktop&&!desktop_was_visible&&IsWindow(desktop))ShowWindow(desktop,0);
 saved_owner=0;saved_pid=0;note(L("Hyundai window restored."));
 /* The shell re-shows its taskbar over Hyundai; close the one this helper started so the car
  * is back in its normal no-shell state. A shell that already existed is left running. */
 if(shell_process){if(TerminateProcess(shell_process,0))note(L("Helper-started CE shell closed."));else note(L("Helper-started CE shell could not be closed."));
  CloseHandle(shell_process);shell_process=0;shell_started=0;desktop=0;taskbar=0;}
 return 1;
}
/* 1=desktop revealed, 0=unavailable/refused. ShowWindow returns old visibility,
 * not success; never interpret it as a BOOL submission result. */
/* Normal boot has no CE shell. Start the ROM explorer once and wait up to 10 s for its desktop. */
static H start_shell(void){U32 pi[4]={0,0,0,0},i;H found;
 note(L("PHASE no CE shell running; starting \\Windows\\explorer.exe."));
 if(!CreateProcessW(L("\\Windows\\explorer.exe"),0,0,0,0,0,0,0,0,pi)){note(L("explorer.exe could not be started."));return 0;}
 if(pi[1])CloseHandle((H)pi[1]);shell_process=(H)pi[0];
 for(i=0;i<100;i++){found=FindWindowW(L("DesktopExplorerWindow"),0);if(found){shell_started=1;note(L("PHASE CE shell started by helper."));return found;}Sleep(100);}
 note(L("explorer.exe started but no desktop window appeared within 10 s."));return 0;
}
int desktop_launch(H owner,U32 ownerpid){U32 shellpid=0,budget=256,n;H ancestor;
 if(saved_owner)return 0;
 /* Validate the Hyundai owner before starting anything. */
 if(!owner){owner=infer_owner(&ownerpid);}
 if(!ownerpid||!belongs(owner,ownerpid))return 0;
 if(!allowed_tree(owner,ownerpid,0,&budget))return 0;
 for(n=0;n<16;n++){ancestor=GetParent(owner);if(!ancestor)break;if(!belongs(ancestor,ownerpid))return 0;owner=ancestor;}
 if(n==16||!IsWindowVisible(owner))return 0;
 desktop=FindWindowW(L("DesktopExplorerWindow"),0);
 if(!desktop)desktop=start_shell();
 if(!desktop||!IsWindow(desktop)||!GetWindowThreadProcessId(desktop,&shellpid)||!shellpid)return 0;
 if(ownerpid==shellpid||owner==desktop)return 0;
 /* A shell the helper started is put away again on Return. */
 desktop_was_visible=shell_started?0:IsWindowVisible(desktop);
 taskbar=FindWindowW(L("HHTaskBar"),0);taskbar_was_visible=!shell_started&&taskbar&&IsWindowVisible(taskbar);
 saved_owner=owner;saved_pid=ownerpid;
 note(L("PHASE hide OEM begin."));
 ShowWindow(owner,0);
 note(L("PHASE hide OEM returned."));
 if(IsWindowVisible(owner)){note(L("OEM hide refused; restoring window."));desktop_restore();return 0;}
 note(L("PHASE shell ShowWindow begin."));ShowWindow(desktop,5);note(L("PHASE shell ShowWindow returned."));
 note(L("PHASE shell foreground begin."));
 if(!SetForegroundWindow(desktop)){desktop_restore();return 0;}
 note(L("PHASE shell foreground returned."));
 if(taskbar&&IsWindow(taskbar))ShowWindow(taskbar,5);
 note(L("Existing CE desktop revealed; OEM frame hidden, processes retained."));
 return 1;
}
/* G Market style: dark panel, teal accent, large touch targets, topmost, left of x=740. */
#define RGB(r,g,b) ((U32)(r)|((U32)(g)<<8)|((U32)(b)<<16))
static void fill(H dc,int x,int y,int w,int h,U32 c){int r[4];H b=CreateSolidBrush(c);r[0]=x;r[1]=y;r[2]=x+w;r[3]=y+h;if(b){FillRect(dc,r,b);DeleteObject(b);}}
static void text(H dc,const W*s,int x,int y,int w,int h,int f,U32 c,U32 flags){int r[4];H old=fonts[f]?SelectObject(dc,fonts[f]):0;r[0]=x;r[1]=y;r[2]=x+w;r[3]=y+h;SetBkMode(dc,1);SetTextColor(dc,c);DrawTextW(dc,s,-1,r,flags);if(old)SelectObject(dc,old);}
static void makefonts(void){int i,j;const W*face=L("HDBa1");for(i=0;i<2;i++)if(!fonts[i]){unsigned char lf[92];for(j=0;j<92;j++)lf[j]=0;*(int*)lf=i?-17:-23;*(int*)(lf+16)=i?400:700;lf[26]=4;for(j=0;face[j];j++)((W*)(lf+28))[j]=face[j];fonts[i]=CreateFontIndirectW(lf);}}
static int card_pressed;
static int card_proc(H h,U32 m,U32 w,U32 l){int r[4];
 if(m==0x14)return 1;
 if(m==0x201){card_pressed=1;SetCapture(h);InvalidateRect(h,0,0);return 0;}
 if(m==0x202){int x=(short)(l&65535),y=(short)(l>>16),was=card_pressed;card_pressed=0;ReleaseCapture();InvalidateRect(h,0,0);GetClientRect(h,r);
  if(was&&x>=0&&y>=0&&x<r[2]&&y<r[3])PostMessageW(return_window,0x111,1,0);return 0;}
 if(m==0xf){unsigned char ps[64] __attribute__((aligned(8)));H dc=BeginPaint(h,ps);GetClientRect(h,r);
  fill(dc,0,0,r[2],r[3],card_pressed?RGB(34,65,78):RGB(23,40,57));fill(dc,0,0,6,r[3],RGB(77,224,198));
  text(dc,L("Return to Hyundai"),6,0,r[2]-6,r[3],0,RGB(239,248,255),0x25);EndPaint(h,ps);return 0;}
 return DefWindowProcW(h,m,w,l);}
/* Replaces MessageBoxW, which the topmost Hyundai screen covered. Tap anywhere to close. */
static const W*notice_text;static volatile int notice_done;
static int notice_proc(H h,U32 m,U32 w,U32 l){
 if(m==0x14)return 1;
 if(m==0xf){unsigned char ps[64] __attribute__((aligned(8)));H dc=BeginPaint(h,ps);
  fill(dc,0,0,560,260,RGB(16,31,46));fill(dc,0,0,560,4,RGB(77,224,198));fill(dc,24,20,4,30,RGB(77,224,198));
  text(dc,L("CE desktop"),38,16,500,36,0,RGB(239,248,255),0x20);text(dc,notice_text,24,62,512,104,1,RGB(215,232,246),0x10);
  fill(dc,156,176,248,64,RGB(23,40,57));fill(dc,156,176,6,64,RGB(77,224,198));text(dc,L("OK"),162,176,242,64,0,RGB(239,248,255),0x25);EndPaint(h,ps);return 0;}
 if(m==0x202||m==0x10||(m==0x100&&(w==13||w==27))){notice_done=1;return 0;}
 return DefWindowProcW(h,m,w,l);}
static void notice(const W*s){WC c={0};MSG m;H win;static int registered;
 makefonts();c.proc=(void*)notice_proc;c.instance=GetModuleHandleW(0);c.name=L("AzeraCeNotice");
 if(!registered)registered=RegisterClassW(&c)!=0;if(!registered)return;
 notice_text=s;notice_done=0;win=CreateWindowExW(0x8,L("AzeraCeNotice"),L("CE desktop"),0x90000000,24,110,560,260,0,0,c.instance,0);if(!win)return;SetForegroundWindow(win);
 while(!notice_done){if(GetMessageW(&m,0,0,0)<=0){PostQuitMessage(0);break;}TranslateMessage(&m);DispatchMessageW(&m);}
 DestroyWindow(win);}
static int window_proc(H h,U32 msg,U32 wp,U32 lp){
 if(msg==0x14)return 1;
 if(msg==0xf){unsigned char ps[64] __attribute__((aligned(8)));H dc=BeginPaint(h,ps);fill(dc,0,0,260,84,RGB(16,31,46));EndPaint(h,ps);return 0;}
 if(msg==0x113&&wp==1&&transition_pending){transition_pending=0;KillTimer(h,1);note(L("PHASE deferred desktop transition."));
  if(!desktop_launch(requested_owner,requested_pid)){note(L("Desktop transition refused or failed."));notice(L("The CE desktop could not be opened. The Hyundai screen was left unchanged. A report (Azera-ce-access-runtime) was saved on the USB stick."));if(!saved_owner)DestroyWindow(h);return 0;}
  note(L("PHASE Return foreground begin."));SetForegroundWindow(h);note(L("PHASE Return foreground returned."));return 0;}
 if((msg==0x111&&(wp&65535)==1)||msg==0x10){
  if(transition_pending){transition_pending=0;KillTimer(h,1);DestroyWindow(h);return 0;}
  if(desktop_restore())DestroyWindow(h);else notice(L("The Hyundai window is unavailable. The Hyundai programs were left running."));return 0;}
 if(msg==2){PostQuitMessage(0);return 0;}return DefWindowProcW(h,msg,wp,lp);
}
static U32 decimal(const W**s){U32 n=0;while(**s>='0'&&**s<='9'){if(n>429496729u||(n==429496729u&&**s>'5'))return 0;n=n*10+(**s-'0');(*s)++;}return n;}
/* Optional command line: --owner <HWND decimal> <PID decimal>. */
static int arguments(H*out,U32*pid){const W*s=GetCommandLineW();if(!s)return 0;
 while(*s){if(s[0]=='-'&&s[1]=='-'&&s[2]=='o'&&s[3]=='w'&&s[4]=='n'&&s[5]=='e'&&s[6]=='r'&&s[7]==' '){s+=8;*out=(H)decimal(&s);if(!*out)return -1;while(*s==' ')s++;*pid=decimal(&s);if(!*pid||(*s&&*s!=' '))return -1;return 1;}s++;}return 0;
}
__attribute__((used)) void DesktopLaunchEntry(void){H owner=0,inst;U32 pid=0;WC wc={0};MSG msg;
 openlog();if(arguments(&owner,&pid)<0){note(L("Invalid owner arguments; no windows changed."));return;}inst=GetModuleHandleW(0);wc.proc=(void*)window_proc;wc.instance=inst;wc.name=L("AzeraCeReturn");
 if(!owner){owner=infer_owner(&pid);if(!owner){note(L("No verified foreground Hyundai window."));return;}}
 requested_owner=owner;requested_pid=pid;
 makefonts();
 if(!RegisterClassW(&wc)){notice(L("Could not create the Return to Hyundai control. Nothing was changed."));return;}
 wc.proc=(void*)card_proc;wc.name=L("AzeraCeCard");if(!RegisterClassW(&wc)){notice(L("Could not create the Return to Hyundai control. Nothing was changed."));return;}
 /* Create the return control before hiding OEM so failures leave OEM visible.
  * Topmost popup above the CE taskbar (y 362..446), left of the clipped right edge. */
 return_window=CreateWindowExW(0x88,L("AzeraCeReturn"),L("CE desktop"),0x80000000,270,362,260,84,0,0,inst,0);
 if(!return_window)return;
 if(!CreateWindowExW(0,L("AzeraCeCard"),L("Return to Hyundai"),0x50000000,6,6,248,70,return_window,(H)1,inst,0)){DestroyWindow(return_window);return;}
 note(L("PHASE Return ShowWindow begin."));ShowWindow(return_window,5);note(L("PHASE Return ShowWindow returned."));
 if(!IsWindowVisible(return_window)){DestroyWindow(return_window);note(L("Return control could not be shown; OEM unchanged."));return;}
 note(L("PHASE initial Return foreground begin."));SetForegroundWindow(return_window);note(L("PHASE initial Return foreground returned."));
 transition_pending=1;if(!SetTimer(return_window,1,300,0)){transition_pending=0;DestroyWindow(return_window);note(L("Deferred timer unavailable; OEM unchanged."));return;}
 note(L("PHASE entering helper message loop."));
 while(GetMessageW(&msg,0,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
 desktop_restore();note(L("Helper ended."));if(logfile!=(H)0xffffffffu)CloseHandle(logfile);
}
