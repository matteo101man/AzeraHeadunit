/* Explicit bench setup/removal. Never launched by the build or Homebrew. */
#include "ce_abi.h"
#include "../shared/bridge_protocol.h"
extern void *GetProcAddressW(HANDLE,LPCWSTR);
typedef BOOL (*IDFn)(LPCWSTR);
typedef BOOL (*RegisterFn)(LPCWSTR,LPCWSTR,LPCWSTR,const USBSettings*);
typedef BOOL (*UnregisterFn)(LPCWSTR,LPCWSTR,const USBSettings*);
void BridgeRegisterEntry(void) {
    WCHAR path[260];DWORD n,i;HANDLE usbd,dll;int choice;BOOL ok=0;
    USBSettings s={40,AB_VID,AB_PID,AB_RELEASE,0xff,0x41,1,0xffffffffu,0xffffffffu,0xffffffffu};
    LPCWSTR id=W("AzeraBridgeLab.v1");
    IDFn regid,unregid;RegisterFn reg;UnregisterFn unreg;
    choice=MessageBoxW(0,W("BENCH PROTOTYPE: physical compatibility is unverified.\n\nYES: register only CAFE:40A3 revision 0100.\nNO: remove that lab registration.\nCANCEL: leave registry unchanged.\n\nDisconnect the bridge before removal. A reboot is needed to unload the pinned lab driver."),W("Azera bridge registration"),3);
    if(choice!=6&&choice!=7){ExitThread(0);return;}
    usbd=LoadLibraryW(W("usbd.dll"));if(!usbd)goto done;
    regid=(IDFn)GetProcAddressW(usbd,W("RegisterClientDriverID"));
    unregid=(IDFn)GetProcAddressW(usbd,W("UnRegisterClientDriverID"));
    reg=(RegisterFn)GetProcAddressW(usbd,W("RegisterClientSettings"));
    unreg=(UnregisterFn)GetProcAddressW(usbd,W("UnRegisterClientSettings"));
    if(!regid||!unregid||!reg||!unreg)goto release;
    if(choice==7){ok=unreg(id,0,&s);if(ok)ok=unregid(id);goto release;}
    n=GetModuleFileNameW(0,path,260);if(!n||n>=240)goto release;
    while(n&&path[n-1]!='\\'&&path[n-1]!='/')n--;
    if(!n)goto release;
    for(i=0;W("AzeraBridge.dll")[i];i++)path[n+i]=W("AzeraBridge.dll")[i];path[n+i]=0;
    dll=LoadLibraryW(path);if(!dll)goto release;
    ok=GetProcAddressW(dll,W("USBDeviceAttach"))!=0;FreeLibrary(dll);
    if(ok)ok=regid(id)&&reg(path,id,0,&s);
release:
    FreeLibrary(usbd);
done:
    MessageBoxW(0,ok?W("Registration operation succeeded. This does not prove USB communication. Reconnect the bridge and run AzeraBridgeTest for a bench test."):W("Registration operation failed or was incomplete. Inspect the lab-specific registry entry before retrying. No broad USB class was registered."),W("Azera bridge registration"),0);
    ExitThread(ok?0:1);
}
