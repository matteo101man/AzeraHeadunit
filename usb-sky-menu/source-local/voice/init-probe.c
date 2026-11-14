/* Standalone initialization-only CE probe. Never loads or modifies OEM handles.
 * All supplied assets are opened read-only. No microphone, speaker, IPC or
 * persistent model/lex/profile writes. Not part of the car package.
 */
typedef unsigned long U32;typedef unsigned short W;typedef void *H;
extern H LoadLibraryW(const W *);
extern H GetProcAddressW(H,const W *);
extern int FreeLibrary(H);
extern U32 GetLastError(void);
extern void Sleep(U32);
extern H CreateFileW(const W *,U32,U32,void *,U32,U32,H);
extern U32 GetFileSize(H,U32 *);
extern int ReadFile(H,void *,U32,U32 *,void *);
extern int CloseHandle(H);
extern int WriteFile(H,const void *,U32,U32 *,void *);
extern U32 SetFilePointer(H,long,long *,U32);
extern int FlushFileBuffers(H);
extern int CreateDirectoryW(const W *,void *);
extern void OutputDebugStringW(const W *);
extern H CreateThread(void *,U32,U32 (*)(void *),void *,U32,U32 *);
extern U32 WaitForSingleObject(H,U32);
extern U32 SuspendThread(H);
extern U32 ResumeThread(H);
extern int GetThreadContext(H,void *);
extern void ExitThread(U32);
extern U32 GetProcessIdOfThread(H);
extern H OpenProcess(U32,int,U32);
extern int TerminateProcess(H,U32);
extern int ReadProcessMemory(H,const void *,void *,U32,U32 *);
#define L(s) ((const W*)L##s)
extern U32 GetTickCount(void);
extern W*GetCommandLineW(void);
extern H CreateFileMappingW(H,void*,U32,U32,U32,const W*);
extern void*MapViewOfFile(H,U32,U32,U32,U32);
extern int UnmapViewOfFile(void*);
extern void InitializeCriticalSection(void*);
extern void EnterCriticalSection(void*);
extern void LeaveCriticalSection(void*);
extern void DeleteCriticalSection(void*);
extern H GetModuleHandleW(const W*);

/* Runtime logging defaults ON with the known CE USB mount, OFF without it.
 * A manual disable marker overrides USB presence. No writes during probing. */
extern U32 GetLastError(void);
static int gm_logging;
static U32(*gm_usb_attr)(const W*);
__attribute__((used,noinline)) static int gm_usb_present(void){U32 a;if(!gm_usb_attr)return 0;a=gm_usb_attr(L("\\DiskB"));return a!=0xffffffffu&&(a&16)!=0;}
static void gm_config(void){
 H c=GetModuleHandleW(L("coredll.dll"));U32 a;gm_logging=0;gm_usb_attr=0;
 if(!c)return;gm_usb_attr=(void*)GetProcAddressW(c,L("GetFileAttributesW"));
 if(!gm_usb_present())return;a=gm_usb_attr(L("\\DiskA3\\GMarket-v2\\Logging.disabled"));if(a==0xffffffffu){U32 e=GetLastError();gm_logging=e==2||e==3;}
}


#include "voice-shared.h"
static VoiceShared*voice;static volatile U32 private_cancel;
static U32 dialog_lock[16];static volatile U32 run_active,run_generation,run_dropped;
static int(*stop_dialog)(void*);
#include "live-audio.c"
#define INIT_TIMEOUT_MS 60000
static U32 trace_seen,context_ok,context_sp,context_lr,context_pc,context_psr,cnc_address;
static U32 context_r4,context_r5,context_r6,context_r7,context_r8,context_fp,stack_ok,stack_bytes;
static U32 private_stack[64];
static U32 private_context[128] __attribute__((aligned(8)));
static volatile U32 private_trace_guard[2]={0x4e505250u,0x48595256u};
static U32 complete=0;
static U32 stage=1,status=0,ready=0,callback_errors=0,os_error=0,callback_id=0,callback_arg=0,callback_result=0;
/* Original ARM parsers consume word headers; internal boolean packing must
 * never make external binary asset buffers byte-aligned. */
static unsigned char config[131072] __attribute__((aligned(8)));
static unsigned char prompts[262144] __attribute__((aligned(8)));
static unsigned char profile[131072] __attribute__((aligned(8)));
static unsigned char dsm[131072] __attribute__((aligned(8)));
static unsigned char private_profile[262144] __attribute__((aligned(8)));
static unsigned char private_dsm[262144] __attribute__((aligned(8)));
static U32 profile_count,dsm_count;

static OfflinePCM private_pcm;
static U32 stamp=0x4e505242;
static void *pak,*ppl_empty,*ppl_prompts,*cnc,*dialog;
static H dll,dependencies[5];
static W diagnostic_path[128];
static void write_diagnostic(const W *out,U32 count){if(!gm_logging||!gm_usb_present())return;
 OutputDebugStringW(out);
 {H file=CreateFileW(diagnostic_path,0x40000000,3,0,4,0,0);U32 written;
 if(file!=(H)-1){SetFilePointer(file,0,0,2);WriteFile(file,out,count*2,&written,0);FlushFileBuffers(file);CloseHandle(file);}}
}
static void log_status(void) {if(!gm_logging||!gm_usb_present())return;
 W out[640];const char *text="NuanceInitProbe stage=";U32 i=0,j,v;
 while(text[i]){out[i]=(W)text[i];i++;}
 v=stage;for(j=0;j<8;j++){U32 n=(v>>((7-j)*4))&15;out[i++]=(W)(n<10?'0'+n:'A'+n-10);}
 text=" status=";j=0;while(text[j])out[i++]=(W)text[j++];
 v=status;for(j=0;j<8;j++){U32 n=(v>>((7-j)*4))&15;out[i++]=(W)(n<10?'0'+n:'A'+n-10);}
 text=" callback_errors=";j=0;while(text[j])out[i++]=(W)text[j++];
 out[i++]=(W)('0'+(callback_errors<10?callback_errors:9));
 text=" os_error=";j=0;while(text[j])out[i++]=(W)text[j++];
 v=os_error;for(j=0;j<8;j++){U32 n=(v>>((7-j)*4))&15;out[i++]=(W)(n<10?'0'+n:'A'+n-10);}
 {const char *labels[3]={" cb_id="," cb_arg="," cb_result="};U32 values[3]={callback_id,callback_arg,callback_result},k;
 for(k=0;k<3;k++){text=labels[k];j=0;while(text[j])out[i++]=(W)text[j++];v=values[k];for(j=0;j<8;j++){U32 n=(v>>((7-j)*4))&15;out[i++]=(W)(n<10?'0'+n:'A'+n-10);}}}
 {const char *labels[6]={" ctx_ok="," ctx_sp="," ctx_lr="," ctx_pc="," ctx_psr="," cnc_pc="};U32 values[6]={context_ok,context_sp,context_lr,context_pc,context_psr,cnc_address},k;
 for(k=0;k<6;k++){text=labels[k];j=0;while(text[j])out[i++]=(W)text[j++];v=values[k];for(j=0;j<8;j++){U32 n=(v>>((7-j)*4))&15;out[i++]=(W)(n<10?'0'+n:'A'+n-10);}}}
 {const char *labels[8]={" r4="," r5="," r6="," r7="," r8="," fp="," stack_ok="," stack_bytes="};U32 values[8]={context_r4,context_r5,context_r6,context_r7,context_r8,context_fp,stack_ok,stack_bytes},k;
 for(k=0;k<8;k++){text=labels[k];j=0;while(text[j])out[i++]=(W)text[j++];v=values[k];for(j=0;j<8;j++){U32 n=(v>>((7-j)*4))&15;out[i++]=(W)(n<10?'0'+n:'A'+n-10);}}}
 text=" ready=";j=0;while(text[j])out[i++]=(W)text[j++];out[i++]=(W)('0'+(ready?1:0));
 {const char *labels[4]={" guard0="," guard1="," guard_va="," stage_va="};U32 values[4]={private_trace_guard[0],private_trace_guard[1],(U32)&private_trace_guard[0],(U32)&stage},k;
 for(k=0;k<4;k++){text=labels[k];j=0;while(text[j])out[i++]=(W)text[j++];v=values[k];for(j=0;j<8;j++){U32 n=(v>>((7-j)*4))&15;out[i++]=(W)(n<10?'0'+n:'A'+n-10);}}}
 {const char *labels[2]={" pcm_position="," pcm_count="};U32 values[2]={private_pcm.position,private_pcm.count},k;
 for(k=0;k<2;k++){text=labels[k];j=0;while(text[j])out[i++]=(W)text[j++];v=values[k];for(j=0;j<8;j++){U32 n=(v>>((7-j)*4))&15;out[i++]=(W)(n<10?'0'+n:'A'+n-10);}}}
 text=" main_complete=";j=0;while(text[j])out[i++]=(W)text[j++];
 v=complete;for(j=0;j<8;j++){U32 n=(v>>((7-j)*4))&15;out[i++]=(W)(n<10?'0'+n:'A'+n-10);}
 out[i++]=10;out[i]=0;
 write_diagnostic(out,i);
}
static void log_private_stack(void){U32 row,j,k,i,v;W out[128];
 for(row=0;row<stack_bytes/4;row+=8){const char *label="NuanceInitStack +";i=0;while(label[i]){out[i]=(W)label[i];i++;}v=row*4;
  for(j=0;j<8;j++){U32 n=(v>>((7-j)*4))&15;out[i++]=(W)(n<10?'0'+n:'A'+n-10);}out[i++]=58;
  for(k=0;k<8&&row+k<stack_bytes/4;k++){out[i++]=32;v=private_stack[row+k];for(j=0;j<8;j++){U32 n=(v>>((7-j)*4))&15;out[i++]=(W)(n<10?'0'+n:'A'+n-10);}}
  out[i++]=10;out[i]=0;write_diagnostic(out,i);
 }
}
static int snapshot_private_worker(H thread){U32 i,prior;H process;
 for(i=0;i<128;i++)private_context[i]=0;private_context[0]=0x41;
 prior=SuspendThread(thread);if(prior==0xffffffffu){os_error=GetLastError();log_status();return 1;}
 context_ok=(U32)(GetThreadContext(thread,private_context)!=0);
 if(context_ok){context_sp=private_context[14];context_lr=private_context[15];context_pc=private_context[16];context_psr=private_context[17];
 context_r4=private_context[5];context_r5=private_context[6];context_r6=private_context[7];context_r7=private_context[8];context_r8=private_context[9];context_fp=private_context[12];
 stack_bytes=0;stack_ok=0;
 if(context_sp&&context_sp<=0xfffffeffu){process=OpenProcess(0x10,0,GetProcessIdOfThread(thread));
 if(process){stack_ok=(U32)(ReadProcessMemory(process,(const void *)context_sp,private_stack,sizeof(private_stack),&stack_bytes)!=0);if(!stack_ok)os_error=GetLastError();CloseHandle(process);}else os_error=GetLastError();}
 if(stack_bytes>sizeof(private_stack)){stack_ok=0;stack_bytes=0;}
 }
 else os_error=GetLastError();
 /* Resume before logger/file calls: target may own a library lock. */
 if(ResumeThread(thread)==0xffffffffu){os_error=GetLastError();context_ok=0;return 0;}
 log_status();if(stack_bytes)log_private_stack();return 1;
}
static int trace_input(U32 id,U32 arg,int result){callback_id=id;callback_arg=arg;callback_result=(U32)result;if(!(trace_seen&(1u<<id))){trace_seen|=1u<<id;log_status();}return result;}
/* Actual SpeechPAK input bridge supplies a HANDLE cell, not the userdata.
 * Keep the cell and all PCM state private to this standalone process. */
static OfflinePCM *from_cell(OfflinePCM *cell){return cell?*(OfflinePCM **)cell:0;}
static int ProbeOpen(OfflinePCM *cell,U32 rate){int r=OfflineOpen(&private_pcm,rate);if(!cell)r=1;if(!r)*(OfflinePCM **)cell=&private_pcm;return trace_input(1,rate,r);}
static int ProbeClose(OfflinePCM *cell){OfflinePCM *p=from_cell(cell);int r=p?OfflineClose(p):0;if(cell)*(OfflinePCM **)cell=0;return trace_input(2,0,r);}
static int ProbeStart(OfflinePCM *p){return trace_input(3,0,OfflineStart(from_cell(p)));}
static int ProbeGet(OfflinePCM *p,const S16 **pcm,U32 *samples){int r=OfflineGetFrame(from_cell(p),pcm,samples);if(!r&&samples&&*samples)Sleep(0);return trace_input(4,samples?*samples:0,r);}
static int ProbeReturn(OfflinePCM *p,const S16 *pcm){return trace_input(5,0,OfflineReturnFrame(from_cell(p),pcm));}
static int ProbeHas(OfflinePCM *p){return trace_input(6,0,OfflineHasFrame(from_cell(p)));}
static int ProbeStop(OfflinePCM *p){return trace_input(7,0,OfflineStop(from_cell(p)));}
static U32 load(const W *path,void *buf,U32 cap) {
 H f=CreateFileW(path,0x80000000,3,0,3,0,0);U32 n=0,got=0;
 if(f==(H)-1)return 0;n=GetFileSize(f,0);
 if(!n||n>cap||!ReadFile(f,buf,n,&got,0)||got!=n)n=0;
 CloseHandle(f);return n;
}
static int save_bytes(int which,U32 total,U32 first,const void *src,U32 size) {
 unsigned char *dst=which?private_dsm:private_profile;
 U32 *count=which?&dsm_count:&profile_count;U32 i;
 if(first)*count=0;
 if(total>262144||size>262144-*count||(size&&!src)){callback_errors++;return 1;}
 for(i=0;i<size;i++)dst[*count+i]=((const unsigned char *)src)[i];
 *count+=size;return 0;
}
static int SaveDSM(void *ctx,U32 total,U32 first,const void *data,U32 bytes) { (void)ctx;return save_bytes(1,total,first,data,bytes); }
static int SaveProfile(void *ctx,U32 total,U32 first,const void *data,U32 bytes) { (void)ctx;return save_bytes(0,total,first,data,bytes); }
static int LoadLex(void *ctx,const char *name,void **out) { (void)ctx;(void)name;if(!out)return 1;*out=0;return 0; }
static int SaveLex(void *ctx,const char *name,U32 total,U32 first,U32 bytes,const void *data) {
 (void)ctx;(void)name;(void)total;(void)first;(void)bytes;(void)data;return 0;
}
static int ReleaseLex(void) { return 0; }
static int Quiet(void *a,U32 b,U32 c,U32 d) {(void)a;(void)b;(void)c;(void)d;return 0;}
static int QuietPut(void *ctx,const void *data,U32 bytes) {(void)ctx;(void)data;return trace_input(11,bytes,0);}
static int Out0(void *ctx,U32 rate){(void)ctx;return trace_input(8,rate,rate?0:1);}static int Out1(void){return trace_input(9,0,0);}
static int Out2(void){return trace_input(10,0,0);}static int Out4(void){return trace_input(12,0,0);}
static int Out5(void){return trace_input(13,0,0);}static int Out6(void){return trace_input(14,0,0);}
typedef struct {U32 size;void *ctx;int (*dsm)(void *,U32,U32,const void *,U32);int (*profile)(void *,U32,U32,const void *,U32);int (*load)(void *,const char *,void **);int (*save)(void *,const char *,U32,U32,U32,const void *);int (*release)(void);} Persistence;
typedef struct {U32 size;void *ctx;void *fn[7];} RawCallbacks;
typedef int (*CreatePAK)(const void *,U32,const void *,U32,const void *,U32,const Persistence *,const InputCallbacks *,const RawCallbacks *,void *,void **);
typedef int (*CreateCNC)(void *,const void *,U32,const RawCallbacks *,const RawCallbacks *,const RawCallbacks *,void **);
typedef int (*CreatePPL)(void *,const void *,U32,void **);
typedef int (*HandleAPI)(void *);
typedef int (*CloseAPI)(void **);
typedef int (*AddAPI)(void *,const char *,const char **,U32);
typedef int (*DialogAPI)(void *,const char *,void **);
#include "voice-result.h"
static void voice_diagnostic(const char*label,U32 value){if(!gm_logging||!gm_usb_present())return;W out[96] __attribute__((aligned(8)));U32 i=0,j;const char*prefix="VoiceDiagnostic ";while(*prefix)out[i++]=(W)*prefix++;while(*label&&i<75)out[i++]=(W)*label++;out[i++]='=';for(j=0;j<8;j++){U32 n=(value>>(28-j*4))&15;out[i++]=(W)(n<10?'0'+n:'A'+n-10);}out[i++]=10;out[i]=0;write_diagnostic(out,i);}
static U32 worker(void *unused) {
 U32 nc,np,nprofile,ndsm;InputCallbacks input;
 Persistence persist;RawCallbacks output,callbacks16,callbacks24,callbacks12;
 CreatePAK create_pak;CreateCNC create_cnc;CreatePPL create_ppl;HandleAPI reset,commit;
 AddAPI add;DialogAPI create_dialog;CloseAPI close_pak,close_ppl,close_dev,close_dialog;
 const char **words=voice_words;U32 i;(void)unused;(void)stamp;log_status();
 nc=load(L"\\DiskA\\Application\\ASR\\Nuance\\SpeechPAK\\data\\ENU\\speechpak\\cnc\\utf8lew2config.bin",config,sizeof(config));
 np=load(L"\\DiskA\\Application\\ASR\\Nuance\\SpeechPAK\\data\\ENU\\speechpak\\cnc\\utf8leprompts.bin",prompts,sizeof(prompts));
 if(!nc||!np){status=1;goto done;}
 nprofile=load(L"\\DiskA3\\ASR\\myprofile.bin",profile,sizeof(profile));
 ndsm=load(L"\\DiskA\\Application\\ASR\\Nuance\\SpeechPAK\\mydsm.bin",dsm,sizeof(dsm));
 /* Dependency loads are read-only, scoped to this private process. */
 {static const W *paths[5]={
 L"\\DiskA\\Application\\ASR\\Nuance\\SpeechPAK\\vocon3200rsrc.dll",
 L"\\DiskA\\Application\\ASR\\Nuance\\SpeechPAK\\comrsrc.dll",
 L"\\DiskA\\Application\\ASR\\Nuance\\SpeechPAK\\combrk.dll",
 L"\\DiskA\\Application\\ASR\\Nuance\\SpeechPAK\\rssoloapi.dll",
 L"\\DiskA\\Application\\ASR\\Nuance\\SpeechPAK\\vocon3200api.dll"};
 for(i=0;i<5;i++){stage=0x21+i;log_status();dependencies[i]=LoadLibraryW(paths[i]);if(!dependencies[i]){os_error=GetLastError();status=2;goto done;}}}
 stage=2;log_status();dll=LoadLibraryW(L"\\DiskA\\Application\\ASR\\Nuance\\SpeechPAK\\speechpak_hyundai_api.dll");
 if(!dll){os_error=GetLastError();status=2;goto done;}
 create_pak=(CreatePAK)GetProcAddressW(dll,L"lhs_CreateSpeechPAK");create_cnc=(CreateCNC)GetProcAddressW(dll,L"lhs_pakCreateCnc");
 create_ppl=(CreatePPL)GetProcAddressW(dll,L"lhs_pakCreatePpl");close_ppl=(CloseAPI)GetProcAddressW(dll,L"lhs_pakPplClose");
 cnc_address=(U32)create_cnc;
 reset=(HandleAPI)GetProcAddressW(dll,L"lhs_pakDevResetSlots");commit=(HandleAPI)GetProcAddressW(dll,L"lhs_pakDevCommitChangesToSlots");
 add=(AddAPI)GetProcAddressW(dll,L"lhs_pakDevAddWordsToSlot");create_dialog=(DialogAPI)GetProcAddressW(dll,L"lhs_pakDevCreateDialog");
 close_pak=(CloseAPI)GetProcAddressW(dll,L"lhs_pakClose");close_dev=(CloseAPI)GetProcAddressW(dll,L"lhs_pakDevClose");close_dialog=(CloseAPI)GetProcAddressW(dll,L"lhs_pakDlgClose");
 if(!create_pak||!create_cnc||!create_ppl||!close_ppl||!reset||!commit||!add||!create_dialog||!close_pak||!close_dev||!close_dialog){status=3;goto done;}
 private_pcm.count=VOICE_CAPACITY;private_pcm.position=private_pcm.held=private_pcm.started=private_pcm.opened=0;OfflineCallbacks(&input,&private_pcm);
 input.open=ProbeOpen;input.close=ProbeClose;input.start=ProbeStart;input.get=ProbeGet;input.giveback=ProbeReturn;input.has=ProbeHas;input.stop=ProbeStop;
 persist.size=28;persist.ctx=0;persist.dsm=SaveDSM;persist.profile=SaveProfile;persist.load=LoadLex;persist.save=SaveLex;persist.release=ReleaseLex;
 output.size=36;output.ctx=0;output.fn[0]=(void *)Out0;output.fn[1]=(void *)Out1;output.fn[2]=(void *)Out2;output.fn[3]=(void *)QuietPut;output.fn[4]=(void *)Out4;output.fn[5]=(void *)Out5;output.fn[6]=(void *)Out6;
 callbacks16.size=16;callbacks16.ctx=0;callbacks24.size=24;callbacks24.ctx=0;callbacks12.size=12;callbacks12.ctx=0;
 for(i=0;i<7;i++){callbacks16.fn[i]=(void *)Quiet;callbacks24.fn[i]=(void *)Quiet;callbacks12.fn[i]=0;}
 stage=3;log_status();status=(U32)create_pak(config,nc,nprofile?profile:0,nprofile,ndsm?dsm:0,ndsm,&persist,&input,&output,0,&pak);log_status();
 if(!status&&!pak)status=7;if(status)goto cleanup;
 /* Match factory44FCC/44FEC. PromptsPPL sets PAK's output rate via its
  * public initializer before CNC constructs an output interface. NoPlay/Speak. */
 stage=0x31;log_status();status=(U32)create_ppl(pak,0,0,&ppl_empty);if(!status&&!ppl_empty)status=7;log_status();if(status)goto cleanup;
 stage=0x32;log_status();status=(U32)create_ppl(pak,prompts,np,&ppl_prompts);if(!status&&!ppl_prompts)status=7;log_status();if(status)goto cleanup;
 stage=4;log_status();status=(U32)create_cnc(pak,prompts,np,&callbacks16,&callbacks24,&callbacks12,&cnc);if(!status&&!cnc)status=7;log_status();if(status)goto cleanup;
 stage=8;status=(U32)create_dialog(cnc,"LineSelUser",&dialog);if(!status&&!dialog)status=7;log_status();
 if(status)goto cleanup;
 stage=5;status=(U32)reset(cnc);if(status)goto cleanup;
 
 stage=6;status=(U32)add(cnc,"s.line_userselection",words,sizeof(voice_words)/sizeof(voice_words[0]));log_status();if(status)goto cleanup;
 stage=7;status=(U32)commit(cnc);log_status();if(status)goto cleanup;

 if(!status&&pak&&ppl_empty&&ppl_prompts&&cnc&&dialog&&!callback_errors){stage=9;ready=1;log_status();}

 if(ready){HandleAPI run_dialog=(HandleAPI)GetProcAddressW(dll,L"lhs_pakDlgRun");
 int(*make_result)(void*,void**)=(void*)GetProcAddressW(dll,L"lhs_pakDlgCreateResult");
 int(*choice_result)(void*,const char**)=(void*)GetProcAddressW(dll,L"lhs_pakResBorrowUserChoice");
 int(*slot_result)(void*,const char*,const char***,U32*)=(void*)GetProcAddressW(dll,L"lhs_pakResBorrowSlotStringValue");
 CloseAPI close_result=(CloseAPI)GetProcAddressW(dll,L"lhs_pakResClose");U32 armed=0,summary_at=0;
 stop_dialog=(HandleAPI)GetProcAddressW(dll,L"lhs_pakDlgStop");
 if(!run_dialog||!stop_dialog||!make_result||!choice_result||!slot_result||!close_result){status=3;goto cleanup;}
 voice->read_index=voice->write_index;
 while(voice_alive()) {void*result=0;const char*choice=0;const char**values=0;U32 count=0,j,now,run_started;W text[320];
  if(!voice->capture){voice->state=3;voice->read_index=voice->write_index;armed=0;voice->armed_until=0;Sleep(50);continue;}
  voice->state=2;stage=10;
  EnterCriticalSection(dialog_lock);run_dropped=voice->dropped;run_generation++;run_active=1;LeaveCriticalSection(dialog_lock);
  run_started=GetTickCount();status=(U32)run_dialog(dialog);
  EnterCriticalSection(dialog_lock);run_active=0;LeaveCriticalSection(dialog_lock);
  voice->dialogs++;now=GetTickCount();
  if(!voice_alive()){status=0;break;}
  if(!voice->capture||voice->dropped!=private_pcm.dropped){voice->read_index=voice->write_index;armed=0;status=0;Sleep(50);continue;}
  if(status){voice->state=4;voice->error=status;log_status();break;}
  status=(U32)make_result(dialog,&result);if(status||!result){if(result)close_result(&result);break;}
  status=(U32)choice_result(result,&choice);
  voice_diagnostic("dialog_ms",now-run_started);voice_diagnostic("pcm_dropped",voice->dropped);
  if(!status&&choice){for(j=0;j<300&&choice[j];j++)text[j]=(W)(unsigned char)choice[j];text[j++]=10;text[j]=0;write_diagnostic(text,j);}
  if(!status&&ascii_equal(choice,">s.line_userselection<"))status=(U32)slot_result(result,"s.line_userselection",&values,&count);
  if(!status&&ascii_equal(choice,">s.line_userselection<"))voice_diagnostic("semantic_slot_count",count);
  if(!status&&count==1&&values&&values[0]) {
   for(j=0;j<300&&values[0][j];j++)text[j]=(W)(unsigned char)values[0][j];text[j++]=10;text[j]=0;write_diagnostic(text,j);
   if(ascii_equal(values[0],"hey jarvis")||ascii_equal(values[0],"HEY JARVIS")){
    voice->last_wake=now;voice->wakes++;voice->accepted++;armed=now;voice->armed_until=now+10000;voice_diagnostic("wake_accepted",voice->wakes);
   }else if(armed&&now-armed<=10000&&voice->armed_until&&(U32)(voice->armed_until-now)<=10000){U32 cmd=voice_result_command(values[0]);if(cmd){voice->command_id=cmd;voice->commands++;voice->accepted++;armed=0;voice->armed_until=0;voice_diagnostic("command_accepted",cmd);}}
   else voice_diagnostic("command_ignored_not_armed",1);

  }
  {U32 e=(U32)close_result(&result);if(e&&!status)status=e;}
  if(status){voice->state=4;voice->error=status;log_status();break;}
  if(now-summary_at>=10000){summary_at=now;stage=15;log_status();}
 }
 }

 cleanup:
 {U32 result;
 if(dialog){result=(U32)close_dialog(&dialog);if(result&&!status)status=result;}
 if(cnc){result=(U32)close_dev(&cnc);if(result&&!status)status=result;}
 if(ppl_prompts){result=(U32)close_ppl(&ppl_prompts);if(result&&!status)status=result;}
 if(ppl_empty){result=(U32)close_ppl(&ppl_empty);if(result&&!status)status=result;}
 if(pak){result=(U32)close_pak(&pak);if(result&&!status)status=result;}
 if(status)ready=0;}
 done:log_status();if(dll)FreeLibrary(dll);for(i=5;i>0;i--)if(dependencies[i-1])FreeLibrary(dependencies[i-1]);return status;
}
static U32 parse_session(void){const W*s=GetCommandLineW();U32 value=0,n=0;while(*s){if(s[0]=='-'&&s[1]=='-'&&s[2]=='s'){while(*s&&*s!=' ')s++;while(*s==' ')s++;break;}s++;}while(n<8){W c=*s++;U32 d=c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:99;if(d>15)return 0;value=value*16+d;n++;}return value;}
void CollectorEntry(void){U32 session=parse_session(),id,started=GetTickCount(),cancel_at=0,stopped_generation=0;H mapping,thread,diagnostic;W name[64];U32 written,j,n;
 if(!session){ExitThread(1);return;}voice_map_name(name,session);
 mapping=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(VoiceShared),name);
 if(!mapping||GetLastError()!=183){if(mapping)CloseHandle(mapping);ExitThread(2);return;}
 voice=(VoiceShared*)MapViewOfFile(mapping,0xf001f,0,0,sizeof(VoiceShared));
 if(!voice||voice->magic!=VOICE_MAGIC||voice->version!=1||voice->session!=session||!voice_alive()){if(voice)UnmapViewOfFile(voice);CloseHandle(mapping);ExitThread(3);return;}
 {const W*prefix=L"\\DiskA3\\GMarket-v2\\Logs\\Azera-voice-";const W*hex=L"0123456789ABCDEF";for(n=0;prefix[n];n++)diagnostic_path[n]=prefix[n];for(j=0;j<8;j++)diagnostic_path[n++]=hex[(session>>(28-j*4))&15];prefix=L".txt";for(j=0;prefix[j];j++)diagnostic_path[n++]=prefix[j];diagnostic_path[n]=0;}
 gm_config();if(gm_logging){diagnostic=CreateFileW(diagnostic_path,0x40000000,1,0,1,0,0);
 if(diagnostic!=(H)-1){U32 bom=0xfeff;if(!WriteFile(diagnostic,&bom,2,&written,0)||written!=2||!FlushFileBuffers(diagnostic))gm_logging=0;CloseHandle(diagnostic);}else gm_logging=0;}

 InitializeCriticalSection(dialog_lock);voice->state=1;log_status();thread=CreateThread(0,0,worker,0,0,&id);
 if(!thread){voice->state=4;voice->error=GetLastError();UnmapViewOfFile(voice);CloseHandle(mapping);ExitThread(4);return;}
 while(WaitForSingleObject(thread,250)!=0){U32 now=GetTickCount();
  if(!voice_alive()&&!private_cancel){private_cancel=1;cancel_at=now;}
  EnterCriticalSection(dialog_lock);
  if(run_active&&stopped_generation!=run_generation&&(!voice_alive()||!voice->capture||voice->dropped!=run_dropped)){
   stopped_generation=run_generation;if(stop_dialog)stop_dialog(dialog);
  }
  LeaveCriticalSection(dialog_lock);
  if((!ready&&now-started>=60000)||(private_cancel&&now-cancel_at>=12000)){
   H process;voice->state=4;voice->error=5;if(gm_logging&&gm_usb_present())OutputDebugStringW(L"Private voice listener exceeded its own shutdown/initialization deadline.");process=OpenProcess(1,0,GetProcessIdOfThread(thread));if(process){TerminateProcess(process,5);CloseHandle(process);}ExitThread(5);return;
  }
 }
 CloseHandle(thread);DeleteCriticalSection(dialog_lock);complete=1;if(status){voice->state=4;voice->error=status;}else voice->state=6;log_status();UnmapViewOfFile(voice);voice=0;CloseHandle(mapping);ExitThread(status);
}
