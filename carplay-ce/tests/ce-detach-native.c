/* Controlled host unplug while the synthetic device has a pending bulk read. */
#include "ce-config.c"
typedef uint32_t U32;typedef uint16_t W;typedef void*H;
#define L(s) ((const W*)L##s)
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);extern int ReadFile(H,void*,U32,U32*,void*);extern int WriteFile(H,const void*,U32,U32*,void*);extern int FlushFileBuffers(H);extern int CloseHandle(H);extern int DeleteFileW(const W*);extern int MoveFileW(const W*,const W*);extern U32 GetTickCount(void);extern void Sleep(U32);extern void ExitThread(U32);extern int RegDeleteKeyW(H,const W*);
static U32 info[32]={0x45525a41,1},ready[32],observed[32];static const W*key_path=L("Drivers\\USB\\LoadClients\\1452_4783_32766\\Default\\Default\\AzeraDetachLab");
static int write(const W*path,const void*p,U32 n){H f;U32 got=0;int ok;f=CreateFileW(path,0x40000000u,0,0,2,0x80,0);if(f==(H)0xffffffffu)return 0;ok=WriteFile(f,p,n,&got,0)&&got==n&&FlushFileBuffers(f);return CloseHandle(f)&&ok;}
static int read(const W*path,void*p,U32 n){H f;U32 got=0;int ok;f=CreateFileW(path,0x80000000u,1,0,3,0,0);if(f==(H)0xffffffffu)return 0;ok=ReadFile(f,p,n,&got,0)&&got==n;return CloseHandle(f)&&ok;}
static int command(U32 sequence,U32 verb){U32 data[]={0x43505541,sequence,verb};if(!write(L("\\DiskB\\usb-control.tmp"),data,sizeof data))return 0;DeleteFileW(L("\\DiskB\\usb-control.bin"));return MoveFileW(L("\\DiskB\\usb-control.tmp"),L("\\DiskB\\usb-control.bin"));}
void CollectorEntry(void){H key=0;U32 disposition,start;int installed=0;static const W dll[]=L"\\DiskB\\AzeraDetachLab.dll",done[]=L"\xfeffnative USBD detach probe complete";
 info[2]=cp_ce_config_enable(0x12af,0x7ffe)==0;if(!info[2])goto finish;
 if(RegCreateKeyExW((H)0x80000002u,key_path,0,0,0,0,0,&key,&disposition))goto finish;info[3]=RegSetValueExW(key,L("DLL"),0,1,dll,sizeof dll)==0&&RegFlushKey(key)==0;installed=1;RegCloseKey(key);key=0;if(!info[3])goto finish;
 info[4]=command(1,4);if(!info[4])goto finish;
 start=GetTickCount();while(GetTickCount()-start<15000){if(read(L("\\DiskB\\detach-ready.bin"),ready,sizeof ready)&&ready[7]&&ready[8]){info[5]=1;break;}Sleep(50);}if(!info[5])goto finish;Sleep(250);
 info[6]=command(2,2);start=GetTickCount();while(GetTickCount()-start<15000){if(read(L("\\DiskB\\detach-observed.bin"),observed,sizeof observed)&&observed[9]==1){info[7]=1;break;}Sleep(50);}
finish:
 if(key)RegCloseKey(key);info[8]=cp_ce_config_restore(0x12af,0x7ffe)==0;
 if(installed){RegOpenKeyExW((H)0x80000002u,key_path,0,0,&key);if(key){RegDeleteValueW(key,L("DLL"));RegCloseKey(key);}info[9]=RegDeleteKeyW((H)0x80000002u,key_path)==0;}
 write(L("\\DiskB\\detach-info.bin"),info,sizeof info);write(L("\\DiskB\\detach-result.txt"),done,sizeof done);ExitThread(0);
}
