/* Temporary registry/device changes exist only in a disposable emulator boot. */
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
#include "net_mailbox.h"
#define NET_DIAL_PROBE 0
#define NET_EXTERNAL_PEER 0
#define NET_USB_PEER 0
typedef struct {U32 size;W type[17],name[129];} RAS_DEVICE;
extern U32 RegCreateKeyExW(H,const W*,U32,W*,U32,U32,void*,H*,U32*);
extern U32 RegSetValueExW(H,const W*,U32,U32,const void*,U32);
extern U32 RegCloseKey(H);
extern U32 RegDeleteKeyW(H,const W*);
extern H ActivateDeviceEx(const W*,const void*,U32,void*);
extern int DeactivateDevice(H);
extern U32 RasEnumDevicesW(RAS_DEVICE*,U32*,U32*);
extern U32 RasGetEntryProperties(const W*,const W*,void*,U32*,void*,U32*);
extern U32 RasSetEntryProperties(const W*,const W*,void*,U32,void*,U32);
extern U32 RasValidateEntryName(const W*,const W*);
extern U32 RasDeleteEntry(const W*,const W*);
extern H CreateMutexW(void*,int,const W*);
extern H CreateFileMappingW(H,void*,U32,U32,U32,const W*);
extern void*MapViewOfFile(H,U32,U32,U32,U32);
extern U32 WaitForSingleObject(H,U32);
extern int ReleaseMutex(H);
extern int UnmapViewOfFile(void*);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int ReadFile(H,void*,U32,U32*,void*);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int GetCommState(H,void*);
extern int SetCommState(H,void*);
extern int GetCommTimeouts(H,void*);
extern int SetCommTimeouts(H,const void*);
extern int GetCommModemStatus(H,U32*);
extern int GetCommProperties(H,void*);
extern int SetCommMask(H,U32);
extern int GetCommMask(H,U32*);
extern int WaitCommEvent(H,U32*,void*);
extern int SetupComm(H,U32,U32);
extern int ClearCommError(H,U32*,void*);
extern int PurgeComm(H,U32);
extern int EscapeCommFunction(H,U32);
extern int SetCommBreak(H);
extern int ClearCommBreak(H);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern int MoveFileW(const W*,const W*);
extern int DeleteFileW(const W*);
extern U32 GetTickCount(void);
extern U32 GetLastError(void);
extern void Sleep(U32);
extern void OutputDebugStringW(const W*);
extern void ExitThread(U32);
static volatile U32 version=1;
static ANMailbox *mail;static H mutex,mapping,device,port;static U32 registry_owned;
static RAS_DEVICE devices[16];
static U32 info[48]={0x53525a41,4};
static int write(H,const void*,U32);
static const W *profile=L("AzeraNetLabPPP");
#if NET_DIAL_PROBE
extern H CreateThread(void*,U32,U32(*)(void*),void*,U32,U32*);
extern U32 RasDial(void*,const W*,void*,U32,void*,H*);
extern U32 RasHangUp(H);
extern U32 RasGetConnectStatus(H,void*);
extern H LoadLibraryW(const W*);
extern void *GetProcAddressW(H,const W*);
static H connection;static U32 dial_params[366],dial_info[32],status[76];
static U32 states[64][3],state_count;
static uint8_t wire[4096];
#if NET_USB_PEER
#include "ce-usb-peer.h"
#define PF_EMIT(data,size) usb_peer_emit(data,size)
#endif
#include "ppp-fixture.h"
#include "socket-probe.h"
#if NET_USB_PEER
static void usb_peer_reset(void){ab_zero(&peer,sizeof(peer));usb_prefix=0;usb_framed=0;}
static void usb_peer_feed(const uint8_t*p,unsigned n){unsigned i,first=0,take=n;
 if(take>sizeof(wire)-usb_raw_size)take=sizeof(wire)-usb_raw_size;ab_copy(wire+usb_raw_size,p,take);usb_raw_size+=take;usb_result[10]+=n;
 if(!usb_framed){for(i=0;i<n;i++){
   if(p[i]==0x7e){usb_framed=1;first=i;break;}
   if(p[i]==(uint8_t)"CLIENT"[usb_prefix])usb_prefix++;else usb_prefix=p[i]=='C'?1:0;
   if(usb_prefix==6){au_output(&usb_device,(const uint8_t*)"CLIENTSERVER",12);usb_prefix=0;dial_info[4]++;}}
  if(!usb_framed)first=n;}
 if(first<n)pf_feed(p+first,n-first);
 if(peer.ip_ack&&peer.ip_accept)usb_device.state=AU_LINKED;
}
#endif
#if NET_EXTERNAL_PEER
static U32 tx_seq,rx_seq;
static void serial_path(W*path,int tx,U32 seq,int temporary){U32 i;const W*base=tx?L("\\DiskB\\ppp-tx-00000000.bin"):L("\\DiskB\\ppp-rx-00000000.bin");
 for(i=0;base[i];i++)path[i]=base[i];path[i]=0;
 for(i=0;i<8;i++)path[21-i]=(W)"0123456789abcdef"[(seq>>(4*i))&15];
 if(temporary){path[23]='t';path[24]='m';path[25]='p';}}
static int external_pump(const uint8_t*data,U32 n){W path[40],tmp[40];H file;uint8_t receive[4096];U32 got=0;int ok;
 if(n){serial_path(path,1,tx_seq,0);serial_path(tmp,1,tx_seq,1);file=CreateFileW(tmp,0x40000000u,0,0,2,0x80,0);
  if(file==(H)0xffffffffu)return 0;ok=write(file,data,n)&&FlushFileBuffers(file);if(!CloseHandle(file))ok=0;
  if(!ok||!MoveFileW(tmp,path))return 0;tx_seq++;}
 serial_path(path,0,rx_seq,0);file=CreateFileW(path,0x80000000u,1,0,3,0x80,0);if(file==(H)0xffffffffu)return 1;
 ok=ReadFile(file,receive,sizeof(receive),&got,0);CloseHandle(file);if(!ok||got>sizeof(receive))return 0;
 if(WaitForSingleObject(mutex,1000)!=0)return 0;
 ok=AN_CAPACITY-mail->from_net.count>=got&&an_put(&mail->from_net,receive,got)==got;ReleaseMutex(mutex);
 if(!ok||!DeleteFileW(path))return 0;rx_seq++;return 1;
}
#endif
static U32 dial_worker(void *unused){(void)unused;dial_info[1]=RasDial(0,0,dial_params,0,0,&connection);
 if(!dial_info[1])socket_probe();dial_info[2]=1;return 0;}
static int dial_probe(void){H thread,file;U32 i,start,n,total=0;uint8_t chunk[512];
#if NET_USB_PEER
 if(!usb_peer_start()){usb_peer_stop();return 1;}
#endif
 dial_params[0]=sizeof(dial_params);for(i=0;profile[i];i++)((W*)(dial_params+1))[i]=profile[i];
 thread=CreateThread(0,0,dial_worker,0,0,0);if(!thread)return 0;dial_info[0]=1;start=GetTickCount();
 while(GetTickCount()-start<30000&&!dial_info[2]){
#if !NET_USB_PEER
  if(WaitForSingleObject(mutex,50)==0){n=an_get(&mail->to_net,chunk,sizeof(chunk));
   if(n){U32 take=n;if(take>sizeof(wire)-total)take=sizeof(wire)-total;an_copy(wire+total,chunk,take);total+=take;
    /* Windows direct-cable preamble, before PPP framing. */
    for(i=0;i+6<=n;i++)if(chunk[i]=='C'&&chunk[i+1]=='L'&&chunk[i+2]=='I'&&chunk[i+3]=='E'&&chunk[i+4]=='N'&&chunk[i+5]=='T'){
     an_put(&mail->from_net,(const uint8_t*)"CLIENTSERVER",12);dial_info[4]++;break;}
#if !NET_EXTERNAL_PEER
    pf_feed(chunk,n);
#endif
   }
   ReleaseMutex(mutex);
#if NET_EXTERNAL_PEER
   if(!external_pump(chunk,n))break;
#endif
  }
#endif
  if(connection){U32 sample[76];an_zero(sample,sizeof(sample));sample[0]=sizeof(sample);
   if(!RasGetConnectStatus(connection,sample)&&state_count<64&&(!state_count||states[state_count-1][0]!=sample[1]||states[state_count-1][1]!=sample[2])){
    states[state_count][0]=sample[1];states[state_count][1]=sample[2];states[state_count++][2]=GetTickCount()-start;}}
  Sleep(10);
 }
#if NET_USB_PEER
 total=usb_raw_size;
#endif
 dial_info[3]=total;dial_info[5]=(U32)connection;
 dial_info[11]=peer.valid;dial_info[12]=peer.bad_fcs;dial_info[13]=peer.lcp_ack;dial_info[14]=peer.ip_ack;dial_info[15]=peer.ip_accept;
 dial_info[24]=peer.dhcp;dial_info[25]=peer.udp_echo;dial_info[26]=peer.sent;dial_info[27]=peer.dropped;
 dial_info[28]=GetTickCount()-start;dial_info[29]=!dial_info[2];dial_info[30]=mail->from_net.count;dial_info[31]=mail->session;
 if(connection){status[0]=sizeof(status);dial_info[6]=RasGetConnectStatus(connection,status);dial_info[7]=status[1];dial_info[8]=status[2];dial_info[9]=RasHangUp(connection);}
 dial_info[10]=WaitForSingleObject(thread,5000);if(dial_info[10])return 0;CloseHandle(thread);
#if NET_USB_PEER
 usb_peer_stop();
#endif
 file=CreateFileW(L("\\DiskB\\dial-info.bin"),0x40000000u,0,0,2,0x80,0);if(file==(H)0xffffffffu)return 0;
 write(file,dial_info,sizeof(dial_info));write(file,wire,total);FlushFileBuffers(file);CloseHandle(file);
 file=CreateFileW(L("\\DiskB\\ras-states.bin"),0x40000000u,0,0,2,0x80,0);if(file==(H)0xffffffffu)return 0;
 write(file,&state_count,4);write(file,states,state_count*12);FlushFileBuffers(file);CloseHandle(file);return 1;
}
#endif
static U32 entry[868],readback[868];
static U32 profile_owned;
static void entry_probe(void){U32 size=sizeof(entry),i;const W*type=L("direct"),*name=L("Azera ESP32 PPP");
 entry[0]=sizeof(entry);info[40]=RasGetEntryProperties(0,L(""),entry,&size,0,0);info[41]=size;
 info[42]=RasValidateEntryName(0,profile);if(info[40]||info[42])return;
 /* CE RASENTRY v5: IPv4 protocol at 324, PPP framing at 328,
    Unicode device type at 1892 and name at 1926. Verify by native readback. */
 an_zero(entry,sizeof(entry));entry[0]=sizeof(entry);entry[81]=4;entry[82]=1;
 for(i=0;type[i];i++)((W*)((uint8_t*)entry+1892))[i]=type[i];
 for(i=0;name[i];i++)((W*)((uint8_t*)entry+1926))[i]=name[i];
 info[43]=RasSetEntryProperties(0,profile,entry,sizeof(entry),0,0);if(info[43])return;profile_owned=1;
 readback[0]=sizeof(readback);size=sizeof(readback);info[44]=RasGetEntryProperties(0,profile,readback,&size,0,0);
 info[45]=size;info[46]=1;for(i=0;i<sizeof(entry);i++)if(((uint8_t*)entry)[i]!=((uint8_t*)readback)[i])info[46]=0;
 {H file=CreateFileW(L("\\DiskB\\entry-pair.bin"),0x40000000u,0,0,2,0x80,0);
  if(file!=(H)0xffffffffu){write(file,entry,sizeof(entry));write(file,readback,sizeof(readback));FlushFileBuffers(file);CloseHandle(file);}}
#if NET_DIAL_PROBE
 if(!info[44]&&info[46]&&!dial_probe()){ExitThread(9);return;}
#endif
 info[47]=RasDeleteEntry(0,profile);if(!info[47])profile_owned=0;
}
static uint8_t state[28]={28,0,0,0,0,0xc2,1,0,1,0,0,0,0,0,0,0,0,0,8,0,0,17,19,0,0,0,0,0};
static U32 timeouts[5]={0xffffffffu,0,100,0,1000};
static int write(H f,const void*p,U32 n){U32 off=0,part,written;while(off<n){part=n-off;if(part>256)part=256;
 if(!WriteFile(f,(const uint8_t*)p+off,part,&written,0)||written!=part)return 0;off+=part;}return 1;}
static int str(H key,const W*name,const W*value){U32 n=0;while(value[n])n++;return !RegSetValueExW(key,name,0,1,value,(n+1)*2);}
static int number(H key,const W*name,U32 n){return !RegSetValueExW(key,name,0,4,&n,4);}
static int configure(void){H key=0,sub=0;U32 disposition;
 /* Copy the ROM's direct-cable Unimodem format into this new device only. */
 static const uint8_t devconfig[24]={0x10,0,0,0,5,0,0,0,0x10,1,0,0,0,0x4b,0,0,0,0,8,0,0,0,0,0};
 if(RegCreateKeyExW((H)0x80000002u,L("Drivers\\AzeraNetLab"),0,0,0,0,0,&key,&disposition))return 0;
 if(disposition!=1){RegCloseKey(key);return 0;} /* Never overwrite any pre-existing key. */
 registry_owned=1;
 if(!str(key,L("Dll"),L("\\DiskB\\AzeraNetStream.dll"))||!str(key,L("Prefix"),L("AZN"))||!number(key,L("Index"),1)||
    !str(key,L("Tsp"),L("Unimodem.dll"))||!number(key,L("DeviceType"),0)||!str(key,L("FriendlyName"),L("Azera ESP32 PPP"))||
    !str(key,L("IClass"),L("{CC5195AC-BA49-48a0-BE17-DF6D1B0173DD}"))){RegCloseKey(key);return 0;}
 if(RegCreateKeyExW(key,L("Unimodem"),0,0,0,0,0,&sub,&disposition)){RegCloseKey(key);return 0;}
 str(sub,L("Tsp"),L("Unimodem.dll"));number(sub,L("DeviceType"),0);str(sub,L("FriendlyName"),L("Azera ESP32 PPP"));
 RegSetValueExW(sub,L("DevConfig"),0,3,devconfig,sizeof(devconfig));
 RegCloseKey(sub);RegCloseKey(key);return 1;
}
static void finish(void){H file;U32 bytes=sizeof(devices),count=0;int ok;W text[]={0xfeff,'P','A','S','S',' ','s','t','r','e','a','m',' ','p','r','o','b','e',' ','c','o','m','p','l','e','t','e'};
 if(port&&port!=(H)0xffffffffu){CloseHandle(port);port=0;}
 {U32 attempt,index;int found=0;
  for(attempt=0;attempt<10&&!found;attempt++){
   devices[0].size=sizeof(RAS_DEVICE);bytes=sizeof(devices);count=0;info[14]=RasEnumDevicesW(devices,&bytes,&count);info[15]=count;
   for(index=0;index<count&&index<16;index++)if(devices[index].name[0]=='A'&&devices[index].name[1]=='z'&&devices[index].name[2]=='e')found=1;
   if(!found)Sleep(200);
  }
 }
 if(device){entry_probe();if(profile_owned)RasDeleteEntry(0,profile);info[16]=DeactivateDevice(device);device=0;}
 if(registry_owned){RegDeleteKeyW((H)0x80000002u,L("Drivers\\AzeraNetLab\\Unimodem"));RegDeleteKeyW((H)0x80000002u,L("Drivers\\AzeraNetLab"));}
 info[17]=GetLastError();info[18]=sizeof(ANMailbox);
 file=CreateFileW(L("\\DiskB\\stream-probe.tmp"),0x40000000u,0,0,2,0x80,0);
 if(file==(H)0xffffffffu){ExitThread(9);return;}
 ok=write(file,info,sizeof(info))&&write(file,devices,count<=16?count*sizeof(RAS_DEVICE):0)&&
    (!mail||write(file,mail->trace,sizeof(mail->trace)))&&FlushFileBuffers(file);
 if(!CloseHandle(file))ok=0;
 if(!ok||!MoveFileW(L("\\DiskB\\stream-probe.tmp"),L("\\DiskB\\stream-probe.bin"))){ExitThread(9);return;}
 file=CreateFileW(L("\\DiskB\\completion.tmp"),0x40000000u,0,0,2,0x80,0);if(file==(H)0xffffffffu){ExitThread(9);return;}
 ok=write(file,text,sizeof(text))&&FlushFileBuffers(file);if(!CloseHandle(file))ok=0;
 if(!ok||!MoveFileW(L("\\DiskB\\completion.tmp"),L("\\DiskB\\result.txt"))){ExitThread(9);return;}
 OutputDebugStringW(L("AZERA STREAM PROBE COMPLETE"));ExitThread(0);
}
void CollectorEntry(void){U32 n=0,written=0,modem=0;uint8_t data[32],properties[128];
 if(version!=1){ExitThread(9);return;}
 mutex=CreateMutexW(0,0,L("AzeraBridgeLab.NetLock.v1"));mapping=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(ANMailbox),L("AzeraBridgeLab.Net.v1"));
 if(mapping)mail=(ANMailbox*)MapViewOfFile(mapping,2,0,0,sizeof(ANMailbox));
 info[2]=1;if(!mutex||!mail){finish();return;}
 an_zero(mail,sizeof(*mail));mail->magic=AN_MAGIC;mail->size=sizeof(*mail);mail->generation=1;mail->online=1;mail->heartbeat=GetTickCount();
 info[2]=2;if(!configure()){finish();return;}
 device=ActivateDeviceEx(L("Drivers\\AzeraNetLab"),0,0,0);info[3]=(U32)device;info[4]=GetLastError();
 if(!device){finish();return;}
 info[2]=3;port=CreateFileW(L("AZN1:"),0xc0000000u,0,0,3,0,0);info[5]=port!=(H)0xffffffffu;info[6]=GetLastError();
 if(!info[5]){finish();return;}
 an_zero(state+4,24);info[7]=GetCommState(port,state);an_copy(&info[21],state+4,4);info[22]=state[18];info[8]=SetCommState(port,state);
 info[9]=GetCommTimeouts(port,timeouts);info[10]=SetCommTimeouts(port,timeouts);
 info[11]=GetCommModemStatus(port,&modem);info[12]=modem;
 an_zero(properties,sizeof(properties));info[13]=GetCommProperties(port,properties);an_copy(&info[23],properties,4);
 info[24]=SetCommMask(port,1);info[25]=GetCommMask(port,&modem);info[32]=modem;info[26]=SetupComm(port,4096,4096);
 info[27]=ClearCommError(port,&modem,properties);info[28]=PurgeComm(port,15);
 info[29]=EscapeCommFunction(port,5);info[30]=SetCommBreak(port);info[31]=ClearCommBreak(port);
 info[35]=EscapeCommFunction(port,6);EscapeCommFunction(port,5);
 info[36]=EscapeCommFunction(port,3);info[37]=EscapeCommFunction(port,4);
 info[38]=EscapeCommFunction(port,1);info[39]=EscapeCommFunction(port,2);
 info[2]=4;
 if(WriteFile(port,"Azera network probe",19,&written,0)&&written==19&&WaitForSingleObject(mutex,1000)==0){
  n=an_get(&mail->to_net,data,32);if(n==19){an_put(&mail->from_net,data,n);info[19]=1;}ReleaseMutex(mutex);
 }
 info[33]=WaitCommEvent(port,&modem,0);info[34]=modem;
 an_zero(data,sizeof(data));n=0;if(ReadFile(port,data,32,&n,0)&&n==19){U32 i;info[20]=1;for(i=0;i<19;i++)if(data[i]!=(uint8_t)"Azera network probe"[i])info[20]=0;}
 info[2]=5;finish();
}
