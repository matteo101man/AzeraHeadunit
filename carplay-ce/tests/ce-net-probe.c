/* SPDX-License-Identifier: GPL-3.0-or-later
 * Private emulator probe: real NDIS/TCPIP, synthetic ARP/UDP Ethernet peer.
 * Uses only newly-created AzeraNcmLab registry keys, never global TCP/IP keys. */
#include "ce-net.h"
extern uint32_t GetFileAttributesW(const CPNW*);
extern CPNH CreateFileW(const CPNW*,uint32_t,uint32_t,void*,uint32_t,uint32_t,CPNH);
extern int DeviceIoControl(CPNH,uint32_t,void*,uint32_t,void*,uint32_t,uint32_t*,void*);
extern int WriteFile(CPNH,const void*,uint32_t,uint32_t*,void*);
extern int FlushFileBuffers(CPNH);
extern void ExitThread(uint32_t);
extern uint32_t RegCreateKeyExW(CPNH,const CPNW*,uint32_t,void*,uint32_t,uint32_t,void*,CPNH*,uint32_t*);
extern uint32_t RegSetValueExW(CPNH,const CPNW*,uint32_t,uint32_t,const void*,uint32_t);
extern uint32_t RegCloseKey(CPNH);
extern uint32_t RegDeleteKeyW(CPNH,const CPNW*);
static uint32_t info[32]={0x4e4e5a41,1};
static CPNH mapping,mutex,event;static CP_NET_SHARED*s;static volatile uint32_t socket_done;
static uint8_t peer_mac[6]={2,0x12,0x34,0x56,0x78,0x9a};
static uint32_t keymask;
static int key(const CPNW*name,CPNH*out,uint32_t bit){uint32_t disp=0;
 if(RegCreateKeyExW((CPNH)0x80000002u,name,0,0,0,0,0,out,&disp))return 0;
 if(disp!=1){RegCloseKey(*out);return 0;}keymask|=bit;return 1;}
static int value(CPNH k,const CPNW*name,uint32_t type,const void*data,uint32_t n){return RegSetValueExW(k,name,0,type,data,n)==0;}
static int setup(void){CPNH k;uint32_t bus=0,ok;static const CPNW tcpip[]=L"TcpIp\0";
 static const CPNW route[]=L"AzeraNcmLab1\0",ip[]=L"198.18.7.2\0",mask[]=L"255.255.255.0\0";
 if(!key(NW("Comm\\AzeraNcmLab"),&k,1))return 0;
 ok=value(k,NW("Group"),1,NW("NDIS"),10)&&value(k,NW("ImagePath"),1,NW("\\DiskB\\AzeraNcmNet.dll"),46);RegCloseKey(k);if(!ok)return 0;
 if(!key(NW("Comm\\AzeraNcmLab\\Linkage"),&k,2))return 0;
 ok=value(k,NW("Route"),7,route,sizeof route);RegCloseKey(k);if(!ok)return 0;
 if(!key(NW("Comm\\AzeraNcmLab1"),&k,4))return 0;RegCloseKey(k);
 if(!key(NW("Comm\\AzeraNcmLab1\\Parms"),&k,8))return 0;
 ok=value(k,NW("BusNumber"),4,&bus,4)&&value(k,NW("BusType"),4,&bus,4)&&value(k,NW("UpperBind"),7,tcpip,sizeof tcpip);RegCloseKey(k);if(!ok)return 0;
 if(!key(NW("Comm\\AzeraNcmLab1\\Parms\\TcpIp"),&k,16))return 0;
 ok=value(k,NW("EnableDHCP"),4,&bus,4)&&value(k,NW("IpAddress"),7,ip,sizeof ip)&&value(k,NW("Subnetmask"),7,mask,sizeof mask);RegCloseKey(k);return ok;
}
static int cleanup(void){int ok=1;
 if(keymask&16)ok&=RegDeleteKeyW((CPNH)0x80000002u,NW("Comm\\AzeraNcmLab1\\Parms\\TcpIp"))==0;
 if(keymask&8)ok&=RegDeleteKeyW((CPNH)0x80000002u,NW("Comm\\AzeraNcmLab1\\Parms"))==0;
 if(keymask&4)ok&=RegDeleteKeyW((CPNH)0x80000002u,NW("Comm\\AzeraNcmLab1"))==0;
 if(keymask&2)ok&=RegDeleteKeyW((CPNH)0x80000002u,NW("Comm\\AzeraNcmLab\\Linkage"))==0;
 if(keymask&1)ok&=RegDeleteKeyW((CPNH)0x80000002u,NW("Comm\\AzeraNcmLab"))==0;return ok;
}
static uint16_t be16(const uint8_t*p){return (uint16_t)((p[0]<<8)|p[1]);}
static void put16(uint8_t*p,uint16_t v){p[0]=(uint8_t)(v>>8);p[1]=(uint8_t)v;}
static uint16_t checksum(const uint8_t*p,uint32_t n){uint32_t sum=0,i;for(i=0;i+1<n;i+=2)sum+=be16(p+i);if(n&1)sum+=p[n-1]<<8;while(sum>>16)sum=(sum&65535)+(sum>>16);return (uint16_t)~sum;}
static uint32_t reply(uint8_t*f,uint32_t n){uint8_t t[6];uint32_t total,ihl;uint16_t port;
 if(n<14)return 0;
 if(be16(f+12)==0x806&&n>=42&&be16(f+14)==1&&be16(f+16)==0x800&&f[18]==6&&f[19]==4&&be16(f+20)==1&&f[38]==198&&f[39]==18&&f[40]==7&&f[41]==1){
  cpn_copy(f,f+6,6);cpn_copy(f+6,peer_mac,6);put16(f+20,2);
  cpn_copy(f+32,f+22,6);cpn_copy(f+38,f+28,4);cpn_copy(f+22,peer_mac,6);f[28]=198;f[29]=18;f[30]=7;f[31]=1;info[12]++;return 42;
 }
 if(be16(f+12)!=0x800||n<42||f[14]>>4!=4||f[23]!=17)return 0;
 ihl=(f[14]&15)*4;total=be16(f+16);if(ihl<20||total<ihl+8||total>n-14||be16(f+20)&0x3fff||checksum(f+14,ihl))return 0;
 if(f[30]!=198||f[31]!=18||f[32]!=7||f[33]!=1||be16(f+14+ihl+2)!=45123)return 0;
 cpn_copy(t,f,6);cpn_copy(f,f+6,6);cpn_copy(f+6,peer_mac,6);
 cpn_copy(t,f+26,4);cpn_copy(f+26,f+30,4);cpn_copy(f+30,t,4);
 port=be16(f+14+ihl);put16(f+14+ihl,45123);put16(f+14+ihl+2,port);put16(f+14+ihl+6,0);
 f[24]=f[25]=0;put16(f+24,checksum(f+14,ihl));info[13]++;return total+14;
}
static void pump(void){uint8_t frame[1516];uint32_t n=0;
 if(WaitForSingleObject(mutex,10)==0){s->heartbeat=GetTickCount();n=cpn_get(&s->tx,frame);ReleaseMutex(mutex);}
 if(n&&(n=reply(frame,n))){if(WaitForSingleObject(mutex,10)==0){if(cpn_put(&s->rx,frame,n))EventModify(event,3);ReleaseMutex(mutex);}}Sleep(5);
}
static uint32_t socket_test(void*unused){CPNH ws;uint8_t data[512],from[16],address[16]={2,0,0xb0,0x43,198,18,7,1};uint32_t sock,readers[65],timeout[2]={5,0};int n,from_size=16;uint32_t i;
 int(*start)(uint16_t,void*);uint32_t(*socket)(int,int,int);int(*send)(uint32_t,const char*,int,int,const void*,int);
 int(*receive)(uint32_t,char*,int,int,void*,int*);int(*select)(int,void*,void*,void*,void*);int(*close)(uint32_t);int(*finish)(void);int(*error)(void);(void)unused;
 ws=LoadLibraryW(NW("ws2.dll"));if(!ws)goto done;
#define WPROC(field,name) field=(void*)GetProcAddressW(ws,NW(name));if(!field)goto done
 WPROC(start,"WSAStartup");WPROC(socket,"socket");WPROC(send,"sendto");WPROC(receive,"recvfrom");WPROC(select,"select");WPROC(close,"closesocket");WPROC(finish,"WSACleanup");WPROC(error,"WSAGetLastError");
#undef WPROC
 info[8]=start(0x202,data);if(info[8])goto done;
 sock=socket(2,2,17);info[9]=sock!=0xffffffffu;if(!info[9]){info[11]=error();finish();goto done;}
 n=send(sock,"Azera native NDIS",17,0,address,16);info[10]=n;
 if(n==17){cpn_zero(readers,sizeof readers);readers[0]=1;readers[1]=sock;
  if(select(0,readers,0,0,timeout)==1){n=receive(sock,(char*)data,sizeof data,0,from,&from_size);
   if(n==17&&from_size==16&&from[0]==2&&from[2]==0xb0&&from[3]==0x43&&from[4]==198&&from[5]==18&&from[6]==7&&from[7]==1){info[14]=1;for(i=0;i<17;i++)if(data[i]!=(uint8_t)"Azera native NDIS"[i])info[14]=0;}}}
 if(!info[14])info[11]=error();close(sock);finish();
done:if(ws)FreeLibrary(ws);socket_done=1;return 0;
}
static void save(void){CPNH f;uint32_t written;static const CPNW text[]=L"\xfeffnative NDIS probe complete";
 f=CreateFileW(NW("\\DiskB\\net-info.bin"),0x40000000u,0,0,2,0x80,0);if(f==(CPNH)0xffffffffu)return;
 WriteFile(f,info,sizeof info,&written,0);FlushFileBuffers(f);CloseHandle(f);
 f=CreateFileW(NW("\\DiskB\\net-result.txt"),0x40000000u,0,0,2,0x80,0);if(f==(CPNH)0xffffffffu)return;
 WriteFile(f,text,sizeof text-2,&written,0);FlushFileBuffers(f);CloseHandle(f);
}
void CollectorEntry(void){CPNH nds=0,thread=0;uint32_t start,bytes=0,registered=0;
 static CPNW registration[]=L"AzeraNcmLab\0AzeraNcmLab1\0";
 if(GetFileAttributesW(NW("\\DiskB\\AZERA-NDIS-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(1);return;}
 mapping=CreateFileMappingW((CPNH)0xffffffffu,0,4,0,sizeof(CP_NET_SHARED),CPN_MAP);if(!mapping||GetLastError()==183)goto done;
 s=MapViewOfFile(mapping,2,0,0,sizeof(CP_NET_SHARED));mutex=CreateMutexW(0,0,CPN_LOCK);event=CreateEventW(0,0,0,CPN_EVENT);if(!s||!mutex||!event)goto done;
 cpn_zero(s,sizeof(*s));s->magic=CPN_MAGIC;s->size=sizeof(*s);s->version=1;s->epoch=23;s->online=1;s->heartbeat=GetTickCount();s->mac[0]=2;s->mac[5]=2;
 info[2]=setup();if(!info[2])goto done;
 nds=CreateFileW(NW("NDS0:"),0xc0000000u,3,0,3,0,0);if(nds==(CPNH)0xffffffffu){nds=0;info[3]=GetLastError();goto done;}
 info[4]=DeviceIoControl(nds,0x170026,registration,sizeof registration,0,0,&bytes,0);info[5]=GetLastError();registered=info[4];
 if(!registered)goto done;start=GetTickCount();while(GetTickCount()-start<4000)pump();
 info[6]=s->initialized;info[7]=s->queries;if(!info[6])goto done;
 thread=CreateThread(0,0,socket_test,0,0,0);if(!thread)goto done;start=GetTickCount();while(!socket_done&&GetTickCount()-start<10000)pump();
 info[15]=WaitForSingleObject(thread,2000)==0;if(info[15]){CloseHandle(thread);thread=0;}
 if(!info[15])goto done;
 if(WaitForSingleObject(mutex,50)==0){s->online=0;ReleaseMutex(mutex);EventModify(event,3);}
 start=GetTickCount();while(s->last_status!=0x4001000c&&GetTickCount()-start<3000)pump();info[24]=s->last_status==0x4001000c;
 if(WaitForSingleObject(mutex,50)==0){s->online=1;ReleaseMutex(mutex);EventModify(event,3);}
 start=GetTickCount();while(s->last_status!=0x4001000b&&GetTickCount()-start<3000)pump();info[25]=s->last_status==0x4001000b;
 socket_done=0;info[14]=0;thread=CreateThread(0,0,socket_test,0,0,0);if(!thread)goto done;
 start=GetTickCount();while(!socket_done&&GetTickCount()-start<10000)pump();info[26]=info[14];
 info[15]&=WaitForSingleObject(thread,2000)==0;if(info[15]){CloseHandle(thread);thread=0;}
done:
 if(registered){info[16]=DeviceIoControl(nds,0x17002a,(void*)NW("AzeraNcmLab1"),26,0,0,&bytes,0);info[17]=GetLastError();}
 if(s){info[18]=s->halted;info[19]=s->tx_ok;info[20]=s->rx_ok;info[21]=s->sets;info[22]=s->last_oid;}
 if(!registered||info[16])info[23]=cleanup();
 if(nds)CloseHandle(nds);if(s)UnmapViewOfFile(s);if(mapping)CloseHandle(mapping);if(mutex)CloseHandle(mutex);if(event)CloseHandle(event);
 save();ExitThread(0);
}
