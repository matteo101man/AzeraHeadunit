/* Setup: register (Install/Repair) or remove (Restore factory, Uninstall) the
 * ESP32 bridge's USB client driver, AzeraBridgeNet.dll, so the PPP link that
 * carries G Market's internet features comes up when the bridge is plugged in.
 *
 * Same steps as phone-bridge/network/ce/setup-ui.c: Device Manager hosts
 * AzeraNetworkSetup.dll for one call (a temporary Drivers\AzeraNetworkSetupHost.v1
 * key, ActivateDeviceEx, IOCTL 0x80002000 with 1 = register, 2 = remove,
 * DeactivateDevice, key deleted). The helper registers only VID CAFE / PID
 * 40A3, owns its registration (Software\AzeraNetworkSetup.v1), refuses a
 * competing driver (183) or an active bridge (170), and derives the client
 * path from its own folder, \DiskA3\GMarket, so all four DLLs live there:
 * AzeraBridgeNet.dll, AzeraNetwork.dll, AzeraNetStream.dll, AzeraNetworkSetup.dll.
 * A failure here never fails the install: G Market runs without internet. */
#ifndef GM_INSTALL_NET_BRIDGE_H
#define GM_INSTALL_NET_BRIDGE_H
#include "common.h"
#ifndef IA_HOST_TEST
extern IA_API U32 RegCreateKeyExW(H,const W*,U32,W*,U32,U32,void*,H*,U32*);
extern IA_API U32 RegSetValueExW(H,const W*,U32,U32,const void*,U32);
extern IA_API U32 RegCloseKey(H);
extern IA_API U32 RegDeleteKeyW(H,const W*);
extern IA_API H ActivateDeviceEx(const W*,const void*,U32,void*);
extern IA_API int DeactivateDevice(H);
extern IA_API int DeviceIoControl(H,U32,void*,U32,void*,U32,U32*,void*);
#define IA_HKLM ((H)0x80000002u)
#define IA_NET_HOST L"Drivers\\AzeraNetworkSetupHost.v1"
static U32 ia_reg_string(H key,const W*name,const W*value){U32 n=0;while(value[n])n++;return RegSetValueExW(key,name,0,1,value,(n+1)*2);}
/* 0 = done; otherwise the helper's or CE's error code. */
static U32 ia_net_op(U32 mode){W dll[300],p[300];H key=0,dev=0,port=0;U32 result=0,disp=0,one=1,got=0,r;
 static const W*need[]={L"AzeraBridgeNet.dll",L"AzeraNetwork.dll",L"AzeraNetStream.dll",L"AzeraNetworkSetup.dll",0};U32 i;
 for(i=0;need[i];i++)if(!ia_exists(ia_path(p,IA_DIR,need[i])))return 2;
 ia_path(dll,IA_DIR,L"AzeraNetworkSetup.dll");
 RegDeleteKeyW(IA_HKLM,IA_NET_HOST);   /* our own host key, left by a power cut mid-setup */
 r=RegCreateKeyExW(IA_HKLM,IA_NET_HOST,0,0,0,0,0,&key,&disp);if(r)return r;if(disp!=1){RegCloseKey(key);return 183;}
 if(ia_reg_string(key,L"Dll",dll)||ia_reg_string(key,L"Prefix",L"AZS")||RegSetValueExW(key,L"Index",0,4,&one,4)){result=13;goto release;}
 RegCloseKey(key);key=0;dev=ActivateDeviceEx(IA_NET_HOST,0,0,0);if(!dev){result=GetLastError()?GetLastError():21;goto release;}
 port=CreateFileW(L"AZS1:",0,0,0,3,0,0);if(port==BAD){port=0;result=GetLastError()?GetLastError():21;goto release;}
 if(!DeviceIoControl(port,0x80002000u,&mode,4,&result,4,&got,0)||got!=4)result=GetLastError()?GetLastError():21;
release:
 if(key)RegCloseKey(key);if(port)CloseHandle(port);if(dev&&!DeactivateDevice(dev)&&!result)result=GetLastError()?GetLastError():21;
 RegDeleteKeyW(IA_HKLM,IA_NET_HOST);return result;}
static void ia_net_note(char*why,const char*what,U32 e){char t[12];ia_sappend(why,what);ia_utoa(t,e);ia_sappend(why,t);
 ia_sappend(why,e==170?": unplug the Wi-Fi bridge, then Repair)":e==183?": another driver owns that USB ID)":e==2?": network files missing)":")");}
static void ia_net_install(char*why){U32 e=ia_net_op(1);if(e)ia_net_note(why,"; Wi-Fi bridge driver not registered (error ",e);else ia_sappend(why,"; Wi-Fi bridge driver registered");}
static void ia_net_remove(char*why){U32 e=ia_net_op(2);if(e&&e!=2)ia_net_note(why,"; Wi-Fi bridge driver not removed (error ",e);else if(!e)ia_sappend(why,"; Wi-Fi bridge driver removed");}
#else
static void ia_net_install(char*why){(void)why;}
static void ia_net_remove(char*why){(void)why;}
#endif
#endif
