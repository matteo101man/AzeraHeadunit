/* Original-ROM initial session + timing + events + screen. Fixture file sink. */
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
#include "timing.c"
#include "timing-ip6.c"
#include "event-ip6.c"
#include "session-setup.c"
/* @NETWORK_HELPERS@ */
static CP_CHANNEL_IP6 control;static CP_SESSION_SETUP session;static CP_PAIR_IDENTITY identity;static CP_RTSP_BUILD event_response;
static CP_RECEIVER_INFO profile={"Azera Headunit","AzeraCE","Community","AZERA-LAB-ONLY","0.1-lab",0,0};
static uint8_t controller_key[32],body[1048576],plain[1048576];static uint32_t lease=1,control_started,event_held,screen_eof,session_seen;
static uint64_t ntp(void*u,uint32_t now){(void)u;(void)now;return UINT64_C(3890000000)<<32;}
static uint32_t fixture_random(void*u,uint8_t*out,uint32_t n){uint32_t i;(void)u;for(i=0;i<n;i++)out[i]=(uint8_t)(71+i);return 0;}
static uint32_t fixture_lookup(void*u,const uint8_t*id,uint32_t n,uint8_t*out){uint32_t i;(void)u;if(n!=5)return 1;for(i=0;i<5;i++)if(id[i]!=(uint8_t)"phone"[i])return 1;for(i=0;i<32;i++)out[i]=controller_key[i];return 0;}
static uint32_t erased(const void*p,uint32_t n){uint32_t i;for(i=0;i<n;i++)if(((const uint8_t*)p)[i])return 0;return 1;}
static uint32_t event_retired(void){uint32_t i;const uint8_t*p=(const uint8_t*)&session.event.cipher,*t=(const uint8_t*)&session.event.cipher.next_token;for(i=0;i<sizeof session.event.cipher;i++)if(!(p+i>=t&&p+i<t+4)&&p[i])return 0;return !session.event.active&&!session.event.opened&&!session.event.owned&&!session.event.closing&&!session.event.control&&!session.event.config.lease&&erased(session.event.read_key,32)&&erased(session.event.write_key,32)&&erased(session.event.rx,sizeof session.event.rx);}
static uint32_t event_output(void){const uint8_t*p,*again;uint32_t n,t,an,at,start;CPNW path[]=L"\\DiskB\\event-0.bin";
 if(cp_event_ip6_plain(&session.event,&p,&n,&t,GetTickCount()))return 0;
 if(info[10]==2){if(!event_held){event_held=info[14]=1;if(!write(NW("\\DiskB\\session-event-held.bin"),&t,4))return 0;}return 1;}
 if(info[10]==0){uint32_t reads=session.event.received;start=GetTickCount();do{if(!pump()||cp_channel_ip6_step(&control,GetTickCount())>1||cp_session_setup_step(&session,GetTickCount())||cp_event_ip6_plain(&session.event,&again,&an,&at,GetTickCount())||again!=p||an!=n||at!=t||session.event.received!=reads)return 0;}while(GetTickCount()-start<150);info[11]=1;}
 if(cp_rtsp_response(&event_response,p,n,200,0,0,0,0))return 0;
 if(cp_event_ip6_send(&session.event,event_response.data,event_response.bytes,GetTickCount()))return 1;
 info[10]++;path[13]=(CPNW)('0'+info[10]);if(!write(path,p,n)||cp_event_ip6_consume(&session.event,t,GetTickCount()))return 0;cp_crypto_wipe(&event_response,sizeof event_response);return 1;
}
static uint32_t screen_output(void){const uint8_t*p;uint32_t n,t;CPNW path[]=L"\\DiskB\\frame-0.bin";
 if(cp_screen_setup_output(&session.screen,&p,&n,&t,GetTickCount()))return 0;
 if(session.screen.stream.protocol.kind==CP_SCREEN_FRAME){if(!session.screen.stream.protocol.authenticated||info[8]>=6)return 0;info[8]++;path[13]=(CPNW)('0'+info[8]);if(!write(path,p,n))return 0;info[20]+=n;}
 else{if(session.screen.stream.protocol.codec!=CP_SCREEN_H264||!write(NW("\\DiskB\\config.bin"),p,n))return 0;info[9]++;}
 return cp_screen_setup_consume(&session.screen,t,GetTickCount())==0;
}
void CollectorEntry(void){uint32_t n=0,i,start,r;int32_t error;CPNH f=0;CP_CHANNEL_CONFIG cfg;CP_SESSION_SETUP_CONFIG sc;static const CPNW done[]=L"\xfeffnative initial session complete";
 info[0]=0x49535a41;f=CreateFileW(NW("\\DiskB\\controller.pub"),0x80000000u,1,0,3,0,0);if(f==(CPNH)0xffffffffu){f=0;goto finish;}r=ReadFile(f,controller_key,32,&n,0)&&n==32;r=CloseHandle(f)&&r;f=0;if(!r)goto finish;
 identity.id_bytes=12;for(i=0;i<12;i++)identity.id[i]=(uint8_t)"AZERA-CIPHER"[i];for(i=0;i<32;i++)identity.seed[i]=(uint8_t)(i+1);
 info[2]=cp_ip6_start(mac,GetTickCount(),random_number)==0;if(!info[2])goto finish;info[3]=preferred()&&cp_ip6_tcp_listen(0,7000,1)==0;if(!info[3]||!write(NW("\\DiskB\\session-setup-ready.bin"),&lease,4))goto finish;
 start=GetTickCount();while(GetTickCount()-start<90000){if(!pump())goto finish;
  if(!control_started&&(cp_ip6_tcp_state(1,&error)==CP_TCP_CONNECTED||cp_ip6_tcp_state(1,&error)==CP_TCP_EOF)){cfg=(CP_CHANNEL_CONFIG){&profile,&identity,fixture_random,fixture_lookup,0};if(cp_channel_ip6_begin(&control,71,1,&lease,&cfg))goto finish;control_started=info[4]=1;sc=(CP_SESSION_SETUP_CONFIG){{1,2,1,45400,&lease,body,plain,sizeof body},{2,3,1,45403,&lease},2,45401,ntp,0};if(cp_session_setup_bind(&session,&control.protocol,71,&sc))goto finish;info[5]=1;}
  if(control.active){r=cp_channel_ip6_step(&control,GetTickCount());if(r==CP_CHANNEL_CLOSED){info[12]=1;break;}if(r!=0&&r!=1){info[23]=100+r;goto finish;}info[6]=control.upgrades==1;}
  if(session.bound||session.closing){r=cp_session_setup_step(&session,GetTickCount());if(r!=0&&r!=1&&r!=7){info[23]=200+r;goto finish;}}
  if(session.committed){session_seen=info[7]=1;if(session.timing.clock.synced)info[13]=1;}
  if(session.event.active&&session.event.cipher.rx_ready&&!event_output()){info[23]=1;goto finish;}
  if(session.screen.stream.protocol.ready&&!screen_output()){info[23]=2;goto finish;}
  if(session.screen.error==CP_SCREEN_CLOSED&&info[8]==6)screen_eof=1;
  if(session_seen&&!session.committed&&event_held)info[15]=event_retired()&&!session.timing.active&&erased(&session.timing.clock,sizeof session.timing.clock)&&!session.screen.bound;
 }
 if(!info[12])goto finish;info[16]=!session.bound&&!session.control&&!session.closing&&!session.config.screen.lease&&event_retired()&&!session.timing.active;info[17]=session.used&&session.event.used&&session.screen.ids.used==1;info[18]=screen_eof;info[19]=(uint32_t)session.screen.stream.received;
 start=GetTickCount();while(GetFileAttributesW(NW("\\DiskB\\session-setup-client-done.bin"))==0xffffffffu&&GetTickCount()-start<8000)if(!pump())goto finish;
finish:cp_channel_ip6_stop(&control);cp_session_setup_stop(&session);cp_ip6_tcp_unlisten(0);cp_ip6_stop();info[21]=cp_ip6_tcp_state(1,&error)==CP_TCP_UNUSED&&cp_ip6_tcp_state(2,&error)==CP_TCP_UNUSED&&cp_ip6_tcp_state(3,&error)==CP_TCP_UNUSED;
 info[22]=erased(body,sizeof body)&&erased(plain,sizeof plain)&&event_retired();cp_crypto_wipe(controller_key,32);cp_crypto_wipe(&identity,sizeof identity);cp_crypto_wipe(&event_response,sizeof event_response);info[24]=sizeof session;info[25]=tx;info[26]=rx;write(NW("\\DiskB\\session-setup-info.bin"),info,sizeof info);write(NW("\\DiskB\\session-setup-result.txt"),done,sizeof done);ExitThread(0);
}
