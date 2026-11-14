/* Native CE IPv6 backend test; Ethernet frames cross into an isolated Linux TAP. */
#include "ce-net.h"
#include "ip6.h"
extern uint32_t GetFileAttributesW(const CPNW*);
extern CPNH CreateFileW(const CPNW*,uint32_t,uint32_t,void*,uint32_t,uint32_t,CPNH);
extern int ReadFile(CPNH,void*,uint32_t,uint32_t*,void*);
extern int WriteFile(CPNH,const void*,uint32_t,uint32_t*,void*);
extern int FlushFileBuffers(CPNH);
extern int MoveFileW(const CPNW*,const CPNW*);
extern int DeleteFileW(const CPNW*);
extern int CeGenRandom(uint32_t,void*);
extern void ExitThread(uint32_t);
static uint32_t info[32]={0x36505a41,1},tx,rx,random_failed;static uint8_t frame[1516],payload[20480],received[20480];
static const uint8_t mac[6]={2,0xa0,0xb0,0xc0,0xd0,0xe0},peer[16]={0xfe,0x80,0,0,0,0,0,0,0,0,0,0,0,0,0,1};
static uint32_t random_number(void){uint32_t value=0;info[27]++;if(!CeGenRandom(4,&value))random_failed=1;return value;}
static void filename(CPNW*out,const CPNW*prefix,uint32_t number,const CPNW*suffix){uint32_t i=0,k;while(*prefix)out[i++]=*prefix++;
 for(k=0;k<8;k++){uint32_t digit=number>>((7-k)*4)&15;out[i++]=(CPNW)(digit<10?'0'+digit:'a'+digit-10);}while(*suffix)out[i++]=*suffix++;out[i]=0;}
static int write(const CPNW*path,const void*data,uint32_t bytes){CPNH f;uint32_t n;int ok;f=CreateFileW(path,0x40000000u,0,0,2,0x80,0);if(f==(CPNH)0xffffffffu)return 0;
 ok=WriteFile(f,data,bytes,&n,0)&&n==bytes&&FlushFileBuffers(f);if(!CloseHandle(f))ok=0;return ok;}
static int pump(void){CPNH f;uint32_t n,r,i;CPNW path[80],tmp[80];cp_ip6_tick(GetTickCount());
 for(i=0;i<8;i++){
  r=cp_ip6_output(frame,sizeof frame,&n);if(r==CP_IP6_WAIT)break;if(r)return 0;
  filename(path,NW("\\DiskB\\v6-tx-"),tx,NW(".bin"));filename(tmp,NW("\\DiskB\\v6-tx-"),tx,NW(".tmp"));
  if(!write(tmp,frame,n)||!MoveFileW(tmp,path))return 0;tx++;
 }
 for(i=0;i<8;i++){
  filename(path,NW("\\DiskB\\v6-rx-"),rx,NW(".bin"));f=CreateFileW(path,0x80000000u,1,0,3,0,0);if(f==(CPNH)0xffffffffu)break;
  n=0;r=ReadFile(f,frame,sizeof frame,&n,0);CloseHandle(f);if(!r||n<14||n>1514)return 0;
  if(frame[12]==0x86&&frame[13]==0xdd){r=cp_ip6_input(frame,n);if(r!=CP_IP6_OK)return 0;}
  if(!DeleteFileW(path))return 0;rx++;
 }Sleep(2);return !random_failed;
}
static int preferred(void){uint8_t addr[16];uint32_t p=0,start=GetTickCount();while(GetTickCount()-start<7000){
 if(cp_ip6_address(addr,&p))return 0;if(p)return 1;if(!pump())return 0;}return 0;}
static int datagrams(uint32_t*count){static const uint32_t sizes[]={1,17,1452};uint32_t i,j,n,start,r;uint8_t from[16];uint16_t port;
 if(cp_ip6_udp_open(0,45200))return 0;
 for(i=0;i<3;i++){for(j=0;j<sizes[i];j++)payload[j]=(uint8_t)(j+i*31);r=cp_ip6_udp_send(0,peer,45123,payload,sizes[i]);if(r)return 0;
  start=GetTickCount();while(GetTickCount()-start<7000){if(!pump())return 0;r=cp_ip6_udp_read(0,received,sizeof received,&n,from,&port);if(!r)break;if(r!=CP_IP6_WAIT)return 0;}
  if(r||n!=sizes[i]||port!=45123)return 0;for(j=0;j<16;j++)if(from[j]!=peer[j])return 0;for(j=0;j<n;j++)if(received[j]!=payload[j])return 0;(*count)++;
 }return 1;}
static int stream(uint32_t total,uint32_t*sent,uint32_t*read,uint32_t*connected,uint32_t*closed){uint32_t i,n,r,start=GetTickCount();int32_t error;
 if(cp_ip6_tcp_connect(0,peer,45124))return 0;
 while(GetTickCount()-start<7000){if(!pump())return 0;r=cp_ip6_tcp_state(0,&error);if(r==CP_TCP_CONNECTED){*connected=1;break;}if(r==CP_TCP_FAILED)return 0;}if(!*connected)return 0;
 for(i=0;i<total;i++)payload[i]=(uint8_t)(i*13+7);start=GetTickCount();
 while((*sent<total||*read<total)&&GetTickCount()-start<15000){
  if(*sent<total){r=cp_ip6_tcp_write(0,payload+*sent,total-*sent,&n);if(r!=CP_IP6_OK&&r!=CP_IP6_WAIT)return 0;*sent+=n;}
  if(!pump())return 0;
  r=cp_ip6_tcp_read(0,received,sizeof received,&n);if(r!=CP_IP6_OK&&r!=CP_IP6_WAIT)return 0;
  if(n>total-*read)return 0;for(i=0;i<n;i++)if(received[i]!=payload[*read+i])return 0;*read+=n;
 }
 if(*sent!=total||*read!=total)return 0;*closed=cp_ip6_tcp_close(0)==0;if(!*closed)return 0;
 start=GetTickCount();while(GetTickCount()-start<500)if(!pump())return 0;return 1;
}
static void finish(void){static const CPNW done[]=L"\xfeffnative receiver IPv6 complete";info[24]=tx;info[25]=rx;
 if(write(NW("\\DiskB\\ip6-info.bin"),info,sizeof info))write(NW("\\DiskB\\ip6-result.txt"),done,sizeof done-2);}
void CollectorEntry(void){uint8_t addr[16],expected[16]={0xfe,0x80,0,0,0,0,0,0,0,0xa0,0xb0,0xff,0xfe,0xc0,0xd0,0xe0};uint32_t p,i;
 if(GetFileAttributesW(NW("\\DiskB\\AZERA-IP6-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(1);return;}
 info[2]=cp_ip6_start(mac,GetTickCount(),random_number)==0;if(!info[2])goto done;
 info[3]=preferred();if(!info[3]){info[26]=1;goto done;}info[4]=cp_ip6_address(addr,&p)==0;
 for(i=0;i<16;i++)if(addr[i]!=expected[i])info[4]=0;if(!info[4]){info[26]=2;goto done;}
 info[5]=datagrams(&info[6]);if(!info[5]){info[26]=3;goto done;}
 info[7]=cp_ip6_udp_send(0,peer,45123,payload,1453)==CP_IP6_LIMIT;
 info[8]=1;info[12]=stream(20000,&info[10],&info[11],&info[9],&info[13]);if(!info[12]){info[26]=4;goto done;}
 cp_ip6_stop();info[14]=1;info[15]=cp_ip6_start(mac,GetTickCount(),random_number)==0;if(!info[15]){info[26]=5;goto done;}
 info[16]=preferred();if(!info[16]||!datagrams(&info[17])){info[26]=6;goto done;}
 info[21]=stream(7777,&info[19],&info[20],&info[18],&info[22]);if(!info[21]){info[26]=7;goto done;}
done:cp_ip6_stop();info[23]=1;finish();ExitThread(0);
}
