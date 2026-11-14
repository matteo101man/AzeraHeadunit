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
#include "offline-audio.c"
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
#include "fixture-pcm.h"
static OfflinePCM private_pcm;
static U32 stamp=0x4e505242;
static void *pak,*ppl_empty,*ppl_prompts,*cnc,*dialog;
static H dll,dependencies[5];
static const W diagnostic_path[]=L"\\DiskA\\__homebrew_test\\NuanceInitProbe.txt";
static void write_diagnostic(const W *out,U32 count){
 OutputDebugStringW(out);
 {H file=CreateFileW(diagnostic_path,0x40000000,3,0,4,0,0);U32 written;
 if(file!=(H)-1){SetFilePointer(file,0,0,2);WriteFile(file,out,count*2,&written,0);FlushFileBuffers(file);CloseHandle(file);}}
}
static void log_status(void) {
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
static int ProbeGet(OfflinePCM *p,const S16 **pcm,U32 *samples){int r=OfflineGetFrame(from_cell(p),pcm,samples);if(!r&&samples&&*samples)Sleep(20);return trace_input(4,samples?*samples:0,r);}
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
static U32 worker(void *unused) {
 U32 nc,np,nprofile,ndsm;InputCallbacks input;
 Persistence persist;RawCallbacks output,callbacks16,callbacks24,callbacks12;
 CreatePAK create_pak;CreateCNC create_cnc;CreatePPL create_ppl;HandleAPI reset,commit;
 AddAPI add;DialogAPI create_dialog;CloseAPI close_pak,close_ppl,close_dev,close_dialog;
 const char *words[2];U32 i;(void)unused;(void)stamp;log_status();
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
 for(i=0;i<sizeof(fixture_pcm)/sizeof(fixture_pcm[0]);i++)voice_pcm[i+4800]=fixture_pcm[i];private_pcm.pcm=voice_pcm;private_pcm.count=sizeof(fixture_pcm)/sizeof(fixture_pcm[0])+4800+16000*8;private_pcm.position=private_pcm.held=private_pcm.started=private_pcm.opened=0;OfflineCallbacks(&input,&private_pcm);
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
 words[0]="HEY JARVIS";words[1]="hey jarvis";stage=6;cnc_address=(*(U32**)(*((U32*)((unsigned char*)cnc-((U32*)*(U32*)cnc)[21]+48))))[23];log_status();status=(U32)add(cnc,"s.line_userselection",words,2);log_status();if(status)goto cleanup;
 stage=7;cnc_address=(*(U32**)(*((U32*)((unsigned char*)cnc-((U32*)*(U32*)cnc)[21]+48))))[25];status=(U32)commit(cnc);log_status();if(status)goto cleanup;

 if(!status&&pak&&ppl_empty&&ppl_prompts&&cnc&&dialog&&!callback_errors){stage=9;ready=1;log_status();}

 if(ready){HandleAPI run_dialog=(HandleAPI)GetProcAddressW(dll,L"lhs_pakDlgRun");
 int(*make_result)(void*,void**)=(void*)GetProcAddressW(dll,L"lhs_pakDlgCreateResult");
 int(*choice_result)(void*,const char**)=(void*)GetProcAddressW(dll,L"lhs_pakResBorrowUserChoice");
 int(*slot_result)(void*,const char*,const char***,U32*)=(void*)GetProcAddressW(dll,L"lhs_pakResBorrowSlotStringValue");
 CloseAPI close_result=(CloseAPI)GetProcAddressW(dll,L"lhs_pakResClose");void*result=0;const char*choice=0;const char**values=0;U32 count=0,j;W text[320];
 if(!run_dialog||!make_result||!choice_result||!slot_result||!close_result){status=3;goto cleanup;}
 stage=10;log_status();status=(U32)run_dialog(dialog);stage=11;log_status();if(status)goto cleanup;
 status=(U32)make_result(dialog,&result);stage=12;log_status();if(status||!result)goto cleanup;
 status=(U32)choice_result(result,&choice);stage=13;log_status();
 if(!status&&choice){for(j=0;j<300&&choice[j];j++)text[j]=(W)(unsigned char)choice[j];text[j++]=10;text[j]=0;write_diagnostic(text,j);}
 if(!status&&choice&&choice[0]=='>'&&choice[1]=='s')status=(U32)slot_result(result,"s.line_userselection",&values,&count);stage=14;log_status();
 if(!status&&count==1&&values&&values[0]){for(j=0;j<300&&values[0][j];j++)text[j]=(W)(unsigned char)values[0][j];text[j++]=10;text[j]=0;write_diagnostic(text,j);}
 close_result(&result);stage=15;log_status();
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
void CollectorEntry(void) {
 U32 id;H thread;H diagnostic;
 CreateDirectoryW(L"\\DiskA\\__homebrew_test",0);
 diagnostic=CreateFileW(diagnostic_path,0x40000000,3,0,2,0,0);
 if(diagnostic!=(H)-1){W bom=0xFEFF;U32 written;WriteFile(diagnostic,&bom,2,&written,0);FlushFileBuffers(diagnostic);CloseHandle(diagnostic);}
 log_status(); /* Entry marker before any worker or Nuance DLL call. */
 thread=CreateThread(0,0,worker,0,0,&id);if(!thread){status=4;log_status();ExitThread(4);return;}
 if(WaitForSingleObject(thread,5000)==0){if(CloseHandle(thread))complete=1;else {os_error=GetLastError();status=8;ready=0;}log_status();ExitThread(status);return;}
 if(!snapshot_private_worker(thread)){H process;status=6;
  /* A failed resume must not log to files possibly locked by the worker. */
  OutputDebugStringW(L"NuanceInitProbe private worker resume failed; aborting private process.");
  process=OpenProcess(1,0,GetProcessIdOfThread(thread));if(process){TerminateProcess(process,6);CloseHandle(process);}ExitThread(6);return;}
 if(WaitForSingleObject(thread,INIT_TIMEOUT_MS-5000)!=0){H process;stage=99;status=5;log_status();
  process=OpenProcess(1,0,GetProcessIdOfThread(thread));
  if(process){TerminateProcess(process,5);CloseHandle(process);}
  ExitThread(5);return;}
 if(CloseHandle(thread))complete=1;else {os_error=GetLastError();status=8;ready=0;}log_status();ExitThread(status);
}
