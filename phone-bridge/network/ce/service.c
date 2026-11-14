/* Private CE network lifecycle. No UI waits, OEM ports or broad registrations. */
#include "../../ce/ce_abi.h"
#include "../service-api.h"
#include "../net_mailbox.h"
extern DWORD RegCreateKeyExW(HANDLE,LPCWSTR,DWORD,WCHAR*,DWORD,DWORD,void*,HANDLE*,DWORD*);
extern DWORD RegSetValueExW(HANDLE,LPCWSTR,DWORD,DWORD,const void*,DWORD);
extern DWORD RegCloseKey(HANDLE);
extern DWORD RegDeleteKeyW(HANDLE,LPCWSTR);
extern HANDLE ActivateDeviceEx(LPCWSTR,const void*,DWORD,void*);
extern BOOL DeactivateDevice(HANDLE);
extern DWORD RasValidateEntryName(LPCWSTR,LPCWSTR);
extern DWORD RasSetEntryProperties(LPCWSTR,LPCWSTR,void*,DWORD,void*,DWORD);
extern DWORD RasDeleteEntry(LPCWSTR,LPCWSTR);
extern DWORD RasDial(void*,LPCWSTR,void*,DWORD,void*,HANDLE*);
extern DWORD RasHangUp(HANDLE);
extern DWORD RasGetConnectStatus(HANDLE,void*);
extern DWORD RasGetProjectionInfoW(HANDLE,DWORD,void*,DWORD*);
extern void*GetProcAddressW(HANDLE,LPCWSTR);

static HANDLE module,pin,guard,thread,owner,net_lock_handle,net_map,device;
static ANMailbox*net;
static volatile int32_t running,closing;
static DWORD desired,desired_epoch,key_owned,profile_owned;
static ASStatus view={sizeof(ASStatus)};
static HANDLE volatile connection;
static HANDLE dial_thread;
static DWORD dial_params[366],dial_result,entry[868];
static LPCWSTR key_name=W("Drivers\\AzeraWifiNet"),profile=W("AzeraWifiLab");
BOOL DllEntry(HANDLE h,DWORD reason,void*unused){(void)unused;if(reason==1)module=h;return 1;}
static int acquire(HANDLE h,DWORD ms){DWORD r=WaitForSingleObject(h,ms);return r==0||r==0x80;}
static void publish(DWORD state,DWORD error,DWORD ras,DWORD epoch,DWORD bridge,const uint8_t*ip){
 if(acquire(guard,50)){view.state=state;view.error=error;view.ras_state=ras;view.epoch=epoch;view.bridge_error=bridge;view.heartbeat=GetTickCount();
  if(ip)an_copy(view.ipv4,ip,4);else an_zero(view.ipv4,4);ReleaseMutex(guard);}}
static int string(HANDLE h,LPCWSTR name,LPCWSTR value){DWORD n=0;while(value[n])n++;return !RegSetValueExW(h,name,0,1,value,(n+1)*2);}
static int number(HANDLE h,LPCWSTR name,DWORD value){return !RegSetValueExW(h,name,0,4,&value,4);}
static DWORD cleanup(void){DWORD error=0,r;unsigned i;
 if(profile_owned){error=RasDeleteEntry(0,profile);if(!error)profile_owned=0;}
 if(device){for(i=0;i<20;i++){if(DeactivateDevice(device)){device=0;break;}Sleep(50);}if(device)error=GetLastError()?GetLastError():170;}
 if(key_owned&&!device){
  /* CE can retain a provider's open subkey while permitting deletion of our
     parent tree. The owned parent deletion determines cleanup success. */
  RegDeleteKeyW((HANDLE)0x80000002u,W("Drivers\\AzeraWifiNet\\Unimodem"));
  r=RegDeleteKeyW((HANDLE)0x80000002u,key_name);if(!r||r==2)key_owned=0;
  if(r&&r!=2&&!error)error=r;
 }
 return error;}
static DWORD prepare(void){HANDLE key=0,sub=0;DWORD disposition,n,i,result;WCHAR path[260];
 static const uint8_t cfg[24]={0x10,0,0,0,5,0,0,0,0x10,1,0,0,0,0x4b,0,0,0,0,8,0,0,0,0,0};
 n=GetModuleFileNameW(module,path,260);if(!n||n>=235)return 206;
 while(n&&path[n-1]!='\\'&&path[n-1]!='/')n--;if(!n)return 3;
 for(i=0;W("AzeraNetStream.dll")[i];i++)path[n+i]=W("AzeraNetStream.dll")[i];path[n+i]=0;
 {HANDLE probe=LoadLibraryW(path);if(!probe)return GetLastError()?GetLastError():21;FreeLibrary(probe);}
 result=RegCreateKeyExW((HANDLE)0x80000002u,key_name,0,0,0,0,0,&key,&disposition);if(result)return result;
 if(disposition!=1){RegCloseKey(key);return 183;}key_owned=1;
 if(!string(key,W("Dll"),path)||!string(key,W("Prefix"),W("AZN"))||!number(key,W("Index"),1)||
  !string(key,W("Tsp"),W("Unimodem.dll"))||!number(key,W("DeviceType"),0)||!string(key,W("FriendlyName"),W("Azera ESP32 PPP"))||
  !string(key,W("IClass"),W("{CC5195AC-BA49-48a0-BE17-DF6D1B0173DD}"))){RegCloseKey(key);return 13;}
 result=RegCreateKeyExW(key,W("Unimodem"),0,0,0,0,0,&sub,&disposition);
 if(!result){
  if(!string(sub,W("Tsp"),W("Unimodem.dll"))||!number(sub,W("DeviceType"),0)||!string(sub,W("FriendlyName"),W("Azera ESP32 PPP"))||RegSetValueExW(sub,W("DevConfig"),0,3,cfg,sizeof(cfg)))result=13;
  RegCloseKey(sub);}
 RegCloseKey(key);if(result)return result;
 device=ActivateDeviceEx(key_name,0,0,0);if(!device)return GetLastError()?GetLastError():21;
 /* Give TAPI's device notification worker time to discover the new provider. */
 for(i=0;i<10&&!closing;i++)Sleep(50);
 result=RasValidateEntryName(0,profile);if(result)return result;
 an_zero(entry,sizeof(entry));entry[0]=sizeof(entry);entry[1]=0x10; /* Remote default gateway. */
 entry[81]=4;entry[82]=1;
 for(i=0;W("direct")[i];i++)((WCHAR*)((uint8_t*)entry+1892))[i]=W("direct")[i];
 for(i=0;W("Azera ESP32 PPP")[i];i++)((WCHAR*)((uint8_t*)entry+1926))[i]=W("Azera ESP32 PPP")[i];
 result=RasSetEntryProperties(0,profile,entry,sizeof(entry),0,0);if(result)return result;profile_owned=1;return 0;
}
static int bridge(DWORD*error){static DWORD observed,heartbeat;DWORD now=GetTickCount();int ready=-1;*error=0;
 if(net&&acquire(net_lock_handle,0)){
  ready=0;observed=0;
  if(net->magic==AN_MAGIC&&net->size==sizeof(*net)&&now-net->heartbeat<2000){*error=net->error;ready=net->online&&!net->error;heartbeat=net->heartbeat;observed=1;}
  ReleaseMutex(net_lock_handle);}
 if(ready<0&&(!observed||now-heartbeat>=2000))ready=0;
 return ready;}
static DWORD dial(void*unused){(void)unused;dial_result=RasDial(0,0,dial_params,0,0,(HANDLE*)&connection);return 0;}
static void local_ip(uint8_t*out){
 /* CE RASPPPIP contains only size, error and 16 UTF-16 address characters. */
 struct {DWORD size,error;WCHAR text[16];} projection;DWORD bytes=sizeof(projection);unsigned i=0,k,n,digits;uint8_t parsed[4];
 an_zero(out,4);an_zero(&projection,sizeof projection);projection.size=sizeof projection;
 if(RasGetProjectionInfoW(connection,0x8021,&projection,&bytes)||projection.error)return;
 for(k=0;k<4;k++){
  n=digits=0;while(i<16&&projection.text[i]>='0'&&projection.text[i]<='9'){
   n=n*10+projection.text[i++]-'0';if(++digits>3||n>255)return;}
  if(!digits||i>=16||projection.text[i]!=(k==3?0:'.'))return;
  parsed[k]=(uint8_t)n;i++;
 }
 an_copy(out,parsed,4);
}
static DWORD worker(void*unused){DWORD on=0,epoch=0,active_epoch=0,attempted=0,fault=0,draining=0,hung=0,be=0,ras[76],r,error=0;uint8_t ip[4]={0};int ready;unsigned i;
 (void)unused;owner=CreateMutexW(0,0,W("Azera.Headunit.NetworkOwner.v1"));
 if(!owner||!acquire(owner,0)){publish(AS_FAILED,170,0,0,0,0);goto done;}
 net_lock_handle=CreateMutexW(0,0,W("AzeraBridgeLab.NetLock.v1"));net_map=CreateFileMappingW((HANDLE)0xffffffffu,0,4,0,sizeof(ANMailbox),W("AzeraBridgeLab.Net.v1"));
 if(net_map)net=(ANMailbox*)MapViewOfFile(net_map,2,0,0,sizeof(ANMailbox));
 if(!net_lock_handle||!net){publish(AS_FAILED,21,0,0,0,0);goto release;}
 while(1){
  if(acquire(guard,50)){on=desired&&!closing;epoch=desired_epoch;ReleaseMutex(guard);}if(closing)on=0;
  ready=bridge(&be);
  if(!on){fault=0;attempted=0;}
  if(active_epoch&&epoch!=active_epoch){fault=0;attempted=0;active_epoch=epoch;if(connection||dial_thread)draining=1;}
  if(!on&&(connection||dial_thread)){draining=1;fault=0;attempted=0;}
  /* A contended mutex is unknown, not a lost bridge. Confirmed offline or
     stale data must not retain an apparently connected RAS session. */
  if(on&&ready==0&&(connection||dial_thread)&&!draining){fault=be?be:1167;draining=1;}
  if(draining){
   if(connection&&!hung){r=RasHangUp(connection);if(!r||r==6)hung=1;}
   if(dial_thread&&WaitForSingleObject(dial_thread,0)==0){CloseHandle(dial_thread);dial_thread=0;}
   if(!dial_thread&&connection&&hung){an_zero(ras,sizeof(ras));ras[0]=sizeof(ras);r=RasGetConnectStatus(connection,ras);if(r||ras[1]==8193)connection=0;}
   if(!dial_thread&&!connection){draining=hung=0;an_zero(ip,4);}
   publish(draining?AS_STOPPING:(fault?AS_FAILED:AS_OFF),fault,0,epoch,be,0);
  }else if(!on){publish(AS_OFF,0,0,epoch,be,0);}
  else if(fault){publish(AS_FAILED,fault,0,epoch,be,0);}
  else if(!connection&&!dial_thread&&!attempted){
   if(ready<=0)publish(AS_WAIT_BRIDGE,0,0,epoch,be,0);
   else{
    active_epoch=epoch;publish(AS_PREPARING,0,0,epoch,0,0);r=device?0:prepare();
    if(r){cleanup();fault=r;attempted=1;}
    else if(!closing){an_zero(dial_params,sizeof(dial_params));dial_params[0]=sizeof(dial_params);
     for(i=0;profile[i];i++)((WCHAR*)(dial_params+1))[i]=profile[i];connection=0;dial_result=0xffffffffu;active_epoch=epoch;attempted=1;
     dial_thread=CreateThread(0,0,dial,0,0,0);if(!dial_thread)fault=21;
    }
   }
  }else if(dial_thread){
   if(WaitForSingleObject(dial_thread,0)==0){CloseHandle(dial_thread);dial_thread=0;
    if(dial_result||!connection){fault=dial_result?dial_result:21;draining=connection!=0;}else local_ip(ip);
   }
   publish(AS_DIALING,0,0,epoch,be,0);
  }else if(connection){an_zero(ras,sizeof(ras));ras[0]=sizeof(ras);r=RasGetConnectStatus(connection,ras);
   if(!r&&ras[1]==8192&&!ras[2])publish(AS_ONLINE,0,ras[1],epoch,be,ip);
   else{fault=ras[2]?ras[2]:(r?r:619);draining=1;}
  }
  if(closing&&!dial_thread&&!connection)break;
  Sleep(50);
 }
 error=cleanup();publish(AS_CLOSED,error,0,epoch,0,0);
release:
 if(net)UnmapViewOfFile(net);net=0;if(net_map)CloseHandle(net_map);if(net_lock_handle)CloseHandle(net_lock_handle);net_map=net_lock_handle=0;
 ReleaseMutex(owner);
done:
 if(owner)CloseHandle(owner);owner=0;InterlockedExchange(&running,0);return 0;
}
BOOL AzeraNetworkInit(void){WCHAR path[260];DWORD n;if(closing)return 0;if(InterlockedCompareExchange(&running,1,0))return 1;
 if(!pin){n=GetModuleFileNameW(module,path,260);if(!n||n>=260||!(pin=LoadLibraryW(path)))goto fail;}
 if(!guard)guard=CreateMutexW(0,0,0);if(!guard)goto fail;thread=CreateThread(0,0,worker,0,0,0);if(!thread)goto fail;return 1;
fail:InterlockedExchange(&running,0);return 0;}
BOOL AzeraNetworkRequest(DWORD enabled,DWORD epoch){if(!running||closing||!guard||!acquire(guard,0))return 0;desired=enabled!=0;desired_epoch=epoch;ReleaseMutex(guard);return 1;}
BOOL AzeraNetworkSnapshot(ASStatus*out,DWORD bytes){if(!out||bytes!=sizeof(*out)||!guard||!acquire(guard,0))return 0;*out=view;ReleaseMutex(guard);return 1;}
void AzeraNetworkClose(void){InterlockedExchange(&closing,1);}
BOOL AzeraNetworkDrained(void){if(thread){if(WaitForSingleObject(thread,0)!=0)return 0;if(!CloseHandle(thread))return 0;thread=0;}return !running;}
