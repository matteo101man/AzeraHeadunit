/* SPDX-License-Identifier: GPL-3.0-or-later
 * Explicitly started, one-session maintenance agent. No registry/startup changes.
 * Pair profile beside executable: AZPC0001, IPv4 bytes, network-order port,
 * 32 random pairing-key bytes. Transport is outbound IPv4 TCP, not host-to-host
 * USB. Deploy only on a backed-up CE unit with a working network interface. */
#include "agent.c"
#include "channel.c"
extern void* LoadLibraryW(const uint16_t*);
extern void* GetProcAddressW(void*,const uint16_t*);
extern int FreeLibrary(void*);
extern uint32_t GetModuleFileNameW(void*,uint16_t*,uint32_t);
extern void* CreateFileW(const uint16_t*,uint32_t,uint32_t,void*,uint32_t,uint32_t,void*);
extern int ReadFile(void*,void*,uint32_t,uint32_t*,void*);
extern int CloseHandle(void*);
extern int MessageBoxW(void*,const uint16_t*,const uint16_t*,uint32_t);
extern int CryptAcquireContextW(uint32_t*,const uint16_t*,const uint16_t*,uint32_t,uint32_t);
extern int CryptGenRandom(uint32_t,uint32_t,uint8_t*);
extern int CryptReleaseContext(uint32_t,uint32_t);
extern void Sleep(uint32_t);
extern void ExitThread(uint32_t);
static AZPC_AGENT agent;static AZPC_CHANNEL channel;
static uint8_t incoming[AZPC_FRAME_MAX+28],plain[AZPC_FRAME_MAX],answer[AZPC_FRAME_MAX],outgoing[AZPC_FRAME_MAX+28];
static int (*pc_recv)(uint32_t,char*,int,int),(*pc_send)(uint32_t,const char*,int,int);
static int pc_io(uint32_t sock,uint8_t*p,uint32_t n,uint32_t sending){uint32_t at=0;int got;while(at<n){got=sending?pc_send(sock,(const char*)p+at,(int)(n-at),0):pc_recv(sock,(char*)p+at,(int)(n-at),0);if(got<=0||(uint32_t)got>n-at)return 0;at+=(uint32_t)got;}return 1;}
#define PC_W(s) ((const uint16_t*)L##s)
#define PC_API(name,type) name=(type)GetProcAddressW(library,PC_W(#name));if(!name)goto finish
void CollectorEntry(void){void*library=0,*file=0;uint32_t sock=0xffffffffu,crypto=0,n=0,size=0,r=1,port,i;uint16_t path[260];uint8_t config[47],transcript[72],auth[64],wsa[512],address[16]={2,0};
 int (*WSAStartup)(uint16_t,void*)=0,(*WSACleanup)(void)=0,(*closesocket)(uint32_t)=0,(*connect)(uint32_t,const void*,int)=0,(*setsockopt)(uint32_t,int,int,const char*,int)=0;
 int (*ioctlsocket)(uint32_t,uint32_t,uint32_t*)=0,(*select)(int,void*,void*,void*,void*)=0,(*getsockopt)(uint32_t,int,int,char*,int*)=0,(*WSAGetLastError)(void)=0;
 uint32_t (*socket)(int,int,int)=0;
 n=GetModuleFileNameW(0,path,240);if(!n||n>=240)goto finish;while(n&&path[n-1]!='\\')n--;if(!n)goto finish;{const uint16_t*s=PC_W("AzeraPC.pair");i=0;while(s[i]){path[n+i]=s[i];i++;}path[n+i]=0;}
 file=CreateFileW(path,0x80000000u,1,0,3,0,0);if(file==(void*)0xffffffffu){file=0;goto finish;}
 if(!ReadFile(file,config,sizeof config,&n,0)||n!=46)goto finish;if(!CloseHandle(file))goto finish;file=0;
 for(i=0;i<8;i++)if(config[i]!=(uint8_t)"AZPC0001"[i])goto finish;port=(uint32_t)config[12]*256+config[13];if(!port)goto finish;
 if(MessageBoxW(0,PC_W("Allow the paired PC to view/control this CE desktop and transfer files? Only start while parked. This session closes on connection loss."),PC_W("Azera PC maintenance"),0x24)!=6)goto finish;
 if(!CryptAcquireContextW(&crypto,0,0,1,0xf0000000u)||!CryptGenRandom(crypto,32,transcript+8))goto finish;
 pa_copy(transcript,"AZPC0001",8);
 library=LoadLibraryW(PC_W("ws2.dll"));if(!library)goto finish;
 PC_API(WSAStartup,int(*)(uint16_t,void*));PC_API(WSACleanup,int(*)(void));PC_API(socket,uint32_t(*)(int,int,int));PC_API(connect,int(*)(uint32_t,const void*,int));PC_API(closesocket,int(*)(uint32_t));PC_API(setsockopt,int(*)(uint32_t,int,int,const char*,int));
 PC_API(ioctlsocket,int(*)(uint32_t,uint32_t,uint32_t*));PC_API(select,int(*)(int,void*,void*,void*,void*));PC_API(getsockopt,int(*)(uint32_t,int,int,char*,int*));PC_API(WSAGetLastError,int(*)(void));
 pc_recv=(int(*)(uint32_t,char*,int,int))GetProcAddressW(library,PC_W("recv"));pc_send=(int(*)(uint32_t,const char*,int,int))GetProcAddressW(library,PC_W("send"));if(!pc_recv||!pc_send||WSAStartup(0x202,wsa))goto finish;
 sock=socket(2,1,6);if(sock==0xffffffffu)goto finish;{uint32_t timeout=10000;if(setsockopt(sock,0xffff,0x1005,(const char*)&timeout,4)||setsockopt(sock,0xffff,0x1006,(const char*)&timeout,4))goto finish;}
 address[2]=config[12];address[3]=config[13];pa_copy(address+4,config+8,4);
 {uint32_t nonblock=1,writable[2]={1,sock},failed[2]={1,sock},timeout[2]={5,0},error=0;int len=4;
  if(ioctlsocket(sock,0x8004667eu,&nonblock))goto finish;
  if(connect(sock,address,16)){
   if(WSAGetLastError()!=10035||select(0,0,writable,failed,timeout)!=1||failed[0]||!writable[0]||getsockopt(sock,0xffff,0x1007,(char*)&error,&len)||len!=4||error)goto finish;
  }
  nonblock=0;if(ioctlsocket(sock,0x8004667eu,&nonblock))goto finish;
 }
 if(!pc_io(sock,transcript,40,1)||!pc_io(sock,incoming,96,0))goto finish;pa_copy(transcript+40,incoming,32);
 if(azpc_channel_begin(&channel,config+14,transcript,incoming+32,0)||azpc_proof(auth,config+14,transcript,0)||!pc_io(sock,auth,64,1))goto finish;
 cp_crypto_wipe(config,sizeof config);cp_crypto_wipe(auth,sizeof auth);cp_crypto_wipe(transcript,sizeof transcript);
 for(;;){if(!pc_io(sock,incoming,12,0))goto finish;size=pa_get(incoming);if(size>AZPC_FRAME_MAX||!pc_io(sock,incoming+12,size+16,0)||azpc_open(&channel,plain,&n,incoming,size+28))goto finish;
  if(azpc_dispatch(&agent,plain,n,answer,&size))goto finish;i=pa_get(plain);if(azpc_seal(&channel,outgoing,&n,answer,size)||!pc_io(sock,outgoing,n,1))goto finish;if(i==AZPC_CLOSE){r=0;break;}
 }
finish:if(sock!=0xffffffffu&&closesocket)closesocket(sock);azpc_channel_stop(&channel);cp_crypto_wipe(config,sizeof config);cp_crypto_wipe(auth,sizeof auth);cp_crypto_wipe(transcript,sizeof transcript);cp_crypto_wipe(plain,sizeof plain);cp_crypto_wipe(answer,sizeof answer);
 while(azpc_agent_close(&agent)){/* Retain failed OS cleanup ownership. */Sleep(100);}
 if(file)CloseHandle(file);if(crypto)CryptReleaseContext(crypto,0);if(WSACleanup)WSACleanup();if(library)FreeLibrary(library);
 if(r)MessageBoxW(0,PC_W("Maintenance session ended or could not connect. Check the pairing profile, PC listener and network connection."),PC_W("Azera PC maintenance"),0);ExitThread(r);
}
