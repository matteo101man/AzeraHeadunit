/* Actual recovered-ROM Winsock calls; test payload goes over the PPP interface. */
extern H LoadLibraryW(const W*);
extern void *GetProcAddressW(H,const W*);
static void socket_probe(void){
 typedef int(*Start)(W,void*);typedef U32(*Socket)(int,int,int);typedef int(*Select)(int,void*,void*,void*,void*);
 typedef int(*Send)(U32,const char*,int,int,const void*,int);typedef int(*Receive)(U32,char*,int,int,void*,int*);
 typedef int(*Close)(U32);typedef int(*Simple)(void);
 H module=LoadLibraryW(L("ws2.dll"));Start start;Socket socket;Select select;Send send;Receive receive;Close close;Simple error,cleanup;
 U32 sock,readers[65],timeout[2]={2,0};uint8_t wsadata[512],address[16]={2,0,0xb0,0x43,10,77,0,1},from[32],data[64];int count,from_size=sizeof(from);U32 i;
 if(!module)return;
 start=(Start)GetProcAddressW(module,L("WSAStartup"));socket=(Socket)GetProcAddressW(module,L("socket"));
 select=(Select)GetProcAddressW(module,L("select"));send=(Send)GetProcAddressW(module,L("sendto"));
 receive=(Receive)GetProcAddressW(module,L("recvfrom"));close=(Close)GetProcAddressW(module,L("closesocket"));
 error=(Simple)GetProcAddressW(module,L("WSAGetLastError"));cleanup=(Simple)GetProcAddressW(module,L("WSACleanup"));
 if(!start||!socket||!select||!send||!receive||!close||!error||!cleanup)return;
 an_zero(wsadata,sizeof(wsadata));dial_info[16]=start(0x202,wsadata);if(dial_info[16])return;
 sock=socket(2,2,17);dial_info[17]=sock!=0xffffffffu;if(sock==0xffffffffu){dial_info[22]=error();cleanup();return;}
 count=send(sock,"Azera PPP UDP proof",19,0,address,sizeof(address));dial_info[19]=count;
 if(count==19){an_zero(readers,sizeof(readers));readers[0]=1;readers[1]=sock;dial_info[18]=select(0,readers,0,0,timeout);
  if(dial_info[18]==1){an_zero(from,sizeof(from));an_zero(data,sizeof(data));count=receive(sock,(char*)data,sizeof(data),0,from,&from_size);dial_info[20]=count;
   if(count==19&&from_size==16&&from[0]==2&&from[2]==0xb0&&from[3]==0x43&&from[4]==10&&from[5]==77&&!from[6]&&from[7]==1){
    dial_info[21]=1;for(i=0;i<19;i++)if(data[i]!=(uint8_t)"Azera PPP UDP proof"[i])dial_info[21]=0;}}
 }
 if(!dial_info[21])dial_info[22]=dial_info[19]==19&&!dial_info[18]?10060:error();dial_info[23]=1;close(sock);cleanup();
}
