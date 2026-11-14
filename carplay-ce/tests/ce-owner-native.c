/* Three actual CE attach/pending-read/unplug cycles, one pinned client DLL. */
#include "ce-config.c"
typedef uint32_t U32;typedef uint16_t W;typedef void*H;
#define L(s) ((const W*)L##s)
extern U32 GetFileAttributesW(const W*);extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);extern int ReadFile(H,void*,U32,U32*,void*);extern int WriteFile(H,const void*,U32,U32*,void*);extern int FlushFileBuffers(H);extern int DeleteFileW(const W*);extern int MoveFileW(const W*,const W*);extern U32 GetTickCount(void);extern void Sleep(U32);extern int RegDeleteKeyW(H,const W*);extern void ExitThread(U32);
static U32 info[32]={0x4e4f5a41,1};static const W*key_path=L("Drivers\\USB\\LoadClients\\1452_4783_32766\\Default\\Default\\AzeraOwnerLab");
static int write(const W*path,const void*p,U32 size){H f;U32 n=0;int ok;f=CreateFileW(path,0x40000000u,0,0,2,0x80,0);if(f==(H)0xffffffffu)return 0;ok=WriteFile(f,p,size,&n,0)&&n==size&&FlushFileBuffers(f);return CloseHandle(f)&&ok;}
static int read(const W*path,U32*p){H f;U32 n=0;int ok;f=CreateFileW(path,0x80000000u,1,0,3,0,0);if(f==(H)0xffffffffu)return 0;ok=ReadFile(f,p,128,&n,0)&&n==128;return CloseHandle(f)&&ok;}
static void path(W*out,const W*prefix,U32 number){while(*prefix)*out++=*prefix++;*out++=(W)('0'+number);*out++='.';*out++='b';*out++='i';*out++='n';*out=0;}
static int wait(const W*prefix,U32 epoch,U32*values){W name[80];U32 start=GetTickCount();path(name,prefix,epoch);while(GetTickCount()-start<15000){if(read(name,values)&&values[2]==epoch)return 1;Sleep(25);}return 0;}
static int command(U32 sequence,U32 verb){U32 data[]={0x43505541,sequence,verb};if(!write(L("\\DiskB\\usb-control.tmp"),data,sizeof data))return 0;DeleteFileW(L("\\DiskB\\usb-control.bin"));return MoveFileW(L("\\DiskB\\usb-control.tmp"),L("\\DiskB\\usb-control.bin"));}
void CollectorEntry(void){H key=0;U32 disposition,epoch,values[32],start;int installed=0;static const W dll[]=L"\\DiskB\\AzeraOwnerLab.dll",done[]=L"\xfeffnative owner reconnect probe complete";
 info[2]=cp_ce_config_enable(0x12af,0x7ffe)==0;if(!info[2])goto finish;
 if(RegCreateKeyExW((H)0x80000002u,key_path,0,0,0,0,0,&key,&disposition))goto finish;
 info[3]=RegSetValueExW(key,L("DLL"),0,1,dll,sizeof dll)==0&&RegFlushKey(key)==0;installed=1;RegCloseKey(key);key=0;if(!info[3])goto finish;
 info[4]=GetFileAttributesW(dll)!=0xffffffffu;if(!info[4])goto finish;
 for(epoch=1;epoch<=3;epoch++){
  if(!command(epoch*2-1,4)||!wait(L("\\DiskB\\owner-ready-"),epoch,values))goto finish;
  info[4+epoch*2-1]=values[3]&&values[4]&&values[5]&&values[6]&&values[7]&&values[8]&&values[9];if(!info[4+epoch*2-1]){info[17]=epoch;info[18]=values[10];command(epoch*2,2);wait(L("\\DiskB\\owner-removed-"),epoch,values);goto finish;}Sleep(250);
  if(!command(epoch*2,2)||!wait(L("\\DiskB\\owner-removed-"),epoch,values))goto finish;
  info[4+epoch*2]=values[3]==6&&values[4]==0&&values[5]&&values[6]&&values[7]&&values[8]&&values[9]&&values[10]&&values[11]&&values[12]&&values[13]&&values[14]&&values[15]&&values[16]==0&&values[17]==6;if(!info[4+epoch*2])goto finish;Sleep(350);
 }
 start=GetTickCount();while(GetTickCount()-start<5000){if(read(L("\\DiskB\\owner-final.bin"),values)){info[11]=values[2]==3;info[12]=values[2]==3&&values[3]&&values[4]&&values[5]&&values[6];break;}Sleep(25);}
finish:
 if(key)RegCloseKey(key);info[13]=cp_ce_config_restore(0x12af,0x7ffe)==0;
 if(installed){RegOpenKeyExW((H)0x80000002u,key_path,0,0,&key);if(key){RegDeleteValueW(key,L("DLL"));RegCloseKey(key);}info[14]=RegDeleteKeyW((H)0x80000002u,key_path)==0;}
 write(L("\\DiskB\\owner-info.bin"),info,sizeof info);write(L("\\DiskB\\owner-result.txt"),done,sizeof done);ExitThread(0);
}
