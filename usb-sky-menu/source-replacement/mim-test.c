/* Emulator-only original-ROM integration probe. Never a factory replacement. */
#include "runtime/core.c"
#include "runtime/mim.c"
extern GM_U32 GetTickCount(void);
extern void Sleep(GM_U32);
extern void ExitThread(GM_U32);
extern int FlushFileBuffers(GM_MH);
extern void OutputDebugStringW(const GM_MW*);
extern GM_U32 GetFileAttributesW(const GM_MW*);
extern GM_MH LoadLibraryW(const GM_MW*);
extern void* GetProcAddressW(GM_MH,const GM_MW*);
extern int FreeLibrary(GM_MH);
typedef struct {GM_U32 size,usage,pid;void*heap;GM_U32 module,threads,parent;int priority;GM_U32 flags;GM_MW exe[260];GM_U32 membase,key;} GM_PE;
static GM_CORE core;
static GM_MIM link;
static GM_U32 step;
static int eq(const GM_MW*a,const GM_MW*b){GM_MW x,y;do{x=*a++;y=*b++;if(x>='A'&&x<='Z')x+=32;if(y>='A'&&y<='Z')y+=32;if(x!=y)return 0;}while(x);return 1;}
static int absent(void){GM_MH lib=LoadLibraryW(GM_ML("toolhelp.dll")),snapshot;GM_PE p={0};int ok=1,next;
 GM_MH(*snap)(GM_U32,GM_U32);int(*first)(GM_MH,void*),(*more)(GM_MH,void*),(*close_snapshot)(GM_MH);
 if(!lib)return 0;snap=(void*)GetProcAddressW(lib,GM_ML("CreateToolhelp32Snapshot"));first=(void*)GetProcAddressW(lib,GM_ML("Process32First"));more=(void*)GetProcAddressW(lib,GM_ML("Process32Next"));close_snapshot=(void*)GetProcAddressW(lib,GM_ML("CloseToolhelp32Snapshot"));
 if(!snap||!first||!more||!close_snapshot){FreeLibrary(lib);return 0;}
 snapshot=snap(2,0);if(!snapshot||snapshot==(GM_MH)0xffffffffu){FreeLibrary(lib);return 0;}
 p.size=sizeof p;next=first(snapshot,&p);if(!next)ok=0;
 while(next){if(eq(p.exe,GM_ML("HGAMedia.exe"))||eq(p.exe,GM_ML("UComH_New.exe"))||eq(p.exe,GM_ML("btNeoP.exe"))||eq(p.exe,GM_ML("HGaPcomH.exe"))||eq(p.exe,GM_ML("HGAVoiceHandler.exe"))||eq(p.exe,GM_ML("CDPCore.exe"))||eq(p.exe,GM_ML("XMDataHandler.exe")))ok=0;p.size=sizeof p;next=more(snapshot,&p);}
 close_snapshot(snapshot);FreeLibrary(lib);return ok;
}
static void finish(int pass){GM_MW text[64];const GM_MW*s=pass?GM_ML("PASS original-ROM MIM ownership receive cancel handshake"):GM_ML("FAIL original-ROM MIM ownership receive cancel handshake");GM_MH file;GM_U32 n=0,written=0;
 text[n++]=0xfeff;while(*s&&n<58)text[n++]=*s++;text[n++]=32;text[n++]='0'+step/10;text[n++]='0'+step%10;
 file=CreateFileW(GM_ML("\\DiskB\\mim-result.txt"),0x40000000u,0,0,2,0x80,0);
 if(file!=(GM_MH)0xffffffffu){WriteFile(file,text,n*2,&written,0);FlushFileBuffers(file);CloseHandle(file);}
 OutputDebugStringW(pass?GM_ML("GM MIM NATIVE PASS"):GM_ML("GM MIM NATIVE FAIL"));Sleep(300);ExitThread(pass?0:9);
}
void CollectorEntry(void){GM_MH conflict;GM_U32 start,n,actual,ticket,epoch,result;GM_U8 p[GM_MAX_PACKET] __attribute__((aligned(4)));
 step=1;if(GetFileAttributesW(GM_ML("\\DiskB\\GM-MIM-EMULATOR-ONLY.marker"))==0xffffffffu||!absent()){finish(0);return;}
 step=2;if(!gm_mim_open(&link)){finish(0);return;}
 step=3;conflict=CreateFileW(GM_ML("MIM1:"),0xc0000000u,0,0,3,0,0);
 if(conflict&&conflict!=(GM_MH)0xffffffffu){CloseHandle(conflict);gm_mim_close(&link);finish(0);return;}
 step=4;if(!gm_mim_start(&link)){gm_mim_close(&link);finish(0);return;}
 Sleep(100);start=GetTickCount();step=5;if(gm_mim_close(&link)!=GM_OK||GetTickCount()-start>2500){finish(0);return;}
 step=6;if(!gm_mim_open(&link)||!gm_mim_start(&link)){gm_mim_close(&link);finish(0);return;}
 gm_reset(&core,123);gm_boot_attach(&core.boot,GetTickCount(),5000);epoch=core.boot.epoch;
 step=7;start=GetTickCount();
 while(GetTickCount()-start<5000){
  if(gm_boot_next(&core.boot,p,&n,&ticket)){
   result=gm_mim_write(&link,p,n,&actual);gm_boot_written(&core.boot,epoch,ticket,result==GM_SUBMITTED,actual,link.error);
  }
  result=gm_mim_take(&link,p,&n);
  if(result==GM_UNKNOWN)break;
  if(result==GM_OK)gm_receive(&core,p,n,GetTickCount());
  gm_tick(&core,GetTickCount());if(core.boot.phase==GM_BOOT_HANDOFF)break;Sleep(10);
 }
 step=8;if(core.boot.phase!=GM_BOOT_HANDOFF||core.life.phase!=GM_LIFE_STANDBY||core.state.hardware_ready||core.state.initialization_ready||!absent()){gm_mim_close(&link);finish(0);return;}
 step=9;if(gm_mim_close(&link)!=GM_OK){finish(0);return;}
 step=10;if(!gm_mim_open(&link)||gm_mim_close(&link)!=GM_OK){finish(0);return;}
 step=11;finish(1);
}
