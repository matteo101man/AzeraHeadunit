"""Build the private listener from the independently exercised engine initializer."""
from pathlib import Path
import shutil
SRC=Path(__file__).resolve().parent;ROOT=SRC.parents[2]
code=(SRC.parent/'nuance-offline/init-probe.c').read_text(encoding='utf-8')
code=code.replace('#include "offline-audio.c"','''#define L(s) ((const W*)L##s)
extern U32 GetTickCount(void);
extern W*GetCommandLineW(void);
extern H CreateFileMappingW(H,void*,U32,U32,U32,const W*);
extern void*MapViewOfFile(H,U32,U32,U32,U32);
extern int UnmapViewOfFile(void*);
extern void InitializeCriticalSection(void*);
extern void EnterCriticalSection(void*);
extern void LeaveCriticalSection(void*);
extern void DeleteCriticalSection(void*);
#include "voice-shared.h"
static VoiceShared*voice;static volatile U32 private_cancel;
static U32 dialog_lock[16];static volatile U32 run_active,run_generation,run_dropped;
static int(*stop_dialog)(void*);
#include "live-audio.c"''')
code=code.replace('#include "fixture-pcm.h"','')
code=code.replace('Sleep(20);','Sleep(0);')
code=code.replace('const char *words[2];','const char **words=voice_words;')
start=code.index(' for(i=0;i<sizeof(fixture_pcm)');end=code.index('OfflineCallbacks(&input,&private_pcm);',start)
code=code[:start]+' private_pcm.count=VOICE_CAPACITY;private_pcm.position=private_pcm.held=private_pcm.started=private_pcm.opened=0;'+code[end:]
start=code.index(' words[0]=');end=code.index('\n if(!status&&pak',start)
code=code[:start]+''' 
 stage=6;status=(U32)add(cnc,"s.line_userselection",words,sizeof(voice_words)/sizeof(voice_words[0]));log_status();if(status)goto cleanup;
 stage=7;status=(U32)commit(cnc);log_status();if(status)goto cleanup;
''' +code[end:]
start=code.index(' if(ready){HandleAPI');end=code.index('\n cleanup:',start)
code=code[:start]+''' if(ready){HandleAPI run_dialog=(HandleAPI)GetProcAddressW(dll,L"lhs_pakDlgRun");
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
''' +code[end:]
# Result decoder accepts only complete strings from one recognized semantic slot.
start=code.index('static U32 worker(')
code=code[:start]+'''#include "voice-result.h"
static void voice_diagnostic(const char*label,U32 value){W out[96] __attribute__((aligned(8)));U32 i=0,j;const char*prefix="VoiceDiagnostic ";while(*prefix)out[i++]=(W)*prefix++;while(*label&&i<75)out[i++]=(W)*label++;out[i++]='=';for(j=0;j<8;j++){U32 n=(value>>(28-j*4))&15;out[i++]=(W)(n<10?'0'+n:'A'+n-10);}out[i++]=10;out[i]=0;write_diagnostic(out,i);}
''' +code[start:]
# Diagnostic path is a fresh USB log per mapping session, with aligned writes.
import re
code=re.sub(r'static const W \*diagnostic_path=[^;]+;', 'static W diagnostic_path[128];',code)
code=re.sub(r'static const W diagnostic_path\[\][^;]+;', 'static W diagnostic_path[128];',code)
start=code.index('void CollectorEntry(void)')
code=code[:start]+'''static U32 parse_session(void){const W*s=GetCommandLineW();U32 value=0,n=0;while(*s){if(s[0]=='-'&&s[1]=='-'&&s[2]=='s'){while(*s&&*s!=' ')s++;while(*s==' ')s++;break;}s++;}while(n<8){W c=*s++;U32 d=c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:99;if(d>15)return 0;value=value*16+d;n++;}return value;}
void CollectorEntry(void){U32 session=parse_session(),id,started=GetTickCount(),cancel_at=0,stopped_generation=0;H mapping,thread,diagnostic;W name[64];U32 written,j,n;
 if(!session){ExitThread(1);return;}voice_map_name(name,session);
 mapping=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(VoiceShared),name);
 if(!mapping||GetLastError()!=183){if(mapping)CloseHandle(mapping);ExitThread(2);return;}
 voice=(VoiceShared*)MapViewOfFile(mapping,0xf001f,0,0,sizeof(VoiceShared));
 if(!voice||voice->magic!=VOICE_MAGIC||voice->version!=1||voice->session!=session||!voice_alive()){if(voice)UnmapViewOfFile(voice);CloseHandle(mapping);ExitThread(3);return;}
 {const W*prefix=L"\\\\DiskB\\\\Azera-voice-";const W*hex=L"0123456789ABCDEF";for(n=0;prefix[n];n++)diagnostic_path[n]=prefix[n];for(j=0;j<8;j++)diagnostic_path[n++]=hex[(session>>(28-j*4))&15];prefix=L".txt";for(j=0;prefix[j];j++)diagnostic_path[n++]=prefix[j];diagnostic_path[n]=0;}
 diagnostic=CreateFileW(diagnostic_path,0x40000000,1,0,1,0,0);
 if(diagnostic==(H)-1){voice->state=4;voice->error=GetLastError();UnmapViewOfFile(voice);CloseHandle(mapping);ExitThread(4);return;}
 {U32 bom=0xfeff;if(!WriteFile(diagnostic,&bom,2,&written,0)||written!=2||!FlushFileBuffers(diagnostic)){CloseHandle(diagnostic);voice->state=4;voice->error=GetLastError();UnmapViewOfFile(voice);CloseHandle(mapping);ExitThread(4);return;}}CloseHandle(diagnostic);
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
   H process;voice->state=4;voice->error=5;OutputDebugStringW(L"Private voice listener exceeded its own shutdown/initialization deadline.");process=OpenProcess(1,0,GetProcessIdOfThread(thread));if(process){TerminateProcess(process,5);CloseHandle(process);}ExitThread(5);return;
  }
 }
 CloseHandle(thread);DeleteCriticalSection(dialog_lock);complete=1;if(status){voice->state=4;voice->error=status;}else voice->state=6;log_status();UnmapViewOfFile(voice);voice=0;CloseHandle(mapping);ExitThread(status);
}
'''
(SRC/'init-probe.c').write_text(code,encoding='utf-8')
shutil.copyfile(ROOT/'usb-sky-menu/source-safe-loader/voice-shared.h',SRC/'voice-shared.h')
shutil.copyfile(ROOT/'usb-sky-menu/source-safe-loader/voice-result.h',SRC/'voice-result.h')
builder=(SRC.parent/'nuance-offline/build-init.py').read_text(encoding='utf-8').replace('NuanceInitProbe.exe','AzeraVoice.exe')
(SRC/'build-init.py').write_text(builder,encoding='utf-8')
