/* Original-ROM microphone ownership probe. Never deploy to a headunit.
 * No PCM samples are logged, stored or interpreted as speech. */
#include "runtime/pcm-in-ce.c"
#include "runtime/speech-input.c"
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
static GM_SPEECH_INPUT input;
static GM_U32 checks,stage,frames,sample_count,rounds,failed_stage,failed_error,cleanup_result;
static void number(W*t,GM_U32*n,GM_U32 v){W digits[12];GM_U32 k=0;do{digits[k++]='0'+v%10;v/=10;}while(v);while(k)t[(*n)++]=digits[--k];}
static void finish(int pass){W text[180];const W*p=pass?L("PASS input native wave"):L("FAIL input native wave");GM_U32 n=0,written=0;H f;
 text[n++]=0xfeff;while(*p)text[n++]=*p++;text[n++]=' ';text[n++]='T';number(text,&n,checks);
 text[n++]=' ';text[n++]='S';number(text,&n,stage);text[n++]=' ';text[n++]='F';number(text,&n,frames);
 text[n++]=' ';text[n++]='N';number(text,&n,sample_count);text[n++]=' ';text[n++]='R';number(text,&n,rounds);
 text[n++]=' ';text[n++]='E';number(text,&n,input.capture.error);text[n++]=' ';text[n++]='A';number(text,&n,input.capture.cause_error);
 text[n++]=' ';text[n++]='P';number(text,&n,input.capture.phase);
 text[n++]=' ';text[n++]='D';number(text,&n,failed_stage);
 text[n++]=' ';text[n++]='C';number(text,&n,failed_error);
 text[n++]=' ';text[n++]='X';number(text,&n,cleanup_result);
 f=CreateFileW(L("\\DiskB\\pcm-in-result.txt"),0x40000000u,0,0,2,0x80,0);
 if(f!=(H)0xffffffffu){WriteFile(f,text,n*2,&written,0);FlushFileBuffers(f);CloseHandle(f);}
}
void CollectorEntry(void){GM_U32 i,start,local,result;const void*data;GM_U32 samples;H owner=0,voice=0;
 if(GetFileAttributesW(L("\\DiskB\\GM-PCM-IN-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(8);return;}
 stage=1;owner=CreateMutexW(0,0,L("GMarketReplacement-v1-microphone"));
 if(!owner||WaitForSingleObject(owner,0)!=0)goto failed;
 stage=2;voice=CreateMutexW(0,0,L("Voice_Handler"));
 if(!voice||GetLastError()==183||!gm_factory_owners_absent())goto failed;
 gm_speech_input_init(&input);stage=3;
 if(gm_speech_input_bind(&input,&gm_input_ce_api,1,GetTickCount)!=GM_OK)goto failed;checks++;
 /* This probe uses synthetic permission. It establishes no car arbitration. */
 for(i=0;i<3;i++){
  stage=4;if(gm_speech_input_open(&input,16000)!=0)goto failed;checks++;
  stage=5;if(gm_speech_input_start(&input)!=0)goto failed;checks++;
  local=0;start=GetTickCount();stage=6;
  while(local<8&&GetTickCount()-start<6500){
   result=gm_input_poll(&input.capture,GetTickCount());if(result!=GM_OK)goto failed;
   if(!gm_speech_input_has(&input)){Sleep(10);continue;}
   data=0;samples=0;
   if(gm_speech_input_get(&input,&data,&samples)!=0||!data||samples>1100)goto failed;checks++;
   /* Never release the owner while a recognition frame lease remains. */
   if(gm_speech_input_close(&input)==0)goto failed;checks++;
   if(gm_speech_input_return(&input,(const GM_U8*)data+2)==0)goto failed;checks++;
   if(gm_speech_input_return(&input,data)!=0)goto failed;checks++;
   local++;frames++;sample_count+=samples;
  }
  if(local!=8)goto failed;
  stage=7;if(gm_speech_input_stop(&input)!=0||gm_speech_input_close(&input)!=0)goto failed;checks++;rounds++;
 }
 gm_speech_input_revoke(&input);stage=8;
 if(gm_speech_input_open(&input,16000)==0||!gm_factory_owners_absent())goto failed;checks++;
 stage=0;finish(rounds==3&&frames==24&&checks==107);CloseHandle(voice);ReleaseMutex(owner);CloseHandle(owner);ExitThread(0);return;
failed:
 /* Process-static callback memory remains alive during explicit cleanup. */
 failed_stage=stage;failed_error=input.capture.error;
 cleanup_result=gm_input_close(&input.capture);finish(0);
 if(voice)CloseHandle(voice);
 if(owner){ReleaseMutex(owner);CloseHandle(owner);}
 ExitThread(8);
}
