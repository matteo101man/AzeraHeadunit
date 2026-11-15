/* Private synthetic phone -> authenticated RTSP session -> lwIP UDP -> native waveOut.
 * TCP/control delivery is a file fixture, output grant is explicit; never deploy. */
#include "audio-stream.c"
#include "audio-ip6.c"
#include "audio-session.h"
#include "audio-playback.c"
#include "ce-audio-playback.c"
typedef uint32_t GM_U32;
#include "../../usb-sky-menu/source-replacement/runtime/owners.c"
typedef void*H;typedef uint16_t W;
#define L(s) ((const W*)L##s)
extern uint32_t waveOutGetPosition(uint32_t,void*,uint32_t);extern uint32_t waveOutGetDevCaps(uint32_t,void*,uint32_t);
extern uint32_t GetTickCount(void);extern void Sleep(uint32_t);extern void ExitThread(uint32_t);
extern uint32_t GetFileAttributesW(const W*);extern uint32_t GetLastError(void);extern uint32_t waveOutGetNumDevs(void);
extern H CreateMutexW(void*,int,const W*);extern uint32_t WaitForSingleObject(H,uint32_t);extern int ReleaseMutex(H);
extern H CreateFileW(const W*,uint32_t,uint32_t,void*,uint32_t,uint32_t,H);
extern int ReadFile(H,void*,uint32_t,uint32_t*,void*);extern int WriteFile(H,const void*,uint32_t,uint32_t*,void*);
extern int FlushFileBuffers(H);extern int CloseHandle(H);
static CP_AUDIO_SESSION audio_session;static CP_SESSION_SETUP session;static CP_CONTROL_CHANNEL channel;
#define network_audio audio_session.audio
#define stream network_audio.stream
static CP_AUDIO_PLAYBACK playback;static uint32_t network_lease;
static uint8_t plain[1416],wire[1514],pcm[1408];static uint32_t lease,info[32]={0x41505a41,1},round,stage;
static H owner,voice,control_file,reply_log;static uint32_t session_state[32]={0x53415a41,1};
static void save_session(int pass);
static int read_exact(H h,void*p,uint32_t n){uint32_t got=0;return ReadFile(h,p,n,&got,0)&&got==n;}
static int poll(void){uint32_t i,r;for(i=0;i<4;i++)if(playback.buffers[i].phase==3&&playback.buffers[i].done&&(playback.buffers[i].header.flags&1))info[6]++;r=cp_audio_play_poll(&playback,GetTickCount());return r==0;}
static int drain(void){uint32_t at=GetTickCount(),i,pending;do{if(!poll())return 0;pending=0;for(i=0;i<4;i++)pending|=playback.buffers[i].phase;if(!pending)return 1;Sleep(2);}while(GetTickCount()-at<2000);return 0;}
static int close_play(void){uint32_t at=GetTickCount(),r;do{r=cp_audio_play_close(&playback);if(!r)return 1;if(r!=CP_AUDIO_WAIT)return 0;Sleep(10);}while(GetTickCount()-at<2000);return 0;}
static void finish(int pass){H h;uint32_t n;W text[90];const W*msg=pass?L("PASS native CarPlay PCM playback"):L("FAIL native CarPlay PCM playback");
 save_session(pass);info[2]=pass;info[10]=playback.active;info[11]=playback.wave;info[12]=playback.error;info[13]=playback.driver_error;info[14]=round;
 h=CreateFileW(L("\\DiskB\\audio-playback-state.bin"),0x40000000u,0,0,2,0x80,0);if(h!=(H)0xffffffffu){WriteFile(h,info,sizeof info,&n,0);FlushFileBuffers(h);CloseHandle(h);}
 text[0]=0xfeff;for(n=0;msg[n];n++)text[n+1]=msg[n];n++;h=CreateFileW(L("\\DiskB\\audio-playback-result.txt"),0x40000000u,0,0,2,0x80,0);if(h!=(H)0xffffffffu){WriteFile(h,text,n*2,&n,0);FlushFileBuffers(h);CloseHandle(h);}
}
static uint32_t network_random(void){return GetTickCount()^0x3e625bc1u;}
static int network_start(void){uint8_t mac[6]={2,0xa0,0xb0,0xc0,0xd0,0xe0},address[16];uint32_t preferred=0,at=GetTickCount();
 if(cp_ip6_start(mac,at,network_random))return 0;
 do{cp_ip6_tick(GetTickCount());if(cp_ip6_address(address,&preferred))return 0;if(preferred)break;Sleep(5);}while(GetTickCount()-at<4000);
 return preferred&&!cp_ip6_udp_open(0,5353);
}
/* Explicit TCP metadata/listener boundary: control bytes use local fixtures.
 * The linked original IPv6 UDP implementation and lwIP remain real. */
static uint32_t tcp_states[4]={0,2,0,0},tcp_listeners[3];
uint32_t cp_ip6_tcp_state(uint32_t slot,int32_t*error){*error=0;return tcp_states[slot];}
uint32_t cp_ip6_tcp_peer(uint32_t slot,uint8_t*peer,uint16_t*port){uint32_t i;if(tcp_states[slot]!=2&&tcp_states[slot]!=3)return 1;for(i=0;i<16;i++)peer[i]=0;peer[0]=0xfe;peer[1]=0x80;peer[15]=1;*port=12345;return 0;}
uint32_t cp_ip6_tcp_listen(uint32_t listener,uint16_t port,uint32_t slot){(void)port;if(tcp_listeners[listener])return 2;tcp_listeners[listener]=slot;tcp_states[slot]=5;return 0;}
uint32_t cp_ip6_tcp_unlisten(uint32_t listener){uint32_t slot=tcp_listeners[listener];tcp_listeners[listener]=0;if(slot&&tcp_states[slot]==5)tcp_states[slot]=0;return 0;}
void cp_ip6_tcp_abort(uint32_t slot){tcp_states[slot]=0;}
uint32_t cp_ip6_tcp_read(uint32_t slot,uint8_t*p,uint32_t cap,uint32_t*n){(void)slot;(void)p;(void)cap;*n=0;return 1;}
uint32_t cp_ip6_tcp_write(uint32_t slot,const uint8_t*p,uint32_t n,uint32_t*used){(void)slot;(void)p;*used=n;return 0;}
uint32_t cp_ip6_tcp_close(uint32_t slot){tcp_states[slot]=0;return 0;}
static CP_PAIR_IDENTITY identity;static uint8_t phone_public[32],screen_body[4096],screen_plain[4096],control_input[4096],control_expected[4096];
static CP_RECEIVER_INFO profile={"Azera Headunit","AzeraCE","Community","AZERA-LAB-ONLY","0.1-lab",0,0};
static uint32_t pair_random(void*u,uint8_t*out,uint32_t n){uint32_t i;(void)u;for(i=0;i<n;i++)out[i]=(uint8_t)(i+71);return 0;}
static uint32_t pair_lookup(void*u,const uint8_t*id,uint32_t n,uint8_t*out){uint32_t i;(void)u;if(n!=5)return 1;for(i=0;i<5;i++)if(id[i]!=(uint8_t)"phone"[i])return 1;for(i=0;i<32;i++)out[i]=phone_public[i];return 0;}
static uint64_t session_ntp(void*u,uint32_t now){(void)u;return (UINT64_C(3890000000)<<32)+(((uint64_t)now<<32)/1000u);}
static int session_gate(uint32_t kind){if(kind==2)return !channel.encrypted;if(kind==3)return !session.committed;if(kind==4)return !cp_session_setup_recorded(&session);if(kind>=10&&kind<=12)return network_audio.active&&!network_audio.committed&&!network_audio.recorded;return 1;}
static int session_exchange(uint32_t expected_kind){uint32_t header[3],kind,i,n,token,consumed,written;const uint8_t*p;
 if(!read_exact(control_file,header,sizeof header))return 0;kind=header[0];session_state[15]=kind;
 if(kind!=expected_kind||!header[1]||header[1]>sizeof control_input||!header[2]||header[2]>sizeof control_expected||!read_exact(control_file,control_input,header[1])||!read_exact(control_file,control_expected,header[2]))return 0;
 if(cp_channel_feed(&channel,71,control_input,header[1],&consumed,GetTickCount())||consumed!=header[1])return 0;
 if(cp_channel_output(&channel,71,&p,&n,&token,GetTickCount())||n!=header[2]||n<2)return 0;
 for(i=0;i<n;i++)if(p[i]!=control_expected[i])return 0;
 if(!session_gate(kind)||!WriteFile(reply_log,p,n-1,&written,0)||written!=n-1||cp_channel_advance(&channel,71,token,n-1,GetTickCount())||!session_gate(kind))return 0;
 if(kind==2||kind==3||kind==4||(kind>=10&&kind<=12))session_state[10]++;
 if(cp_channel_output(&channel,71,&p,&n,&token,GetTickCount())||n!=1||!WriteFile(reply_log,p,1,&written,0)||written!=1||cp_channel_advance(&channel,71,token,1,GetTickCount()))return 0;
 if(kind==2){if(!channel.encrypted||channel.pair.state!=CP_PV_CLAIMED)return 0;session_state[4]++;}
 if(kind==3){if(!session.committed)return 0;session_state[5]++;}
 if(kind==4){if(!cp_session_setup_recorded(&session))return 0;session_state[6]++;}
 if(kind>=10&&kind<=12){if(!network_audio.committed||!network_audio.recorded)return 0;session_state[7]++;}
 if(kind==20||kind==21){if(network_audio.active||network_audio.owned||!cp_session_setup_recorded(&session))return 0;session_state[8]++;}
 if(kind==22){if(network_audio.active||network_audio.owned||session.committed||session.timing.active||session.event.active||cp_session_setup_recorded(&session))return 0;session_state[9]++;}
 session_state[3]++;cp_crypto_wipe(control_input,sizeof control_input);cp_crypto_wipe(control_expected,sizeof control_expected);return 1;
}
static int session_start(void){H h;uint32_t i;CP_CHANNEL_CONFIG cc;CP_SESSION_SETUP_CONFIG sc={{1,2,1,45400,&network_lease,screen_body,screen_plain,sizeof screen_body},{2,3,1,45405,&network_lease},1,45401,session_ntp,0};CP_AUDIO_SESSION_CONFIG ac={2,3,45403,45404,0,plain,sizeof plain};
 h=CreateFileW(L("\\DiskB\\audio-session-phone.bin"),0x80000000u,1,0,3,0,0);if(h==(H)0xffffffffu||!read_exact(h,phone_public,32))return 0;CloseHandle(h);
 for(i=0;i<12;i++)identity.id[i]=(uint8_t)"AZERA-CIPHER"[i];identity.id_bytes=12;for(i=0;i<32;i++)identity.seed[i]=(uint8_t)(i+1);cc=(CP_CHANNEL_CONFIG){&profile,&identity,pair_random,pair_lookup,0};network_lease=1;
 if(cp_channel_begin(&channel,71,&cc)||cp_audio_session_bind(&audio_session,&session,&channel,71,&sc,&ac))return 0;
 control_file=CreateFileW(L("\\DiskB\\audio-session-control.bin"),0x80000000u,1,0,3,0,0);reply_log=CreateFileW(L("\\DiskB\\audio-session-replies.bin"),0x40000000u,0,0,2,0x80,0);if(control_file==(H)0xffffffffu||reply_log==(H)0xffffffffu)return 0;
 for(i=1;i<=4;i++)if(!session_exchange(i))return 0;return 1;
}
static int network_begin(uint32_t epoch,uint32_t rate,uint32_t channels){return !session_exchange(9+epoch)||audio_session.offer.rate!=rate||audio_session.offer.channels!=channels;}
static int session_finish(void){uint32_t i;session_state[13]=session.screen.ids.used;cp_channel_stop(&channel);session_state[12]=!channel.active&&!audio_session.bound&&!audio_session.closing;
 for(i=0;i<32;i++)if(stream.read_key[i]||stream.write_key[i])return 0;
 if(!session_state[12]||session_state[13]!=3||cp_ip6_udp_open(1,45401)||cp_ip6_udp_open(2,45403)||cp_ip6_udp_open(3,45404)||cp_ip6_udp_open(0,5353)!=CP_IP6_INVALID)return 0;
 for(i=1;i<4;i++)if(cp_ip6_udp_close(i))return 0;session_state[14]=1;return 1;
}
static void save_session(int pass){H h;uint32_t n;session_state[2]=pass;session_state[16]=stage;
 if(reply_log&&reply_log!=(H)0xffffffffu){FlushFileBuffers(reply_log);CloseHandle(reply_log);reply_log=0;}if(control_file&&control_file!=(H)0xffffffffu){CloseHandle(control_file);control_file=0;}
 h=CreateFileW(L("\\DiskB\\audio-session-state.bin"),0x40000000u,0,0,2,0x80,0);if(h!=(H)0xffffffffu){WriteFile(h,session_state,sizeof session_state,&n,0);FlushFileBuffers(h);CloseHandle(h);}
}
void CollectorEntry(void){H file=0;uint32_t i,j,r=0,n,t,at;const uint8_t*p;uint32_t rates[3]={22050,44100,48000},channels[3]={1,2,2};const W*paths[3]={L("\\DiskB\\audio-packets-0.bin"),L("\\DiskB\\audio-packets-1.bin"),L("\\DiskB\\audio-packets-2.bin")};
 if(GetFileAttributesW(L("\\DiskB\\AUDIO-PRIVATE-ONLY.marker"))==0xffffffffu){ExitThread(8);return;}
 owner=CreateMutexW(0,0,L("GMarketReplacement-v1-audio"));if(!owner||WaitForSingleObject(owner,0)!=0)goto failed;
 voice=CreateMutexW(0,0,L("Voice_Handler"));if(!voice||GetLastError()==183||!gm_factory_owners_absent())goto failed;
 info[3]=waveOutGetNumDevs();if(info[3]<2)goto failed;{uint8_t caps[168]={0};H capfile;uint32_t got;waveOutGetDevCaps(0,caps,84);waveOutGetDevCaps(1,caps+84,84);capfile=CreateFileW(L("\\DiskB\\audio-device-caps.bin"),0x40000000u,0,0,2,0x80,0);if(capfile!=(H)0xffffffffu){WriteFile(capfile,caps,sizeof caps,&got,0);FlushFileBuffers(capfile);CloseHandle(capfile);}}
 if(cp_audio_play_begin(&playback,&cp_audio_ce_wave_api,&lease,1,1,44100,2,GetTickCount())!=CP_AUDIO_INVALID)goto failed;
 stage=30;if(!network_start()||!session_start())goto failed;
 for(round=0;round<3;round++){
  stage=10;lease=round+1;if(network_begin(round+1,rates[round],channels[round])||cp_audio_play_begin(&playback,&cp_audio_ce_wave_api,&lease,round+1,1,rates[round],channels[round],GetTickCount()))goto failed;
  stage=17;at=GetTickCount();do{r=cp_audio_play_poll(&playback,GetTickCount());if(!r)break;if(r!=CP_AUDIO_WAIT||GetTickCount()-at>=2000)goto failed;Sleep(2);}while(1);
  file=CreateFileW(paths[round],0x80000000u,1,0,3,0,0);if(file==(H)0xffffffffu)goto failed;
  n=round?1408:640;
  for(i=0;i<12;i++){
   stage=11;if(!read_exact(file,wire,n+98)||cp_ip6_input(wire,n+98)||cp_audio_session_step(&audio_session,GetTickCount())||cp_audio_ip6_output(&network_audio,71,&p,&j,&t,GetTickCount())||j!=n||cp_audio_pcm16(pcm,p,j))goto failed;
   stage=12;for(j=0;j<n/2;j++){uint16_t expected=(uint16_t)((int)((j+i*7)%129)-64);if(pcm[j*2]!=(uint8_t)expected||pcm[j*2+1]!=(uint8_t)(expected>>8))goto failed;}info[4]++;
   stage=13;at=GetTickCount();do{if(!poll())goto failed;r=cp_audio_play_submit(&playback,round+1,pcm,n,GetTickCount());if(r==0)break;if(r!=CP_AUDIO_WAIT||GetTickCount()-at>=250||cp_audio_tick(&stream,GetTickCount()))goto failed;Sleep(2);}while(1);info[5]++;
   stage=14;if(cp_audio_ip6_consume(&network_audio,71,t,GetTickCount()))goto failed;cp_crypto_wipe(pcm,sizeof pcm);cp_crypto_wipe(wire,sizeof wire);
  }
  CloseHandle(file);file=0;if(round<2){stage=15;if(!drain())goto failed;info[7]++;}else{uint32_t pending=0;for(i=0;i<4;i++)pending+=playback.buffers[i].phase!=0;if(!pending)goto failed;lease++;if(cp_audio_play_submit(&playback,round+1,pcm,n,GetTickCount())!=CP_AUDIO_STALE)goto failed;info[8]=pending;}
  stage=16;if(!close_play())goto failed;if(!session_exchange(20+round))goto failed;info[9]++;
 }
 if(!session_finish())goto failed;cp_ip6_stop();info[15]=gm_factory_owners_absent();if(!info[15])goto failed;finish(1);ReleaseMutex(owner);CloseHandle(owner);CloseHandle(voice);ExitThread(0);return;
failed:
 info[16]=stage;info[17]=stream.ready;info[18]=stream.at;info[19]=GetTickCount();info[20]=playback.closing;info[21]=playback.error;info[22]=playback.driver_error;{uint32_t at=GetTickCount(),done=0,pos[3]={4,0,0};do{done=0;for(i=0;i<4;i++)done+=playback.buffers[i].phase==3&&playback.buffers[i].done;if(done)break;Sleep(10);}while(playback.wave&&GetTickCount()-at<1000);info[24]=done;info[25]=GetTickCount()-at;if(playback.wave)info[26]=waveOutGetPosition(playback.wave,pos,sizeof pos);info[27]=pos[0];info[28]=pos[1];info[30]=r;info[31]=playback.buffers[0].header.flags;}
 if(file&&file!=(H)0xffffffffu)CloseHandle(file);close_play();cp_channel_stop(&channel);cp_audio_session_stop(&audio_session);cp_ip6_stop();finish(0);
 while(playback.active)Sleep(100);if(owner){ReleaseMutex(owner);CloseHandle(owner);}if(voice)CloseHandle(voice);ExitThread(8);
}
