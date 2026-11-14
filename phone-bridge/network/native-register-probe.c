/* Disposable-ROM inspection of the real USB registration API and key layout. */
#include "../ce/ce_abi.h"
#include "../shared/bridge_protocol.h"
extern void*GetProcAddressW(HANDLE,LPCWSTR);
extern DWORD RegOpenKeyExW(HANDLE,LPCWSTR,DWORD,DWORD,HANDLE*);
extern DWORD RegEnumKeyExW(HANDLE,DWORD,WCHAR*,DWORD*,DWORD*,WCHAR*,DWORD*,void*);
extern DWORD RegCloseKey(HANDLE);
extern HANDLE CreateFileW(LPCWSTR,DWORD,DWORD,void*,DWORD,DWORD,HANDLE);
extern BOOL WriteFile(HANDLE,const void*,DWORD,DWORD*,void*);
extern BOOL FlushFileBuffers(HANDLE);
extern BOOL MoveFileW(LPCWSTR,LPCWSTR);
static HANDLE log;
static volatile DWORD version=1;
static void line(LPCWSTR s){DWORD n=0,w;while(s[n])n++;WriteFile(log,s,n*2,&w,0);WriteFile(log,W("\r\n"),4,&w,0);}
static void tree(HANDLE parent,LPCWSTR path,unsigned depth){HANDLE key;DWORD i,n,r;WCHAR name[260],full[520];unsigned j,k;
 if(depth>5||RegOpenKeyExW(parent,path,0,0,&key))return;
 for(i=0;i<128;i++){n=260;r=RegEnumKeyExW(key,i,name,&n,0,0,0,0);if(r)break;
  for(j=0;path[j]&&j<250;j++)full[j]=path[j];full[j++]='\\';for(k=0;k<n&&j<510;k++)full[j++]=name[k];full[j]=0;line(full);tree(parent,full,depth+1);}
 RegCloseKey(key);}
void CollectorEntry(void){typedef BOOL(*ID)(LPCWSTR);typedef BOOL(*Register)(LPCWSTR,LPCWSTR,LPCWSTR,const USBSettings*);typedef BOOL(*Remove)(LPCWSTR,LPCWSTR,const USBSettings*);
 HANDLE dll,file;ID regid,unregid;Register reg;Remove remove;DWORD info[8]={0x47525a41,1},written;WCHAR marker[]={0xfeff,'P','A','S','S',' ','r','e','g','i','s','t','e','r',' ','p','r','o','b','e',' ','c','o','m','p','l','e','t','e'};
 USBSettings settings={40,AB_VID,AB_PID,AB_RELEASE,255,65,1,0xffffffffu,0xffffffffu,0xffffffffu};LPCWSTR id=W("AzeraNetworkProbe.v1");
 if(version!=1){return;}
 log=CreateFileW(W("\\DiskB\\registration-tree.txt"),0x40000000u,0,0,2,0x80,0);if(log==(HANDLE)0xffffffffu)goto done;
 WriteFile(log,marker,2,&written,0);info[7]=1;dll=LoadLibraryW(W("usbd.dll"));if(!dll)goto close;info[7]=2;
 regid=(void*)GetProcAddressW(dll,W("RegisterClientDriverID"));unregid=(void*)GetProcAddressW(dll,W("UnRegisterClientDriverID"));reg=(void*)GetProcAddressW(dll,W("RegisterClientSettings"));remove=(void*)GetProcAddressW(dll,W("UnRegisterClientSettings"));
 if(!regid||!unregid||!reg||!remove)goto release;info[7]=3;
 line(W("BEFORE"));tree((HANDLE)0x80000002u,W("Drivers\\USB\\LoadClients"),0);
 info[2]=regid(id);if(info[2])info[3]=reg(W("\\DiskB\\AzeraBridgeNet.dll"),id,0,&settings);
 line(W("REGISTERED"));tree((HANDLE)0x80000002u,W("Drivers\\USB\\LoadClients"),0);tree((HANDLE)0x80000002u,W("Drivers\\USB\\ClientDrivers"),0);
 if(info[3])info[4]=remove(id,0,&settings);if(info[2])info[5]=unregid(id);info[6]=GetLastError();
 line(W("REMOVED"));tree((HANDLE)0x80000002u,W("Drivers\\USB\\LoadClients"),0);
release:FreeLibrary(dll);
close:FlushFileBuffers(log);CloseHandle(log);
done:
 info[6]=GetLastError();
 file=CreateFileW(W("\\DiskB\\register-info.bin"),0x40000000u,0,0,2,0x80,0);if(file!=(HANDLE)0xffffffffu){WriteFile(file,info,sizeof info,&written,0);FlushFileBuffers(file);CloseHandle(file);}
#ifndef REGISTRATION_KERNEL
 file=CreateFileW(W("\\DiskB\\register-result.tmp"),0x40000000u,0,0,2,0x80,0);if(file!=(HANDLE)0xffffffffu){WriteFile(file,marker,sizeof marker,&written,0);FlushFileBuffers(file);CloseHandle(file);MoveFileW(W("\\DiskB\\register-result.tmp"),W("\\DiskB\\result.txt"));}ExitThread(0);
#endif
}
