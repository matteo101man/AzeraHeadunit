/* Real CE UDP sockets. Every reply must traverse USB; no guest echo peer. */
static uint32_t socket_test(void*unused){CPNH ws=0;uint8_t data[2048],payload[1472],from[16],address[16]={2,0,0xb0,0x43,198,18,7,1};uint32_t sock=0xffffffffu,readers[65],timeout[2];int n,from_size;uint32_t i,v;static const uint32_t lengths[]={17,440,441,952,1000,1472};
 int(*start)(uint16_t,void*);uint32_t(*socket)(int,int,int);int(*send)(uint32_t,const char*,int,int,const void*,int);
 int(*receive)(uint32_t,char*,int,int,void*,int*);int(*select)(int,void*,void*,void*,void*);int(*close)(uint32_t);int(*finish)(void);int(*error)(void);(void)unused;
 ws=LoadLibraryW(NW("ws2.dll"));if(!ws)goto done;
#define WPROC(field,name) field=(void*)GetProcAddressW(ws,NW(name));if(!field)goto done
 WPROC(start,"WSAStartup");WPROC(socket,"socket");WPROC(send,"sendto");WPROC(receive,"recvfrom");WPROC(select,"select");WPROC(close,"closesocket");WPROC(finish,"WSACleanup");WPROC(error,"WSAGetLastError");
#undef WPROC
 info[8]=start(0x202,data);if(info[8])goto done;sock=socket(2,2,17);info[9]=sock!=0xffffffffu;if(!info[9])goto cleanup;
 for(v=0;v<sizeof lengths/sizeof lengths[0];v++){
  for(i=0;i<lengths[v];i++)payload[i]=(uint8_t)(i+29*v);
  n=send(sock,(const char*)payload,lengths[v],0,address,16);info[10]=n;if(n!=(int)lengths[v])goto cleanup;
  cpn_zero(readers,sizeof readers);readers[0]=1;readers[1]=sock;timeout[0]=5;timeout[1]=0;
  if(select(0,readers,0,0,timeout)!=1)goto cleanup;
  from_size=16;n=receive(sock,(char*)data,sizeof data,0,from,&from_size);
  if(n!=(int)lengths[v]||from_size!=16||from[0]!=2||from[2]!=0xb0||from[3]!=0x43||from[4]!=198||from[5]!=18||from[6]!=7||from[7]!=1)goto cleanup;
  for(i=0;i<lengths[v];i++)if(data[i]!=payload[i])goto cleanup;
 }
 info[14]=1;
cleanup:if(!info[14])info[11]=error();if(sock!=0xffffffffu)close(sock);finish();
done:if(ws)FreeLibrary(ws);socket_done=1;return 0;
}
