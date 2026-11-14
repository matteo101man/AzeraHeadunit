/* Private native CE capability test. No registry changes or physical network. */
#include "ce-net.h"
extern CPNH CreateFileW(const CPNW*,uint32_t,uint32_t,void*,uint32_t,uint32_t,CPNH);
extern uint32_t GetFileAttributesW(const CPNW*);
extern int WriteFile(CPNH,const void*,uint32_t,uint32_t*,void*);
extern int FlushFileBuffers(CPNH);
extern void ExitThread(uint32_t);
static uint32_t info[32]={0x36565a41,1};static uint8_t buffer[32768];
static void save(void){CPNH f;uint32_t n;static const CPNW done[]=L"\xfeffnative IPv6 capability complete";
 f=CreateFileW(NW("\\DiskB\\ipv6-info.bin"),0x40000000u,0,0,2,0x80,0);if(f==(CPNH)0xffffffffu)return;
 WriteFile(f,info,sizeof info,&n,0);FlushFileBuffers(f);CloseHandle(f);
 f=CreateFileW(NW("\\DiskB\\ipv6-result.txt"),0x40000000u,0,0,2,0x80,0);if(f==(CPNH)0xffffffffu)return;
 WriteFile(f,done,sizeof done-2,&n,0);FlushFileBuffers(f);CloseHandle(f);
}
void CollectorEntry(void){CPNH ws=0,ip=0;uint32_t v4=0xffffffffu,v6=0xffffffffu,tcp6=0xffffffffu;int n,size;uint8_t address[28]={23,0},from[28];uint32_t readers[65],timeout[2]={2,0},bytes;
 int(*start)(uint16_t,void*);uint32_t(*socket)(int,int,int);int(*bind)(uint32_t,const void*,int);int(*name)(uint32_t,void*,int*);
 int(*send)(uint32_t,const char*,int,int,const void*,int);int(*receive)(uint32_t,char*,int,int,void*,int*);int(*select)(int,void*,void*,void*,void*);
 int(*close)(uint32_t);int(*finish)(void);int(*error)(void);int(*enumerate)(int*,void*,uint32_t*);uint32_t(*adapters)(uint32_t,uint32_t,void*,void*,uint32_t*);
 if(GetFileAttributesW(NW("\\DiskB\\AZERA-IPV6-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(1);return;}
 ws=LoadLibraryW(NW("ws2.dll"));info[2]=ws!=0;if(!ws)goto done;
#define PROC(field,text) field=(void*)GetProcAddressW(ws,NW(text));if(!field)goto done
 PROC(start,"WSAStartup");PROC(socket,"socket");PROC(bind,"bind");PROC(name,"getsockname");PROC(send,"sendto");PROC(receive,"recvfrom");PROC(select,"select");PROC(close,"closesocket");PROC(finish,"WSACleanup");PROC(error,"WSAGetLastError");
#undef PROC
 info[3]=start(0x202,buffer);if(info[3])goto done;
 enumerate=(void*)GetProcAddressW(ws,NW("WSAEnumProtocolsW"));info[20]=enumerate!=0;
 if(enumerate){bytes=sizeof buffer;info[21]=enumerate(0,buffer,&bytes);info[22]=error();info[23]=bytes;}
 v4=socket(2,2,17);info[4]=v4!=0xffffffffu;if(!info[4])info[5]=error();
 v6=socket(23,2,17);info[6]=v6!=0xffffffffu;if(!info[6])info[7]=error();
 tcp6=socket(23,1,6);info[8]=tcp6!=0xffffffffu;if(!info[8])info[9]=error();
 if(info[6]){address[23]=1;info[10]=bind(v6,address,sizeof address);info[11]=error();size=sizeof address;
  info[12]=name(v6,address,&size);info[13]=(uint32_t)(address[2]<<8|address[3]);
  if(!info[10]&&!info[12]){
   info[14]=send(v6,"Azera IPv6 loopback",19,0,address,size);cpn_zero(readers,sizeof readers);readers[0]=1;readers[1]=v6;
   info[15]=select(0,readers,0,0,timeout);if(info[15]==1){size=sizeof from;n=receive(v6,(char*)buffer,sizeof buffer,0,from,&size);info[16]=n;
    info[17]=n==19;for(n=0;n<19;n++)if(buffer[n]!=(uint8_t)"Azera IPv6 loopback"[n])info[17]=0;}
  }
 }
 ip=LoadLibraryW(NW("iphlpapi.dll"));if(ip){adapters=(void*)GetProcAddressW(ip,NW("GetAdaptersAddresses"));info[18]=adapters!=0;
  if(adapters){bytes=sizeof buffer;info[19]=adapters(23,0,0,buffer,&bytes);info[24]=bytes;}}
 info[25]=1;if(v4!=0xffffffffu)info[25]&=close(v4)==0;if(v6!=0xffffffffu)info[25]&=close(v6)==0;if(tcp6!=0xffffffffu)info[25]&=close(tcp6)==0;
 info[26]=finish()==0;
done:if(ip)FreeLibrary(ip);if(ws)info[27]=FreeLibrary(ws)!=0;save();ExitThread(0);
}
