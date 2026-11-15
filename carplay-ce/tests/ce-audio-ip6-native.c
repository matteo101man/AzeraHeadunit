/* Private original-ROM Ethernet -> lwIP -> audio owner -> waveOut probe.
 * Synthetic fresh per-format keys, explicit commit/RECORD and output lease.
 * No authenticated RTSP session or physical transport; never deploy. */
#include "audio-stream.c"
#include "audio-ip6.c"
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
static CP_AUDIO_IP6 network_audio;
#define stream network_audio.stream
static CP_AUDIO_PLAYBACK playback;static uint32_t network_lease;
static uint8_t keys[192],plain[1416],wire[1514],pcm[1408];static uint32_t lease,info[32]={0x41505a41,1},round,stage;
static H owner,voice;
static int read_exact(H h,void*p,uint32_t n){uint32_t got=0;return ReadFile(h,p,n,&got,0)&&got==n;}
static int poll(void){uint32_t i,r;for(i=0;i<4;i++)if(playback.buffers[i].phase==3&&playback.buffers[i].done&&(playback.buffers[i].header.flags&1))info[6]++;r=cp_audio_play_poll(&playback,GetTickCount());return r==0;}
static int drain(void){uint32_t at=GetTickCount(),i,pending;do{if(!poll())return 0;pending=0;for(i=0;i<4;i++)pending|=playback.buffers[i].phase;if(!pending)return 1;Sleep(2);}while(GetTickCount()-at<2000);return 0;}
static int close_play(void){uint32_t at=GetTickCount(),r;do{r=cp_audio_play_close(&playback);if(!r)return 1;if(r!=CP_AUDIO_WAIT)return 0;Sleep(10);}while(GetTickCount()-at<2000);return 0;}
static void finish(int pass){H h;uint32_t n;W text[90];const W*msg=pass?L("PASS native CarPlay PCM playback"):L("FAIL native CarPlay PCM playback");
 info[2]=pass;info[10]=playback.active;info[11]=playback.wave;info[12]=playback.error;info[13]=playback.driver_error;info[14]=round;
 h=CreateFileW(L("\\DiskB\\audio-playback-state.bin"),0x40000000u,0,0,2,0x80,0);if(h!=(H)0xffffffffu){WriteFile(h,info,sizeof info,&n,0);FlushFileBuffers(h);CloseHandle(h);}
 text[0]=0xfeff;for(n=0;msg[n];n++)text[n+1]=msg[n];n++;h=CreateFileW(L("\\DiskB\\audio-playback-result.txt"),0x40000000u,0,0,2,0x80,0);if(h!=(H)0xffffffffu){WriteFile(h,text,n*2,&n,0);FlushFileBuffers(h);CloseHandle(h);}
}
static uint32_t network_random(void){return GetTickCount()^0x3e625bc1u;}
static int network_start(void){uint8_t mac[6]={2,0xa0,0xb0,0xc0,0xd0,0xe0},address[16];uint32_t preferred=0,at=GetTickCount();
 if(cp_ip6_start(mac,at,network_random))return 0;
 do{cp_ip6_tick(GetTickCount());if(cp_ip6_address(address,&preferred))return 0;if(preferred)break;Sleep(5);}while(GetTickCount()-at<4000);
 return preferred&&!cp_ip6_udp_open(0,5353)&&!cp_ip6_udp_open(1,45401);
}
static int network_begin(uint32_t epoch,uint32_t rate,uint32_t channels){CP_AUDIO_IP6_CONFIG cfg={2,3,45403,45404,0,0,100,rate,channels,epoch==1?320:352,&network_lease,0,{0xfe,0x80,0,0,0,0,0,0,0,0,0,0,0,0,0,1}};uint32_t now=GetTickCount();
 network_lease=epoch;return cp_audio_ip6_begin(&network_audio,epoch,&cfg,keys+(epoch-1)*64,plain,sizeof plain,now)||cp_audio_ip6_commit(&network_audio,epoch,now)||cp_audio_ip6_record(&network_audio,epoch,now);
}
void CollectorEntry(void){H file=0;uint32_t i,j,r=0,n,t,at;const uint8_t*p;uint32_t rates[3]={22050,44100,48000},channels[3]={1,2,2};const W*paths[3]={L("\\DiskB\\audio-packets-0.bin"),L("\\DiskB\\audio-packets-1.bin"),L("\\DiskB\\audio-packets-2.bin")};
 if(GetFileAttributesW(L("\\DiskB\\AUDIO-PRIVATE-ONLY.marker"))==0xffffffffu){ExitThread(8);return;}
 owner=CreateMutexW(0,0,L("GMarketReplacement-v1-audio"));if(!owner||WaitForSingleObject(owner,0)!=0)goto failed;
 voice=CreateMutexW(0,0,L("Voice_Handler"));if(!voice||GetLastError()==183||!gm_factory_owners_absent())goto failed;
 info[3]=waveOutGetNumDevs();if(info[3]<2)goto failed;{uint8_t caps[168]={0};H capfile;uint32_t got;waveOutGetDevCaps(0,caps,84);waveOutGetDevCaps(1,caps+84,84);capfile=CreateFileW(L("\\DiskB\\audio-device-caps.bin"),0x40000000u,0,0,2,0x80,0);if(capfile!=(H)0xffffffffu){WriteFile(capfile,caps,sizeof caps,&got,0);FlushFileBuffers(capfile);CloseHandle(capfile);}}
 if(cp_audio_play_begin(&playback,&cp_audio_ce_wave_api,&lease,1,1,44100,2,GetTickCount())!=CP_AUDIO_INVALID)goto failed;
 file=CreateFileW(L("\\DiskB\\audio-keys.bin"),0x80000000u,1,0,3,0,0);if(file==(H)0xffffffffu||!read_exact(file,keys,sizeof keys))goto failed;CloseHandle(file);file=0;
 if(!network_start())goto failed;
 for(round=0;round<3;round++){
  stage=10;lease=round+1;if(network_begin(round+1,rates[round],channels[round])||cp_audio_play_begin(&playback,&cp_audio_ce_wave_api,&lease,round+1,1,rates[round],channels[round],GetTickCount()))goto failed;
  stage=17;at=GetTickCount();do{r=cp_audio_play_poll(&playback,GetTickCount());if(!r)break;if(r!=CP_AUDIO_WAIT||GetTickCount()-at>=2000)goto failed;Sleep(2);}while(1);
  file=CreateFileW(paths[round],0x80000000u,1,0,3,0,0);if(file==(H)0xffffffffu)goto failed;
  n=round?1408:640;
  for(i=0;i<12;i++){
   stage=11;if(!read_exact(file,wire,n+98)||cp_ip6_input(wire,n+98)||cp_audio_ip6_step(&network_audio,GetTickCount())||cp_audio_ip6_output(&network_audio,round+1,&p,&j,&t,GetTickCount())||j!=n||cp_audio_pcm16(pcm,p,j))goto failed;
   stage=12;for(j=0;j<n/2;j++){uint16_t expected=(uint16_t)((int)((j+i*7)%129)-64);if(pcm[j*2]!=(uint8_t)expected||pcm[j*2+1]!=(uint8_t)(expected>>8))goto failed;}info[4]++;
   stage=13;at=GetTickCount();do{if(!poll())goto failed;r=cp_audio_play_submit(&playback,round+1,pcm,n,GetTickCount());if(r==0)break;if(r!=CP_AUDIO_WAIT||GetTickCount()-at>=250||cp_audio_tick(&stream,GetTickCount()))goto failed;Sleep(2);}while(1);info[5]++;
   stage=14;if(cp_audio_ip6_consume(&network_audio,round+1,t,GetTickCount()))goto failed;cp_crypto_wipe(pcm,sizeof pcm);cp_crypto_wipe(wire,sizeof wire);
  }
  CloseHandle(file);file=0;if(round<2){stage=15;if(!drain())goto failed;info[7]++;}else{uint32_t pending=0;for(i=0;i<4;i++)pending+=playback.buffers[i].phase!=0;if(!pending)goto failed;lease++;if(cp_audio_play_submit(&playback,round+1,pcm,n,GetTickCount())!=CP_AUDIO_STALE)goto failed;info[8]=pending;}
  stage=16;if(!close_play())goto failed;cp_audio_ip6_stop(&network_audio);info[9]++;
 }
 cp_ip6_stop();cp_crypto_wipe(keys,sizeof keys);info[15]=gm_factory_owners_absent();if(!info[15])goto failed;finish(1);ReleaseMutex(owner);CloseHandle(owner);CloseHandle(voice);ExitThread(0);return;
failed:
 info[16]=stage;info[17]=stream.ready;info[18]=stream.at;info[19]=GetTickCount();info[20]=playback.closing;info[21]=playback.error;info[22]=playback.driver_error;{uint32_t at=GetTickCount(),done=0,pos[3]={4,0,0};do{done=0;for(i=0;i<4;i++)done+=playback.buffers[i].phase==3&&playback.buffers[i].done;if(done)break;Sleep(10);}while(playback.wave&&GetTickCount()-at<1000);info[24]=done;info[25]=GetTickCount()-at;if(playback.wave)info[26]=waveOutGetPosition(playback.wave,pos,sizeof pos);info[27]=pos[0];info[28]=pos[1];info[30]=r;info[31]=playback.buffers[0].header.flags;}
 if(file&&file!=(H)0xffffffffu)CloseHandle(file);close_play();cp_audio_ip6_stop(&network_audio);cp_ip6_stop();cp_crypto_wipe(keys,sizeof keys);finish(0);
 while(playback.active)Sleep(100);if(owner){ReleaseMutex(owner);CloseHandle(owner);}if(voice)CloseHandle(voice);ExitThread(8);
}
