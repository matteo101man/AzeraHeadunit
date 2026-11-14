/* Appended to the native network probe by probe-ce-service.py. */
#include "service-api.h"
extern U32 RegOpenKeyExW(H,const W*,U32,U32,H*);
static U32 service_info[48]={0x53565a41,2};
static ASStatus service_view;
static int service_wait(int(*snapshot)(ASStatus*,U32),unsigned target,unsigned timeout){U32 start=GetTickCount();
 while(GetTickCount()-start<timeout){if(snapshot(&service_view,sizeof(service_view))&&service_view.state==target)return 1;
  if(service_view.state==AS_FAILED&&target==AS_ONLINE)return 0;Sleep(20);}return 0;}
static void service_finish(void){H file;int ok;const W message[]={0xfeff,'P','A','S','S',' ','n','e','t','w','o','r','k',' ','s','e','r','v','i','c','e',' ','c','o','m','p','l','e','t','e'};
 file=CreateFileW(L("\\DiskB\\service-info.bin"),0x40000000u,0,0,2,0x80,0);if(file!=(H)0xffffffffu){write(file,service_info,sizeof(service_info));FlushFileBuffers(file);CloseHandle(file);}
 file=CreateFileW(L("\\DiskB\\completion.tmp"),0x40000000u,0,0,2,0x80,0);if(file==(H)0xffffffffu){ExitThread(9);return;}
 ok=write(file,message,sizeof(message))&&FlushFileBuffers(file);if(!CloseHandle(file))ok=0;
 if(ok)MoveFileW(L("\\DiskB\\completion.tmp"),L("\\DiskB\\result.txt"));ExitThread(ok?0:9);}
void CollectorEntry(void){H control=0,key=0;int(*init)(void)=0;int(*request)(U32,U32)=0;int(*snapshot)(ASStatus*,U32)=0;void(*close)(void)=0;int(*drained)(void)=0;U32 start,n;
 mutex=CreateMutexW(0,0,L("AzeraBridgeLab.NetLock.v1"));mapping=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(ANMailbox),L("AzeraBridgeLab.Net.v1"));
 if(mapping)mail=MapViewOfFile(mapping,2,0,0,sizeof(ANMailbox));if(!mutex||!mail)goto done;
 an_zero(mail,sizeof(*mail));mail->magic=AN_MAGIC;mail->size=sizeof(*mail);mail->generation=1;mail->heartbeat=GetTickCount();
 if(!usb_peer_start())goto done;
 control=LoadLibraryW(L("\\DiskB\\AzeraNetwork.dll"));if(!control)goto done;
 init=(void*)GetProcAddressW(control,L("AzeraNetworkInit"));request=(void*)GetProcAddressW(control,L("AzeraNetworkRequest"));snapshot=(void*)GetProcAddressW(control,L("AzeraNetworkSnapshot"));close=(void*)GetProcAddressW(control,L("AzeraNetworkClose"));drained=(void*)GetProcAddressW(control,L("AzeraNetworkDrained"));
 if(!init||!request||!snapshot||!close||!drained)goto done;
 service_info[2]=init();service_info[3]=request(1,11);service_info[4]=service_wait(snapshot,AS_ONLINE,30000);
 service_info[5]=service_view.state;service_info[6]=service_view.error;service_info[7]=service_view.ras_state;an_copy(&service_info[8],service_view.ipv4,4);
 if(!service_info[4])goto done;
 {U32 bytes=sizeof(entry);entry[0]=sizeof(entry);service_info[9]=RasGetEntryProperties(0,L("AzeraWifiLab"),entry,&bytes,0,0);service_info[10]=entry[1];}
 socket_probe();service_info[11]=dial_info[19];service_info[12]=dial_info[20];service_info[13]=dial_info[21];service_info[14]=dial_info[22];
 service_info[15]=request(0,11);service_info[16]=service_wait(snapshot,AS_OFF,10000);service_info[17]=mail->session==0;
 service_info[18]=request(1,11);service_info[19]=service_wait(snapshot,AS_ONLINE,30000);an_copy(&service_info[20],service_view.ipv4,4);
 if(!service_info[19])goto done;
 /* Inject the device's real Wi-Fi-loss status through the USB vendor peer.
    Do not assign CE mailbox state or the service's internal connection. */
 if(WaitForSingleObject(usb_guard,1000)==0){au_fault(&usb_device,AU_ERR_WIFI);ReleaseMutex(usb_guard);}
 service_info[32]=service_wait(snapshot,AS_FAILED,10000);service_info[33]=service_view.error;service_info[34]=service_view.bridge_error;service_info[35]=mail->session==0;
 service_info[36]=request(0,11)&&service_wait(snapshot,AS_OFF,10000);
 service_info[37]=request(1,11)&&service_wait(snapshot,AS_ONLINE,30000);an_copy(&service_info[39],service_view.ipv4,4);
 if(service_info[37]){an_zero(dial_info,sizeof dial_info);socket_probe();service_info[38]=dial_info[19]==19&&dial_info[20]==19&&dial_info[21]&&dial_info[22]==0;}
done:
 if(close)close();if(drained){start=GetTickCount();while(!drained()&&GetTickCount()-start<10000)Sleep(20);service_info[21]=drained();}
 if(snapshot&&snapshot(&service_view,sizeof(service_view))){service_info[22]=service_view.state;service_info[23]=service_view.error;}
 service_info[24]=RasValidateEntryName(0,L("AzeraWifiLab"))==0;
 service_info[25]=RegOpenKeyExW((H)0x80000002u,L("Drivers\\AzeraWifiNet"),0,0,&key)==2;if(key)RegCloseKey(key);
 service_info[26]=usb_driver_state?usb_driver_state():0;
 usb_peer_stop();service_info[27]=usb_result[5];service_info[28]=usb_result[8];service_info[29]=usb_result[9];
 service_info[30]=GetLastError();n=0;(void)n;service_finish();
}
