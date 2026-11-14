/* Only writes a fresh dedicated DiskA3 folder and fresh USB logs. No driver,
 * registry, startup, OEM updater or map-volume access. No overwrite operation. */
typedef unsigned int U32;typedef unsigned short W;typedef void *H;
void __aeabi_memclr4(void*p,U32 n){volatile unsigned char*s=p;while(n--)*s++=0;}
#define BAD ((H)0xffffffffu)
#define L(s) ((const W*)L##s)
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int ReadFile(H,void*,U32,U32*,void*);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern int CreateDirectoryW(const W*,void*);
extern int MoveFileW(const W*,const W*);
extern H LoadLibraryW(const W*);
extern void* GetProcAddressW(H,const W*);
extern int FreeLibrary(H);
extern int DeleteFileW(const W*);
extern int RemoveDirectoryW(const W*);
extern U32 GetFileAttributesW(const W*);
extern U32 GetLastError(void);
extern U32 GetModuleFileNameW(H,W*,U32);
extern int MessageBoxW(H,const W*,const W*,U32);
extern void ExitThread(U32);
#include "payload.h"
#include "legacy-payload.h"
static const W *folder=L("\\DiskA3\\Isv"),*target=L("\\DiskA3\\Isv\\MatMessage.dll");
static H logh=BAD;static U32 logbad;static unsigned char check[1024] __attribute__((aligned(8)));
static U32 length(const W*s){U32 n=0;while(s[n])n++;return n;}
static void logline(const W*s){W text[512] __attribute__((aligned(8)));U32 i=0,n;if(logh==BAD)return;while(s[i]&&i<509){text[i]=s[i];i++;}text[i++]=13;text[i++]=10;if(!WriteFile(logh,text,i*2,&n,0)||n!=i*2)logbad=1;if(!FlushFileBuffers(logh))logbad=1;}
static int gm_modal(const W*,U32);
static int msg(const W*s,U32 flags){return gm_modal(s,flags);}
static void fail(const W*s){W code[11];U32 e=GetLastError(),i;const W*d=L("0123456789ABCDEF");code[0]='0';code[1]='x';for(i=0;i<8;i++)code[i+2]=d[(e>>(28-i*4))&15];code[10]=0;logline(s);logline(code);msg(s,0);}
static int exactbytes(const W*path,const unsigned char*bytes,U32 size){H h=CreateFileW(path,0x80000000u,1,0,3,0x80,0);U32 p=0,n=0,i,want;int ok=1;if(h==BAD)return 0;
 while(p<size){want=size-p;if(want>sizeof check)want=sizeof check;if(!ReadFile(h,check,want,&n,0)||n!=want){ok=0;break;}for(i=0;i<n;i++)if(check[i]!=bytes[p+i]){ok=0;break;}if(!ok)break;p+=n;}
 if(ok&&(!ReadFile(h,check,1,&n,0)||n))ok=0;if(!CloseHandle(h))ok=0;return ok;
}

static int exact_previous_usb_policy(const W*path){const unsigned char*bytes=previous_owner_payload;U32 size=sizeof previous_owner_payload;H h=CreateFileW(path,0x80000000u,1,0,3,0x80,0);U32 p=0,n=0,i,want;int ok=1;if(h==BAD)return 0;
 while(p<size){want=size-p;if(want>sizeof check)want=sizeof check;if(!ReadFile(h,check,want,&n,0)||n!=want){ok=0;break;}for(i=0;i<n;i++){unsigned char expected=bytes[p+i];switch(p+i){case 4164u:expected=83u;break;case 4212u:expected=83u;break;case 4468u:expected=126u;break;case 4469u:expected=29u;break;case 4470u:expected=248u;break;case 4471u:expected=75u;break;}if(check[i]!=expected){ok=0;break;}}if(!ok)break;p+=n;}
 if(ok&&(!ReadFile(h,check,1,&n,0)||n))ok=0;if(!CloseHandle(h))ok=0;return ok;
}

static int exactpath(const W*path){return exactbytes(path,payload,sizeof payload);}
static int exact(void){return exactpath(target);}
static int recognized(void){return exact()||exact_previous_usb_policy(target)||exactbytes(target,previous_payload,sizeof previous_payload)||exactbytes(target,previous_owner_payload,sizeof previous_owner_payload)||exactbytes(target,previous_capture_payload,sizeof previous_capture_payload)||exactbytes(target,initial_safe_payload,sizeof initial_safe_payload)||exactbytes(target,feedback_safe_payload,sizeof feedback_safe_payload)||exactbytes(target,routing_safe_payload,sizeof routing_safe_payload)||exactbytes(target,menu_safe_payload,sizeof menu_safe_payload)||exactbytes(target,background_safe_payload,sizeof background_safe_payload)||exactbytes(target,diagnostics_safe_payload,sizeof diagnostics_safe_payload)||exactbytes(target,live_safe_payload,sizeof live_safe_payload)||exactbytes(target,heron_safe_payload,sizeof heron_safe_payload);}
static const W*pending=L("\\DiskA3\\Isv\\MatMessage.safe-pending-v1");
static const W*failed=L("\\DiskA3\\Isv\\MatMessage.safe-failed-v1");
typedef struct {U32 size,usage,pid;void*heap;U32 module,threads,parent;int priority;U32 flags;W exe[260];U32 membase,key;} PE;
static int samefold(const W*a,const W*b){W x,y;do{x=*a++;y=*b++;if(x>='A'&&x<='Z')x+=32;if(y>='A'&&y<='Z')y+=32;if(x!=y)return 0;}while(x);return 1;}
static int oemquiet(void){H lib=LoadLibraryW(L("toolhelp.dll")),s;PE p={0};int quiet=1,next;
 H(*snap)(U32,U32);int(*first)(H,void*),(*more)(H,void*),(*close_snapshot)(H);
 if(!lib)return 0;
 snap=(void*)GetProcAddressW(lib,L("CreateToolhelp32Snapshot"));first=(void*)GetProcAddressW(lib,L("Process32First"));more=(void*)GetProcAddressW(lib,L("Process32Next"));close_snapshot=(void*)GetProcAddressW(lib,L("CloseToolhelp32Snapshot"));
 if(!snap||!first||!more||!close_snapshot){FreeLibrary(lib);return 0;}
 s=snap(0x40000002u,0);if(s==BAD||!s){FreeLibrary(lib);return 0;}p.size=sizeof p;
 if(!first(s,&p)){close_snapshot(s);FreeLibrary(lib);return 0;}
 do{const W*name=p.exe,*q=p.exe;p.exe[259]=0;while(*q){if(*q=='\\')name=q+1;q++;}
 if(samefold(name,L("HGAMedia.exe"))||samefold(name,L("UComH_New.exe"))||samefold(name,L("btNeoP.exe"))||samefold(name,L("HGaPcomH.exe"))||samefold(name,L("AzeraVoice.exe"))||samefold(name,L("AzeraHeronSplash.exe"))||samefold(name,L("AzeraWifiCheck.exe"))||samefold(name,L("AzeraDesktop.exe"))){quiet=0;break;}p.size=sizeof p;next=more(s,&p);}while(next);
 /* ERROR_NO_MORE_FILES is required: enumeration failures must fail closed. */
 if(quiet&&GetLastError()!=18)quiet=0;if(!close_snapshot(s))quiet=0;FreeLibrary(lib);return quiet;
}
/* Appended to the existing exact-loader verifier and fail-closed process scan.
 * Only this manager writes internal app files. Runtime never repairs at boot.
 */
#include "assets.h"
__attribute__((used)) volatile U32 gm_version=2;
extern int CopyFileW(const W*,const W*,int);
extern U32 GetFileSize(H,U32*);
extern int GetDiskFreeSpaceExW(const W*,void*,void*,void*);
extern H GetModuleHandleW(const W*);
extern U32 RegisterClassW(const void*);
extern H CreateWindowExW(U32,const W*,const W*,U32,int,int,int,int,H,H,H,void*);
extern int DefWindowProcW(H,U32,U32,U32);
extern int DestroyWindow(H);
extern int GetMessageW(void*,H,U32,U32);
extern int TranslateMessage(const void*);
extern int DispatchMessageW(const void*);
extern int PostMessageW(H,U32,U32,U32);
extern void PostQuitMessage(int);
extern int SetWindowTextW(H,const W*);
extern H CreateThread(void*,U32,U32(*)(void*),void*,U32,U32*);
extern U32 WaitForSingleObject(H,U32);
extern H BeginPaint(H,void*);
extern int EndPaint(H,const void*);
extern int GetClientRect(H,void*);
extern H CreateSolidBrush(U32);
extern int FillRect(H,const void*,H);
extern int DeleteObject(H);
extern H SelectObject(H,H);
extern H CreateFontIndirectW(const void*);
extern int SetBkMode(H,int);
extern U32 SetTextColor(H,U32);
extern int DrawTextW(H,const W*,int,void*,U32);
extern int InvalidateRect(H,const void*,int);
extern int GetWindowLongW(H,int);
extern H SetCapture(H);
extern int ReleaseCapture(void);
extern H CreateMutexW(void*,int,const W*);
static const W*gm_root=L("\\DiskA3\\GMarket-v2");
static const W*gm_recovery=L("\\DiskA3\\GMarketRecovery");
static const W*gm_manager=L("\\DiskA3\\GMarketRecovery\\GMarketManage.exe");
static const W*gm_logdisabled=L("\\DiskA3\\GMarket-v2\\Logging.disabled");
static const W*gm_logflag=L("\\DiskA3\\GMarket-v2\\Logging.enabled");
static W gm_exe[260];static H gm_window,gm_thread,gm_buttons[6],gm_fonts[3],gm_pressed;static volatile U32 gm_busy;
static const W*gm_result;
static const W*gm_modal_text;static U32 gm_modal_flags;static volatile U32 gm_modal_result;static H gm_modal_window,gm_modal_pressed;
__attribute__((used)) static volatile U32 gm_manual_mode;
__attribute__((used)) static volatile U32 gm_relocate_mode;
static const W*gm_labels[]={L("Install / Repair"),L("Quarantine"),L("Uninstall"),L("Logging ON"),L("Logging OFF"),L("Close")};
static const W*gm_hints[]={L("Restore app files"),L("Disable; keep all files"),L("Keep offline recovery"),L("Collect diagnostics"),L("Less background work"),L("Return to CE desktop")};
typedef struct{int left,top,right,bottom;} GMRect;
typedef struct{int height,width,escapement,orientation,weight;unsigned char italic,underline,strikeout,charset,outprecision,clipprecision,quality,pitch;W face[32];} GMFont;
static U32 gm_rgb(U32 r,U32 g,U32 b){return r|(g<<8)|(b<<16);}
static void gm_fill(H dc,int x,int y,int width,int height,U32 color){GMRect r={x,y,x+width,y+height};H b=CreateSolidBrush(color);if(b){FillRect(dc,&r,b);DeleteObject(b);}}
static void gm_text(H dc,const W*s,int x,int y,int width,int height,int font,U32 color){GMRect r={x,y,x+width,y+height};H old=gm_fonts[font]?SelectObject(dc,gm_fonts[font]):0;SetBkMode(dc,1);SetTextColor(dc,color);DrawTextW(dc,s,-1,&r,0x10);if(old)SelectObject(dc,old);}
static void gm_refresh(void){U32 i;InvalidateRect(gm_window,0,0);for(i=0;i<6;i++)if(gm_buttons[i])InvalidateRect(gm_buttons[i],0,0);}
static void gm_setstatus(const W*s){gm_result=s;gm_refresh();}
static int gm_card(H h,U32 m,U32 w,U32 l){int id=GetWindowLongW(h,-12),i=id-101;
 if(i<0||i>5)return DefWindowProcW(h,m,w,l);
 if(m==0x14)return 1;
 if(m==0x201){if(!gm_busy&&!gm_modal_window){gm_pressed=h;SetCapture(h);InvalidateRect(h,0,0);}return 0;}
 if(m==0x202){int x=(short)(l&65535),y=(short)(l>>16);int pressed=gm_pressed==h;gm_pressed=0;ReleaseCapture();InvalidateRect(h,0,0);if(pressed&&!gm_busy&&x>=0&&x<220&&y>=0&&y<70)PostMessageW(gm_window,0x111,(U32)id,0);return 0;}
 if(m==0x100&&(w==13||w==32)){if(!gm_busy)PostMessageW(gm_window,0x111,(U32)id,0);return 0;}
 if(m==0xf){unsigned char ps[64] __attribute__((aligned(8)));H dc=BeginPaint(h,ps);U32 accent=i==2?gm_rgb(242,143,143):gm_rgb(77,224,198);
  gm_fill(dc,0,0,220,70,gm_pressed==h?gm_rgb(34,65,78):gm_rgb(23,40,57));gm_fill(dc,0,0,4,70,gm_busy?gm_rgb(65,78,91):accent);
  gm_text(dc,gm_labels[i],17,9,196,29,1,gm_busy?gm_rgb(115,135,151):gm_rgb(238,246,255));gm_text(dc,gm_hints[i],17,40,198,24,2,gm_rgb(158,184,206));EndPaint(h,ps);return 0;}
 return DefWindowProcW(h,m,w,l);
}
/* Custom modal replacing MessageBoxW: large touch buttons, panel kept left of the
 * headunit's clipped right edge. Keeps the legacy dialog title and accepts posted
 * IDOK/IDCANCEL/IDYES/IDNO commands. Failure to show a question answers No. */
static void gm_make_fonts(void){U32 i,j;for(i=0;i<3;i++)if(!gm_fonts[i]){GMFont f={0};const W*face=L("HDBa1");f.height=-(i==0?34:i==1?23:17);f.weight=i<2?700:400;f.quality=4;for(j=0;face[j];j++)f.face[j]=face[j];gm_fonts[i]=CreateFontIndirectW(&f);}}
static int gm_modal_button(H h,U32 m,U32 w,U32 l){int id=GetWindowLongW(h,-12);
 if(m==0x14)return 1;
 if(m==0x201){gm_modal_pressed=h;SetCapture(h);InvalidateRect(h,0,0);return 0;}
 if(m==0x202){int x=(short)(l&65535),y=(short)(l>>16);int pressed=gm_modal_pressed==h;gm_modal_pressed=0;ReleaseCapture();InvalidateRect(h,0,0);if(pressed&&x>=0&&x<248&&y>=0&&y<90)PostMessageW(gm_modal_window,0x111,(U32)id,0);return 0;}
 if(m==0xf){unsigned char ps[64] __attribute__((aligned(8)));GMRect r={0,0,248,90};H dc=BeginPaint(h,ps),old;
  gm_fill(dc,0,0,248,90,gm_modal_pressed==h?gm_rgb(34,65,78):gm_rgb(23,40,57));gm_fill(dc,0,0,6,90,id==7?gm_rgb(242,143,143):gm_rgb(77,224,198));
  old=gm_fonts[0]?SelectObject(dc,gm_fonts[0]):0;SetBkMode(dc,1);SetTextColor(dc,gm_rgb(238,246,255));DrawTextW(dc,id==6?L("Yes"):id==7?L("No"):L("OK"),-1,&r,0x25);if(old)SelectObject(dc,old);EndPaint(h,ps);return 0;}
 return DefWindowProcW(h,m,w,l);
}
static int gm_modal_proc(H h,U32 m,U32 w,U32 l){int yesno=(gm_modal_flags&15)==4;
 if(m==0x14)return 1;
 if(m==0xf){unsigned char ps[64] __attribute__((aligned(8)));H dc=BeginPaint(h,ps);
  gm_fill(dc,0,0,560,340,gm_rgb(16,31,46));gm_fill(dc,0,0,560,4,gm_rgb(77,224,198));gm_fill(dc,24,22,4,36,gm_rgb(77,224,198));
  gm_text(dc,yesno?L("Confirm"):L("G Market"),38,18,500,40,0,gm_rgb(239,248,255));
  gm_text(dc,gm_modal_text,24,72,512,146,length(gm_modal_text)<120?1:2,gm_rgb(215,232,246));EndPaint(h,ps);return 0;}
 if(m==0x111){U32 id=w&65535;if(id==1||id==2||id==6||id==7)gm_modal_result=id;return 0;}
 if(m==0x100&&w==27){gm_modal_result=yesno?7:1;return 0;}
 if(m==0x10){gm_modal_result=yesno?7:1;return 0;}
 return DefWindowProcW(h,m,w,l);
}
__attribute__((used,noinline)) static int gm_modal(const W*s,U32 flags){
 typedef struct{U32 style;void*proc;int cls,win;H instance,icon,cursor,brush;const W*menu,*name;} WC;
 typedef struct{H hwnd;U32 msg,wp,lp,time;int x,y;} MSG;
 static U32 registered;WC c={0};MSG m;H instance=GetModuleHandleW(0);int yesno=(flags&15)==4,quit=0;U32 result;
 if(gm_modal_window)return yesno?7:1;
 gm_make_fonts();c.instance=instance;
 if(!(registered&1)){c.proc=(void*)gm_modal_proc;c.name=L("GMarketModal");if(RegisterClassW(&c))registered|=1;}
 if(!(registered&2)){c.proc=(void*)gm_modal_button;c.name=L("GMarketModalButton");if(RegisterClassW(&c))registered|=2;}
 if(registered!=3)return yesno?7:1;
 gm_modal_text=s;gm_modal_flags=flags;gm_modal_result=0;gm_modal_pressed=0;
 gm_modal_window=CreateWindowExW(8,L("GMarketModal"),L("Azera Hyundai Menu App"),0x90000000u,24,70,560,340,0,0,instance,0);
 if(!gm_modal_window)return yesno?7:1;
 if(yesno){CreateWindowExW(0,L("GMarketModalButton"),L("Yes"),0x50010000u,24,226,248,90,gm_modal_window,(H)6,instance,0);
  CreateWindowExW(0,L("GMarketModalButton"),L("No"),0x50010000u,288,226,248,90,gm_modal_window,(H)7,instance,0);}
 else CreateWindowExW(0,L("GMarketModalButton"),L("OK"),0x50010000u,156,226,248,90,gm_modal_window,(H)1,instance,0);
 while(!gm_modal_result){if(GetMessageW(&m,0,0,0)<=0){quit=1;break;}TranslateMessage(&m);DispatchMessageW(&m);}
 result=gm_modal_result;DestroyWindow(gm_modal_window);gm_modal_window=0;gm_modal_pressed=0;
 if(quit)PostQuitMessage(0);
 if(yesno)return !quit&&result==6?6:7;
 return 1;
}
static W*gm_copy(W*out,const W*s){while(*s)*out++=*s++;*out=0;return out;}
static int gm_diag_fail(const W*,const W*,U32);
static int gm_recovery_error(const W*stage){static W text[240];U32 e=GetLastError(),i;W*p=gm_copy(gm_copy(text,L("Recovery copy failed: ")),stage);gm_diag_fail(stage,gm_manager,e);p=gm_copy(p,L(" (0x"));for(i=0;i<8;i++)*p++=L("0123456789ABCDEF")[(e>>(28-i*4))&15];gm_copy(p,L("). No app activated. Preserve existing files."));gm_result=text;return 0;}
static void gm_path(W*out,const W*name){gm_copy(gm_copy(gm_copy(out,gm_root),L("\\")),name);}
static int gm_absent(const W*path){U32 a=GetFileAttributesW(path),e=GetLastError();return a==0xffffffffu&&(e==2||e==3);}
static int gm_directory(const W*path){U32 a=GetFileAttributesW(path);if(a==0xffffffffu)return gm_absent(path)&&CreateDirectoryW(path,0);return (a&16)!=0;}
static int gm_fresh(const W*path,const W*suffix,W*out){U32 i,j;W*p=gm_copy(gm_copy(out,path),suffix);for(i=1;i<10000;i++){for(j=0;j<8;j++)p[j]=L("0123456789ABCDEF")[(i>>(28-j*4))&15];p[8]=0;if(gm_absent(out))return 1;}return 0;}
#include "install-diagnostics.h"
#include "disk-write-access.h"
static int gm_quarantine(const W*path){W q[260];if(!oemquiet())return gm_diag_fail(L("quarantine process check"),path,0);if(gm_absent(path))return 1;if(!gm_fresh(path,L(".gmarket-quarantine-"),q))return gm_diag_fail(L("quarantine name"),path,GetLastError());
 if(!MoveFileW(path,q))return gm_diag_fail(L("quarantine rename"),path,GetLastError());
 if(!gm_absent(path)||GetFileAttributesW(q)==0xffffffffu)return gm_diag_fail(L("quarantine verification"),path,GetLastError());return 1;}
static int gm_disable(void){
 if(!oemquiet())return 0;
 if(gm_absent(target))return 1;
 if(!recognized()){gm_result=L("Unknown or damaged active loader: nothing changed. Use the existing SplashCheck recovery tool to collect and identify it.");return 0;}
 return gm_quarantine(target);
}
static int gm_samefiles(const W*a,const W*b){
 H x=CreateFileW(a,0x80000000u,1,0,3,0x80,0),y;U32 nx,ny,i,total=0;int ok=1;
 unsigned char other[1024] __attribute__((aligned(8)));
 if(x==BAD)return 0;y=CreateFileW(b,0x80000000u,1,0,3,0x80,0);if(y==BAD){CloseHandle(x);return 0;}
 do{nx=ny=0;if(!ReadFile(x,check,sizeof check,&nx,0)||!ReadFile(y,other,sizeof other,&ny,0)||nx!=ny){ok=0;break;}
 for(i=0;i<nx;i++)if(check[i]!=other[i])ok=0;total+=nx;if(total>8u*1024u*1024u){ok=0;break;}
 }while(ok&&nx);
 if(!CloseHandle(x))ok=0;if(!CloseHandle(y))ok=0;return ok&&total>0;
}
static int gm_save_recovery(void){W stagepath[260],previouspath[260];H h;int ok,replaced=0;
 if(samefold(gm_exe,gm_manager))return 1;
 if(!gm_directory(gm_recovery))return gm_recovery_error(L("directory"));
 if(!gm_absent(gm_manager)&&gm_samefiles(gm_exe,gm_manager))return 1;
 if(!gm_fresh(gm_manager,L(".pending-"),stagepath))return gm_recovery_error(L("staging name"));
 if(!CopyFileW(gm_exe,stagepath,1))return gm_recovery_error(L("copy executable"));
 h=CreateFileW(stagepath,0x40000000u,0,0,3,0x80,0);if(h==BAD)return gm_recovery_error(L("open for flush"));
 ok=FlushFileBuffers(h);if(!ok)gm_diag_fail(L("recovery flush"),stagepath,GetLastError());if(!CloseHandle(h)){gm_diag_fail(L("recovery close"),stagepath,GetLastError());ok=0;}
 if(!ok)return gm_recovery_error(L("flush/close"));if(!gm_samefiles(gm_exe,stagepath))return gm_recovery_error(L("staged readback"));if(!oemquiet())return gm_recovery_error(L("process check"));
 if(!gm_absent(gm_manager)){
  if(!gm_fresh(gm_manager,L(".gmarket-quarantine-"),previouspath)||!MoveFileW(gm_manager,previouspath))return gm_recovery_error(L("preserve earlier manager"));replaced=1;
 }
 if(!MoveFileW(stagepath,gm_manager)){gm_diag_fail(L("recovery activation rename"),gm_manager,GetLastError());if(replaced)MoveFileW(previouspath,gm_manager);return gm_recovery_error(L("activation rename"));}if(!gm_samefiles(gm_exe,gm_manager))return gm_recovery_error(L("active readback"));return 1;
}
static int gm_write_source(const W*path,const unsigned char*data,U32 size,const W*source){
 W stagepath[260],parent[260];H h;U32 offset=0,n,want,e,i,last=0;int ok=1;
 gm_diag_step(L("Deploy"),path);
 gm_diag_metadata(path);gm_diag_number(L("embedded data address"),(U32)data);gm_diag_number(L("embedded data alignment modulo 4"),((U32)data)&3);
 if(exactbytes(path,data,size)){gm_diag_step(L("Already exact"),path);return 1;}
 gm_diag_number(L("embedded FNV1a32 before write"),gm_diag_hash(2166136261u,data,size));
 if(!oemquiet())return gm_diag_fail(L("deployment process check"),path,0);
 if(!gm_fresh(path,L(".pending-"),stagepath))return gm_diag_fail(L("staging name"),path,GetLastError());
 if(source){
  gm_diag_step(L("METHOD: verified USB source + CE CopyFile"),source);
  if(!gm_verify(source,data,size))return 0;
  if(!CopyFileW(source,stagepath,1)){
   e=GetLastError();gm_diag_step(L("CopyFile refused"),stagepath);gm_diag_number(L("CopyFile API error"),e);
   gm_diag_metadata(source);gm_diag_metadata(stagepath);
   for(i=0;path[i]&&i<259;i++){parent[i]=path[i];if(path[i]=='\\')last=i;}parent[last]=0;gm_diag_metadata(parent);
   if(e!=5)return gm_diag_fail(L("staging CopyFile"),stagepath,e);
   /* Preserve a partial CopyFile result; retry once at a fresh staging name.
    * No active owner has been touched, and both paths require exact readback. */
   if(!gm_fresh(path,L(".pending-"),stagepath))return gm_diag_fail(L("fallback staging name"),path,GetLastError());
   gm_diag_line(L("FALLBACK: CopyFile access denied; trying RAM staging once"));source=0;
  }
 }
 if(!source){gm_diag_line(L("METHOD: writable page-aligned RAM buffer, 4096-byte writes"));gm_diag_number(L("RAM buffer address"),(U32)gm_ram);}
 h=CreateFileW(stagepath,0x40000000u,0,0,source?3:1,0x80,0);if(h==BAD)return gm_diag_fail(L("staging open"),stagepath,GetLastError());
 while(!source&&offset<size){want=size-offset;if(want>sizeof gm_ram)want=sizeof gm_ram;n=0;
 if(!gm_ram_write(h,data+offset,want,&n)){gm_diag_fail(L("staging write"),stagepath,GetLastError());ok=0;break;}
 if(n!=want){gm_diag_fail(L("staging short write"),stagepath,0x1d);ok=0;break;}offset+=n;}
 if(!FlushFileBuffers(h)){gm_diag_fail(L("staging flush"),stagepath,GetLastError());ok=0;}
 if(!CloseHandle(h)){gm_diag_fail(L("staging close"),stagepath,GetLastError());ok=0;}
 if(!ok){gm_diag_export(stagepath,data,size);return 0;}if(!gm_verify(stagepath,data,size))return 0;
 if(!oemquiet())return gm_diag_fail(L("staged process check"),path,0);
 if(!gm_absent(path)&&!gm_quarantine(path))return 0;
 if(!oemquiet())return gm_diag_fail(L("activation process check"),path,0);
 if(!MoveFileW(stagepath,path)){gm_diag_fail(L("activation rename"),path,GetLastError());gm_diag_export(stagepath,data,size);return 0;}
 if(!gm_verify(path,data,size)){gm_quarantine(path);return 0;}gm_diag_step(L("Verified"),path);return 1;
}
static int gm_write(const W*path,const unsigned char*data,U32 size){return gm_write_source(path,data,size,0);}
static int gm_write_bt_owner(const W*path,const unsigned char*data,U32 size){
 W prefix[8],source[260];U32 i,last=0;
 for(i=0;i<7&&gm_exe[i];i++)prefix[i]=gm_exe[i];prefix[i]=0;
 if(samefold(prefix,L("\\DiskB\\"))){
  for(i=0;gm_exe[i]&&i<200;i++){source[i]=gm_exe[i];if(source[i]=='\\')last=i+1;}source[last]=0;
  gm_copy(source+last,L("BluetoothOwner\\btNeoP.exe"));
  if(!gm_absent(source))return gm_write_source(path,data,size,source);
  gm_diag_step(L("USB owner source absent; using verified RAM staging"),source);
 }
 return gm_write(path,data,size);
}
#include "bluetooth-install.c"
#include "relocation-diagnostics.h"
static void gm_manual_check(void){U32 i;W path[260];
 for(i=0;i<sizeof gm_files/sizeof gm_files[0];i++){gm_path(path,gm_files[i].name);if(!gm_verify(path,gm_files[i].data,gm_files[i].size))return;}
 if(!gm_verify(gm_bt_backup,gm_bt_original,sizeof gm_bt_original))return;
 if(gm_redirect_active()){
  if(!gm_redirect_load_backup()){gm_diag_fail(L("startup backup invalid"),gm_redirect_backup,0x17);return;}
  for(i=0;i<sizeof gm_relocated_files/sizeof gm_relocated_files[0];i++){gm_copy(gm_copy(gm_copy(path,gm_redirect_root),L("\\")),gm_relocated_files[i].name);if(!gm_verify(path,gm_relocated_files[i].data,gm_relocated_files[i].size))return;}
 }else if(!gm_verify(gm_bt_proxy,gm_bt_proxy_data,sizeof gm_bt_proxy_data)||!gm_verify(gm_bt_owner,gm_bt_derived,sizeof gm_bt_derived))return;
 if(!gm_samefiles(gm_exe,gm_manager)){gm_diag_fail(L("copied recovery manager differs/unreadable"),gm_manager,0x17);return;}
 if(gm_absent(target))gm_result=L("Manual copy verified; startup hook absent. Copy LAST-STEP / MatMessage.dll to DiskA3 / Isv, then check again before restarting.");
 else if(gm_verify(target,payload,sizeof payload))gm_result=L("Manual installation verified, including startup hook, Bluetooth owner, original backup and recovery manager. Restart normally.");
}
static void gm_repair(void){U32 i;W path[260];
 if(!gm_absent(target)&&!recognized()){gm_result=L("Unrecognized active hook. Preserve it and use SplashCheck; nothing changed.");return;}
 if(!gm_save_recovery())return;
 if(!gm_disable())return;
 if(!gm_directory(gm_root)){gm_diag_fail(L("app directory"),gm_root,GetLastError());return;}
 if(!gm_directory(L("\\DiskA3\\GMarket-v2\\Logs"))){gm_diag_fail(L("logs directory"),L("\\DiskA3\\GMarket-v2\\Logs"),GetLastError());return;}
 if(!gm_directory(folder)){gm_diag_fail(L("hook directory"),folder,GetLastError());return;}
 for(i=0;i<sizeof gm_files/sizeof gm_files[0];i++){gm_path(path,gm_files[i].name);if(!gm_write(path,gm_files[i].data,gm_files[i].size))return;}
 /* Verify the whole deployed set again before installing the boot hook last. */
 for(i=0;i<sizeof gm_files/sizeof gm_files[0];i++){gm_path(path,gm_files[i].name);if(!gm_verify(path,gm_files[i].data,gm_files[i].size))return;}
 if(!oemquiet()||!gm_absent(target))return;
 if(!gm_bt_install())return;
 if(!gm_write(target,payload,sizeof payload)){
  if(!gm_absent(target))gm_result=L("CRITICAL: active loader readback/quarantine failed. Stay in CE recovery and remove MatMessage.dll from the boot path before restarting.");return;
 }
 if(!gm_redirect_activate()){gm_disable();return;}
 gm_result=L("Installed and verified internally, including the single Bluetooth owner interface. Restart normally. Original owner backup and restore are in recovery.");
}
static void gm_uninstall(void){U32 i,retained=0;W path[260];
 if(!gm_bt_restore())return;
 if(!gm_disable())return;
 for(i=0;i<sizeof gm_files/sizeof gm_files[0];i++){gm_path(path,gm_files[i].name);if(gm_absent(path))continue;
  if(!oemquiet())return;
  if(!exactbytes(path,gm_files[i].data,gm_files[i].size)||!DeleteFileW(path))retained++;
 }
 gm_result=retained?L("Homebrew disabled. Changed/unreadable app files were retained. Recovery manager, settings, logs and quarantines are preserved."):L("Homebrew uninstalled. OEM startup hook disabled; verified app files removed. Recovery manager, settings, logs and quarantines remain for offline reinstall.");
}
static void gm_logging_set(int enabled){static const unsigned char flag[8] __attribute__((aligned(8)))={1};
 if(!gm_directory(gm_root)||!gm_directory(L("\\DiskA3\\GMarket-v2\\Logs")))return;
 if(enabled){if(!gm_write(gm_logflag,flag,1))return;if(!gm_absent(gm_logdisabled)&&!DeleteFileW(gm_logdisabled))return;}
 else {if(!gm_write(gm_logdisabled,flag,1))return;if(!gm_absent(gm_logflag)&&!DeleteFileW(gm_logflag))return;}
 if(enabled?(!exactbytes(gm_logflag,flag,1)||!gm_absent(gm_logdisabled)):(!gm_absent(gm_logflag)||!exactbytes(gm_logdisabled,flag,1)))return;
 gm_result=enabled?L("Automatic logging allowed with USB connected at startup: app, voice, Bluetooth and splash. Without USB, runtime logging stays OFF."):L("Automatic USB logging disabled. Runtime writers and the Bluetooth diagnostic timer stay OFF. Existing logs are preserved.");
}
static U32 gm_run(void*arg){U32 id=(U32)arg;int quiet,access_ok=1,collect_only=id==104&&gm_relocate_mode;
 gm_access_remount_attempted=0;gm_access_mount_ok=1;gm_redirect_ready=0;gm_redirect_attempted=0;gm_collect_count=gm_collect_total=0;gm_diag_bad=0;gm_diag_first[0]=gm_diag_path[0]=0;
 if(gm_manual_mode&&id!=101){gm_result=L("Copy checker is read-only. Use Check copied files or Close.");PostMessageW(gm_window,0x8001,0,0);return 0;}
 gm_result=L("Operation stopped: storage/process check failed. Partial and quarantined files preserved. Use Repair again from CE recovery; do not assume installation succeeded.");
 if(gm_manual_mode)gm_result=L("Copied files incomplete or different. Do not restart or copy the startup hook. Read the saved report.");
 quiet=oemquiet();if((id>=101&&id<=103)||collect_only)gm_diag_begin(quiet&&!gm_manual_mode&&!collect_only);
 if(gm_relocate_mode&&((id>=101&&id<=103)||collect_only))gm_collect_snapshot(L("before operation"),collect_only);
 if(quiet&&!gm_manual_mode&&id>=101&&id<=103)access_ok=gm_access_begin();
 if(collect_only)gm_result=L("Startup report collected. Installation and startup settings were not changed. Keep this report and its collected files together.");
 else if(!quiet)gm_result=L("Use the special CE recovery desktop with Hyundai media/controller and Homebrew helpers absent. Nothing changed.");
 else if(!access_ok)gm_result=L("DiskA write access could not be verified. No installation attempted. Read the partition diagnostics.");
 else if(id==101){if(gm_manual_mode)gm_manual_check();else gm_repair();}else if(id==102){if(gm_bt_restore()&&gm_disable())gm_result=L("Homebrew quarantined and original Bluetooth owner restored. All recovery files preserved.");}
 else if(id==103)gm_uninstall();else if(id==104)gm_logging_set(1);else if(id==105)gm_logging_set(gm_relocate_mode?1:0);
 if(!gm_manual_mode&&id>=101&&id<=103&&!gm_access_end())gm_result=L("DiskA protection restore failed. Read the saved report before restarting; installation status is not confirmed.");
 if(((id>=101&&id<=103)&&(gm_relocate_mode||gm_redirect_attempted))||collect_only){gm_collect_snapshot(L("after operation"),!collect_only);}
 if((id>=101&&id<=103)||collect_only)gm_diag_finish();
 PostMessageW(gm_window,0x8001,0,0);return 0;
}
static int gm_proc(H h,U32 m,U32 w,U32 l){(void)l;
 if(m==0x14)return 1;
 if(m==0xf){unsigned char ps[64] __attribute__((aligned(8)));H dc=BeginPaint(h,ps);
  gm_fill(dc,0,0,740,440,gm_rgb(9,20,34));gm_fill(dc,20,20,4,47,gm_rgb(77,224,198));
  gm_text(dc,L("G Market"),36,15,420,43,0,gm_rgb(239,248,255));gm_text(dc,L("HOMEBREW  /  DEVICE TOOLS"),38,59,590,25,2,gm_rgb(125,174,195));
  gm_fill(dc,20,277,700,138,gm_rgb(16,31,46));gm_text(dc,gm_busy?L("WORKING"):L("STATUS"),35,288,650,23,2,gm_rgb(77,224,198));
  gm_text(dc,gm_busy?L("Verifying internal files. Keep power on. The window will stay open until the operation finishes."):gm_result,35,319,668,89,2,gm_rgb(215,232,246));EndPaint(h,ps);return 0;}
 if(m==0x111){U32 id=w&65535;const W*confirm;
  if(gm_modal_window)return 0;
  if(id==106){if(!gm_busy)DestroyWindow(h);return 0;}
  if(gm_busy||id<101||id>105||(gm_manual_mode&&id!=101))return 0;
  confirm=id==103?L("Restore original Bluetooth and uninstall Homebrew? Recovery and quarantines remain."):id==102?L("Restore original Bluetooth and quarantine Homebrew? Recovery files remain."):id==101?L("Install Homebrew and its Bluetooth interface at the original single-owner startup path? Factory owner is backed up and verified. Use only from CE recovery with Bluetooth stopped."):L("Change global logging for the next normal start?");
  if(gm_relocate_mode&&id==104)confirm=L("Collect startup registry, configurations, executable identities, processes and runtime logs without changing installation? This can run while Hyundai processes are active.");
  else if(gm_relocate_mode&&id==101)confirm=L("Install the verified DiskA3 startup chain? Original startup is backed up, and before/after diagnostics are saved automatically. Use CE recovery with Hyundai processes stopped.");
  if(gm_manual_mode)confirm=L("Verify copied internal files without installing, replacing or activating anything? A diagnostic report is saved beside this checker on USB.");
  if(msg(confirm,4)!=6)return 0;gm_busy=1;gm_refresh();
  gm_thread=CreateThread(0,0,gm_run,(void*)id,0,0);if(!gm_thread){gm_busy=0;gm_setstatus(L("Could not start maintenance worker. Nothing changed."));}return 0;
 }
 if(m==0x8001){if(gm_thread){WaitForSingleObject(gm_thread,1000);CloseHandle(gm_thread);gm_thread=0;}gm_busy=0;gm_refresh();return 0;}
 if(m==0x10){if(!gm_busy)DestroyWindow(h);return 0;}
 if(m==2){PostQuitMessage(0);return 0;}return DefWindowProcW(h,m,w,l);
}
__attribute__((used)) void CollectorEntry(void){
 typedef struct{U32 style;void*proc;int cls,win;H instance,icon,cursor,brush;const W*menu,*name;} WC;
 typedef struct{H hwnd;U32 msg,wp,lp,time;int x,y;} MSG;
 WC c={0};MSG m;H instance=GetModuleHandleW(0),mutex;U32 i;
 mutex=CreateMutexW(0,1,L("GMarketRecoveryMaintenance-v2"));if(!mutex){msg(L("Could not acquire the maintenance lock. Nothing changed."),0);ExitThread(1);return;}if(GetLastError()==183){CloseHandle(mutex);msg(L("G Market recovery is already open. Use the existing window."),0);ExitThread(0);return;}
 if(!GetModuleFileNameW(0,gm_exe,260)||(GetFileAttributesW(L("\\DiskA3"))&16)==0||GetFileAttributesW(L("\\DiskA3"))==0xffffffffu){msg(L("Internal storage / manager location unavailable."),0);ExitThread(1);return;}gm_exe[259]=0;
 {const W*name=gm_exe,*p=gm_exe;while(*p){if(*p=='\\')name=p+1;p++;}gm_manual_mode=samefold(name,L("GMarketCopyCheck.exe"));gm_relocate_mode=samefold(name,L("GMarketRelocate.exe"));}
 gm_make_fonts();
 gm_result=L("Use the special CE recovery desktop. Runtime logging defaults ON only with USB. Install / Repair saves everything internally, including a recovery copy.");
 if(gm_relocate_mode){gm_labels[3]=L("Collect report");gm_hints[3]=L("Startup + failure evidence");gm_labels[4]=L("Logging ON");gm_hints[4]=L("Next boot runtime logs");}
 if(gm_relocate_mode)gm_result=L("DiskA3 Bluetooth startup installer. Installs a verified relocated chain and redirects one factory startup entry; recovery restores it.");
 if(gm_manual_mode){gm_labels[0]=L("Check copied files");gm_hints[0]=L("Read-only verification");gm_result=L("Copy-and-paste installation checker. No internal files are modified. Check once before copying the startup hook, then again after copying it.");}
 c.proc=(void*)gm_proc;c.instance=instance;c.name=L("GMarketRecovery");
 if(!RegisterClassW(&c)){ExitThread(1);return;}
 gm_window=CreateWindowExW(0,c.name,L("G Market - internal installation and recovery"),0x90000000u,8,8,740,440,0,0,instance,0);
 if(!gm_window){ExitThread(1);return;}
 c.proc=(void*)gm_card;c.name=L("GMarketAction");if(!RegisterClassW(&c)){DestroyWindow(gm_window);ExitThread(1);return;}
 for(i=0;i<6;i++)if(!gm_manual_mode||i==0||i==5)gm_buttons[i]=CreateWindowExW(0,c.name,gm_labels[i],0x50010000u,20+(i%3)*240,100+(i/3)*84,220,70,gm_window,(H)(101+i),instance,0);
 while(GetMessageW(&m,0,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}for(i=0;i<3;i++)if(gm_fonts[i])DeleteObject(gm_fonts[i]);CloseHandle(mutex);ExitThread(0);
}
