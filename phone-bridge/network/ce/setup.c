/* Explicit, synchronous setup operations hosted by Device Manager. */
#include "../../ce/ce_abi.h"
#include "../../ce/mailbox.h"
extern void*GetProcAddressW(HANDLE,LPCWSTR);
extern DWORD RegOpenKeyExW(HANDLE,LPCWSTR,DWORD,DWORD,HANDLE*);
extern DWORD RegCreateKeyExW(HANDLE,LPCWSTR,DWORD,WCHAR*,DWORD,DWORD,void*,HANDLE*,DWORD*);
extern DWORD RegQueryValueExW(HANDLE,LPCWSTR,DWORD*,DWORD*,void*,DWORD*);
extern DWORD RegSetValueExW(HANDLE,LPCWSTR,DWORD,DWORD,const void*,DWORD);
extern DWORD RegEnumKeyExW(HANDLE,DWORD,WCHAR*,DWORD*,DWORD*,WCHAR*,DWORD*,void*);
extern DWORD RegCloseKey(HANDLE);
extern DWORD RegDeleteKeyW(HANDLE,LPCWSTR);
static HANDLE module;
static LPCWSTR marker=W("Software\\AzeraNetworkSetup.v1"),id=W("AzeraNetworkLab.v1");
static LPCWSTR idkey=W("Drivers\\USB\\ClientDrivers\\AzeraNetworkLab.v1");
static LPCWSTR parent=W("Drivers\\USB\\LoadClients\\51966_16547_256\\255_65_1\\Default");
static LPCWSTR leaf=W("Drivers\\USB\\LoadClients\\51966_16547_256\\255_65_1\\Default\\AzeraNetworkLab.v1");
typedef BOOL(*IDFn)(LPCWSTR);
typedef BOOL(*RegisterFn)(LPCWSTR,LPCWSTR,LPCWSTR,const USBSettings*);
typedef BOOL(*RemoveFn)(LPCWSTR,LPCWSTR,const USBSettings*);
static USBSettings settings={40,AB_VID,AB_PID,AB_RELEASE,255,65,1,0xffffffffu,0xffffffffu,0xffffffffu};
BOOL DllEntry(HANDLE h,DWORD reason,void*unused){(void)unused;if(reason==1)module=h;return 1;}
DWORD AZS_Init(DWORD context){(void)context;return 1;}
BOOL AZS_Deinit(DWORD context){(void)context;return 1;}
DWORD AZS_Open(DWORD context,DWORD access,DWORD share){(void)context;(void)access;(void)share;return 1;}
BOOL AZS_Close(DWORD context){(void)context;return 1;}
static DWORD exists(LPCWSTR path){HANDLE key;DWORD r=RegOpenKeyExW((HANDLE)0x80000002u,path,0,0,&key);if(!r)RegCloseKey(key);return r;}
static int same(LPCWSTR a,LPCWSTR b){unsigned i=0;while(a[i]&&a[i]==b[i])i++;return a[i]==b[i];}
static DWORD text(LPCWSTR path,LPCWSTR name,WCHAR*out){HANDLE key;DWORD type=0,bytes=520,r;
 r=RegOpenKeyExW((HANDLE)0x80000002u,path,0,0,&key);if(r)return r;
 r=RegQueryValueExW(key,name,0,&type,out,&bytes);RegCloseKey(key);
 if(r)return r;if(type!=1||bytes<2||bytes>520||(bytes&1)||out[bytes/2-1])return 13;return 0;}
static DWORD set_string(HANDLE key,LPCWSTR name,LPCWSTR value){DWORD n=0;while(value[n])n++;return RegSetValueExW(key,name,0,1,value,(n+1)*2);}
static DWORD empty_parent(void){HANDLE key;WCHAR name[260];DWORD n=260,r=RegOpenKeyExW((HANDLE)0x80000002u,parent,0,0,&key);if(r==2)return 0;if(r)return r;
 r=RegEnumKeyExW(key,0,name,&n,0,0,0,0);RegCloseKey(key);return r==259?0:(r?r:183);}
static DWORD busy(void){HANDLE lock=0,map=0;ABMailbox*mail=0;DWORD result=0,r;
 lock=CreateMutexW(0,0,AB_LOCK_NAME);if(!lock)return 21;r=WaitForSingleObject(lock,50);if(r!=0&&r!=0x80){CloseHandle(lock);return 170;}
 map=CreateFileMappingW((HANDLE)0xffffffffu,0,4,0,sizeof(ABMailbox),AB_MAIL_NAME);if(map)mail=MapViewOfFile(map,2,0,0,sizeof(ABMailbox));
 if(!mail)result=21;
 else if(mail->magic==AB_MAIL_MAGIC&&mail->size==sizeof(*mail)&&mail->state!=AB_OFFLINE&&GetTickCount()-mail->heartbeat<2000)result=170;
 if(mail)UnmapViewOfFile(mail);if(map)CloseHandle(map);ReleaseMutex(lock);CloseHandle(lock);return result;}
static DWORD owned(LPCWSTR path){WCHAR value[260];DWORD r=text(marker,W("Path"),value);if(r)return r;return same(value,path)?0:183;}
static DWORD marker_phase(void){HANDLE key;DWORD phase=0,type=0,bytes=4,r=RegOpenKeyExW((HANDLE)0x80000002u,marker,0,0,&key);if(r)return 0;
 r=RegQueryValueExW(key,W("Phase"),0,&type,&phase,&bytes);RegCloseKey(key);return !r&&type==4&&bytes==4?phase:0;}
static DWORD remove_owned(LPCWSTR path,IDFn unregid,RemoveFn unreg){DWORD r,phase;WCHAR value[260];HANDLE key;DWORD bytes=4,type=0;
 r=exists(marker);if(r==2){DWORD a=exists(leaf),b=exists(idkey);return a==2&&b==2?0:183;}if(r)return r;
 r=owned(path);if(r)return r==2?13:r;
 r=RegOpenKeyExW((HANDLE)0x80000002u,marker,0,0,&key);if(r)return r;
 r=RegQueryValueExW(key,W("Phase"),0,&type,&phase,&bytes);RegCloseKey(key);if(r||type!=4||bytes!=4||(phase!=1&&phase!=2))return 13;
 r=exists(leaf);if(!r){
  r=text(leaf,W("DLL"),value);if((r&&!(phase==1&&r==2))||(!r&&!same(value,path)))return 183;
  if(!unreg(id,0,&settings)&&exists(leaf)!=2)return GetLastError()?GetLastError():21;
 }else if(r!=2)return r;
 r=exists(idkey);if(!r){if(!unregid(id)&&exists(idkey)!=2)return GetLastError()?GetLastError():21;}else if(r!=2)return r;
 if(exists(leaf)!=2||exists(idkey)!=2)return 13;
 return RegDeleteKeyW((HANDLE)0x80000002u,marker);}
static DWORD operation(DWORD op){HANDLE serial=0,owner=0,usb=0,key=0;DWORD result=0,r,disposition,phase=1,n,i;WCHAR path[260],value[260];IDFn regid=0,unregid=0;RegisterFn reg=0;RemoveFn unreg=0;
 if(op!=1&&op!=2)return 87;
 serial=CreateMutexW(0,0,W("Azera.NetworkSetup.Operation.v1"));if(!serial)return 21;
 r=WaitForSingleObject(serial,1000);if(r!=0&&r!=0x80){CloseHandle(serial);return 170;}
 owner=CreateMutexW(0,0,W("Azera.Headunit.NetworkOwner.v1"));if(!owner){result=21;goto done;}
 r=WaitForSingleObject(owner,0);if(r!=0&&r!=0x80){CloseHandle(owner);owner=0;result=170;goto done;}
 result=busy();if(result)goto done;
 n=GetModuleFileNameW(module,path,260);if(!n||n>=235){result=206;goto done;}
 while(n&&path[n-1]!='\\'&&path[n-1]!='/')n--;if(!n||path[0]!='\\'){result=3;goto done;}
 for(i=0;W("AzeraBridgeNet.dll")[i];i++)path[n+i]=W("AzeraBridgeNet.dll")[i];path[n+i]=0;
 usb=LoadLibraryW(W("usbd.dll"));if(!usb){result=GetLastError()?GetLastError():21;goto done;}
 regid=(void*)GetProcAddressW(usb,W("RegisterClientDriverID"));unregid=(void*)GetProcAddressW(usb,W("UnRegisterClientDriverID"));reg=(void*)GetProcAddressW(usb,W("RegisterClientSettings"));unreg=(void*)GetProcAddressW(usb,W("UnRegisterClientSettings"));
 if(!regid||!unregid||!reg||!unreg){result=127;goto done;}
 if(op==2){result=remove_owned(path,unregid,unreg);goto done;}
 r=exists(marker);if(!r){result=owned(path);if(result)goto done;if(marker_phase()!=2){result=13;goto done;}result=text(leaf,W("DLL"),value);if(!result&&!same(value,path))result=183;if(!result&&exists(idkey))result=13;goto done;}
 if(r!=2){result=r;goto done;}result=empty_parent();if(result)goto done;
 r=exists(idkey);if(r!=2){result=r?r:183;goto done;}
 /* Validate the sibling client DLL before claiming any registry state. */
 {HANDLE client=LoadLibraryW(path);if(!client){result=GetLastError()?GetLastError():21;goto done;}result=GetProcAddressW(client,W("USBDeviceAttach"))?0:127;FreeLibrary(client);if(result)goto done;}
 r=RegCreateKeyExW((HANDLE)0x80000002u,marker,0,0,0,0,0,&key,&disposition);if(r){result=r;goto done;}if(disposition!=1){RegCloseKey(key);key=0;result=183;goto done;}
 result=set_string(key,W("Path"),path);if(!result)result=RegSetValueExW(key,W("Phase"),0,4,&phase,4);
 if(result){RegCloseKey(key);key=0;RegDeleteKeyW((HANDLE)0x80000002u,marker);goto done;}
 if(!regid(id)||!reg(path,id,0,&settings)){result=GetLastError()?GetLastError():21;goto rollback;}
 result=text(leaf,W("DLL"),value);if(!result&&!same(value,path))result=13;if(result)goto rollback;
 phase=2;result=RegSetValueExW(key,W("Phase"),0,4,&phase,4);if(result)goto rollback;goto done;
rollback:
 RegCloseKey(key);key=0;{DWORD rollback=remove_owned(path,unregid,unreg);if(rollback)result=rollback;}
done:
 if(key)RegCloseKey(key);if(usb)FreeLibrary(usb);if(owner){ReleaseMutex(owner);CloseHandle(owner);}ReleaseMutex(serial);CloseHandle(serial);return result?result:0;}
BOOL AZS_IOControl(DWORD context,DWORD code,void*in,DWORD in_bytes,void*out,DWORD out_bytes,DWORD*actual){DWORD result;(void)context;
 if(actual)*actual=0;if(code!=0x80002000u||!in||in_bytes!=4||!out||out_bytes!=4)return 0;
 result=operation(*(DWORD*)in);*(DWORD*)out=result;if(actual)*actual=4;return 1;}
