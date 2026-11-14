/* Emulator-only probe: reproduce the car's normal boot, where the CE shell is never
 * started (Init Launch50 is empty). CERF's original-ROM fixture starts explorer.exe,
 * so this probe terminates it once the Hyundai programs are up, then reports whether
 * any DesktopExplorerWindow/HHTaskBar remains. Never used on the car. */
typedef unsigned int U32;
typedef unsigned short W;
typedef void *H;
#define BAD ((H)0xffffffffu)
#define EXPORT __attribute__((used))
#define LIT(s) ((const W*)L##s)
__attribute__((used)) volatile U32 noshell_version=1;
__attribute__((used)) static U32 noshell_bss[4];
extern void Sleep(U32);
extern H FindWindowW(const W*,const W*);
extern void OutputDebugStringW(const W*);
extern H LoadLibraryW(const W*);
extern void *GetProcAddressW(H,const W*);
extern H OpenProcess(U32,int,U32);
extern int TerminateProcess(H,U32);
extern int CloseHandle(H);
extern void ExitThread(U32);
void *memset(void *p,int c,U32 n){unsigned char*q=p;while(n--)*q++=(unsigned char)c;return p;}
void *memcpy(void *p,const void*s,U32 n){unsigned char*q=p;const unsigned char*r=s;while(n--)*q++=*r++;return p;}
static W lower(W c){return c>=65&&c<=90?c+32:c;}
static int ieq(const W*a,const W*b){while(*a&&lower(*a)==lower(*b)){a++;b++;}return lower(*a)==lower(*b);}
typedef H(*SNAP)(U32,U32);typedef int(*WALK)(H,void*);typedef int(*CLOSESNAP)(H);
static U32 find_explorer(void){H t=LoadLibraryW(LIT("toolhelp.dll"));SNAP snap;WALK first,next;CLOSESNAP done;unsigned char e[564];H s;U32 pid=0;
 if(!t)return 0;snap=GetProcAddressW(t,LIT("CreateToolhelp32Snapshot"));first=GetProcAddressW(t,LIT("Process32First"));next=GetProcAddressW(t,LIT("Process32Next"));done=GetProcAddressW(t,LIT("CloseToolhelp32Snapshot"));
 if(!snap||!first||!next||!done)return 0;s=snap(2,0);if(s==BAD)return 0;memset(e,0,sizeof e);*(U32*)e=564;
 if(first(s,e))do{if(ieq((W*)(e+36),LIT("explorer.exe")))pid=*(U32*)(e+8);*(U32*)e=564;}while(!pid&&next(s,e));done(s);return pid;}
EXPORT void CollectorEntry(void){U32 pid,i;H p;
 Sleep(6000);
 for(i=0;i<3;i++){pid=find_explorer();if(!pid)break;p=OpenProcess(0,0,pid);if(p){TerminateProcess(p,0);CloseHandle(p);}Sleep(1500);}
 Sleep(1500);
 OutputDebugStringW(find_explorer()?LIT("NOSHELL: explorer.exe still running\r\n"):LIT("NOSHELL: explorer.exe not running\r\n"));
 OutputDebugStringW(FindWindowW(LIT("DesktopExplorerWindow"),0)?LIT("NOSHELL: DesktopExplorerWindow present\r\n"):LIT("NOSHELL: DesktopExplorerWindow absent (car-like)\r\n"));
 OutputDebugStringW(FindWindowW(LIT("HHTaskBar"),0)?LIT("NOSHELL: HHTaskBar present\r\n"):LIT("NOSHELL: HHTaskBar absent (car-like)\r\n"));
 ExitThread(0);}
