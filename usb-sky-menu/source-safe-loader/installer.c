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
static int msg(const W*s,U32 flags){return MessageBoxW(0,s,L("Azera Hyundai Menu App"),flags);}
static void fail(const W*s){W code[11];U32 e=GetLastError(),i;const W*d=L("0123456789ABCDEF");code[0]='0';code[1]='x';for(i=0;i<8;i++)code[i+2]=d[(e>>(28-i*4))&15];code[10]=0;logline(s);logline(code);msg(s,0);}
static int exactbytes(const W*path,const unsigned char*bytes,U32 size){H h=CreateFileW(path,0x80000000u,1,0,3,0x80,0);U32 p=0,n=0,i,want;int ok=1;if(h==BAD)return 0;
 while(p<size){want=size-p;if(want>sizeof check)want=sizeof check;if(!ReadFile(h,check,want,&n,0)||n!=want){ok=0;break;}for(i=0;i<n;i++)if(check[i]!=bytes[p+i]){ok=0;break;}if(!ok)break;p+=n;}
 if(ok&&(!ReadFile(h,check,1,&n,0)||n))ok=0;if(!CloseHandle(h))ok=0;return ok;
}

static int exactpath(const W*path){return exactbytes(path,payload,sizeof payload);}
static int exact(void){return exactpath(target);}
static int recognized(void){return exact()||exactbytes(target,initial_safe_payload,sizeof initial_safe_payload)||exactbytes(target,feedback_safe_payload,sizeof feedback_safe_payload)||exactbytes(target,routing_safe_payload,sizeof routing_safe_payload)||exactbytes(target,menu_safe_payload,sizeof menu_safe_payload)||exactbytes(target,background_safe_payload,sizeof background_safe_payload)||exactbytes(target,diagnostics_safe_payload,sizeof diagnostics_safe_payload)||exactbytes(target,live_safe_payload,sizeof live_safe_payload)||exactbytes(target,heron_safe_payload,sizeof heron_safe_payload);}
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
 if(samefold(name,L("HGAMedia.exe"))||samefold(name,L("UComH_New.exe"))){quiet=0;break;}p.size=sizeof p;next=more(s,&p);}while(next);
 /* ERROR_NO_MORE_FILES is required: enumeration failures must fail closed. */
 if(quiet&&GetLastError()!=18)quiet=0;if(!close_snapshot(s))quiet=0;FreeLibrary(lib);return quiet;
}
static void install(void){H h;U32 n=0,attr;int ok;
 if(GetFileAttributesW(target)!=0xffffffffu){msg(L("Active MatMessage.dll already exists. Choose NO in this installer to remove a recognized safe loader first. Unknown hooks require splash recovery. Nothing overwritten."),0);return;}
 if(GetFileAttributesW(pending)!=0xffffffffu||GetFileAttributesW(failed)!=0xffffffffu){msg(L("A previous staging file exists. Installation stopped; preserve it for diagnosis. Nothing overwritten."),0);return;}
 if(!oemquiet()){msg(L("Hyundai media/controller is running, or process enumeration failed. Install only from the CE recovery desktop before those applications start."),0);return;}
 attr=GetFileAttributesW(folder);if(attr==0xffffffffu){if(!CreateDirectoryW(folder,0)){fail(L("Could not create Isv folder."));return;}}else if(!(attr&16)){msg(L("Isv is not a directory. Nothing changed."),0);return;}
 logline(L("INSTALL stage inactive filename; preserve all existing quarantine files."));if(logbad)return;
 h=CreateFileW(pending,0x40000000u,0,0,1,0x80,0);if(h==BAD){fail(L("Could not create inactive staging file."));return;}
 ok=WriteFile(h,payload,sizeof payload,&n,0)&&n==sizeof payload;if(!FlushFileBuffers(h))ok=0;if(!CloseHandle(h))ok=0;if(ok)ok=exactpath(pending);
 if(!ok){fail(L("Staging verification failed. Inactive file retained for diagnosis; no active boot DLL created."));return;}
 logline(L("STAGE PASS byte-for-byte readback and flush; about to activate by rename."));if(logbad)return;
 if(!oemquiet()||GetFileAttributesW(target)!=0xffffffffu){msg(L("Activation refused: Hyundai started or an active hook appeared. Inactive staging file retained."),0);return;}
 if(!MoveFileW(pending,target)){fail(L("Activation rename failed. Inactive file retained; no overwrite requested."));return;}
 if(!exact()){logline(L("ACTIVE readback failed; attempting quarantine."));if(!MoveFileW(target,failed))fail(L("CRITICAL: could not quarantine failed active hook. Do not restart; use the CE recovery desktop to rename MatMessage.dll out of the boot path."));else msg(L("Active readback failed. Hook quarantined; nothing will load at boot."),0);return;}
 logline(L("INSTALL PASS small loader verified. Large app remains on USB and loads only on tap."));
 msg(L("Small Homebrew launcher installed and verified. Keep AzeraSafeMenu-v1 on DiskB to open the app. Hyundai can start without the USB.\r\nUse NO in this installer to remove this exact loader.\r\nKeep the damaged v7 quarantine file for diagnosis."),0);
}
static void uninstall(void){
 if(!oemquiet()){msg(L("Hyundai media/controller is running, or enumeration failed. Remove only from the CE recovery desktop."),0);return;}
 if(!recognized()){fail(L("Uninstall refused: not a recognized safe loader. Nothing deleted."));return;}
 if(msg(L("Remove the recognized safe MatMessage.dll from DiskA3/Isv?\r\nNo other files will be deleted."),4)!=6){logline(L("UNINSTALL cancelled."));return;}
 if(!oemquiet()||!recognized()){msg(L("Removal refused: factory processes started or loader changed after confirmation. Nothing deleted."),0);return;}
 if(!DeleteFileW(target)){fail(L("Could not delete menu plugin. The Hyundai application may have the DLL loaded. Return to your existing CE desktop boot method and retry; do not force-stop system processes."));return;}
 if(!RemoveDirectoryW(folder)){fail(L("MatMessage.dll removed. Folder retained because it contains other files or could not be removed."));return;}
 logline(L("UNINSTALL PASS: matching menu plugin and empty dedicated folder removed."));msg(L("Menu plugin removed. The dedicated folder was removed too."),0);
}
static U32 logerror,logstage;
static void logfailure(void){W text[160];const W *s=L("USB log failed.\r\nStage: ");const W *stage=logstage==1?L("create"):logstage==2?L("write"):L("flush");const W *hex=L("0123456789ABCDEF");U32 n=0,j;
 while(*s)text[n++]=*s++;while(*stage)text[n++]=*stage++;s=L("\r\nError: 0x");while(*s)text[n++]=*s++;for(j=0;j<8;j++)text[n++]=hex[(logerror>>(28-4*j))&15];s=L("\r\nNothing installed.");while(*s)text[n++]=*s++;text[n]=0;msg(text,0);
}
/* CREATE_NEW remains mandatory. Skip existing files before creation because
 * device filesystems may report collisions as something other than 80/183. */
static int logat(const W *directory){W path[260];U32 i,j,n,e;const W *stem=L("Azera-sky-install-");const W*d=L("0123456789ABCDEF");unsigned char bom[2] __attribute__((aligned(8)))={255,254};
 n=length(directory);if(n+length(stem)+14>=260){logstage=1;logerror=206;return 0;}for(j=0;j<n;j++)path[j]=directory[j];path[n++]='\\';for(j=0;stem[j];j++)path[n++]=stem[j];
 for(i=1;i<10000;i++){for(j=0;j<8;j++)path[n+j]=d[(i>>(28-4*j))&15];for(j=0;j<5;j++)path[n+8+j]=L(".txt")[j];
  if(GetFileAttributesW(path)!=0xffffffffu)continue;
  logh=CreateFileW(path,0x40000000u,1,0,1,0x80,0);if(logh!=BAD)break;e=GetLastError();
  if(e==80||e==183||GetFileAttributesW(path)!=0xffffffffu)continue;
  logstage=1;logerror=e;return 0;
 }
 if(logh==BAD){logstage=1;logerror=80;return 0;}
 if(!WriteFile(logh,bom,2,&j,0)||j!=2){logstage=2;logerror=GetLastError();CloseHandle(logh);logh=BAD;return 0;}
 if(!FlushFileBuffers(logh)){logstage=3;logerror=GetLastError();CloseHandle(logh);logh=BAD;return 0;}return 1;
}
static int startlog(W *exe){U32 n=length(exe);if(logat(L("\\DiskB")))return 1;if(logstage!=1)return 0;
 while(n&&exe[n-1]!='\\')n--;if(n<=7)return 0;exe[n-1]=0;return logat(exe);
}
__attribute__((used)) void CollectorEntry(void){W exe[260]={0};U32 i;int choice;
 if(!GetModuleFileNameW(0,exe,260)){msg(L("Could not identify installer location."),0);ExitThread(1);return;}
 for(i=0;i<7;i++)if(exe[i]!=L("\\DiskB\\")[i]){msg(L("Run this installer from the USB drive DiskB."),0);ExitThread(1);return;}
 if(GetFileAttributesW(L("\\DiskA3"))==0xffffffffu){msg(L("DiskA3 is unavailable. Nothing changed."),0);ExitThread(1);return;}
 if(!startlog(exe)){logfailure();ExitThread(1);return;}
 logline(L("Azera safe launcher v1. No OS flash, maps, OEM replacement or startup configuration changes."));
 if(logbad){msg(L("USB logging failed. Nothing installed."),0);CloseHandle(logh);ExitThread(1);return;}
 choice=msg(L("YES: install the small, staged Homebrew launcher in DiskA3/Isv.\r\nNO: remove a recognized current or initial safe loader.\r\nCANCEL: exit.\r\n\r\nThis adds a Homebrew button through an optional OEM hook. It does not flash the OS."),3);
 if(choice==6)install();else if(choice==7)uninstall();else logline(L("No change requested."));
 logline(L("END"));if(!CloseHandle(logh))logbad=1;if(logbad)msg(L("USB report writes failed. Keep the partial log and note the dialogs shown."),0);ExitThread(logbad?1:0);
}
