/* Original-ROM TCP control + screen session. Explicit fixture trust, file sink. */
#include "control-channel.c"
#include "control-channel-ip6.c"
#include "rtsp.c"
#include "receiver-info.c"
#include "bplist.c"
#include "pair-verify.c"
#include "pair-setup.c"
#include "tlv8.c"
#include "control-cipher.c"
#include "bplist-view.c"
#include "screen-offer.c"
#include "screen-stream.c"
#include "screen-stream-ip6.c"
#include "screen-setup.c"
/* @NETWORK_HELPERS@ */
static CP_CHANNEL_IP6 control;static CP_SCREEN_SETUP media;static CP_PAIR_IDENTITY identity;
static CP_RECEIVER_INFO profile={"Azera Headunit","AzeraCE","Community","AZERA-LAB-ONLY","0.1-lab",0,0};
static uint8_t controller_key[32],body[1048576],plain[1048576];static uint32_t lease=1,control_started,media_eof;
static uint32_t fixture_random(void*u,uint8_t*out,uint32_t n){uint32_t i;(void)u;for(i=0;i<n;i++)out[i]=(uint8_t)(71+i);return 0;}
static uint32_t fixture_lookup(void*u,const uint8_t*id,uint32_t n,uint8_t*out){uint32_t i;(void)u;if(n!=5)return 1;for(i=0;i<5;i++)if(id[i]!=(uint8_t)"phone"[i])return 1;for(i=0;i<32;i++)out[i]=controller_key[i];return 0;}
static int marker(const CPNW*path){CPNH f=CreateFileW(path,0x80000000u,1,0,3,0,0);if(f==(CPNH)0xffffffffu)return 0;return CloseHandle(f);}
static uint32_t checksum(const uint8_t*p,uint32_t n){uint32_t i,sum=0;for(i=0;i<n;i++)sum=sum*33+p[i];return sum;}
static int output(void){const uint8_t*p,*again;uint32_t n,t,an,at,start,sum;CPNW path[]=L"\\DiskB\\frame-0.bin";
 if(cp_screen_setup_output(&media,&p,&n,&t,GetTickCount()))return 0;
 if(media.stream.protocol.kind==CP_SCREEN_FRAME){if(!media.stream.protocol.authenticated||info[8]>=6)return 0;
  if(!info[8]){uint64_t received=media.stream.received;sum=checksum(p,n);start=GetTickCount();do{if(!pump()||cp_channel_ip6_step(&control,GetTickCount())>1||cp_screen_setup_step(&media,GetTickCount())||cp_screen_setup_output(&media,&again,&an,&at,GetTickCount())||p!=again||n!=an||t!=at||media.stream.received!=received||checksum(p,n)!=sum)return 0;}while(GetTickCount()-start<200);info[11]=1;}
  info[8]++;path[13]=(CPNW)('0'+info[8]);if(!write(path,p,n))return 0;info[20]+=n;
 }else{if(media.stream.protocol.codec!=CP_SCREEN_H264||media.stream.protocol.authenticated||!write(NW("\\DiskB\\config.bin"),p,n))return 0;info[9]++;}
 return cp_screen_setup_consume(&media,t,GetTickCount())==0;
}
static int retired(void){const uint8_t*p=(const uint8_t*)&control.protocol,*a=(const uint8_t*)&control.protocol.next_token,*b=(const uint8_t*)&control.protocol.pair.next_token,*c=(const uint8_t*)&control.protocol.cipher.next_token,*d=(const uint8_t*)&control.protocol.setup.next_token;uint32_t i;
 for(i=0;i<sizeof control.protocol;i++)if(!((p+i>=a&&p+i<a+4)||(p+i>=b&&p+i<b+4)||(p+i>=c&&p+i<c+4)||(p+i>=d&&p+i<d+4))&&p[i])return 0;for(i=0;i<sizeof control.rx;i++)if(control.rx[i])return 0;return 1;
}
void CollectorEntry(void){uint32_t n=0,i,start,r,ms;int32_t error;CPNH f=0;CP_CHANNEL_CONFIG cfg;CP_SCREEN_SETUP_CONFIG sc;static const CPNW done[]=L"\xfeffnative RTSP screen setup complete";
 info[0]=0x55535a41;f=CreateFileW(NW("\\DiskB\\controller.pub"),0x80000000u,1,0,3,0,0);if(f==(CPNH)0xffffffffu){f=0;goto finish;}r=ReadFile(f,controller_key,32,&n,0)&&n==32;r=CloseHandle(f)&&r;f=0;if(!r)goto finish;
 identity.id_bytes=12;for(i=0;i<12;i++)identity.id[i]=(uint8_t)"AZERA-CIPHER"[i];for(i=0;i<32;i++)identity.seed[i]=(uint8_t)(i+1);
 info[2]=cp_ip6_start(mac,GetTickCount(),random_number)==0;if(!info[2])goto finish;info[3]=preferred()&&cp_ip6_tcp_listen(0,7000,1)==0;if(!info[3]||!write(NW("\\DiskB\\screen-setup-ready.bin"),&lease,4))goto finish;
 start=GetTickCount();while(GetTickCount()-start<90000){if(!pump())goto finish;
  if(!control_started&&(cp_ip6_tcp_state(1,&error)==CP_TCP_CONNECTED||cp_ip6_tcp_state(1,&error)==CP_TCP_EOF)){cfg=(CP_CHANNEL_CONFIG){&profile,&identity,fixture_random,fixture_lookup,0};if(cp_channel_ip6_begin(&control,71,1,&lease,&cfg))goto finish;control_started=info[4]=1;sc=(CP_SCREEN_SETUP_CONFIG){1,2,1,45400,&lease,body,plain,sizeof body};if(cp_screen_setup_bind(&media,&control.protocol,71,&sc))goto finish;info[5]=1;}
  if(control.active){r=cp_channel_ip6_step(&control,GetTickCount());if(r==CP_CHANNEL_CLOSED){info[12]=1;break;}if(r!=0&&r!=1){info[23]=100+r;goto finish;}info[6]=control.upgrades==1;}
  if(media.bound||media.closing){ms=cp_screen_setup_step(&media,GetTickCount());if(ms==0){if(!output()){info[23]=1;goto finish;}}else if(ms==CP_SCREEN_CLOSED){if(!media_eof&&info[8]==6){media_eof=info[10]=1;info[19]=(uint32_t)media.stream.received;}}else if(ms!=CP_SCREEN_WAIT){info[23]=200+ms;goto finish;}}
 }
 if(!info[12])goto finish;info[7]=media.next_token==3;info[21]=media.ids.used;info[13]=!media.bound&&!media.opened&&!media.prepared&&!media.closing&&!media.control&&!media.config.lease&&!media.stream.active&&!media.stream.owned;info[14]=retired();info[15]=cp_ip6_tcp_unlisten(0)==0;
 start=GetTickCount();while(!marker(NW("\\DiskB\\screen-setup-client-done.bin"))&&GetTickCount()-start<8000)if(!pump())goto finish;
finish:
 cp_channel_ip6_stop(&control);cp_screen_setup_stop(&media);cp_ip6_tcp_unlisten(0);cp_ip6_stop();info[16]=cp_ip6_tcp_state(1,&error)==CP_TCP_UNUSED&&cp_ip6_tcp_state(2,&error)==CP_TCP_UNUSED;
 for(i=0;i<32;i++)if(media.key[i]||media.stream.protocol.key[i])info[13]=0;for(i=0;i<sizeof body;i++)if(body[i]||plain[i])info[13]=0;cp_crypto_wipe(controller_key,32);cp_crypto_wipe(&identity,sizeof identity);
 info[17]=sizeof media;info[18]=sizeof control;info[22]=sizeof body;info[25]=tx;info[26]=rx;write(NW("\\DiskB\\screen-setup-info.bin"),info,sizeof info);write(NW("\\DiskB\\screen-setup-result.txt"),done,sizeof done);ExitThread(0);
}
