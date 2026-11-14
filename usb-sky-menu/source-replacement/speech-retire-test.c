/* Emulator-only root/PPL dependency probe. No recognizer or dialogue dispatch. */
#include "runtime/speech-assets-ce.c"
#include "runtime/speech-engine.c"
#include "runtime/speech-library.c"
#include "runtime/speech-name.c"
#include "runtime/speech-session.c"
#include "runtime/speech-qdc.c"
#include "runtime/speech-entry.c"
#include "runtime/speech-flow.c"
#include "runtime/speech-next.c"
#include "runtime/speech-history.c"
#include "runtime/speech-render.c"
#include "runtime/speech-play.c"
#include "runtime/speech-frame.c"
#include "runtime/speech-turn.c"
#include "runtime/speech-worker.c"
#include "runtime/speech-worker-ce.c"
#include "runtime/speech-collection.c"
#include "runtime/speech-controller.c"
#include "runtime/speech-retire.c"
static GM_SPEECH_RETIRE retirement;
static GM_SPEECH_CONTROLLER voice_controller;
static GM_SPEECH_COLLECTION collection;
static GM_SPEECH_TURN turn;static GM_SPEECH_WORKER worker_job;static GM_SPEECH_THREADS worker_api;
static GM_SPEECH_FRAME captured_frame;static GM_SPEECH_SLOT frame_scratch;
static GM_SPEECH_PLAY playback;
static GM_SPEECH_RENDER rendered;
static GM_SPEECH_HISTORY history;static GM_SPEECH_FRAME history_frame,restored;
#include "runtime/speech-result.c"
#include "runtime/speech-store-ce.c"
#include "runtime/speech-services.c"
#include "runtime/pcm-ce.c"
#include "runtime/speech-output.c"
#include "runtime/pcm-in-ce.c"
#include "runtime/speech-input.c"
#include "runtime/owners.c"
#include "runtime/speech-events.c"
#include "runtime/speech-dialogue.c"
#include "runtime/speech-prompts.c"
#include "runtime/speech-vde.c"
#include "runtime/speech-vad.c"
#include "runtime/speech-vad-store-ce.c"
#include "speech-ppl-fixtures.h"
#include "speech-dialogue-fixtures.h"
#define RW(s) ((const unsigned short*)L##s)
extern GM_U32 GetFileAttributesW(const unsigned short*);
extern void*CreateMutexW(void*,int,const unsigned short*);
extern int CopyFileW(const unsigned short*,const unsigned short*,int);
extern GM_U32 GetTickCount(void);
extern void Sleep(GM_U32);
extern void ExitThread(GM_U32);
extern void*CreateThread(void*,GM_U32,GM_U32(*)(void*),void*,GM_U32,GM_U32*);
extern GM_U32 WaitForSingleObject(void*,GM_U32);
extern int ReleaseMutex(void*);
static void*session_gate;static volatile GM_U32 run_result=GM_UNKNOWN;static GM_U32 stop_result=GM_UNKNOWN;
static GM_U32 gate_enter(void*c){return WaitForSingleObject(c,10000)==0?GM_OK:GM_BUSY;}
static void gate_leave(void*c){ReleaseMutex(c);}


extern int GetSystemMemoryDivision(GM_U32*,GM_U32*,GM_U32*);
extern GM_U32 SetSystemMemoryDivision(GM_U32);
static GM_SPEECH_ENGINE engine;static GM_SPEECH_ASSETS assets;
static GM_SPEECH_SESSION session;static GM_SPEECH_RESULT result;static GM_SPEECH_CHOICE choice;static GM_SPEECH_SLOT slot_record;static GM_U32 choice_sum;

static GM_SPEECH_LIBRARY library;static GM_SPEECH_NAME name;
static GM_SPEECH_SERVICES services;static GM_SPEECH_INPUT input;static GM_SPEECH_OUTPUT output;static GM_SPEECH_USE grant;
static volatile GM_U32 observed_open,observed_start,observed_frames,observed_returns,observed_samples;
static volatile GM_U32 observed_output_open,observed_output_put,observed_output_samples,observed_output_close,observed_output_close_enter;
static GM_U32 listen_output_open(void*c){GM_U32 e=gm_output_open(c);if(!e)observed_output_open++;return e;}
static GM_U32 listen_output_put(void*c,const void*p,GM_U32 n){GM_U32 e=gm_output_put(c,p,n);if(!e&&n){observed_output_put++;observed_output_samples+=n;}return e;}
static GM_U32 listen_output_close(void*c){GM_U32 e;observed_output_close_enter++;e=gm_output_close(c);if(!e)observed_output_close++;return e;}
static GM_U32 listen_open(void*c,GM_U32 rate){GM_U32 e=gm_speech_input_open(c,rate);if(!e)observed_open++;return e;}
static GM_U32 listen_start(void*c){GM_U32 e=gm_speech_input_start(c);if(!e)observed_start++;return e;}
static GM_U32 listen_get(void*c,const void**p,GM_U32*n){GM_U32 e=gm_speech_input_get(c,p,n);if(!e&&p&&*p&&n&&*n){observed_frames++;observed_samples+=*n;}return e;}
static GM_U32 listen_return(void*c,const void*p){GM_U32 e=gm_speech_input_return(c,p);if(!e)observed_returns++;return e;}
static GM_U32 checks,stage,created,named,prompts,file_error,storage_pages,ram_pages,page_size;
static GM_SPEECH_VAD vad;static GM_SPEECH_EVENTS events;static GM_SPEECH_DIALOGUE policy;static GM_SPEECH_PROMPTS generic;static GM_SPEECH_VDE vde;
static GM_SPEECH_PROMPT_RECORD notices[8];static char policy_events[8][512];static GM_SPEECH_VDE_COMMAND rejected;
static GM_U32 notice_count,event_count,command_count;
static GM_U32 borrow_name(void*c,const char**out){(void)c;return gm_speech_name_borrow(&name,out);}
static GM_U32 notice(void*c,GM_U32 message,GM_U32 subtype,const GM_SPEECH_PROMPT_RECORD*r){(void)c;(void)message;(void)subtype;if(notice_count==8)return GM_UNAVAILABLE;notices[notice_count++]=*r;return GM_OK;}
static GM_U32 event(void*c,const char*text){GM_U32 i;(void)c;if(event_count==8)return GM_UNAVAILABLE;for(i=0;i<512;i++){policy_events[event_count][i]=text[i];if(!text[i]){event_count++;return GM_OK;}}return GM_UNAVAILABLE;}
static GM_U32 command(void*c,const GM_SPEECH_VDE_COMMAND*r){(void)c;command_count++;rejected=*r;return GM_UNAVAILABLE;}

static void number(unsigned short*t,GM_U32*n,GM_U32 v){unsigned short d[12];GM_U32 k=0;do{d[k++]='0'+v%10;v/=10;}while(v);while(k)t[(*n)++]=d[--k];}
static void status(const unsigned short*path,const unsigned short*prefix){unsigned short t[512];GM_U32 n=0,w=0;void*f;
 t[n++]=0xfeff;while(*prefix)t[n++]=*prefix++;t[n++]=' ';t[n++]='T';number(t,&n,checks);t[n++]=' ';t[n++]='S';number(t,&n,stage);t[n++]=' ';t[n++]='E';number(t,&n,engine.error);t[n++]=' ';t[n++]='K';number(t,&n,engine.phase);
 t[n++]=' ';t[n++]='R';number(t,&n,created);t[n++]=' ';t[n++]='N';number(t,&n,named);t[n++]=' ';t[n++]='P';number(t,&n,prompts);t[n++]=' ';t[n++]='A';number(t,&n,assets.error);t[n++]=' ';t[n++]='I';number(t,&n,input.capture.error);t[n++]=' ';t[n++]='O';number(t,&n,output.error);
 t[n++]=' ';t[n++]='F';number(t,&n,file_error);
 t[n++]=' ';t[n++]='B';number(t,&n,storage_pages);t[n++]=' ';t[n++]='Z';number(t,&n,page_size);
 t[n++]=' ';t[n++]='G';number(t,&n,generic.error);t[n++]=' ';t[n++]='V';number(t,&n,vad.error);t[n++]=' ';t[n++]='Q';number(t,&n,events.error);
 t[n++]=' ';t[n++]='J';number(t,&n,notice_count);t[n++]=' ';t[n++]='U';number(t,&n,event_count);t[n++]=' ';t[n++]='H';number(t,&n,command_count);
 t[n++]=' ';t[n++]='D';number(t,&n,services.error);t[n++]=' ';t[n++]='L';number(t,&n,session.error);t[n++]=' ';t[n++]='C';number(t,&n,stop_result);t[n++]=' ';t[n++]='X';number(t,&n,run_result);t[n++]=' ';t[n++]='M';number(t,&n,session.phase);t[n++]=' ';t[n++]='W';number(t,&n,session.run_active);t[n++]=' ';t[n++]='Z';number(t,&n,session.stop_active);
 t[n++]=' ';t[n++]='a';number(t,&n,observed_open);t[n++]=' ';t[n++]='b';number(t,&n,observed_start);t[n++]=' ';t[n++]='c';number(t,&n,observed_frames);t[n++]=' ';t[n++]='d';number(t,&n,observed_returns);t[n++]=' ';t[n++]='e';number(t,&n,observed_samples);
 t[n++]=' ';t[n++]='f';number(t,&n,observed_output_open);t[n++]=' ';t[n++]='g';number(t,&n,observed_output_put);t[n++]=' ';t[n++]='h';number(t,&n,observed_output_samples);t[n++]=' ';t[n++]='i';number(t,&n,observed_output_close);
 t[n++]=' ';t[n++]='j';number(t,&n,observed_output_close_enter);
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
 target=20u*1024u*1024u/page_size;
 if(storage_pages<target){if(ram_pages<target-storage_pages+8192||SetSystemMemoryDivision(target)!=0)return 0;}
 if(!GetSystemMemoryDivision(&storage_pages,&ram_pages,&page_size))return 0;return storage_pages>=target;
}
void CollectorEntry(void){GM_U32 i;const char*borrowed=0;void*voice,*audio,*microphone;
 if(GetFileAttributesW(RW("\\DiskB\\GM-ENGINE-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(8);return;}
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
 CHECK(40,dirs(gm_speech_asset_path(1,0))&&CopyFileW(RW("\\DiskB\\fixtures\\PhoneBook.asr"),gm_speech_asset_path(1,0),1));
 gm_speech_assets_init(&assets);CHECK(8,gm_speech_assets_load(&assets,&gm_speech_assets_ce_api,1)==GM_OK);
 gm_speech_session_init(&session);gm_speech_engine_init(&engine);gm_speech_library_init(&library);gm_speech_name_init(&name);
 CHECK(9,gm_speech_library_open(&library,&engine,RW("\\DiskB\\speechpak_hyundai_api.dll"))==GM_OK);
 CHECK(10,gm_speech_name_open(&name,&library,RW("\\DiskB\\speechpak_hyundai_api.dll"),1)==GM_OK);
 CHECK(43,gm_speech_session_open(&session,&library,RW("\\DiskB\\speechpak_hyundai_api.dll"),1)==GM_OK);
 gm_speech_result_init(&result);CHECK(64,gm_speech_result_bind(&result,&session)==GM_OK);
 session_gate=CreateMutexW(0,0,0);CHECK(55,session_gate!=0);
 CHECK(56,gm_speech_session_control(&session,session_gate,gate_enter,gate_leave)==GM_OK);
 CHECK(44,gm_speech_name_dialogue_source(&name,&session,gm_speech_session_current,1)==GM_OK);
 gm_speech_services_init(&services);CHECK(11,gm_speech_services_begin(&services,&assets,&gm_speech_services_ce_api)==GM_OK);
 CHECK(12,gm_speech_services_table(&services,engine.callbacks.service)==GM_OK);
 gm_speech_input_init(&input);CHECK(13,gm_speech_input_bind(&input,&gm_input_ce_api,1,GetTickCount)==GM_OK);
 CHECK(41,gm_speech_input_sdk_attach(&input,&engine)==GM_OK);
 gm_speech_output_init(&output);grant.phase=GM_SPEECH_GRANTED;grant.epoch=1;
 CHECK(14,gm_speech_output_bind(&output,&gm_pcm_ce_api,&grant,GetTickCount,Sleep)==GM_OK);
 input.table[2]=(GM_U32)listen_open;input.table[4]=(GM_U32)listen_start;input.table[5]=(GM_U32)listen_get;input.table[6]=(GM_U32)listen_return;
 output.table[4]=(GM_U32)listen_output_open;output.table[5]=(GM_U32)listen_output_put;output.table[7]=(GM_U32)listen_output_close;
 for(i=0;i<9;i++){engine.callbacks.audio_in[i]=input.table[i];engine.callbacks.audio_out[i]=output.table[i];}
 for(i=0;i<GM_DIALOGUE_FIXTURE_COUNT;i++){stage=200+i;CHECK(stage,dirs(gm_dialogue_destinations[i])&&CopyFileW(gm_dialogue_sources[i],gm_dialogue_destinations[i],1));}
 gm_speech_events_init(&events);CHECK(26,gm_speech_events_bind(&events,1)==GM_OK);
 gm_speech_dialogue_init(&policy);CHECK(27,gm_speech_dialogue_bind(&policy,event,0,1,1)==GM_OK);
 {GM_SPEECH_PROMPT_API a={0,borrow_name,notice};gm_speech_prompts_init(&generic);CHECK(28,gm_speech_prompts_bind(&generic,&policy,&a,1)==GM_OK);}
 {GM_SPEECH_VDE_API a={0,command};gm_speech_vde_init(&vde);CHECK(29,gm_speech_vde_bind(&vde,&a,1)==GM_OK);}
 for(i=0;i<4;i++)engine.callbacks.generic[i]=generic.table[i];
 for(i=0;i<6;i++)engine.callbacks.stream[i]=events.table[i];
 for(i=0;i<7;i++)engine.callbacks.vde[i]=vde.table[i];
 gm_speech_vad_init(&vad);CHECK(37,gm_speech_vad_bind(&vad,&assets,&gm_speech_vad_ce_api,1)==GM_OK);
 for(i=0;i<10;i++)engine.callbacks.vad[i]=vad.table[i];
 engine.callbacks.cnc[0]=12;engine.callbacks.cnc[1]=(GM_U32)&engine;engine.callbacks.cnc[2]=0;
 CHECK(15,gm_speech_engine_begin(&engine,&assets,&library.api,&engine.callbacks,1)==GM_ACCEPTED);
 /* Full maintained creation sequence; no manual step skipping. */
 stage=16;status(RW("\\DiskB\\retire-progress.txt"),RW("PROGRESS retire native"));
 CHECK(16,gm_speech_engine_step(&engine)==GM_ACCEPTED&&engine.root);created=1;
 stage=17;status(RW("\\DiskB\\retire-progress.txt"),RW("PROGRESS retire native"));
 CHECK(17,gm_speech_name_borrow(&name,&borrowed)==GM_UNAVAILABLE&&!borrowed);named=0;
 stage=18;status(RW("\\DiskB\\retire-progress.txt"),RW("PROGRESS retire native"));
 CHECK(18,gm_speech_engine_step(&engine)==GM_ACCEPTED&&engine.plain);
 CHECK(19,gm_speech_engine_step(&engine)==GM_ACCEPTED&&engine.ppl);prompts=1;
 stage=38;status(RW("\\DiskB\\retire-progress.txt"),RW("PROGRESS retire native"));
 CHECK(38,gm_speech_engine_step(&engine)==GM_ACCEPTED&&engine.vad);
 stage=30;status(RW("\\DiskB\\retire-progress.txt"),RW("PROGRESS retire native"));
 CHECK(30,gm_speech_engine_step(&engine)==GM_ACCEPTED&&engine.vde);
 CHECK(31,gm_speech_engine_step(&engine)==GM_ACCEPTED&&engine.cnc);
 CHECK(32,gm_speech_engine_step(&engine)==GM_ACCEPTED);
 CHECK(33,gm_speech_engine_step(&engine)==GM_OK&&engine.phase==GM_ENGINE_READY);
 /* No SDK-created dialogue handle exists yet; never pass the root. */
 CHECK(35,gm_speech_name_borrow(&name,&borrowed)==GM_UNAVAILABLE&&!borrowed);named=0;
 CHECK(45,gm_speech_qdc_phone_main(&session)==GM_OK&&session.handle);
 CHECK(46,gm_speech_name_borrow(&name,&borrowed)==GM_OK&&borrowed);named=1;
 {const char expected[]="MainMenuVAD";GM_U32 q;for(q=0;q<sizeof expected&&borrowed[q]==expected[q];q++){}CHECK(47,q==sizeof expected);}
 CHECK(50,gm_speech_session_engine_close(&session)==GM_BUSY);
 CHECK(48,gm_speech_session_close(&session)==GM_BUSY);
 CHECK(49,gm_speech_qdc_phone_main(&session)==GM_BUSY);
 {GM_SPEECH_ENTRY entry;GM_U32 before=observed_output_samples;gm_speech_entry_init(&entry);
 CHECK(73,gm_speech_entry_phone_main(&entry,&session,1)==GM_OK&&entry.phase==GM_ENTRY_DONE&&entry.epoch==1);
 CHECK(74,observed_output_samples>before&&!observed_start&&session.phase==GM_SESSION_LIVE);
 CHECK(75,gm_speech_entry_phone_main(&entry,&session,1)==GM_BUSY);}
 {GM_U32 joined,start=GetTickCount();
 gm_speech_controller_init(&voice_controller);gm_speech_threads_ce(&worker_api);
 CHECK(125,gm_speech_controller_bind(&voice_controller,&session,&result,&worker_api)==GM_OK);
 CHECK(57,gm_speech_controller_start(&voice_controller,GM_FLOW_MENU)==GM_ACCEPTED&&voice_controller.worker.run_thread);
 CHECK(121,gm_speech_controller_start(&voice_controller,GM_FLOW_MENU)==GM_BUSY);
 CHECK(122,gm_speech_controller_acknowledge(&voice_controller)==GM_BUSY);
 CHECK(123,gm_speech_controller_start(&voice_controller,GM_FLOW_NAV)==GM_INVALID);
 while(!session.run_active&&(GM_U32)(GetTickCount()-start)<3000)Sleep(10);
 CHECK(58,session.run_active&&gm_speech_session_engine_close(&session)==GM_BUSY);
 start=GetTickCount();while(session.run_active&&(observed_frames<4||observed_returns<4)&&(GM_U32)(GetTickCount()-start)<40000)Sleep(10);stage=59;status(RW("\\DiskB\\retire-progress.txt"),RW("PROGRESS retire native"));
 CHECK(59,gm_speech_controller_cancel(&voice_controller)==GM_ACCEPTED);
 start=GetTickCount();do{joined=gm_speech_controller_poll(&voice_controller);if(joined!=GM_BUSY)break;Sleep(10);}while((GM_U32)(GetTickCount()-start)<30000);
 CHECK(60,joined==GM_OK&&voice_controller.phase==GM_VC_READY);
 run_result=voice_controller.worker.run_result;stop_result=voice_controller.worker.stop_result;
 CHECK(61,(run_result==GM_OK||run_result==GM_ACCEPTED)&&stop_result==GM_OK&&!session.run_error&&!session.stop_error&&!session.run_active&&!session.stop_active&&session.phase==GM_SESSION_LIVE);
 CHECK(124,gm_speech_controller_poll(&voice_controller)==GM_OK&&!voice_controller.worker.run_thread&&!voice_controller.worker.stop_thread);
 CHECK(62,!voice_controller.collection.thread&&voice_controller.collection.phase==GM_WORKER_JOINED);}
 CHECK(126,gm_speech_controller_bind(&voice_controller,&session,&result,&worker_api)==GM_BUSY);
 CHECK(127,voice_controller.collection.turn.phase==GM_TURN_READY&&!voice_controller.collection.turn.error);
 CHECK(117,voice_controller.collection.turn.disposition==GM_OK||voice_controller.collection.turn.disposition==GM_UNAVAILABLE);
 CHECK(118,result.phase==GM_RESULT_BOUND&&!result.handle&&!session.result_live);
 CHECK(119,gm_speech_controller_start(&voice_controller,GM_FLOW_MENU)==GM_BUSY);
 CHECK(120,gm_speech_controller_acknowledge(&voice_controller)==GM_OK&&voice_controller.phase==GM_VC_IDLE&&!voice_controller.collection.turn.frame.plan.valid&&!voice_controller.collection.turn.frame.arguments.valid);
 CHECK(65,gm_speech_result_create(&result,1)==GM_OK&&result.handle);
 CHECK(66,gm_speech_session_run(&session)==GM_BUSY);
 CHECK(67,gm_speech_result_choice(&result,&choice)==GM_OK&&choice.valid&&choice.epoch==1&&choice.length>0&&choice.length<512);
 {GM_U32 e=gm_speech_frame_from_result(&result,1,GM_FLOW_MENU,&captured_frame,&frame_scratch);
 CHECK(115,(e==GM_OK&&captured_frame.plan.valid&&captured_frame.plan.epoch==1&&captured_frame.arguments.valid&&captured_frame.arguments.epoch==1)||(e==GM_UNAVAILABLE&&!captured_frame.plan.valid&&!captured_frame.arguments.valid&&!captured_frame.arguments.mask));
 CHECK(116,!frame_scratch.valid&&!frame_scratch.count&&!frame_scratch.key[0]&&!frame_scratch.values[0][0]);}

 {GM_SPEECH_FLOW plan;GM_U32 e=gm_speech_flow_plan(&choice,1,GM_FLOW_MENU,&plan);
 CHECK(76,(e==GM_OK&&plan.valid&&plan.epoch==1&&plan.domain!=GM_FLOW_NAV)||(e==GM_UNAVAILABLE&&!plan.valid&&!plan.epoch&&!plan.event[0]&&!plan.prompt[0]&&!plan.dialogue[0]));}
 {GM_SPEECH_CHOICE fixture={1,1,7,">radio<"};GM_SPEECH_FLOW plan;
 CHECK(77,gm_speech_flow_plan(&fixture,1,GM_FLOW_MENU,&plan)==GM_OK&&plan.valid&&plan.domain==GM_FLOW_RADIO&&plan.index==48&&plan.prompt[0]=='<'&&!plan.dialogue[0]);
 fixture.length=5;fixture.choice[0]='>';fixture.choice[1]='m';fixture.choice[2]='a';fixture.choice[3]='p';fixture.choice[4]='<';fixture.choice[5]=0;
 CHECK(78,gm_speech_flow_plan(&fixture,1,GM_FLOW_MENU,&plan)==GM_UNAVAILABLE&&!plan.valid&&!plan.epoch&&!plan.event[0]&&!plan.prompt[0]&&!plan.dialogue[0]);}

 {GM_U32 slot_status=gm_speech_result_slot(&result,"s0.number",&slot_record);CHECK(71,(slot_status==GM_OK&&slot_record.valid&&slot_record.epoch==1&&!slot_record.count)||(slot_status==GM_UNAVAILABLE&&!slot_record.valid&&!slot_record.count));}
 for(i=0;i<choice.length;i++)choice_sum=choice_sum*33+(GM_U8)choice.choice[i];
 CHECK(68,gm_speech_result_close(&result)==GM_OK&&!result.handle&&!session.result_live);
 gm_speech_history_init(&history,1);
 {GM_SPEECH_CHOICE seed={1,1,22,">main_menu_with_phone<"};
 gm_speech_flow_plan(&seed,1,GM_FLOW_MENU,&history_frame.plan);history_frame.arguments.valid=1;history_frame.arguments.epoch=1;
 CHECK(90,gm_speech_history_push(&history,&history_frame)==GM_OK&&history.count==1);}

 {GM_SPEECH_CHOICE fixture={1,1,16,">telephone_help<"};GM_SPEECH_FLOW plan;GM_U32 q;const char*expected="Phone";
 CHECK(79,gm_speech_flow_plan(&fixture,1,GM_FLOW_MENU,&plan)==GM_OK);
 history_frame.plan=plan;CHECK(91,gm_speech_history_push(&history,&history_frame)==GM_OK&&history.count==2);
 CHECK(80,gm_speech_next_apply(&session,&plan,1)==GM_OK&&session.handle&&session.phase==GM_SESSION_LIVE&&!session.completed);
 borrowed=0;CHECK(81,gm_speech_name_borrow(&name,&borrowed)==GM_OK&&borrowed);
 for(q=0;q<sizeof "Phone"&&borrowed[q]==expected[q];q++){}CHECK(85,q==sizeof "Phone");}
 {GM_SPEECH_CHOICE fixture={1,1,13,">dial_number<"};GM_SPEECH_FLOW plan;GM_U32 q;const char*expected="DialogDialNumber";
 CHECK(82,gm_speech_flow_plan(&fixture,1,GM_FLOW_MENU,&plan)==GM_OK);
 history_frame.plan=plan;CHECK(92,gm_speech_history_push(&history,&history_frame)==GM_OK&&history.count==3);
 CHECK(83,gm_speech_next_apply(&session,&plan,1)==GM_OK&&session.handle&&session.phase==GM_SESSION_LIVE&&!session.completed);
 borrowed=0;CHECK(84,gm_speech_name_borrow(&name,&borrowed)==GM_OK&&borrowed);
 for(q=0;q<sizeof "DialogDialNumber"&&borrowed[q]==expected[q];q++){}CHECK(86,q==sizeof "DialogDialNumber");}

 {GM_U32 q=0;for(i=0;i<choice.length;i++)q=q*33+(GM_U8)choice.choice[i];CHECK(69,q==choice_sum&&choice.choice[choice.length]==0);}
 CHECK(93,gm_speech_history_restore(&history,1,1,&restored)==GM_OK&&history.count==2&&restored.plan.index==29);
 CHECK(94,gm_speech_next_apply(&session,&restored.plan,1)==GM_OK);
 {const char*expected="Phone";GM_U32 q;borrowed=0;CHECK(95,gm_speech_name_borrow(&name,&borrowed)==GM_OK&&borrowed);
 for(q=0;q<sizeof "Phone"&&borrowed[q]==expected[q];q++){}CHECK(96,q==sizeof "Phone");}
 CHECK(97,gm_speech_history_restore(&history,1,0,&restored)==GM_OK&&history.count==2&&restored.plan.index==29);
 CHECK(98,gm_speech_next_apply(&session,&restored.plan,1)==GM_OK);
 {const char*expected="Phone";GM_U32 q;borrowed=0;CHECK(99,gm_speech_name_borrow(&name,&borrowed)==GM_OK&&borrowed);
 for(q=0;q<sizeof "Phone"&&borrowed[q]==expected[q];q++){}CHECK(100,q==sizeof "Phone");}
 CHECK(101,gm_speech_render_prepare(&restored,1,&rendered)==GM_OK&&rendered.valid&&rendered.epoch==1&&rendered.count==1&&rendered.segments[0].type==GM_SAY_PROMPT);
 {GM_SPEECH_CHOICE fixture={1,1,16,">s.AM_frequency<"};GM_U32 q;const char*expected="<F_AM_frequency_(d.00)>";
 gm_speech_flow_plan(&fixture,1,GM_FLOW_MENU,&history_frame.plan);
 history_frame.arguments.mask=1;history_frame.arguments.lengths[0]=5;history_frame.arguments.values[0][0]='9';history_frame.arguments.values[0][1]=' ';history_frame.arguments.values[0][2]='1';history_frame.arguments.values[0][3]='0';history_frame.arguments.values[0][4]='0';history_frame.arguments.values[0][5]=0;
 CHECK(102,gm_speech_render_prepare(&history_frame,1,&rendered)==GM_OK&&rendered.count==1&&rendered.segments[0].count==1);
 for(q=0;q<sizeof "<F_AM_frequency_(d.00)>"&&rendered.segments[0].text[q]==expected[q];q++){}CHECK(103,q==sizeof "<F_AM_frequency_(d.00)>"&&rendered.segments[0].slots[0][0]=='9'&&rendered.segments[0].slots[0][1]=='0'&&rendered.segments[0].slots[0][2]=='0'&&!rendered.segments[0].slots[0][3]);
 {GM_U32 before=observed_output_samples;gm_speech_play_init(&playback);
 CHECK(107,gm_speech_play_frame(&playback,&session,&history_frame,1)==GM_OK&&playback.phase==GM_PLAY_DONE&&playback.completed==1&&session.phase==GM_SESSION_LIVE);
 CHECK(108,observed_output_samples>before&&!output.failed);
 CHECK(109,gm_speech_play_frame(&playback,&session,&history_frame,1)==GM_BUSY);
 CHECK(110,gm_speech_play_clear(&playback)==GM_OK);}
 history_frame.arguments.mask=0;history_frame.arguments.lengths[0]=0;history_frame.arguments.values[0][0]=0;
 CHECK(104,gm_speech_render_prepare(&history_frame,1,&rendered)==GM_UNAVAILABLE&&!rendered.valid&&!rendered.epoch&&!rendered.count);}
 {GM_SPEECH_CHOICE fixture={1,1,15,">s.XM_category<"};GM_U32 before=observed_output_samples;
 CHECK(111,gm_speech_flow_plan(&fixture,1,GM_FLOW_MENU,&history_frame.plan)==GM_OK);
 history_frame.arguments.mask=1;history_frame.arguments.lengths[0]=4;history_frame.arguments.values[0][0]='J';history_frame.arguments.values[0][1]='a';history_frame.arguments.values[0][2]='z';history_frame.arguments.values[0][3]='z';history_frame.arguments.values[0][4]=0;
 CHECK(112,gm_speech_play_frame(&playback,&session,&history_frame,1)==GM_OK&&playback.phase==GM_PLAY_DONE&&playback.completed==2);
 CHECK(113,observed_output_samples>before&&!output.failed);
 CHECK(114,gm_speech_play_clear(&playback)==GM_OK);}
 gm_speech_history_clear(&history);
 CHECK(36,command_count==0&&!generic.failed&&!vde.failed&&!events.failed);
 CHECK(20,gm_speech_library_close(&library)==GM_BUSY&&gm_speech_assets_clear(&assets)==GM_BUSY);
 gm_speech_prompts_revoke(&generic);gm_speech_dialogue_revoke(&policy);gm_speech_events_revoke(&events);gm_speech_vde_revoke(&vde);gm_speech_vad_revoke(&vad);
 gm_speech_name_revoke(&name);gm_speech_input_revoke(&input);gm_speech_output_revoke(&output);
 CHECK(21,gm_input_close(&input.capture)==GM_OK&&gm_pcm_close(&output.playback)==GM_OK);
 CHECK(128,gm_speech_controller_shutdown(&voice_controller)==GM_OK&&voice_controller.phase==GM_VC_QUIESCED&&!session.armed);
 gm_speech_retire_init(&retirement);
 CHECK(129,gm_speech_retire_start(&retirement,&voice_controller)==GM_ACCEPTED);
 CHECK(130,gm_speech_retire_start(&retirement,&voice_controller)==GM_BUSY);
 CHECK(131,gm_speech_retire_clear(&retirement)==GM_BUSY);
 {GM_U32 e,start=GetTickCount();do{e=gm_speech_retire_poll(&retirement);if(e!=GM_BUSY)break;Sleep(10);}while((GM_U32)(GetTickCount()-start)<15000);
 CHECK(51,e==GM_OK&&retirement.phase==GM_WORKER_JOINED&&retirement.step==5&&!retirement.thread&&!session.handle);}
 CHECK(132,gm_speech_retire_clear(&retirement)==GM_OK&&retirement.phase==GM_WORKER_EMPTY);
 {GM_U32 token=1;CHECK(52,gm_speech_session_current(&session,&token)==GM_UNAVAILABLE&&!token);}
 CHECK(22,engine.phase==GM_ENGINE_EMPTY&&!assets.pinned);
 CHECK(42,gm_speech_input_sdk_release(&input)==GM_OK);
 CHECK(39,gm_speech_vad_clear(&vad)==GM_OK);
 CHECK(70,result.phase==GM_RESULT_EMPTY&&!session.result_owner);
 CHECK(53,session.phase==GM_SESSION_EMPTY&&!session.module);
 CHECK(23,gm_speech_name_close(&name)==GM_OK&&gm_speech_library_close(&library)==GM_OK);
 CHECK(63,CloseHandle(session_gate));
 CHECK(24,gm_speech_services_clear(&services)==GM_OK&&gm_speech_assets_clear(&assets)==GM_OK&&gm_factory_owners_absent());
 CHECK(72,observed_open&&observed_start&&observed_frames>=4&&observed_returns>=4&&observed_samples);
 stage=0;status(RW("\\DiskB\\retire-result.txt"),RW("PASS retire native"));CloseHandle(microphone);CloseHandle(audio);CloseHandle(voice);ExitThread(0);return;
failed:status(RW("\\DiskB\\retire-result.txt"),RW("FAIL retire native"));ExitThread(8);
}

