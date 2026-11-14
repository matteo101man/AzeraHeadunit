/* Original CE loader/reference probe. Never calls name API with a fake root. */
#include "runtime/speech-assets.c"
#include "runtime/speech-engine.c"
#include "runtime/speech-library.c"
#include "runtime/speech-name.c"
#include "runtime/owners.c"
#define NW(s) ((const unsigned short*)L##s)
extern GM_U32 GetFileAttributesW(const unsigned short*);
extern void*CreateMutexW(void*,int,const unsigned short*);
extern void*CreateFileW(const unsigned short*,GM_U32,GM_U32,void*,GM_U32,GM_U32,void*);
extern int WriteFile(void*,const void*,GM_U32,GM_U32*,void*);
extern int FlushFileBuffers(void*);
extern int CloseHandle(void*);
extern void ExitThread(GM_U32);
static GM_SPEECH_LIBRARY library;static GM_SPEECH_ENGINE engine;static GM_SPEECH_NAME name;
static GM_U32 checks,stage;
static void number(unsigned short*t,GM_U32*n,GM_U32 v){unsigned short d[12];GM_U32 k=0;do{d[k++]='0'+v%10;v/=10;}while(v);while(k)t[(*n)++]=d[--k];}
static void finish(int ok){unsigned short t[160];const unsigned short*p=ok?NW("PASS name native binding"):NW("FAIL name native binding");GM_U32 n=0,w=0;void*f;
 t[n++]=0xfeff;while(*p)t[n++]=*p++;t[n++]=' ';t[n++]='T';number(t,&n,checks);t[n++]=' ';t[n++]='S';number(t,&n,stage);t[n++]=' ';t[n++]='E';number(t,&n,name.error);t[n++]=' ';t[n++]='K';number(t,&n,name.phase);
 f=CreateFileW(NW("\\DiskB\\name-result.txt"),0x40000000u,0,0,2,0x80,0);if(f!=(void*)0xffffffffu){WriteFile(f,t,n*2,&w,0);FlushFileBuffers(f);CloseHandle(f);}
}
#define CHECK(s,c) do{stage=(s);if(!(c))goto failed;checks++;}while(0)
void CollectorEntry(void){GM_U32 round;const char*p=0;void*voice;
 if(GetFileAttributesW(NW("\\DiskB\\GM-NAME-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(8);return;}
 voice=CreateMutexW(0,0,NW("Voice_Handler"));CHECK(1,voice&&GetLastError()!=183&&gm_factory_owners_absent());
 gm_speech_engine_init(&engine);gm_speech_library_init(&library);gm_speech_name_init(&name);
 CHECK(2,gm_speech_name_open(&name,&library,NW("relative.dll"),7)==GM_INVALID&&!name.module);
 for(round=0;round<3;round++){
  CHECK(3,gm_speech_library_open(&library,&engine,NW("\\DiskB\\speechpak_hyundai_api.dll"))==GM_OK);
  CHECK(4,gm_speech_name_open(&name,&library,NW("\\DiskB\\speechpak_hyundai_api.dll"),round+1)==GM_OK&&name.module==library.module&&name.owner==&engine);
  CHECK(5,(void*)name.borrow==GetProcAddressW(name.module,NW("lhs_pakDlgBorrowName")));
  CHECK(6,gm_speech_name_open(&name,&library,NW("\\DiskB\\speechpak_hyundai_api.dll"),round+1)==GM_BUSY);
  CHECK(7,gm_speech_name_borrow(&name,&p)==GM_UNAVAILABLE&&!p);
  CHECK(8,gm_speech_name_close(&name)==GM_BUSY&&name.module);
  /* Synthetic state checks guards only, never invokes the exported SDK API. */
  engine.phase=GM_ENGINE_STARTING;
  CHECK(9,gm_speech_name_borrow(&name,&p)==GM_UNAVAILABLE&&!p);
  gm_speech_name_revoke(&name);
  CHECK(10,gm_speech_name_close(&name)==GM_BUSY&&name.module);
  engine.phase=GM_ENGINE_EMPTY;
  CHECK(11,gm_speech_name_borrow(&name,&p)==GM_UNAVAILABLE&&!p);
  CHECK(12,gm_speech_library_close(&library)==GM_OK&&!library.module);
  CHECK(13,GetProcAddressW(name.module,NW("lhs_pakDlgBorrowName"))==(void*)name.borrow);
  CHECK(14,gm_speech_name_close(&name)==GM_OK&&!name.module&&!name.borrow&&name.phase==GM_NAME_EMPTY);
  CHECK(15,gm_speech_name_close(&name)==GM_OK&&gm_speech_name_borrow(&name,&p)==GM_UNAVAILABLE&&!p);
 }
 CHECK(16,gm_factory_owners_absent());stage=0;finish(checks==42);CloseHandle(voice);ExitThread(0);return;
failed:finish(0);ExitThread(8);
}
