/* Native TCP listener test only, with isolated Linux kernel clients. */
/* @NETWORK_HELPERS@ */
static uint8_t buffers[2][1024];
static void cycle_path(CPNW*out,uint32_t epoch){filename(out,NW("\\DiskB\\listener-ready-"),epoch,NW(".bin"));}
static int serve(uint32_t epoch){uint32_t phase,j,i,r,n,start=GetTickCount(),got[2],sent[2],pending[2],offset[2],seen[2],closed[2],expected[2];int32_t error;uint8_t remote[16];uint16_t remote_port;CPNW path[80];uint32_t ready[3]={0x4c535a41,1,epoch};
 if(cp_ip6_tcp_listen(0,7000,1))return 1;info[4]++;if(cp_ip6_tcp_listen(1,7001,2))return 2;info[5]++;
 if(cp_ip6_tcp_connect(1,peer,45333)!=CP_IP6_INVALID||cp_ip6_tcp_listen(1,7002,1)!=CP_IP6_INVALID)return 3;info[13]++;
 if(cp_ip6_tcp_unlisten(1)||cp_ip6_tcp_listen(1,7000,2)!=CP_IP6_ERROR||cp_ip6_tcp_listen(1,7001,2))return 4;info[14]++;
 cycle_path(path,epoch);if(!write(path,ready,sizeof ready))return 5;
 for(phase=0;phase<2;phase++){
  for(i=0;i<2;i++){got[i]=sent[i]=pending[i]=offset[i]=seen[i]=closed[i]=0;expected[i]=phase?333:i?7777:20000;}
  while(GetTickCount()-start<60000){if(!pump())return 6;
   for(i=0;i<(phase?1u:2u);i++)if(!closed[i]){
    r=cp_ip6_tcp_state(i+1,&error);if(r==CP_TCP_FAILED)return 7;
    if(!seen[i]&&(r==CP_TCP_CONNECTED||r==CP_TCP_EOF)){
     if(cp_ip6_tcp_peer(i+1,remote,&remote_port)||!remote_port)return 8;for(j=0;j<16;j++)if(remote[j]!=peer[j])return 9;
     seen[i]=1;info[6]++;info[16]++;if(phase){if(cp_ip6_tcp_unlisten(0))return 10;info[10]++;if(cp_ip6_tcp_state(1,&error)!=r)return 11;}
    }
    if(!seen[i])continue;
    if(pending[i]){r=cp_ip6_tcp_write(i+1,buffers[i]+offset[i],pending[i],&n);if(r!=CP_IP6_OK&&r!=CP_IP6_WAIT)return 12;offset[i]+=n;pending[i]-=n;sent[i]+=n;info[8]+=n;}
    if(!pending[i]){r=cp_ip6_tcp_read(i+1,buffers[i],sizeof buffers[i],&n);if(r!=CP_IP6_OK&&r!=CP_IP6_WAIT)return 13;if(n>expected[i]-got[i])return 14;
     for(j=0;j<n;j++)if(buffers[i][j]!=(uint8_t)((got[i]+j)*13+epoch*7+(phase?99:i*31)))return 15;
     got[i]+=n;info[7]+=n;pending[i]=n;offset[i]=0;
    }
    r=cp_ip6_tcp_state(i+1,&error);
    if(r==CP_TCP_EOF&&got[i]==expected[i]&&sent[i]==expected[i]&&!pending[i]){if(cp_ip6_tcp_close(i+1))return 16;closed[i]=1;info[9]++;info[17]++;if(cp_ip6_tcp_state(i+1,&error)!=(phase?CP_TCP_UNUSED:CP_TCP_LISTENING))return 17;}
   }
   if(closed[0]&&(phase||closed[1]))break;
  }
  if(!closed[0]||(!phase&&!closed[1]))return 18;
 }
 if(cp_ip6_tcp_unlisten(0)||cp_ip6_tcp_unlisten(1)||cp_ip6_tcp_unlisten(1))return 19;info[11]++;
 for(i=0;i<4;i++)if(cp_ip6_tcp_state(i,&error)!=CP_TCP_UNUSED)return 20;info[12]++;
 start=GetTickCount();while(GetTickCount()-start<300)if(!pump())return 21;return 0;
}
void CollectorEntry(void){uint32_t epoch,r;static const CPNW done[]=L"\xfeffnative TCP listener complete";info[0]=0x4c535a41;
 if(GetFileAttributesW(NW("\\DiskB\\LISTENER-ONLY.marker"))==0xffffffffu){ExitThread(1);return;}
 for(epoch=1;epoch<=2;epoch++){
  if(cp_ip6_start(mac,GetTickCount(),random_number)){info[26]=100+epoch;break;}info[2]++;
  if(!preferred()){info[26]=200+epoch;break;}info[3]++;
  if(cp_ip6_tcp_listen(2,7000,1)!=CP_IP6_INVALID||cp_ip6_tcp_listen(0,0,1)!=CP_IP6_INVALID||cp_ip6_tcp_listen(0,7000,4)!=CP_IP6_INVALID||cp_ip6_tcp_unlisten(2)!=CP_IP6_INVALID){info[26]=300+epoch;break;}info[15]++;
  r=serve(epoch);if(r){info[26]=epoch*1000+r;break;}cp_ip6_stop();
 }
 cp_ip6_stop();info[21]=1;info[22]=tx;info[23]=rx;
 if(write(NW("\\DiskB\\listener-info.bin"),info,sizeof info))write(NW("\\DiskB\\listener-result.txt"),done,sizeof done-2);ExitThread(0);
}
