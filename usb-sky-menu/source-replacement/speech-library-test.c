/* Private emulator-only DLL binding probe. No engine creation calls. */
#include "runtime/speech-assets.c"
#include "runtime/speech-engine.c"
#include "runtime/speech-library.c"
#include "runtime/owners.c"
#define LW(s) ((const unsigned short*)L##s)
extern GM_U32 GetFileAttributesW(const unsigned short*);
extern void*CreateMutexW(void*,int,const unsigned short*);
extern void*CreateFileW(const unsigned short*,GM_U32,GM_U32,void*,GM_U32,GM_U32,void*);
extern int WriteFile(void*,const void*,GM_U32,GM_U32*,void*);
extern int FlushFileBuffers(void*);
extern int CloseHandle(void*);
extern void ExitThread(GM_U32);
static GM_SPEECH_LIBRARY library;
static GM_SPEECH_ENGINE engine;
static GM_U32 checks,stage;
static void number(unsigned short*t,GM_U32*n,GM_U32 v){unsigned short d[12];GM_U32 k=0;do{d[k++]='0'+v%10;v/=10;}while(v);while(k)t[(*n)++]=d[--k];}
static void finish(int ok){unsigned short t[160];const unsigned short*p=ok?LW("PASS speech library native"):LW("FAIL speech library native");GM_U32 n=0,w=0;void*f;
 t[n++]=0xfeff;while(*p)t[n++]=*p++;t[n++]=' ';t[n++]='T';number(t,&n,checks);t[n++]=' ';t[n++]='S';number(t,&n,stage);t[n++]=' ';t[n++]='E';number(t,&n,library.error);t[n++]=' ';t[n++]='K';number(t,&n,library.phase);t[n++]=' ';t[n++]='A';number(t,&n,library.cause_error);
 f=CreateFileW(LW("\\DiskB\\library-result.txt"),0x40000000u,0,0,2,0x80,0);if(f!=(void*)0xffffffffu){WriteFile(f,t,n*2,&w,0);FlushFileBuffers(f);CloseHandle(f);}
}
void CollectorEntry(void){GM_U32 round,i;void*voice;
 if(GetFileAttributesW(LW("\\DiskB\\GM-LIBRARY-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(8);return;}
 stage=1;voice=CreateMutexW(0,0,LW("Voice_Handler"));if(!voice||GetLastError()==183||!gm_factory_owners_absent())goto failed;checks++;
 gm_speech_engine_init(&engine);gm_speech_library_init(&library);
 stage=2;if(gm_speech_library_open(&library,&engine,LW("relative.dll"))!=GM_INVALID||library.module)goto failed;checks++;
 for(round=0;round<3;round++){
  stage=3;if(gm_speech_library_open(&library,&engine,LW("\\DiskB\\speechpak_hyundai_api.dll"))!=GM_OK||!library.module||library.owner!=&engine)goto failed;checks++;
  stage=4;for(i=0;i<10;i++){if(!((GM_U32*)&library.api)[i])goto failed;checks++;}
  stage=5;engine.phase=GM_ENGINE_STARTING;if(gm_speech_library_close(&library)!=GM_BUSY)goto failed;checks++;
  stage=6;engine.phase=GM_ENGINE_EMPTY;engine.root=1;if(gm_speech_library_close(&library)!=GM_BUSY)goto failed;checks++;
  stage=7;engine.root=0;if(gm_speech_library_close(&library)!=GM_OK||library.module||library.owner)goto failed;checks++;
  stage=8;for(i=0;i<10;i++)if(((GM_U32*)&library.api)[i])goto failed;checks++;
 }
 stage=9;if(gm_speech_library_open(&library,&engine,LW("\\DiskB\\GM-no-such-speech-library.dll"))!=GM_UNAVAILABLE||!library.error||library.module||library.phase!=GM_LIBRARY_EMPTY)goto failed;checks++;
 stage=0;finish(checks==48&&gm_factory_owners_absent());CloseHandle(voice);ExitThread(0);return;
failed:finish(0);ExitThread(8);
}
