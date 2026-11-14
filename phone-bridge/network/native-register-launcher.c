/* The helper is activated only for this disposable native probe. */
#include "../ce/ce_abi.h"
extern DWORD RegCreateKeyExW(HANDLE,LPCWSTR,DWORD,WCHAR*,DWORD,DWORD,void*,HANDLE*,DWORD*);
extern DWORD RegSetValueExW(HANDLE,LPCWSTR,DWORD,DWORD,const void*,DWORD);
extern DWORD RegCloseKey(HANDLE);
extern DWORD RegDeleteKeyW(HANDLE,LPCWSTR);
extern HANDLE ActivateDeviceEx(LPCWSTR,const void*,DWORD,void*);
extern BOOL DeactivateDevice(HANDLE);
extern HANDLE CreateFileW(LPCWSTR,DWORD,DWORD,void*,DWORD,DWORD,HANDLE);
extern BOOL WriteFile(HANDLE,const void*,DWORD,DWORD*,void*);
extern BOOL FlushFileBuffers(HANDLE);
extern BOOL MoveFileW(LPCWSTR,LPCWSTR);
static volatile DWORD launcher_version=1;
static BOOL string(HANDLE key,LPCWSTR name,LPCWSTR value){DWORD n=0;while(value[n])n++;return !RegSetValueExW(key,name,0,1,value,(n+1)*2);}
void CollectorEntry(void){HANDLE key=0,device=0,file;DWORD disposition,number,written,info[8]={0x4c525a41,1};LPCWSTR path=W("Drivers\\AzeraRegistrationProbe");
 const WCHAR marker[]={0xfeff,'P','A','S','S',' ','r','e','g','i','s','t','e','r',' ','p','r','o','b','e',' ','c','o','m','p','l','e','t','e'};
 if(launcher_version!=1){ExitThread(9);return;}
 if(RegCreateKeyExW((HANDLE)0x80000002u,path,0,0,0,0,0,&key,&disposition))goto done;
 if(disposition!=1){RegCloseKey(key);goto done;}info[2]=1;
 number=1;info[3]=string(key,W("Dll"),W("\\DiskB\\AzeraRegisterProbe.dll"))&&string(key,W("Prefix"),W("AZS"))&&!RegSetValueExW(key,W("Index"),0,4,&number,4);RegCloseKey(key);
 if(info[3]){device=ActivateDeviceEx(path,0,0,0);info[4]=device!=0;info[7]=GetLastError();}
 if(device)info[5]=DeactivateDevice(device);
 if(!device||info[5])info[6]=RegDeleteKeyW((HANDLE)0x80000002u,path)==0;
done:
 file=CreateFileW(W("\\DiskB\\register-launcher.bin"),0x40000000u,0,0,2,0x80,0);if(file!=(HANDLE)0xffffffffu){WriteFile(file,info,sizeof info,&written,0);FlushFileBuffers(file);CloseHandle(file);}
 file=CreateFileW(W("\\DiskB\\register-result.tmp"),0x40000000u,0,0,2,0x80,0);if(file!=(HANDLE)0xffffffffu){WriteFile(file,marker,sizeof marker,&written,0);FlushFileBuffers(file);CloseHandle(file);MoveFileW(W("\\DiskB\\register-result.tmp"),W("\\DiskB\\result.txt"));}ExitThread(0);}
