/* Private nonblocking receiver/TCP-gate -> paired session -> real UDP -> native waveOut.
 * TCP queues/phone peer are fixtures; original CE driver callbacks are real. */
#include "audio-stream.c"
#include "audio-ip6.c"
#include "audio-receiver.h"
#include "media-resources.h"
#include "audio-resource-gate.h"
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
static CP_AUDIO_RECEIVER receiver;static CP_AUDIO_SESSION audio_session;static CP_SESSION_SETUP session;static CP_CHANNEL_IP6 connection;
#define channel connection.protocol
#define network_audio audio_session.audio
#define stream network_audio.stream
#define playback receiver.playback
static uint32_t network_lease;static CP_MEDIA_RESOURCES resources;static CP_AUDIO_RESOURCE_GATE resource_gate;static CP_EVENT_SERVICE event_service;static CP_BP_VIEW resource_parser;
static int resource_update(void);static int resource_start(void);static int resource_exchange(uint32_t kind);
static uint8_t plain[1416],wire[1514],pcm[1408];static uint32_t lease,info[32]={0x41505a41,1},round,stage;
static H owner,voice,control_file,reply_log,resource_file,resource_log;static uint32_t session_state[32]={0x53415a41,1};
static void save_session(int pass);
static int read_exact(H h,void*p,uint32_t n){uint32_t got=0;return ReadFile(h,p,n,&got,0)&&got==n;}
static int poll(void){uint32_t r;if(!resource_update())return 0;r=cp_audio_receiver_step(&receiver,GetTickCount());return r==0||r==1;}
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
static uint32_t control_in_at,control_in_bytes,control_out_bytes,control_budget;static uint8_t control_actual[4096];static uint8_t control_input[4096];static uint8_t resource_input[2048],resource_expected[512],resource_actual[512];static uint32_t resource_in_at,resource_in_bytes,resource_out_bytes;
uint32_t cp_ip6_tcp_read(uint32_t slot,uint8_t*p,uint32_t cap,uint32_t*n){uint32_t i;*n=0;if(slot==3){*n=resource_in_bytes-resource_in_at;if(*n>cap)*n=cap;for(i=0;i<*n;i++)p[i]=resource_input[resource_in_at++];return *n?0:1;}if(slot!=1||control_in_at==control_in_bytes)return 1;*n=control_in_bytes-control_in_at;if(*n>cap)*n=cap;for(i=0;i<*n;i++)p[i]=control_input[control_in_at++];return 0;}
uint32_t cp_ip6_tcp_write(uint32_t slot,const uint8_t*p,uint32_t n,uint32_t*used){uint32_t i,written;*used=0;if(slot==3){if(n>sizeof resource_actual-resource_out_bytes||!WriteFile(resource_log,p,n,&written,0)||written!=n)return 4;for(i=0;i<n;i++)resource_actual[resource_out_bytes++]=p[i];*used=n;return 0;}if(slot!=1)return 1;if(n>control_budget)n=control_budget;if(!n)return 1;if(n>sizeof control_actual-control_out_bytes)return 4;if(!WriteFile(reply_log,p,n,&written,0)||written!=n)return 4;for(i=0;i<n;i++)control_actual[control_out_bytes++]=p[i];control_budget-=n;*used=n;return 0;}
uint32_t cp_ip6_tcp_close(uint32_t slot){tcp_states[slot]=0;return 0;}
static CP_PAIR_IDENTITY identity;static uint8_t phone_public[32],screen_body[4096],screen_plain[4096],control_expected[4096];
static CP_RECEIVER_INFO profile={"Azera Headunit","AzeraCE","Community","AZERA-LAB-ONLY","0.1-lab",0,0};
static uint32_t pair_random(void*u,uint8_t*out,uint32_t n){uint32_t i;(void)u;for(i=0;i<n;i++)out[i]=(uint8_t)(i+71);return 0;}
static uint32_t pair_lookup(void*u,const uint8_t*id,uint32_t n,uint8_t*out){uint32_t i;(void)u;if(n!=5)return 1;for(i=0;i<5;i++)if(id[i]!=(uint8_t)"phone"[i])return 1;for(i=0;i<32;i++)out[i]=phone_public[i];return 0;}
static uint64_t session_ntp(void*u,uint32_t now){(void)u;return (UINT64_C(3890000000)<<32)+(((uint64_t)now<<32)/1000u);}
static int session_gate(uint32_t kind){if(kind==2)return !channel.encrypted;if(kind==3)return !session.committed;if(kind==4)return !cp_session_setup_recorded(&session);if(kind>=10&&kind<=12)return network_audio.active&&!network_audio.committed&&!network_audio.recorded;return 1;}
static CP_AUDIO_WAVE_API observed_wave;
static void observed_callback(uint32_t wave,uint32_t message,void*owner,uint32_t header,uint32_t unused){if(message==0x3bd&&!playback.warming&&!playback.closing)info[6]++;cp_audio_play_callback(wave,message,owner,header,unused);}
static uint32_t observed_open(uint32_t*h,uint32_t d,const CP_AUDIO_WAVE_FORMAT*f,void*cb,void*owner){if(cb!=(void*)cp_audio_play_callback)return 13;return cp_audio_ce_wave_api.open(h,d,f,(void*)observed_callback,owner);}
static int session_exchange(uint32_t expected_kind){uint32_t header[3],kind,i,r,at,held=0;
 if(!read_exact(control_file,header,sizeof header))return 0;kind=header[0];session_state[15]=kind;
 if(kind!=expected_kind||!header[1]||header[1]>sizeof control_input||!header[2]||header[2]>sizeof control_expected||!read_exact(control_file,control_input,header[1])||!read_exact(control_file,control_expected,header[2]))return 0;
 control_in_at=0;control_in_bytes=header[1];control_out_bytes=0;control_budget=(kind>=10&&kind<=12)?header[2]:0;at=GetTickCount();
 do{
  if(!resource_update())return 0;r=cp_audio_receiver_step(&receiver,GetTickCount());if(r!=0&&r!=1)return 0;
  if(kind>=10&&kind<=12&&channel.response.bytes&&cp_audio_receiver_output_ready(&receiver))break;
  r=cp_channel_ip6_step_gated(&connection,GetTickCount(),cp_audio_receiver_output_ready,&receiver);if(r!=0&&r!=1)return 0;
  if(kind>=10&&kind<=12&&receiver.pending_token&&playback.warming){if(control_out_bytes||cp_audio_receiver_output_ready(&receiver))return 0;held=1;}
  if(channel.response.bytes&&cp_audio_receiver_output_ready(&receiver))break;
  if(GetTickCount()-at>=2000)return 0;Sleep(2);
 }while(1);
 if(kind>=10&&kind<=12){if(!held||playback.warming)return 0;session_state[18]++;}
 if(!session_gate(kind))return 0;control_budget=header[2]-1;
 r=cp_channel_ip6_step_gated(&connection,GetTickCount(),cp_audio_receiver_output_ready,&receiver);if(r!=0&&r!=1)return 0;
 if(control_out_bytes!=header[2]-1||!session_gate(kind))return 0;
 for(i=0;i<control_out_bytes;i++)if(control_actual[i]!=control_expected[i])return 0;
 if(kind==2||kind==3||kind==4||(kind>=10&&kind<=12))session_state[10]++;
 control_budget=1;r=cp_channel_ip6_step_gated(&connection,GetTickCount(),cp_audio_receiver_output_ready,&receiver);if(r!=0&&r!=1)return 0;
 if(control_out_bytes!=header[2])return 0;for(i=0;i<control_out_bytes;i++)if(control_actual[i]!=control_expected[i])return 0;
 if(kind==2){if(!channel.encrypted||channel.pair.state!=CP_PV_CLAIMED)return 0;session_state[4]++;}
 if(kind==3){if(!session.committed)return 0;session_state[5]++;}
 if(kind==4){if(!cp_session_setup_recorded(&session))return 0;session_state[6]++;}
 if(kind>=10&&kind<=12){if(!network_audio.committed||!network_audio.recorded||playback.warming)return 0;session_state[7]++;}
 if(kind==20||kind==21){if(network_audio.active||network_audio.owned||playback.active||!cp_session_setup_recorded(&session))return 0;session_state[8]++;}
 if(kind==22){if(network_audio.active||network_audio.owned||playback.active||session.committed||session.timing.active||session.event.active||cp_session_setup_recorded(&session))return 0;session_state[9]++;}
 session_state[3]++;cp_crypto_wipe(control_input,sizeof control_input);cp_crypto_wipe(control_expected,sizeof control_expected);cp_crypto_wipe(control_actual,sizeof control_actual);return 1;
}
static uint32_t resource_request(void*u,uint32_t epoch,const uint8_t*p,const CP_EVENT_MESSAGE_VIEW*v){(void)u;if(epoch!=71)return 470;return cp_media_resources_request(&resources,&resource_parser,p,v);}
static int resource_update(void){uint32_t r;
 if(event_service.active){if(!session.event.active){cp_event_service_stop(&event_service);cp_audio_resource_gate_stop(&resource_gate);cp_media_resources_stop(&resources);return 1;}r=cp_event_service_step(&event_service,GetTickCount());if(r!=0&&r!=1){cp_audio_resource_gate_stop(&resource_gate);cp_media_resources_stop(&resources);return 0;}}
 if(resource_gate.active){r=cp_audio_resource_gate_step(&resource_gate);if(r!=0&&r!=1)return 0;}return 1;
}
static int resource_exchange(uint32_t kind){uint32_t h[3],i,at,r;
 if(!read_exact(resource_file,h,sizeof h)||h[0]!=kind||!h[1]||h[1]>sizeof resource_input||!h[2]||h[2]>sizeof resource_expected||!read_exact(resource_file,resource_input,h[1])||!read_exact(resource_file,resource_expected,h[2]))return 0;
 resource_in_at=0;resource_in_bytes=h[1];resource_out_bytes=0;at=GetTickCount();
 do{if(!resource_update())return 0;r=cp_audio_receiver_step(&receiver,GetTickCount());if(r!=0&&r!=1)return 0;if(resource_out_bytes==h[2])break;if(GetTickCount()-at>=2000)return 0;Sleep(2);}while(1);
 for(i=0;i<h[2];i++)if(resource_actual[i]!=resource_expected[i])return 0;cp_crypto_wipe(resource_input,sizeof resource_input);cp_crypto_wipe(resource_expected,sizeof resource_expected);cp_crypto_wipe(resource_actual,sizeof resource_actual);return 1;
}
static int resource_start(void){uint32_t at=GetTickCount(),r;CP_EVENT_SERVICE_CONFIG cfg={resource_request,0,0};tcp_states[3]=CP_TCP_CONNECTED;
 do{r=cp_audio_receiver_step(&receiver,GetTickCount());if(r!=0&&r!=1)return 0;if(session.event.started)break;if(GetTickCount()-at>=2000)return 0;Sleep(2);}while(1);
 if(cp_event_service_begin(&event_service,&session.event,&cfg)||cp_media_resources_begin(&resources,&event_service)||cp_audio_resource_gate_begin(&resource_gate,&resources.audio,&lease))return 0;
 resource_file=CreateFileW(L("\\DiskB\\audio-resource-events.bin"),0x80000000u,1,0,3,0,0);resource_log=CreateFileW(L("\\DiskB\\audio-resource-replies.bin"),0x40000000u,0,0,2,0x80,0);if(resource_file==(H)0xffffffffu||resource_log==(H)0xffffffffu||!resource_exchange(1))return 0;
 if(!cp_audio_resource_allowed(&resources.audio)||!cp_screen_resource_allowed(&resources.screen)||resource_gate.output_lease||playback.active)return 0;session_state[21]=1;lease=1;if(cp_audio_resource_gate_step(&resource_gate)||!resource_gate.output_lease)return 0;session_state[22]=1;return 1;
}
static int session_start(void){H h;uint32_t i;CP_CHANNEL_CONFIG cc;CP_SESSION_SETUP_CONFIG sc={{1,2,1,45400,&network_lease,screen_body,screen_plain,sizeof screen_body},{2,3,1,45405,&network_lease},1,45401,session_ntp,0};CP_AUDIO_SESSION_CONFIG ac={2,3,45403,45404,0,plain,sizeof plain};CP_AUDIO_RECEIVER_CONFIG rc={&observed_wave,&resource_gate.output_lease,1};observed_wave=cp_audio_ce_wave_api;observed_wave.open=observed_open;
 h=CreateFileW(L("\\DiskB\\audio-session-phone.bin"),0x80000000u,1,0,3,0,0);if(h==(H)0xffffffffu||!read_exact(h,phone_public,32))return 0;CloseHandle(h);
 for(i=0;i<12;i++)identity.id[i]=(uint8_t)"AZERA-CIPHER"[i];identity.id_bytes=12;for(i=0;i<32;i++)identity.seed[i]=(uint8_t)(i+1);cc=(CP_CHANNEL_CONFIG){&profile,&identity,pair_random,pair_lookup,0};network_lease=1;
 lease=0;if(cp_channel_ip6_begin(&connection,71,1,&network_lease,&cc)||cp_audio_receiver_bind(&receiver,&audio_session,&session,&channel,71,&sc,&ac,&rc))return 0;
 control_file=CreateFileW(L("\\DiskB\\audio-session-control.bin"),0x80000000u,1,0,3,0,0);reply_log=CreateFileW(L("\\DiskB\\audio-session-replies.bin"),0x40000000u,0,0,2,0x80,0);if(control_file==(H)0xffffffffu||reply_log==(H)0xffffffffu)return 0;
 for(i=1;i<=4;i++)if(!session_exchange(i))return 0;return resource_start();
}
static int network_begin(uint32_t epoch,uint32_t rate,uint32_t channels){return !session_exchange(9+epoch)||audio_session.offer.rate!=rate||audio_session.offer.channels!=channels;}
static int session_finish(void){uint32_t i;session_state[13]=session.screen.ids.used;session_state[19]=receiver.submitted;session_state[25]=resources.audio.accepted;session_state[26]=resources.screen.entity;session_state[27]=event_service.requests;session_state[28]=resource_gate.next_generation;cp_audio_resource_gate_stop(&resource_gate);cp_media_resources_stop(&resources);cp_event_service_stop(&event_service);session_state[29]=!resource_gate.output_lease;cp_channel_ip6_stop(&connection);session_state[12]=!channel.active&&!audio_session.bound&&!audio_session.closing;
 for(i=0;i<32;i++)if(stream.read_key[i]||stream.write_key[i])return 0;
 if(!session_state[12]||session_state[13]!=3||cp_ip6_udp_open(1,45401)||cp_ip6_udp_open(2,45403)||cp_ip6_udp_open(3,45404)||cp_ip6_udp_open(0,5353)!=CP_IP6_INVALID)return 0;
 for(i=1;i<4;i++)if(cp_ip6_udp_close(i))return 0;session_state[14]=1;return 1;
}
static void save_session(int pass){H h;uint32_t n;session_state[2]=pass;session_state[16]=stage;
 if(resource_log&&resource_log!=(H)0xffffffffu){FlushFileBuffers(resource_log);CloseHandle(resource_log);resource_log=0;}if(resource_file&&resource_file!=(H)0xffffffffu){CloseHandle(resource_file);resource_file=0;}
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
  stage=10;lease=round+1;if(network_begin(round+1,rates[round],channels[round]))goto failed;
  stage=17;if(!playback.active||playback.warming)goto failed;
  file=CreateFileW(paths[round],0x80000000u,1,0,3,0,0);if(file==(H)0xffffffffu)goto failed;
  n=round?1408:640;
  for(i=0;i<12;i++){
   uint32_t before=receiver.submitted,matched=0,k;
   stage=11;if(!read_exact(file,wire,n+98)||cp_ip6_input(wire,n+98))goto failed;
   stage=13;at=GetTickCount();do{if(!poll())goto failed;if(receiver.submitted==before+1)break;if(GetTickCount()-at>=250)goto failed;Sleep(2);}while(1);
   stage=12;for(k=0;k<4;k++){CP_AUDIO_PLAY_BUFFER*b=&playback.buffers[k];if(b->phase!=3||b->header.bytes!=n)continue;matched=1;for(j=0;j<n/2;j++){uint16_t expected=(uint16_t)((int)((j+i*7)%129)-64);if(b->data[j*2]!=(uint8_t)expected||b->data[j*2+1]!=(uint8_t)(expected>>8)){matched=0;break;}}if(matched)break;}if(!matched)goto failed;info[4]++;info[5]++;
   stage=14;cp_crypto_wipe(wire,sizeof wire);
  }
  CloseHandle(file);file=0;if(round<2){stage=15;if(!drain())goto failed;info[7]++;}else{uint32_t pending=0;for(i=0;i<4;i++)pending+=playback.buffers[i].phase!=0;if(!pending)goto failed;if(!resource_exchange(2)||resource_gate.output_lease||cp_audio_receiver_step(&receiver,GetTickCount())!=0||playback.active||network_audio.active||lease!=round+1)goto failed;session_state[20]=1;session_state[23]=1;session_state[24]=cp_screen_resource_allowed(&resources.screen)&&cp_session_setup_recorded(&session);if(!session_state[24])goto failed;info[8]=pending;}
  stage=16;if(!session_exchange(20+round))goto failed;info[9]++;
 }
 if(!session_finish())goto failed;cp_ip6_stop();info[15]=gm_factory_owners_absent();if(!info[15])goto failed;finish(1);ReleaseMutex(owner);CloseHandle(owner);CloseHandle(voice);ExitThread(0);return;
failed:
 info[16]=stage;info[17]=stream.ready;info[18]=stream.at;info[19]=GetTickCount();info[20]=playback.closing;info[21]=playback.error;info[22]=playback.driver_error;{uint32_t at=GetTickCount(),done=0,pos[3]={4,0,0};do{done=0;for(i=0;i<4;i++)done+=playback.buffers[i].phase==3&&playback.buffers[i].done;if(done)break;Sleep(10);}while(playback.wave&&GetTickCount()-at<1000);info[24]=done;info[25]=GetTickCount()-at;if(playback.wave)info[26]=waveOutGetPosition(playback.wave,pos,sizeof pos);info[27]=pos[0];info[28]=pos[1];info[30]=r;info[31]=playback.buffers[0].header.flags;}
 if(file&&file!=(H)0xffffffffu)CloseHandle(file);cp_audio_resource_gate_stop(&resource_gate);cp_media_resources_stop(&resources);cp_event_service_stop(&event_service);cp_channel_ip6_stop(&connection);cp_audio_receiver_stop(&receiver);cp_ip6_stop();finish(0);
 while(playback.active)Sleep(100);if(owner){ReleaseMutex(owner);CloseHandle(owner);}if(voice)CloseHandle(voice);ExitThread(8);
}
