/* Original-ROM wave probe. Never deploy to a headunit. */
#include "runtime/pcm-ce.c"
#include "runtime/owners.c"
typedef void* H;typedef unsigned short W;
#define L(s) ((const W*)L##s)
extern H CreateMutexW(void*,int,const W*);
extern int ReleaseMutex(H);
extern GM_U32 WaitForSingleObject(H,GM_U32);
extern GM_U32 GetLastError(void);
extern GM_U32 GetTickCount(void);
extern GM_U32 waveOutGetNumDevs(void);
extern GM_U32 waveOutGetPosition(GM_U32,void*,GM_U32);
extern void Sleep(GM_U32);
extern GM_U32 GetFileAttributesW(const W*);
extern H CreateFileW(const W*,GM_U32,GM_U32,void*,GM_U32,GM_U32,H);
extern int WriteFile(H,const void*,GM_U32,GM_U32*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern void ExitThread(GM_U32);
static GM_PCM_OUT stream;
static GM_U32 devices,rounds,completed,checks,stage;
static GM_U32 position[3],position_error,elapsed,queued_start;
static GM_U32 late_done,late_position[3],late_error,late_elapsed;
static void number(W*t,GM_U32*n,GM_U32 value){W digits[12];GM_U32 k=0;do{digits[k++]='0'+value%10;value/=10;}while(value);while(k)t[(*n)++]=digits[--k];}
static void finish(int pass){W t[350];const W*s=pass?L("PASS pcm native wave"):L("FAIL pcm native wave");GM_U32 n=0,written=0,i;H f;
 t[n++]=0xfeff;while(*s)t[n++]=*s++;t[n++]=' ';t[n++]='D';number(t,&n,devices);t[n++]=' ';t[n++]='R';number(t,&n,rounds);t[n++]=' ';t[n++]='C';number(t,&n,completed);t[n++]=' ';t[n++]='T';number(t,&n,checks);t[n++]=' ';t[n++]='S';number(t,&n,stage);t[n++]=' ';t[n++]='E';number(t,&n,stream.error);
 t[n++]=' ';t[n++]='F';for(i=0;i<8;i++){if(i)t[n++]=',';number(t,&n,stream.buffers[i].header.flags);}
 t[n++]=' ';t[n++]='B';for(i=0;i<8;i++){if(i)t[n++]=',';number(t,&n,stream.buffers[i].phase);}
 t[n++]=' ';t[n++]='N';for(i=0;i<8;i++){if(i)t[n++]=',';number(t,&n,stream.buffers[i].done);}
 t[n++]=' ';t[n++]='K';number(t,&n,stream.phase);t[n++]=' ';t[n++]='A';number(t,&n,stream.cause_error);
 t[n++]=' ';t[n++]='P';number(t,&n,position_error);t[n++]=',';number(t,&n,position[0]);t[n++]=',';number(t,&n,position[1]);t[n++]=' ';t[n++]='M';number(t,&n,elapsed);
 t[n++]=' ';t[n++]='Q';number(t,&n,late_done);t[n++]=' ';t[n++]='Z';number(t,&n,late_error);t[n++]=',';number(t,&n,late_position[0]);t[n++]=',';number(t,&n,late_position[1]);t[n++]=' ';t[n++]='H';number(t,&n,late_elapsed);
 f=CreateFileW(L("\\DiskB\\pcm-result.txt"),0x40000000u,0,0,2,0x80,0);
 if(f!=(H)0xffffffffu){WriteFile(f,t,n*2,&written,0);FlushFileBuffers(f);CloseHandle(f);}
}
void CollectorEntry(void){GM_SPEECH_USE grant={0};static GM_U8 samples[8320];GM_U32 i,j,start,before,result;H owner,voice;
 if(GetFileAttributesW(L("\\DiskB\\GM-PCM-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(8);return;}
 owner=CreateMutexW(0,0,L("GMarketReplacement-v1-audio"));
 if(!owner||WaitForSingleObject(owner,0)!=0){stage=1;finish(0);ExitThread(8);return;}
 voice=CreateMutexW(0,0,L("Voice_Handler"));
 if(!voice||GetLastError()==183||!gm_factory_owners_absent()){stage=2;finish(0);ExitThread(8);return;}
 devices=waveOutGetNumDevs();gm_pcm_init(&stream);
 if(gm_pcm_open(&stream,&gm_pcm_ce_api,&grant)!=GM_UNAVAILABLE){stage=3;finish(0);ExitThread(8);return;}checks++;
 grant.phase=GM_SPEECH_GRANTED;grant.epoch=1;
 for(i=0;i<3;i++){
  stage=4;if(gm_pcm_open(&stream,&gm_pcm_ce_api,&grant)!=GM_OK)goto failed;checks++;
  stage=5;
  for(j=0;j<8;j++){if(gm_pcm_submit(&stream,&grant,samples,sizeof samples,GetTickCount())!=GM_SUBMITTED)goto failed;checks++;}
  /* Local buffer edits must not affect the driver-owned private copies. */
  samples[0]=7;if(stream.buffers[0].bytes[0]!=0){stage=6;goto failed;}samples[0]=0;checks++;
  start=GetTickCount();queued_start=start;stage=7;
  do{
   result=gm_pcm_poll(&stream,GetTickCount());if(result!=GM_OK)goto failed;
   before=0;for(j=0;j<8;j++)if(stream.buffers[j].phase==GM_PCM_FREE)before++;
   completed=rounds*8+before;
   if(before==8)break;Sleep(10);
  }while(GetTickCount()-start<35000);
  if(before!=8)goto failed;checks++;
  /* Reset/close with a buffer still in flight exercises early cleanup. */
  stage=8;if(gm_pcm_submit(&stream,&grant,samples,sizeof samples,GetTickCount())!=GM_SUBMITTED)goto failed;checks++;
  grant.phase=GM_SPEECH_RELEASING;
  if(gm_pcm_submit(&stream,&grant,samples,sizeof samples,GetTickCount())!=GM_UNAVAILABLE)goto failed;checks++;
  stage=9;if(gm_pcm_close(&stream)!=GM_OK||stream.wave||stream.phase!=GM_PCM_CLOSED)goto failed;checks++;
  grant.phase=GM_SPEECH_GRANTED;rounds++;
 }
 stage=0;finish(rounds==3&&completed==24&&checks==43&&gm_factory_owners_absent());CloseHandle(voice);ReleaseMutex(owner);CloseHandle(owner);ExitThread(0);return;
failed:
 elapsed=GetTickCount()-queued_start;position[0]=4;
 if(stream.wave)position_error=waveOutGetPosition(stream.wave,position,sizeof position);else position_error=0xffffffffu;
 /* Diagnose late driver callbacks without changing production deadlines or
  * submitting any additional samples. The original failure stays a failure.
  * Existing callback-owned storage remains alive throughout observation. */
 if(stage==7&&stream.wave&&stream.cause_error==1460){
  start=GetTickCount();
  do{
   late_done=0;
   for(j=0;j<8;j++)if(stream.buffers[j].phase==GM_PCM_FREE||
    (stream.buffers[j].done&&(stream.buffers[j].header.flags&1)))late_done++;
   if(late_done==8)break;Sleep(10);
  }while(GetTickCount()-start<20000);
  late_elapsed=GetTickCount()-queued_start;late_position[0]=4;
  late_error=waveOutGetPosition(stream.wave,late_position,sizeof late_position);
 }
 /* An explicit test cleanup may establish resource release, but cannot turn
  * the failed playback/drain assertion into a pass. Cause evidence survives. */
 gm_pcm_close(&stream);finish(0);
 ExitThread(8);
}
