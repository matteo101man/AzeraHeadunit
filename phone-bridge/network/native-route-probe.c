/* Real CE resolver and off-subnet socket over the actual lifecycle service. */
#include "service-api.h"
static U32 route_info[32]={0x54525a41,1};static volatile U32 route_done;static H route_thread;
static int route_tick(void){uint8_t chunk[512];U32 n=0;
 if(WaitForSingleObject(mutex,50)==0){mail->heartbeat=GetTickCount();n=an_get(&mail->to_net,chunk,sizeof chunk);
  if(n){U32 i;
   for(i=0;i+6<=n;i++)if(chunk[i]=='C'&&chunk[i+1]=='L'&&chunk[i+2]=='I'&&chunk[i+3]=='E'&&chunk[i+4]=='N'&&chunk[i+5]=='T'){an_put(&mail->from_net,(const uint8_t*)"CLIENTSERVER",12);break;}}
  ReleaseMutex(mutex);}
 if(!external_pump(chunk,n))return 0;Sleep(10);return 1;}
static U32 route_socket(void*unused){
 typedef int(*Start)(W,void*);typedef U32(*Socket)(int,int,int);typedef int(*Select)(int,void*,void*,void*,void*);
 typedef int(*Send)(U32,const char*,int,int,const void*,int);typedef int(*Receive)(U32,char*,int,int,void*,int*);typedef int(*Close)(U32);typedef int(*Simple)(void);
 typedef void*(*Resolve)(const char*);H ws=LoadLibraryW(L("ws2.dll"));Start start;Socket socket;Select select;Send send;Receive receive;Close close;Simple cleanup,error;Resolve resolve;
 U32 sock,readers[65],timeout[2]={3,0};uint8_t data[512],address[16]={2,0,0xb0,0x43,198,18,0,1},from[16];int n,from_bytes=16;unsigned i;void*host;
 (void)unused;if(!ws)goto done;
 start=(void*)GetProcAddressW(ws,L("WSAStartup"));socket=(void*)GetProcAddressW(ws,L("socket"));select=(void*)GetProcAddressW(ws,L("select"));send=(void*)GetProcAddressW(ws,L("sendto"));receive=(void*)GetProcAddressW(ws,L("recvfrom"));close=(void*)GetProcAddressW(ws,L("closesocket"));cleanup=(void*)GetProcAddressW(ws,L("WSACleanup"));error=(void*)GetProcAddressW(ws,L("WSAGetLastError"));resolve=(void*)GetProcAddressW(ws,L("gethostbyname"));
 if(!start||!socket||!select||!send||!receive||!close||!cleanup||!error||!resolve)goto done;
 route_info[8]=start(0x202,data);if(route_info[8])goto done;
 host=resolve("headunit.azera.test");route_info[9]=host!=0;
 if(host){U32*words=host;uint16_t*shorts=host;
  if(shorts[4]==2&&shorts[5]==4&&words[3]){U32*list=(U32*)words[3];if(list[0])an_copy(&route_info[10],(void*)list[0],4);}}
 if(!host)route_info[11]=error();
 sock=socket(2,2,17);route_info[12]=sock!=0xffffffffu;if(sock==0xffffffffu){route_info[11]=error();cleanup();goto done;}
 n=send(sock,"Azera routed proof",18,0,address,16);route_info[13]=n;
 if(n==18){an_zero(readers,sizeof readers);readers[0]=1;readers[1]=sock;route_info[14]=select(0,readers,0,0,timeout);
  if(route_info[14]==1){an_zero(from,16);n=receive(sock,(char*)data,512,0,from,&from_bytes);route_info[15]=n;
   if(n==18&&from_bytes==16&&from[0]==2&&from[2]==0xb0&&from[3]==0x43&&from[4]==198&&from[5]==18&&!from[6]&&from[7]==1){
    route_info[16]=1;for(i=0;i<18;i++)if(data[i]!=(uint8_t)"Azera routed proof"[i])route_info[16]=0;}}}
 if(!route_info[16])route_info[11]=error();close(sock);cleanup();
done:route_done=1;return 0;}
static void route_save(void){H file;int ok;const W marker[]={0xfeff,'P','A','S','S',' ','r','o','u','t','e',' ','p','r','o','b','e',' ','c','o','m','p','l','e','t','e'};
 file=CreateFileW(L("\\DiskB\\route-info.bin"),0x40000000u,0,0,2,0x80,0);if(file!=(H)0xffffffffu){write(file,route_info,sizeof route_info);FlushFileBuffers(file);CloseHandle(file);}
 file=CreateFileW(L("\\DiskB\\route-result.tmp"),0x40000000u,0,0,2,0x80,0);if(file==(H)0xffffffffu){ExitThread(9);return;}
 ok=write(file,marker,sizeof marker)&&FlushFileBuffers(file);if(!CloseHandle(file))ok=0;if(ok)MoveFileW(L("\\DiskB\\route-result.tmp"),L("\\DiskB\\result.txt"));ExitThread(ok?0:9);}
void CollectorEntry(void){H lib;int(*init)(void)=0,(*request)(U32,U32)=0,(*snapshot)(ASStatus*,U32)=0,(*drained)(void)=0;void(*close)(void)=0;ASStatus view;U32 start;
 mutex=CreateMutexW(0,0,L("AzeraBridgeLab.NetLock.v1"));mapping=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(ANMailbox),L("AzeraBridgeLab.Net.v1"));
 if(mapping)mail=MapViewOfFile(mapping,2,0,0,sizeof(ANMailbox));if(!mutex||!mail)goto done;
 an_zero(mail,sizeof(*mail));mail->magic=AN_MAGIC;mail->size=sizeof(*mail);mail->generation=1;mail->online=1;mail->heartbeat=GetTickCount();
 lib=LoadLibraryW(L("\\DiskB\\AzeraNetwork.dll"));if(!lib)goto done;
 init=(void*)GetProcAddressW(lib,L("AzeraNetworkInit"));request=(void*)GetProcAddressW(lib,L("AzeraNetworkRequest"));snapshot=(void*)GetProcAddressW(lib,L("AzeraNetworkSnapshot"));close=(void*)GetProcAddressW(lib,L("AzeraNetworkClose"));drained=(void*)GetProcAddressW(lib,L("AzeraNetworkDrained"));
 if(!init||!request||!snapshot||!close||!drained)goto done;
 route_info[2]=init();route_info[3]=request(1,21);start=GetTickCount();
 while(GetTickCount()-start<30000){if(snapshot(&view,sizeof view)&&view.state==AS_ONLINE){route_info[4]=1;an_copy(&route_info[5],view.ipv4,4);break;}if(!route_tick())break;}
 if(!route_info[4])goto done;
 {U32 size=sizeof(entry);entry[0]=size;route_info[6]=RasGetEntryProperties(0,L("AzeraWifiLab"),entry,&size,0,0);route_info[7]=entry[1];}
 route_thread=CreateThread(0,0,route_socket,0,0,0);if(!route_thread)goto done;start=GetTickCount();
 while(!route_done&&GetTickCount()-start<20000)if(!route_tick())break;
done:
 if(close)close();if(drained){start=GetTickCount();while(!drained()&&GetTickCount()-start<15000){if(mail)route_tick();else Sleep(10);}route_info[17]=drained();}
 if(route_thread){route_info[18]=WaitForSingleObject(route_thread,5000)==0;if(route_info[18])CloseHandle(route_thread);}
 if(snapshot&&snapshot(&view,sizeof view)){route_info[19]=view.state;route_info[20]=view.error;}
 route_info[21]=RasValidateEntryName(0,L("AzeraWifiLab"))==0;route_save();}
