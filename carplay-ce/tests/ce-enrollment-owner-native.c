/* Three complete USB/control/provider exchanges, unplugged with IO pending. */
#include "ce-config.c"
#include "app-control.c"
typedef uint32_t U32;typedef uint16_t W;typedef void*H;
#define L(s) ((const W*)L##s)
extern U32 GetFileAttributesW(const W*);extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);extern int ReadFile(H,void*,U32,U32*,void*);extern int WriteFile(H,const void*,U32,U32*,void*);extern int FlushFileBuffers(H);extern int DeleteFileW(const W*);extern int MoveFileW(const W*,const W*);extern U32 GetTickCount(void);extern void Sleep(U32);extern int RegDeleteKeyW(H,const W*);extern void ExitThread(U32);
static U32 info[32]={0x4e575a41,1};static const W*key_path=L("Drivers\\USB\\LoadClients\\1452_4783_32766\\Default\\Default\\AzeraReceiverOwnerLab");
static int write(const W*path,const void*p,U32 size){H f;U32 n=0;int ok;f=CreateFileW(path,0x40000000u,0,0,2,0x80,0);if(f==(H)0xffffffffu)return 0;ok=WriteFile(f,p,size,&n,0)&&n==size&&FlushFileBuffers(f);return CloseHandle(f)&&ok;}
static int read(const W*path,U32*p,U32 size){H f;U32 n=0;int ok;f=CreateFileW(path,0x80000000u,1,0,3,0,0);if(f==(H)0xffffffffu)return 0;ok=ReadFile(f,p,size,&n,0)&&n==size;return CloseHandle(f)&&ok;}
static void name(W*out,const W*prefix,U32 epoch){while(*prefix)*out++=*prefix++;*out++=(W)('0'+epoch);*out++='.';*out++='b';*out++='i';*out++='n';*out=0;}
static int wait(const W*prefix,U32 epoch,U32*values,U32 timeout){W path[80],worker[80];U32 start=GetTickCount(),bad[32];name(path,prefix,epoch);name(worker,L("\\DiskB\\receiver-worker-"),epoch);
 while(GetTickCount()-start<timeout){if(read(path,values,128)&&values[2]==epoch)return 1;if(read(worker,bad,128)&&bad[24]){info[17]=epoch;info[18]=bad[24];return 0;}Sleep(25);}return 0;
}
static int prepare(U32 epoch){W request[80],ready[80];U32 data[3]={0x50575a41,1,epoch},got[3],start=GetTickCount();name(request,L("\\DiskB\\receiver-peer-request-"),epoch);name(ready,L("\\DiskB\\receiver-peer-ready-"),epoch);if(!write(request,data,sizeof data))return 0;
 while(GetTickCount()-start<15000){if(read(ready,got,sizeof got)&&got[0]==data[0]&&got[1]==1&&got[2]==epoch)return 1;Sleep(25);}return 0;
}
static int command(U32 sequence,U32 verb){U32 data[]={0x43505541,sequence,verb};if(!write(L("\\DiskB\\usb-control.tmp"),data,sizeof data))return 0;DeleteFileW(L("\\DiskB\\usb-control.bin"));return MoveFileW(L("\\DiskB\\usb-control.tmp"),L("\\DiskB\\usb-control.bin"));}
extern H CreateMutexW(void*,int,const W*);extern H CreateFileMappingW(H,void*,U32,U32,U32,const W*);extern void*MapViewOfFile(H,U32,U32,U32,U32);extern int UnmapViewOfFile(void*);extern U32 WaitForSingleObject(H,U32);extern int ReleaseMutex(H);
static int app_open_window(void){H mutex=0,map=0;CP_APP_SHARED*m=0;U32 start=GetTickCount(),r;int queued=0,ok=0;
 mutex=CreateMutexW(0,0,CP_APP_LOCK);map=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(*m),CP_APP_MAP);if(!mutex||!map)goto done;m=MapViewOfFile(map,2,0,0,sizeof(*m));if(!m)goto done;
 while(GetTickCount()-start<10000){r=WaitForSingleObject(mutex,0);if(r==0){if(cp_app_snapshot_valid(m,GetTickCount())&&m->session==72&&m->capable){if(!queued){/* Inject a malformed public command before the valid UI operation. */m->command_operation=99;m->command_revision=m->revision;m->command_argument=0;m->command_session=72;m->command_sequence=1;queued=1;}else if(queued==1&&m->last_sequence==1&&m->last_result==CP_APP_INVALID){info[20]=1;queued=2;}else if(queued==2){if(cp_app_submit(m,72,m->revision,2,CP_APP_OPEN,GetTickCount())==0)queued=3;}else if(queued==3&&m->last_sequence==2&&m->last_result==0){ok=1;}}ReleaseMutex(mutex);if(ok)break;}else if(r==0x80){ReleaseMutex(mutex);break;}Sleep(20);}
 done:if(m)UnmapViewOfFile(m);if(map)CloseHandle(map);if(mutex)CloseHandle(mutex);return ok;
}
void CollectorEntry(void){H key=0;U32 disposition,epoch=0,values[32],start;int installed=0,connected=0;static const W dll[]=L"\\DiskB\\AzeraReceiverOwnerLab.dll",done[]=L"\xfeffnative receiver owner probe complete";
 info[2]=cp_ce_config_enable(0x12af,0x7ffe)==0;if(!info[2])goto finish;
 if(RegCreateKeyExW((H)0x80000002u,key_path,0,0,0,0,0,&key,&disposition))goto finish;
 info[3]=RegSetValueExW(key,L("DLL"),0,1,dll,sizeof dll)==0&&RegFlushKey(key)==0;installed=1;RegCloseKey(key);key=0;if(!info[3])goto finish;info[4]=GetFileAttributesW(dll)!=0xffffffffu;if(!info[4])goto finish;
 for(epoch=1;epoch<=3;epoch++){
  if(!prepare(epoch)||!command(epoch*2-1,11))goto finish;connected=1;
  if(epoch==1){info[19]=app_open_window();if(!info[19])goto finish;}
  if(!wait(L("\\DiskB\\receiver-ready-"),epoch,values,70000))goto finish;
  /* Client counters describe its latest signing operation. The independent
   * TCP/provider peers check both jobs' cumulative 132/6134 wire bytes. */
  info[4+epoch*2-1]=values[3]==1&&values[4]==2&&values[5]==1&&values[6]==1&&values[7]==1&&values[8]==3&&values[9]==1090&&values[10]==7&&values[11]==4&&values[12]==6420&&values[13]==5&&values[14]>=1&&values[15]>=1&&!values[16]&&values[17]==131&&values[18]==131&&values[19]&&values[20]&&values[21]&&values[22]&&values[23]&&values[24]&&values[25]&&values[26]==(epoch==1?1301:534)&&values[27]==(epoch==1?1912:1008)&&values[28]&&values[29]&&values[30]&&values[31]==epoch;if(!info[4+epoch*2-1])goto finish;Sleep(100);
  if(!command(epoch*2,2)||!wait(L("\\DiskB\\receiver-closed-"),epoch,values,15000))goto finish;connected=0;
  info[4+epoch*2]=values[3]==6&&values[4]==1&&values[5]==2&&values[6]&&values[7]&&values[8]&&values[9]&&values[10]&&values[11]&&values[12]&&values[13]&&values[14]&&values[15]&&values[16]&&values[17]&&values[18]&&values[19]&&!values[20]&&values[21]==6&&values[22]&&values[23]&&!values[24]&&values[25]&&values[26]&&values[27]&&values[28]&&values[29]&&values[30]&&values[31];if(!info[4+epoch*2])goto finish;Sleep(350);
 }
 start=GetTickCount();while(GetTickCount()-start<5000){if(read(L("\\DiskB\\receiver-final.bin"),values,128)){info[11]=values[2]==3;info[12]=values[2]==3&&values[3]&&values[4]&&values[5]&&values[6];break;}Sleep(25);}
finish:
 if(connected){command(100,2);wait(L("\\DiskB\\receiver-closed-"),epoch,values,15000);}if(key)RegCloseKey(key);info[13]=cp_ce_config_restore(0x12af,0x7ffe)==0;
 if(installed){RegOpenKeyExW((H)0x80000002u,key_path,0,0,&key);if(key){RegDeleteValueW(key,L("DLL"));RegCloseKey(key);}info[14]=RegDeleteKeyW((H)0x80000002u,key_path)==0;}
 write(L("\\DiskB\\receiver-owner-info.bin"),info,sizeof info);write(L("\\DiskB\\receiver-owner-result.txt"),done,sizeof done);ExitThread(0);
}
