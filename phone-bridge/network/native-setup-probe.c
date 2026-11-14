/* Actual helper install/remove operations, only in a disposable CE boot. */
#include "../ce/ce_abi.h"
#include "../ce/mailbox.h"
extern DWORD RegCreateKeyExW(HANDLE,LPCWSTR,DWORD,WCHAR*,DWORD,DWORD,void*,HANDLE*,DWORD*);
extern DWORD RegSetValueExW(HANDLE,LPCWSTR,DWORD,DWORD,const void*,DWORD);
extern DWORD RegOpenKeyExW(HANDLE,LPCWSTR,DWORD,DWORD,HANDLE*);
extern DWORD RegCloseKey(HANDLE);
extern DWORD RegDeleteKeyW(HANDLE,LPCWSTR);
extern HANDLE ActivateDeviceEx(LPCWSTR,const void*,DWORD,void*);
extern BOOL DeactivateDevice(HANDLE);
extern HANDLE CreateFileW(LPCWSTR,DWORD,DWORD,void*,DWORD,DWORD,HANDLE);
extern BOOL WriteFile(HANDLE,const void*,DWORD,DWORD*,void*);
extern BOOL FlushFileBuffers(HANDLE);
extern BOOL MoveFileW(LPCWSTR,LPCWSTR);
extern BOOL DeviceIoControl(HANDLE,DWORD,void*,DWORD,void*,DWORD,DWORD*,void*);
static volatile DWORD version=1;
static DWORD info[32]={0x50535a41,1};static HANDLE port;
static LPCWSTR marker=W("Software\\AzeraNetworkSetup.v1");
static LPCWSTR leaf=W("Drivers\\USB\\LoadClients\\51966_16547_256\\255_65_1\\Default\\AzeraNetworkLab.v1");
static LPCWSTR idkey=W("Drivers\\USB\\ClientDrivers\\AzeraNetworkLab.v1");
static LPCWSTR other=W("Drivers\\USB\\LoadClients\\51966_16547_256\\255_65_1\\Default\\Other.v1");
static BOOL string(HANDLE key,LPCWSTR name,LPCWSTR value){DWORD n=0;while(value[n])n++;return !RegSetValueExW(key,name,0,1,value,(n+1)*2);}
static DWORD present(LPCWSTR path){HANDLE key;DWORD r=RegOpenKeyExW((HANDLE)0x80000002u,path,0,0,&key);if(!r)RegCloseKey(key);return r;}
static DWORD control(DWORD mode){DWORD result=0xffffffffu,actual=0;
 if(!DeviceIoControl(port,0x80002000u,&mode,4,&result,4,&actual,0)||actual!=4)return 0x80000000u|GetLastError();return result;}
void CollectorEntry(void){HANDLE key=0,device=0,file,map=0,lock=0;ABMailbox*mail=0;DWORD disposition,number,written,r;LPCWSTR path=W("Drivers\\AzeraNetworkSetupProbe");
 const WCHAR done[]={0xfeff,'P','A','S','S',' ','s','e','t','u','p',' ','p','r','o','b','e',' ','c','o','m','p','l','e','t','e'};
 if(version!=1){ExitThread(9);return;}
 if(RegCreateKeyExW((HANDLE)0x80000002u,path,0,0,0,0,0,&key,&disposition)||disposition!=1)goto done;
 info[2]=1;number=1;info[3]=string(key,W("Dll"),W("\\DiskB\\AzeraNetworkSetup.dll"))&&string(key,W("Prefix"),W("AZS"))&&!RegSetValueExW(key,W("Index"),0,4,&number,4);RegCloseKey(key);key=0;
 if(!info[3])goto done;device=ActivateDeviceEx(path,0,0,0);info[4]=device!=0;if(!device)goto done;
 port=CreateFileW(W("AZS1:"),0,0,0,3,0,0);info[5]=port!=(HANDLE)0xffffffffu;if(!info[5]){port=0;goto done;}
 info[6]=control(99)==87;
 info[7]=control(1);info[8]=present(leaf)==0&&present(idkey)==0&&present(marker)==0;if(info[7]||!info[8])goto done;
 info[9]=control(1);
 if(!RegOpenKeyExW((HANDLE)0x80000002u,marker,0,0,&key)){string(key,W("Path"),W("\\DiskB\\foreign.dll"));RegCloseKey(key);key=0;}
 info[10]=control(2);info[11]=present(leaf)==0&&present(idkey)==0;
 if(!RegOpenKeyExW((HANDLE)0x80000002u,marker,0,0,&key)){string(key,W("Path"),W("\\DiskB\\AzeraBridgeNet.dll"));RegCloseKey(key);key=0;}
 info[12]=control(2);info[13]=present(leaf)==2&&present(idkey)==2&&present(marker)==2;info[14]=control(2);
 if(!RegCreateKeyExW((HANDLE)0x80000002u,other,0,0,0,0,0,&key,&disposition)&&disposition==1){string(key,W("DLL"),W("\\DiskB\\foreign.dll"));RegCloseKey(key);key=0;
  info[15]=control(1);info[16]=present(other)==0&&present(marker)==2&&present(idkey)==2;RegDeleteKeyW((HANDLE)0x80000002u,other);}
 lock=CreateMutexW(0,0,AB_LOCK_NAME);map=CreateFileMappingW((HANDLE)0xffffffffu,0,4,0,sizeof(ABMailbox),AB_MAIL_NAME);if(map)mail=MapViewOfFile(map,2,0,0,sizeof(ABMailbox));
 if(lock&&mail&&WaitForSingleObject(lock,1000)==0){ab_zero(mail,sizeof(*mail));mail->magic=AB_MAIL_MAGIC;mail->size=sizeof(*mail);mail->state=AB_READY;mail->heartbeat=GetTickCount();ReleaseMutex(lock);
  info[17]=control(1);if(WaitForSingleObject(lock,1000)==0){mail->state=AB_OFFLINE;ReleaseMutex(lock);}}
 info[18]=present(marker)==2&&present(idkey)==2;
 if(MoveFileW(W("\\DiskB\\AzeraBridgeNet.dll"),W("\\DiskB\\AzeraBridgeNet.disabled"))){info[19]=control(1);info[20]=MoveFileW(W("\\DiskB\\AzeraBridgeNet.disabled"),W("\\DiskB\\AzeraBridgeNet.dll"));info[21]=present(marker)==2&&present(idkey)==2;}
 info[22]=present(W("Drivers\\USB\\LoadClients\\Default\\Default\\3\\Hid_Class"))==0&&present(W("Drivers\\USB\\LoadClients\\Default\\Default\\8\\Mass_Storage_Class"))==0;
 if(!RegCreateKeyExW((HANDLE)0x80000002u,marker,0,0,0,0,0,&key,&disposition)&&disposition==1){RegCloseKey(key);key=0;
  info[27]=control(2);info[28]=present(marker)==0;info[29]=RegDeleteKeyW((HANDLE)0x80000002u,marker)==0;}
done:
 if(key)RegCloseKey(key);if(mail)UnmapViewOfFile(mail);if(map)CloseHandle(map);if(lock)CloseHandle(lock);
 if(port)info[23]=CloseHandle(port);if(device)info[24]=DeactivateDevice(device);if(info[2]&&(!device||info[24]))info[25]=RegDeleteKeyW((HANDLE)0x80000002u,path)==0;
 info[26]=GetLastError();r=0;(void)r;
 file=CreateFileW(W("\\DiskB\\setup-info.bin"),0x40000000u,0,0,2,0x80,0);if(file!=(HANDLE)0xffffffffu){WriteFile(file,info,sizeof info,&written,0);FlushFileBuffers(file);CloseHandle(file);}
 file=CreateFileW(W("\\DiskB\\setup-result.tmp"),0x40000000u,0,0,2,0x80,0);if(file!=(HANDLE)0xffffffffu){WriteFile(file,done,sizeof done,&written,0);FlushFileBuffers(file);CloseHandle(file);MoveFileW(W("\\DiskB\\setup-result.tmp"),W("\\DiskB\\result.txt"));}ExitThread(0);}
