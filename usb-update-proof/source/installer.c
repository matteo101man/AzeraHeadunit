/* Only writes a fresh dedicated DiskA3 folder and fresh USB logs. No driver,
 * registry, startup, OEM updater or map-volume access. No overwrite operation. */
typedef unsigned int U32;typedef unsigned short W;typedef void *H;
#define BAD ((H)0xffffffffu)
#define L(s) ((const W*)L##s)
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int ReadFile(H,void*,U32,U32*,void*);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern int CreateDirectoryW(const W*,void*);
extern int DeleteFileW(const W*);
extern int RemoveDirectoryW(const W*);
extern U32 GetFileAttributesW(const W*);
extern U32 GetLastError(void);
extern U32 GetModuleFileNameW(H,W*,U32);
extern int MessageBoxW(H,const W*,const W*,U32);
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern void ExitThread(U32);
#include "payload.h"
static const W *folder=L("\\DiskA3\\AzeraHomebrewProof"),*target=L("\\DiskA3\\AzeraHomebrewProof\\Proof.exe");
static H logh=BAD;static U32 logbad;static unsigned char check[1024] __attribute__((aligned(8)));
static U32 length(const W*s){U32 n=0;while(s[n])n++;return n;}
static void logline(const W*s){U32 n,bytes=length(s)*2;if(logh!=BAD){if(!WriteFile(logh,s,bytes,&n,0)||n!=bytes)logbad=1;if(!WriteFile(logh,L("\r\n"),4,&n,0)||n!=4)logbad=1;if(!FlushFileBuffers(logh))logbad=1;}}
static int msg(const W*s,U32 flags){return MessageBoxW(0,s,L("Azera Reversible USB Proof"),flags);}
static void fail(const W*s){W code[11];U32 e=GetLastError(),i;const W*d=L("0123456789ABCDEF");code[0]='0';code[1]='x';for(i=0;i<8;i++)code[i+2]=d[(e>>(28-i*4))&15];code[10]=0;logline(s);logline(code);msg(s,0);}
static int exact(void){H h=CreateFileW(target,0x80000000u,1,0,3,0x80,0);U32 p=0,n=0,i,want;int ok=1;if(h==BAD)return 0;
 while(p<sizeof payload){want=sizeof payload-p;if(want>sizeof check)want=sizeof check;if(!ReadFile(h,check,want,&n,0)||n!=want){ok=0;break;}for(i=0;i<n;i++)if(check[i]!=payload[p+i]){ok=0;break;}if(!ok)break;p+=n;}
 if(ok&&(!ReadFile(h,check,1,&n,0)||n))ok=0;if(!CloseHandle(h))ok=0;return ok;
}
static void runproof(void){U32 si[17]={68},pi[4]={0};if(!exact()){fail(L("Installed file is missing or differs. Nothing launched."));return;}
 if(!CreateProcessW(target,0,0,0,0,0,0,folder,si,pi)){fail(L("Could not launch installed proof."));return;}CloseHandle((H)pi[0]);CloseHandle((H)pi[1]);logline(L("RUN installed proof launched; persistence needs a real restart test."));}
static void install(void){H h;U32 n=0;int ok;
 if(!CreateDirectoryW(folder,0)){fail(L("Install refused: the target folder already exists or cannot be created. No files overwritten."));return;}
 logline(L("INSTALL created fresh DiskA3 proof folder."));
 if(logbad){RemoveDirectoryW(folder);msg(L("USB logging failed. Install stopped after creating the empty folder; check whether cleanup removed it."),0);return;}
 h=CreateFileW(target,0x40000000u,0,0,1,0x80,0);
 if(h==BAD){fail(L("Could not create proof file. Removing the fresh empty folder."));if(!RemoveDirectoryW(folder))logline(L("Cleanup could not remove empty folder."));return;}
 ok=WriteFile(h,payload,sizeof payload,&n,0)&&n==sizeof payload;if(!FlushFileBuffers(h))ok=0;if(!CloseHandle(h))ok=0;if(ok)ok=exact();
 if(!ok){fail(L("Install failed write/read-back verification. Cleaning up only the file created by this attempt."));if(!DeleteFileW(target))logline(L("Cleanup failed to delete partial proof file."));if(!RemoveDirectoryW(folder))logline(L("Cleanup failed to remove proof folder."));return;}
 logline(L("INSTALL PASS: persisted file read back byte-for-byte; restart persistence unverified."));
 msg(L("Installed and verified on DiskA3.\r\n\r\nRestart the head unit normally, return to the CE desktop and open:\r\n\\DiskA3\\AzeraHomebrewProof\\Proof.exe\r\n\r\nThat restart test is needed to prove persistence."),0);
 if(msg(L("Launch the installed proof now?"),4)==6)runproof();
}
static void uninstall(void){
 if(!exact()){fail(L("Uninstall refused: proof file is missing or differs from this installer. Nothing deleted."));return;}
 if(msg(L("Remove the exact matching Proof.exe from the dedicated DiskA3 folder?\r\nNo other files will be deleted."),4)!=6){logline(L("UNINSTALL cancelled."));return;}
 if(!DeleteFileW(target)){fail(L("Could not delete proof file. Close the proof application and retry."));return;}
 if(!RemoveDirectoryW(folder)){fail(L("Proof.exe removed. Folder retained because it contains other files or could not be removed."));return;}
 logline(L("UNINSTALL PASS: matching proof file and empty dedicated folder removed."));msg(L("Proof removed. The dedicated folder was removed too."),0);
}
static int startlog(void){W path[260];U32 i,j,n;const W *stem=L("\\DiskB\\Azera-proof-log-");const W*d=L("0123456789ABCDEF");unsigned char bom[2]={255,254};
 n=length(stem);for(j=0;j<n;j++)path[j]=stem[j];for(i=1;i<10000;i++){for(j=0;j<8;j++)path[n+j]=d[(i>>(28-4*j))&15];for(j=0;j<5;j++)path[n+8+j]=L(".txt")[j];logh=CreateFileW(path,0x40000000u,1,0,1,0x80,0);if(logh!=BAD)break;if(GetLastError()!=80&&GetLastError()!=183)return 0;}
 if(logh==BAD)return 0;if(!WriteFile(logh,bom,2,&j,0)||j!=2||!FlushFileBuffers(logh)){CloseHandle(logh);logh=BAD;return 0;}return 1;
}
__attribute__((used)) void CollectorEntry(void){W exe[260]={0};U32 i;int choice;
 if(!GetModuleFileNameW(0,exe,260)){msg(L("Could not identify installer location."),0);ExitThread(1);return;}
 for(i=0;i<7;i++)if(exe[i]!=L("\\DiskB\\")[i]){msg(L("Run this installer from the USB drive DiskB."),0);ExitThread(1);return;}
 if(GetFileAttributesW(L("\\DiskA3"))==0xffffffffu){msg(L("DiskA3 is unavailable. Nothing changed."),0);ExitThread(1);return;}
 if(!startlog()){msg(L("Could not create and flush a fresh log on DiskB. Nothing installed."),0);ExitThread(1);return;}
 logline(L("Azera reversible application install proof v1. No OS flashing, map access, OEM updates or startup changes."));
 if(logbad){msg(L("USB logging failed. Nothing installed."),0);CloseHandle(logh);ExitThread(1);return;}
 choice=msg(L("YES: install proof in a NEW DiskA3 folder.\r\nNO: uninstall the exact matching proof.\r\nCANCEL: exit.\r\n\r\nThis tests a reversible application install from USB. It does not flash the OS."),3);
 if(choice==6)install();else if(choice==7)uninstall();else logline(L("No change requested."));
 logline(L("END"));if(!CloseHandle(logh))logbad=1;if(logbad)msg(L("USB report writes failed. Keep the partial log and note the dialogs shown."),0);ExitThread(logbad?1:0);
}
