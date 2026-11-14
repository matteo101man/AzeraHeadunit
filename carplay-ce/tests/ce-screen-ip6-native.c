/* Native TCP screen owner. Fixture keys and file sink; no RTSP or decoder. */
#include "screen-stream.c"
#include "screen-stream-ip6.c"
/* @NETWORK_HELPERS@ */
static CP_SCREEN_IP6 screen;static uint8_t screen_body[1048576],screen_plain[1048576],screen_key[32],screen_shared[32];static uint32_t screen_lease=1,screen_phase,screen_frames,screen_configs;
static int screen_marker(const CPNW*path){CPNH f=CreateFileW(path,0x80000000u,1,0,3,0,0);if(f==(CPNH)0xffffffffu)return 0;return CloseHandle(f);}
static uint32_t screen_sum(const uint8_t*p,uint32_t n){uint32_t sum=0,i;for(i=0;i<n;i++)sum=sum*33+p[i];return sum;}
static int screen_output(void){const uint8_t*p,*again;uint32_t n,t,an,at,start,sum;CPNW path[]=L"\\DiskB\\frame-0.bin";
 if(cp_screen_ip6_output(&screen,&p,&n,&t,GetTickCount()))return 0;
 if(screen.protocol.kind==CP_SCREEN_FRAME){if(screen_phase!=1||!screen.protocol.authenticated||screen_frames>=6)return 0;
  if(!screen_frames){uint64_t wire=screen.received;sum=screen_sum(p,n);start=GetTickCount();do{if(!pump()||cp_screen_ip6_step(&screen,GetTickCount())||cp_screen_ip6_output(&screen,&again,&an,&at,GetTickCount())||again!=p||an!=n||at!=t||screen.received!=wire||screen_sum(p,n)!=sum)return 0;}while(GetTickCount()-start<200);info[20]=1;}
  screen_frames++;path[13]=(CPNW)('0'+screen_frames);if(!write(path,p,n))return 0;
 }else{if(screen.protocol.codec!=CP_SCREEN_H264||screen.protocol.authenticated)return 0;screen_configs++;if(!write(screen_phase==1?NW("\\DiskB\\config.bin"):NW("\\DiskB\\config-bad.bin"),p,n))return 0;}
 return cp_screen_ip6_consume(&screen,t,GetTickCount())==0;
}
static int screen_cycle(uint32_t phase){uint32_t start,r=CP_SCREEN_WAIT,state;int32_t error;CPNW marker[]=L"\\DiskB\\screen-tcp-phase-0.bin",done[]=L"\\DiskB\\screen-tcp-done-0.bin";
 screen_phase=phase;screen_frames=screen_configs=0;screen_lease=phase;marker[24]=(CPNW)('0'+phase);done[23]=(CPNW)('0'+phase);
 if(cp_screen_key(screen_key,screen_shared,(const uint8_t*)(phase==1?"71":"72"),2)||!write(marker,&phase,4))return 0;
 start=GetTickCount();do{if(!pump())return 0;state=cp_ip6_tcp_state(2,&error);if(state==CP_TCP_CONNECTED||state==CP_TCP_EOF)break;}while(GetTickCount()-start<15000);if(state!=CP_TCP_CONNECTED&&state!=CP_TCP_EOF)return 0;
 if(cp_screen_ip6_begin(&screen,70+phase,2,&screen_lease,screen_key,screen_body,screen_plain,sizeof screen_body))return 0;if(phase==1)info[4]=1;
 start=GetTickCount();while(GetTickCount()-start<30000){if(!pump())return 0;r=cp_screen_ip6_step(&screen,GetTickCount());if(r==CP_SCREEN_OK){if(!screen_output())return 0;}else if(r!=CP_SCREEN_WAIT)break;}
 if(phase==1){info[5]=r==CP_SCREEN_CLOSED;info[6]=screen_frames;info[7]=screen_configs;info[16]=(uint32_t)screen.received;if(!info[5]||screen_frames!=6||screen_configs!=1)return 0;}
 else{info[8]=r;info[9]=screen_frames;info[10]=screen_configs;info[17]=(uint32_t)screen.received;if(r!=CP_SCREEN_AUTH||screen_frames||screen_configs!=1)return 0;}
 start=GetTickCount();while(!screen_marker(done)&&GetTickCount()-start<8000)if(!pump())return 0;return screen_marker(done);
}
void CollectorEntry(void){uint32_t i;int32_t error;static const CPNW done[]=L"\xfeffnative TCP screen stream complete";info[0]=0x4e535a41;
 for(i=0;i<32;i++)screen_shared[i]=(uint8_t)i;info[2]=cp_ip6_start(mac,GetTickCount(),random_number)==0;if(!info[2])goto finish;
 info[3]=preferred()&&cp_ip6_tcp_listen(1,45400,2)==0;if(!info[3]||!screen_cycle(1)||!screen_cycle(2))goto finish;info[11]=1;
 info[12]=cp_ip6_tcp_state(2,&error)==CP_TCP_LISTENING;info[13]=cp_ip6_tcp_unlisten(1)==0;
finish:
 cp_screen_ip6_stop(&screen);cp_ip6_tcp_unlisten(1);cp_ip6_stop();info[14]=cp_ip6_tcp_state(2,&error)==CP_TCP_UNUSED;info[15]=!screen.active&&!screen.owned&&!screen.lease;
 for(i=0;i<sizeof screen_body;i++)if(screen_body[i]||screen_plain[i])info[15]=0;for(i=0;i<32;i++)if(screen.protocol.key[i])info[15]=0;
 cp_crypto_wipe(screen_shared,sizeof screen_shared);cp_crypto_wipe(screen_key,sizeof screen_key);info[18]=sizeof screen_body;info[19]=sizeof screen;info[22]=tx;info[23]=rx;write(NW("\\DiskB\\screen-tcp-info.bin"),info,sizeof info);write(NW("\\DiskB\\screen-tcp-result.txt"),done,sizeof done);
 ExitThread(0);
}
