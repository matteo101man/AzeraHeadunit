/* Emulator-only root/PPL dependency probe. No recognizer or dialogue dispatch. */
#include "runtime/speech-assets-ce.c"
#include "runtime/speech-engine.c"
#include "runtime/speech-library.c"
#include "runtime/speech-name.c"
#include "runtime/speech-store-ce.c"
#include "runtime/speech-services.c"
#include "runtime/pcm-ce.c"
#include "runtime/speech-output.c"
#include "runtime/pcm-in-ce.c"
#include "runtime/speech-input.c"
#include "runtime/owners.c"
#include "speech-ppl-fixtures.h"
#define RW(s) ((const unsigned short*)L##s)
extern GM_U32 GetFileAttributesW(const unsigned short*);
extern void*CreateMutexW(void*,int,const unsigned short*);
extern int CopyFileW(const unsigned short*,const unsigned short*,int);
extern GM_U32 GetTickCount(void);
extern void Sleep(GM_U32);
extern void ExitThread(GM_U32);
extern int GetSystemMemoryDivision(GM_U32*,GM_U32*,GM_U32*);
extern GM_U32 SetSystemMemoryDivision(GM_U32);
static GM_SPEECH_ENGINE engine;static GM_SPEECH_ASSETS assets;
static GM_SPEECH_LIBRARY library;static GM_SPEECH_NAME name;
static GM_SPEECH_SERVICES services;static GM_SPEECH_INPUT input;static GM_SPEECH_OUTPUT output;static GM_SPEECH_USE grant;
static GM_U32 checks,stage,created,named,prompts,file_error,storage_pages,ram_pages,page_size;
static void number(unsigned short*t,GM_U32*n,GM_U32 v){unsigned short d[12];GM_U32 k=0;do{d[k++]='0'+v%10;v/=10;}while(v);while(k)t[(*n)++]=d[--k];}
static void status(const unsigned short*path,const unsigned short*prefix){unsigned short t[240];GM_U32 n=0,w=0;void*f;
 t[n++]=0xfeff;while(*prefix)t[n++]=*prefix++;t[n++]=' ';t[n++]='T';number(t,&n,checks);t[n++]=' ';t[n++]='S';number(t,&n,stage);t[n++]=' ';t[n++]='E';number(t,&n,engine.error);t[n++]=' ';t[n++]='K';number(t,&n,engine.phase);
 t[n++]=' ';t[n++]='R';number(t,&n,created);t[n++]=' ';t[n++]='N';number(t,&n,named);t[n++]=' ';t[n++]='P';number(t,&n,prompts);t[n++]=' ';t[n++]='A';number(t,&n,assets.error);t[n++]=' ';t[n++]='I';number(t,&n,input.capture.error);t[n++]=' ';t[n++]='O';number(t,&n,output.error);
 t[n++]=' ';t[n++]='F';number(t,&n,file_error);
 t[n++]=' ';t[n++]='B';number(t,&n,storage_pages);t[n++]=' ';t[n++]='Z';number(t,&n,page_size);
 f=CreateFileW(path,0x40000000u,0,0,2,0x80,0);if(f!=(void*)0xffffffffu){WriteFile(f,t,n*2,&w,0);FlushFileBuffers(f);CloseHandle(f);}
}
#define CHECK(s,c) do{stage=(s);if(!(c))goto failed;checks++;}while(0)
static int dirs(const unsigned short*p){unsigned short s[260];GM_U32 i;for(i=0;p[i]&&i<259;i++){s[i]=p[i];if(i&&s[i]=='\\'){s[i]=0;if(GetFileAttributesW(s)==0xffffffffu&&!CreateDirectoryW(s,0))return 0;s[i]='\\';}}return p[i]==0;}
static int models(void){
 const unsigned short*src[3]={RW("\\DiskB\\fixtures\\acmod3200_car_enu_f16_compact_lew2.dat"),RW("\\DiskB\\fixtures\\ddg2p_enu_vadvde_ttsasr_large_char_lew2.dat"),RW("\\DiskB\\fixtures\\spawords.dcb")};
 const unsigned short*dst[3]={RW("\\DiskA\\Application\\ASR\\Nuance\\SpeechPAK\\data\\ENU\\models\\acmod3200_car_enu_f16_compact_lew2.dat"),RW("\\DiskA\\Application\\ASR\\Nuance\\SpeechPAK\\data\\ENU\\models\\ddg2p_enu_vadvde_ttsasr_large_char_lew2.dat"),RW("\\DiskA\\Application\\ASR\\Nuance\\SpeechPAK\\data\\enu\\speechpak\\vad\\spawords.dcb")};
 GM_U32 i;for(i=0;i<3;i++){stage=70+i*2;if(!dirs(dst[i])){file_error=GetLastError();return 0;}stage++;if(!CopyFileW(src[i],dst[i],1)){file_error=GetLastError();return 0;}}return 1;
}
static int storage(void){GM_U32 target;
 if(!GetSystemMemoryDivision(&storage_pages,&ram_pages,&page_size)||page_size!=4096)return 0;
 target=16u*1024u*1024u/page_size;
 if(storage_pages<target){if(ram_pages<target-storage_pages+8192||SetSystemMemoryDivision(target)!=0)return 0;}
 if(!GetSystemMemoryDivision(&storage_pages,&ram_pages,&page_size))return 0;return storage_pages>=target;
}
void CollectorEntry(void){GM_U32 i;const char*borrowed=0;void*voice,*audio,*microphone;
 if(GetFileAttributesW(RW("\\DiskB\\GM-PPL-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(8);return;}
 CHECK(1,GetFileAttributesW(RW("\\DiskA"))==0xffffffffu&&GetFileAttributesW(RW("\\DiskA3"))==0xffffffffu&&gm_factory_owners_absent());
 voice=CreateMutexW(0,0,RW("Voice_Handler"));CHECK(2,voice&&GetLastError()!=183);
 audio=CreateMutexW(0,0,RW("GMarketReplacement-v1-audio"));CHECK(3,audio&&GetLastError()!=183);
 microphone=CreateMutexW(0,0,RW("GMarketReplacement-v1-microphone"));CHECK(4,microphone&&GetLastError()!=183);
 CHECK(4,storage());
 CHECK(5,dirs(gm_speech_asset_path(1,1))&&CopyFileW(RW("\\DiskB\\fixtures\\utf8lew2config.bin"),gm_speech_asset_path(1,1),1));
 CHECK(6,dirs(gm_speech_asset_path(1,2))&&CopyFileW(RW("\\DiskB\\fixtures\\utf8leprompts.bin"),gm_speech_asset_path(1,2),1));
 CHECK(7,CreateDirectoryW(RW("\\DiskA3"),0)&&CreateDirectoryW(RW("\\DiskA3\\GMarket-replacement-v1"),0)&&gm_speech_store_ce_begin()==GM_OK);
 CHECK(7,models());
 for(i=0;i<GM_PPL_FIXTURE_COUNT;i++){stage=80+i;CHECK(stage,dirs(gm_ppl_destinations[i])&&CopyFileW(gm_ppl_sources[i],gm_ppl_destinations[i],1));}
 gm_speech_assets_init(&assets);CHECK(8,gm_speech_assets_load(&assets,&gm_speech_assets_ce_api,1)==GM_OK);
 gm_speech_engine_init(&engine);gm_speech_library_init(&library);gm_speech_name_init(&name);
 CHECK(9,gm_speech_library_open(&library,&engine,RW("\\DiskB\\speechpak_hyundai_api.dll"))==GM_OK);
 CHECK(10,gm_speech_name_open(&name,&library,RW("\\DiskB\\speechpak_hyundai_api.dll"),1)==GM_OK);
 gm_speech_services_init(&services);CHECK(11,gm_speech_services_begin(&services,&assets,&gm_speech_services_ce_api)==GM_OK);
 CHECK(12,gm_speech_services_table(&services,engine.callbacks.service)==GM_OK);
 gm_speech_input_init(&input);CHECK(13,gm_speech_input_bind(&input,&gm_input_ce_api,1,GetTickCount)==GM_OK);
 gm_speech_output_init(&output);grant.phase=GM_SPEECH_GRANTED;grant.epoch=1;
 CHECK(14,gm_speech_output_bind(&output,&gm_pcm_ce_api,&grant,GetTickCount,Sleep)==GM_OK);
 for(i=0;i<9;i++){engine.callbacks.audio_in[i]=input.table[i];engine.callbacks.audio_out[i]=output.table[i];}
 CHECK(15,gm_speech_assets_pin(&assets)==GM_OK);
 /* Dependency-only bootstrap: use production step/cleanup, stopping before
  * VAD/VDE/CNC. Missing downstream callback tables are never passed to SDK. */
 engine.assets=&assets;engine.api=library.api;engine.phase=GM_ENGINE_STARTING;engine.step=GM_ENGINE_ROOT;
 stage=16;status(RW("\\DiskB\\ppl-progress.txt"),RW("PROGRESS PPL native"));
 CHECK(16,gm_speech_engine_step(&engine)==GM_ACCEPTED&&engine.root);created=1;
 stage=17;status(RW("\\DiskB\\ppl-progress.txt"),RW("PROGRESS PPL native"));
 CHECK(17,gm_speech_name_borrow(&name,&borrowed)==GM_UNAVAILABLE&&!borrowed);named=0;
 stage=18;status(RW("\\DiskB\\ppl-progress.txt"),RW("PROGRESS PPL native"));
 CHECK(18,gm_speech_engine_step(&engine)==GM_ACCEPTED&&engine.plain);
 CHECK(19,gm_speech_engine_step(&engine)==GM_ACCEPTED&&engine.ppl);prompts=1;
 CHECK(20,gm_speech_library_close(&library)==GM_BUSY&&gm_speech_assets_clear(&assets)==GM_BUSY);
 gm_speech_name_revoke(&name);gm_speech_input_revoke(&input);gm_speech_output_revoke(&output);
 CHECK(21,gm_input_close(&input.capture)==GM_OK&&gm_pcm_close(&output.playback)==GM_OK);
 CHECK(22,gm_speech_engine_close(&engine)==GM_OK&&engine.phase==GM_ENGINE_EMPTY&&!assets.pinned);
 CHECK(23,gm_speech_name_close(&name)==GM_OK&&gm_speech_library_close(&library)==GM_OK);
 CHECK(24,gm_speech_services_clear(&services)==GM_OK&&gm_speech_assets_clear(&assets)==GM_OK&&gm_factory_owners_absent());
 stage=0;status(RW("\\DiskB\\ppl-result.txt"),RW("PASS PPL native"));CloseHandle(microphone);CloseHandle(audio);CloseHandle(voice);ExitThread(0);return;
failed:status(RW("\\DiskB\\ppl-result.txt"),RW("FAIL PPL native"));ExitThread(8);
}
