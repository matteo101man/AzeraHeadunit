/* Native owner/UDP fixture. Peer is explicit synthetic Linux phone. */
/* @NETWORK_HELPERS@ */
#include "timing.c"
#include "timing-ip6.c"
static CP_TIMING_IP6 timing;static uint32_t generation=1;
static uint32_t erased(const void*p,uint32_t n){uint32_t i;for(i=0;i<n;i++)if(((const uint8_t*)p)[i])return 0;return 1;}
static void mark(const CPNW*prefix,uint32_t epoch){CPNW path[100];uint32_t data[]={0x55545a41,1,epoch};filename(path,prefix,epoch,NW(".bin"));write(path,data,sizeof data);}
static uint32_t exists(const CPNW*prefix,uint32_t epoch){CPNW path[100];filename(path,prefix,epoch,NW(".bin"));return GetFileAttributesW(path)!=0xffffffffu;}
static int cycle(uint32_t epoch){CP_TIMING_IP6_CONFIG cfg={2,45401,45402,&generation,{0xfe,0x80,0,0,0,0,0,0,0,0,0,0,0,0,0,1}};uint32_t start=GetTickCount(),r,i,marks=0,record[32]={0x55545a41,1},now;uint8_t multicast[16]={0xff,2,0,0,0,0,0,0,0,0,0,0,0,0,0,1},dummy[32]={0};CPNW path[100];
 if(cp_timing_ip6_begin(&timing,epoch,&cfg,GetTickCount(),UINT64_C(3890000000)<<32))return 1;info[4]++;mark(NW("\\DiskB\\timing-ready-"),epoch);
 while(GetTickCount()-start<400){if(!pump()||cp_timing_ip6_step(&timing,GetTickCount())!=CP_TIME_WAIT)return 2;}
 if(timing.received||timing.sent||timing.committed||timing.clock.waiting)return 3;info[5]++;
 if(cp_timing_ip6_commit(&timing,epoch,GetTickCount()))return 4;info[6]++;mark(NW("\\DiskB\\timing-committed-"),epoch);
 start=GetTickCount();while(GetTickCount()-start<25000){
  if(!pump())return 5;r=cp_timing_ip6_step(&timing,GetTickCount());if(r!=CP_TIME_OK&&r!=CP_TIME_WAIT)return 6;
  if(timing.dropped>=1&&marks<1){mark(NW("\\DiskB\\timing-port-rejected-"),epoch);marks=1;}
  if(timing.dropped>=2&&marks<2){mark(NW("\\DiskB\\timing-peer-rejected-"),epoch);marks=2;}
  if(timing.dropped>=3&&marks<3){mark(NW("\\DiskB\\timing-malformed-rejected-"),epoch);marks=3;}
  if(exists(NW("\\DiskB\\timing-peer-done-"),epoch)&&timing.clock.synced&&timing.clock.samples>=3&&timing.replies==2&&timing.dropped==3)break;
 }if(!timing.clock.synced||timing.clock.samples<3||timing.replies!=2||timing.dropped!=3||!exists(NW("\\DiskB\\timing-peer-done-"),epoch))return 7;info[7]++;info[14]++;
 record[2]=epoch;record[3]=timing.received;record[4]=timing.sent;record[5]=timing.dropped;record[6]=timing.clock.samples;record[7]=timing.requests;record[8]=timing.replies;record[9]=timing.clock.synced;
 info[8]+=timing.received;info[9]+=timing.sent;info[10]+=timing.dropped;info[11]+=timing.clock.samples;info[12]+=timing.requests;info[13]+=timing.replies;
 if(epoch==2){
  /* Real lwIP transmit backpressure: fill the Ethernet queue with unrelated
   * multicast traffic, then retain one unsent timing request at shutdown. */
  for(i=0;i<50;i++)if(!pump())return 8;
  if(cp_ip6_udp_open(3,45404))return 9;
  for(i=0;i<32;i++){r=cp_ip6_udp_send(3,multicast,49999,dummy,32);if(r==CP_IP6_WAIT)break;if(r)return 10;}
  if(!i||i>16)return 11;info[25]=i;now=GetTickCount()+2000;
  for(i=0;i<4&&!timing.queued;i++){r=cp_timing_ip6_step(&timing,now);if(r!=CP_TIME_WAIT&&r!=CP_TIME_OK)return 12;}
  if(!timing.queued||!timing.queued_request||!timing.clock.waiting)return 13;info[19]=record[10]=1;
 }
 cp_timing_ip6_stop(&timing);cp_timing_ip6_stop(&timing);
 record[11]=erased(&timing.clock,sizeof timing.clock)&&erased(&timing.config,sizeof timing.config)&&erased(timing.rx,sizeof timing.rx)&&erased(timing.tx,sizeof timing.tx)&&!timing.active&&!timing.owned&&!timing.queued;if(!record[11])return 14;info[15]++;
 record[12]=cp_ip6_udp_open(2,45401)==0;if(!record[12]||cp_ip6_udp_close(2))return 15;info[16]++;
 if(epoch==2&&cp_ip6_udp_close(3))return 16;
 record[13]=sizeof timing;filename(path,NW("\\DiskB\\timing-epoch-"),epoch,NW(".bin"));if(!write(path,record,sizeof record))return 17;
 mark(NW("\\DiskB\\timing-retired-"),epoch);generation++;return 0;
}
void CollectorEntry(void){uint32_t epoch,r;static const CPNW done[]=L"\xfeffnative timing UDP complete";info[0]=0x55545a41;info[17]=sizeof timing;
 info[2]=cp_ip6_start(mac,GetTickCount(),random_number)==0;if(!info[2])goto finish;info[3]=preferred();if(!info[3])goto finish;
 for(epoch=1;epoch<=2;epoch++){r=cycle(epoch);if(r){info[26]=epoch*100+r;goto finish;}}
 for(epoch=0;epoch<100;epoch++)if(!pump())goto finish;info[18]=1;
finish:cp_timing_ip6_stop(&timing);cp_ip6_stop();info[20]=1;info[21]=tx;info[22]=rx;write(NW("\\DiskB\\timing-ip6-info.bin"),info,sizeof info);write(NW("\\DiskB\\timing-ip6-result.txt"),done,sizeof done);ExitThread(0);
}
