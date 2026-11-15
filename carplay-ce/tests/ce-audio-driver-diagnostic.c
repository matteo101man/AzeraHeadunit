/* Private measurement only. No production playback deadline is changed. */
#include "audio-playback.h"
typedef void*H;typedef uint16_t W;typedef uint32_t GM_U32;
#include "../../usb-sky-menu/source-replacement/runtime/owners.c"
#define L(s) ((const W*)L##s)
extern uint32_t GetTickCount(void);extern void Sleep(uint32_t);extern void ExitThread(uint32_t);extern uint32_t GetFileAttributesW(const W*);
extern H CreateMutexW(void*,int,const W*);extern uint32_t WaitForSingleObject(H,uint32_t);extern int ReleaseMutex(H);
extern uint32_t GetLastError(void);extern int CloseHandle(H);
extern H CreateFileW(const W*,uint32_t,uint32_t,void*,uint32_t,uint32_t,H);extern int WriteFile(H,const void*,uint32_t,uint32_t*,void*);extern int FlushFileBuffers(H);
extern uint32_t waveOutOpen(uint32_t*,uint32_t,const CP_AUDIO_WAVE_FORMAT*,uint32_t,uint32_t,uint32_t);
extern uint32_t waveOutPrepareHeader(uint32_t,CP_AUDIO_WAVE_HEADER*,uint32_t);extern uint32_t waveOutWrite(uint32_t,CP_AUDIO_WAVE_HEADER*,uint32_t);
extern uint32_t waveOutUnprepareHeader(uint32_t,CP_AUDIO_WAVE_HEADER*,uint32_t);extern uint32_t waveOutReset(uint32_t);extern uint32_t waveOutClose(uint32_t);extern uint32_t waveOutGetPosition(uint32_t,void*,uint32_t);
static CP_AUDIO_WAVE_HEADER headers[4];static uint8_t samples[4][8192];static uint32_t rows[12][16],state[32]={0x41445a41,1},wave;static volatile uint32_t callbacks;
static void callback(uint32_t h,uint32_t msg,void*c,uint32_t p,uint32_t unused){uint32_t i;(void)c;(void)unused;if(h!=wave||msg!=0x3bd)return;for(i=0;i<4;i++)if(p==(uint32_t)&headers[i]&&(headers[i].flags&1))callbacks++;}
static int write(const W*path,const void*p,uint32_t n){H h=CreateFileW(path,0x40000000u,0,0,2,0x80,0);uint32_t done=0;int ok;if(h==(H)0xffffffffu)return 0;ok=WriteFile(h,p,n,&done,0)&&done==n&&FlushFileBuffers(h);CloseHandle(h);return ok;}
void CollectorEntry(void){uint32_t rates[3]={16000,44100,48000},channels[3]={1,2,2},sizes[4]={640,1408,4096,8192};uint32_t i,j,k,index=0,start,position[3],done,pass=0;H owner=0,voice=0;const W*result;
 if(GetFileAttributesW(L("\\DiskB\\AUDIO-PRIVATE-ONLY.marker"))==0xffffffffu){ExitThread(8);return;}
 owner=CreateMutexW(0,0,L("GMarketReplacement-v1-audio"));if(!owner||WaitForSingleObject(owner,0)!=0)goto finish;
 voice=CreateMutexW(0,0,L("Voice_Handler"));if(!voice||GetLastError()==183||!gm_factory_owners_absent())goto finish;
 for(i=0;i<3;i++)for(j=0;j<4;j++,index++){
  CP_AUDIO_WAVE_FORMAT f={1,(uint16_t)channels[i],rates[i],rates[i]*channels[i]*2,(uint16_t)(channels[i]*2),16,0};uint32_t*r=rows[index];
  r[0]=rates[i];r[1]=channels[i];r[2]=sizes[j];wave=0;callbacks=0;
  r[3]=waveOutOpen(&wave,1,&f,(uint32_t)callback,0,0x30000);if(r[3]||!wave)goto finish;
  for(k=0;k<4;k++){headers[k]=(CP_AUDIO_WAVE_HEADER){samples[k],sizes[j],0,0,0,0,0,0};r[4]=waveOutPrepareHeader(wave,&headers[k],sizeof headers[k]);if(r[4])goto finish;r[5]=waveOutWrite(wave,&headers[k],sizeof headers[k]);if(r[5])goto finish;}
  start=GetTickCount();do{done=0;for(k=0;k<4;k++)done+=(headers[k].flags&1)!=0;if(done==4)break;Sleep(10);}while(GetTickCount()-start<1000);
  r[6]=done;r[10]=GetTickCount()-start;position[0]=4;position[1]=position[2]=0;r[7]=waveOutGetPosition(wave,position,sizeof position);r[8]=position[0];r[9]=position[1];r[14]=headers[0].flags;r[15]=callbacks;
  r[11]=waveOutReset(wave);if(r[11])goto finish;for(k=0;k<4;k++){r[12]=waveOutUnprepareHeader(wave,&headers[k],sizeof headers[k]);if(r[12])goto finish;}r[13]=waveOutClose(wave);if(r[13])goto finish;wave=0;state[3]++;
 }
 pass=state[3]==12;
finish:
 if(wave){waveOutReset(wave);for(k=0;k<4;k++)waveOutUnprepareHeader(wave,&headers[k],sizeof headers[k]);if(!waveOutClose(wave))wave=0;}
 state[2]=pass;state[4]=wave;state[5]=index;write(L("\\DiskB\\audio-driver-rows.bin"),rows,sizeof rows);write(L("\\DiskB\\audio-playback-state.bin"),state,sizeof state);
 result=pass?L("\xfeff" "PASS native CarPlay audio driver diagnostic"):L("\xfeff" "FAIL native CarPlay audio driver diagnostic");for(i=0;result[i];i++){}write(L("\\DiskB\\audio-playback-result.txt"),result,i*2);
 if(owner){ReleaseMutex(owner);CloseHandle(owner);}if(voice)CloseHandle(voice);while(wave)Sleep(100);ExitThread(pass?0:8);
}
