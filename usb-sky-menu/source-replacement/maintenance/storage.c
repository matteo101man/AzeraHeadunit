/* Exact-byte staging for this candidate only. Never activates factory startup. */
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
#define BAD ((H)0xffffffffu)
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int ReadFile(H,void*,U32,U32*,void*);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern int MoveFileW(const W*,const W*);
extern int DeleteFileW(const W*);
extern int CreateDirectoryW(const W*,void*);
extern U32 GetFileAttributesW(const W*);
extern U32 GetLastError(void);
extern H LoadLibraryW(const W*);
extern void*GetProcAddressW(H,const W*);
extern int FreeLibrary(H);
#include "payload.h"
static const W*gmm_root=L("\\DiskA3\\GMarket-replacement-v1");
static const W*gmm_target=L("\\DiskA3\\GMarket-replacement-v1\\GMarket.exe");
static const W*gmm_recovery=L("\\DiskA3\\GMarketReplacementRecovery-v1");
static const W*gmm_internal=L("\\DiskA3\\GMarketReplacementRecovery-v1\\GMarketManage.exe");
static unsigned char gmm_buffer[4096] __attribute__((aligned(4096)));
static const W*gmm_result=L("Complete replacement is not ready. Startup takeover is disabled.");
static W*gmm_copy(W*p,const W*s){while(*s)*p++=*s++;*p=0;return p;}
static int gmm_absent(const W*path){U32 a=GetFileAttributesW(path),error=GetLastError();return a==0xffffffffu&&(error==2||error==3);}
static int gmm_directory(const W*path){U32 a=GetFileAttributesW(path);if(a==0xffffffffu)return gmm_absent(path)&&CreateDirectoryW(path,0);return (a&16)!=0;}
static int gmm_exact(const W*path,const unsigned char*expected,U32 size){H file;U32 pos=0,n,i,want;int ok=1;
 file=CreateFileW(path,0x80000000u,1,0,3,0x80,0);if(file==BAD)return 0;
 while(pos<size){want=size-pos;if(want>sizeof gmm_buffer)want=sizeof gmm_buffer;n=0;
  if(!ReadFile(file,gmm_buffer,want,&n,0)||n!=want){ok=0;break;}
  for(i=0;i<n;i++)if(gmm_buffer[i]!=expected[pos+i])ok=0;if(!ok)break;pos+=n;
 }
 if(ok){n=0;if(!ReadFile(file,gmm_buffer,1,&n,0)||n)ok=0;}
 if(!CloseHandle(file))ok=0;return ok;
}
static int gmm_new_name(const W*base,const W*suffix,W*out){U32 i,j;W*p=gmm_copy(gmm_copy(out,base),suffix);
 for(i=1;i<10000;i++){for(j=0;j<8;j++)p[j]=L("0123456789ABCDEF")[(i>>(28-4*j))&15];p[8]=0;if(gmm_absent(out))return 1;}return 0;
}
static int gmm_write_new(const W*path,const unsigned char*data,U32 size){H file;U32 pos=0,n,i,want;int ok=1;
 file=CreateFileW(path,0x40000000u,0,0,1,0x80,0);if(file==BAD)return 0;
 while(pos<size){want=size-pos;if(want>sizeof gmm_buffer)want=sizeof gmm_buffer;
  for(i=0;i<want;i++)gmm_buffer[i]=data[pos+i];n=0;
  if(!WriteFile(file,gmm_buffer,want,&n,0)||n!=want){ok=0;break;}pos+=n;
 }
 if(!FlushFileBuffers(file))ok=0;if(!CloseHandle(file))ok=0;
 return ok&&gmm_exact(path,data,size);
}
typedef struct {U32 size,usage,pid;void*heap;U32 module,threads,parent;int priority;U32 flags;W exe[260];U32 membase,key;} GMM_PE;
static int gmm_equal(const W*a,const W*b){W x,y;do{x=*a++;y=*b++;if(x>='A'&&x<='Z')x+=32;if(y>='A'&&y<='Z')y+=32;if(x!=y)return 0;}while(x);return 1;}
static int gmm_quiet(void){H lib=LoadLibraryW(L("toolhelp.dll")),snapshot;GMM_PE p={0};int ok=1,next;
 H(*snap)(U32,U32);int(*first)(H,void*),(*more)(H,void*),(*close_snapshot)(H);
 if(!lib)return 0;snap=(void*)GetProcAddressW(lib,L("CreateToolhelp32Snapshot"));first=(void*)GetProcAddressW(lib,L("Process32First"));more=(void*)GetProcAddressW(lib,L("Process32Next"));close_snapshot=(void*)GetProcAddressW(lib,L("CloseToolhelp32Snapshot"));
 if(!snap||!first||!more||!close_snapshot){FreeLibrary(lib);return 0;}
 snapshot=snap(2,0);if(!snapshot||snapshot==BAD){FreeLibrary(lib);return 0;}
 p.size=sizeof p;next=first(snapshot,&p);if(!next)ok=0;
 while(next){if(gmm_equal(p.exe,L("GMarket.exe")))ok=0;p.size=sizeof p;next=more(snapshot,&p);}
 close_snapshot(snapshot);FreeLibrary(lib);return ok;
}
static int gmm_quarantine(void){W saved[260];
 if(!gmm_quiet()){gmm_result=L("Close the standalone app before maintenance.");return 0;}
 if(gmm_absent(gmm_target)){gmm_result=L("Candidate is already absent; startup remains factory.");return 1;}
 if(!gmm_exact(gmm_target,gmm_payload,sizeof gmm_payload)){gmm_result=L("Unknown candidate bytes preserved; quarantine refused.");return 0;}
 if(!gmm_new_name(gmm_target,L(".quarantine-"),saved)||!MoveFileW(gmm_target,saved)||!gmm_absent(gmm_target)||!gmm_exact(saved,gmm_payload,sizeof gmm_payload)){
  gmm_result=L("Quarantine verification failed. Preserve all files.");return 0;
 }
 gmm_result=L("Candidate quarantined; retained for recovery. Factory startup unchanged.");return 1;
}
static int gmm_install(void){W stage[260],backup[260];
 if(!gmm_quiet()){gmm_result=L("Close the standalone app before maintenance.");return 0;}
 if(!gmm_absent(gmm_target)){
  if(gmm_exact(gmm_target,gmm_payload,sizeof gmm_payload)){gmm_result=L("Candidate already verifies. Startup takeover remains disabled.");return 1;}
  gmm_result=L("Unknown installed bytes preserved; install refused.");return 0;
 }
 if(!gmm_directory(L("\\DiskA3"))||!gmm_directory(gmm_root)||!gmm_directory(gmm_recovery)){
  gmm_result=L("Internal directory creation failed; no candidate activated.");return 0;}
 if(!gmm_exact(L("\\DiskA\\Application\\systemCfg.xml"),gmm_factory_config,sizeof gmm_factory_config)){
  gmm_result=L("Factory startup configuration differs or is unreadable; install refused.");return 0;}
 gmm_copy(backup,L("\\DiskA3\\GMarketReplacementRecovery-v1\\systemCfg.original.xml"));
 if(gmm_absent(backup)){if(!gmm_write_new(backup,gmm_factory_config,sizeof gmm_factory_config)){
   gmm_result=L("Factory configuration backup failed verification; install refused.");return 0;}}
 else if(!gmm_exact(backup,gmm_factory_config,sizeof gmm_factory_config)){
  gmm_result=L("Unknown startup backup preserved; install refused.");return 0;}
 if(!gmm_new_name(gmm_target,L(".pending-"),stage)||!gmm_write_new(stage,gmm_payload,sizeof gmm_payload)){
  gmm_result=L("Staging failed verification. Keep the pending file as evidence.");return 0;}
 if(!gmm_quiet()||!gmm_absent(gmm_target)||!MoveFileW(stage,gmm_target)){
  gmm_result=L("Candidate activation refused or rename failed. Startup unchanged.");return 0;}
 if(!gmm_exact(gmm_target,gmm_payload,sizeof gmm_payload)){
  if(gmm_new_name(gmm_target,L(".failed-"),stage))MoveFileW(gmm_target,stage);
  gmm_result=L("Activated candidate readback failed; startup takeover remains disabled.");return 0;}
 gmm_result=L("Candidate staged and verified internally. Launch manually; full replacement is not ready.");return 1;
}
static int gmm_uninstall(void){
 if(!gmm_quiet()){gmm_result=L("Close the standalone app before maintenance.");return 0;}
 if(gmm_absent(gmm_target)){gmm_result=L("Candidate is absent. Recovery and preserved files remain.");return 1;}
 if(!gmm_exact(gmm_target,gmm_payload,sizeof gmm_payload)){
  gmm_result=L("Unknown candidate bytes preserved; uninstall refused.");return 0;}
 if(!DeleteFileW(gmm_target)||!gmm_absent(gmm_target)){
  gmm_result=L("Candidate removal failed. Preserve files and report.");return 0;}
 gmm_result=L("Candidate removed. Recovery, backups and quarantines remain.");return 1;
}
