/* Original-ROM output callback probe. Emulator only, synthetic sound grant. */
#include "runtime/pcm-ce.c"
#include "runtime/speech-output.c"
#include "runtime/owners.c"
typedef void* H;typedef unsigned short W;
#define L(s) ((const W*)L##s)
extern H CreateMutexW(void*,int,const W*);
extern int ReleaseMutex(H);
extern GM_U32 WaitForSingleObject(H,GM_U32);
extern GM_U32 GetLastError(void);
extern GM_U32 GetTickCount(void);
extern void Sleep(GM_U32);
extern GM_U32 GetFileAttributesW(const W*);
extern H CreateFileW(const W*,GM_U32,GM_U32,void*,GM_U32,GM_U32,H);
extern int WriteFile(H,const void*,GM_U32,GM_U32*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern void ExitThread(GM_U32);
static GM_SPEECH_OUTPUT output;static GM_SPEECH_USE grant;
static GM_U32 checks,rounds,completed,unprepared,stage,tail;
static GM_U32 unprepare(GM_U32 w,GM_PCM_HEADER*h){GM_U32 result=gm_pcm_ce_unprepare(w,h);if(!result)unprepared++;return result;}
static GM_U32 op(GM_U32 i){return ((GM_U32(*)(void*))output.table[i])((void*)output.table[1]);}
static GM_U32 put(const void*p,GM_U32 n){return ((GM_U32(*)(void*,const void*,GM_U32))output.table[5])((void*)output.table[1],p,n);}
static void number(W*t,GM_U32*n,GM_U32 v){W digits[12];GM_U32 k=0;do{digits[k++]='0'+v%10;v/=10;}while(v);while(k)t[(*n)++]=digits[--k];}
static void finish(int pass){W t[180];const W*p=pass?L("PASS output native table"):L("FAIL output native table");GM_U32 n=0,written=0;H f;
 t[n++]=0xfeff;while(*p)t[n++]=*p++;
 t[n++]=' ';t[n++]='T';number(t,&n,checks);t[n++]=' ';t[n++]='R';number(t,&n,rounds);
 t[n++]=' ';t[n++]='C';number(t,&n,completed);t[n++]=' ';t[n++]='S';number(t,&n,stage);
 t[n++]=' ';t[n++]='E';number(t,&n,output.error);t[n++]=' ';t[n++]='A';number(t,&n,output.cause_error);
 t[n++]=' ';t[n++]='P';number(t,&n,output.playback.phase);t[n++]=' ';t[n++]='W';number(t,&n,output.playback.wave);
 t[n++]=' ';t[n++]='L';number(t,&n,tail);
 f=CreateFileW(L("\\DiskB\\speech-output-result.txt"),0x40000000u,0,0,2,0x80,0);
 if(f!=(H)0xffffffffu){WriteFile(f,t,n*2,&written,0);FlushFileBuffers(f);CloseHandle(f);}
}
void CollectorEntry(void){GM_U32 i,j;static GM_U8 samples[8320];GM_PCM_API api=gm_pcm_ce_api;H owner=0,voice=0;
 if(GetFileAttributesW(L("\\DiskB\\GM-OUTPUT-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(8);return;}
 stage=1;owner=CreateMutexW(0,0,L("GMarketReplacement-v1-audio"));
 if(!owner||WaitForSingleObject(owner,0)!=0)goto failed;
 stage=2;voice=CreateMutexW(0,0,L("Voice_Handler"));
 if(!voice||GetLastError()==183||!gm_factory_owners_absent())goto failed;
 gm_speech_output_init(&output);api.unprepare=unprepare;stage=3;
 if(gm_speech_output_bind(&output,&api,&grant,GetTickCount,Sleep)!=GM_OK)goto failed;checks++;
 if(output.table[0]!=36||output.table[1]!=(GM_U32)&output)goto failed;checks++;
 if(op(4)==0)goto failed;checks++;
 grant.phase=GM_SPEECH_GRANTED;grant.epoch=1;
 for(i=0;i<3;i++){
  stage=4;if(op(4)!=0)goto failed;checks++;
  for(j=0;j<3;j++){if(op(j==2?8:j+2)!=0)goto failed;checks++;}
  stage=5;for(j=0;j<8;j++){if(put(samples,4160)!=0)goto failed;checks++;}
  samples[0]=7;if(output.playback.buffers[0].bytes[0]!=0)goto failed;samples[0]=0;checks++;
  /* A ninth request crosses the eight-slot admission boundary. */
  if(put(samples,4160)!=0)goto failed;checks++;
  stage=6;if(op(7)!=0)goto failed;checks++;
  if(output.playback.phase!=GM_PCM_CLOSED||output.playback.wave)goto failed;checks++;
  if(unprepared!=(i+1)*9)goto failed;checks++;rounds++;completed=unprepared;
 }
 stage=7;if(op(4)!=0)goto failed;checks++;
 if(put(samples,512)!=0)goto failed;checks++;
 if(output.playback.buffers[0].header.length!=1024)goto failed;checks++;
 if(op(7)!=0)goto failed;checks++;
 if(unprepared!=28||output.playback.phase!=GM_PCM_CLOSED||output.playback.wave)goto failed;checks++;tail=1;
 stage=8;if(op(4)!=0)goto failed;checks++;
 if(put(samples,4160)!=0)goto failed;checks++;
 gm_speech_output_revoke(&output);
 if(put(samples,4160)==0)goto failed;checks++;
 if(op(7)==0||output.playback.wave||output.playback.phase!=GM_PCM_CLOSED)goto failed;checks++;
 if(op(4)==0||!gm_factory_owners_absent())goto failed;checks++;
 stage=0;finish(checks==64&&rounds==3&&completed==27&&tail==1);
 CloseHandle(voice);ReleaseMutex(owner);CloseHandle(owner);ExitThread(0);return;
failed:
 gm_pcm_close(&output.playback);finish(0);
 if(voice)CloseHandle(voice);if(owner){ReleaseMutex(owner);CloseHandle(owner);}ExitThread(8);
}
