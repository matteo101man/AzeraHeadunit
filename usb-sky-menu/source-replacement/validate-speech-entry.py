"""Compiled ARM session ownership/fault checks; fixture loader and SDK APIs."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import *
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
names=('runtime/speech-entry.c','runtime/speech-entry.h','runtime/speech-qdc.c','runtime/speech-qdc.h','runtime/speech-session.c','runtime/speech-session.h','runtime/speech-library.h','runtime/speech-engine.h','runtime/speech-assets.h','runtime/protocol.h')
hashes={n:digest(HERE/n) for n in names};BUILD=HERE/'build/speech-entry-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text(r'''
#include "../../runtime/speech-session.c"
#include "../../runtime/speech-qdc.c"
#include "../../runtime/speech-entry.c"
GM_SPEECH_ENTRY entry;GM_U32 plays,play_error,play_abi,entry_reentry,entry_run,entry_close,entry_engine,entry_revoke;
extern GM_SPEECH_SESSION state;
GM_U32 Play(GM_U32 ppl,const char*text,const char**slots,GM_U32 count){GM_U32 i;const char*expected="<F_say_command>";plays++;play_abi=ppl==55&&!slots&&!count;for(i=0;i<sizeof "<F_say_command>";i++)if(text[i]!=expected[i])play_abi=0;entry_reentry=gm_speech_entry_phone_main(&entry,&state,7);entry_run=gm_speech_session_run(&state);entry_close=gm_speech_session_close_dialogue(&state);entry_engine=gm_speech_session_engine_close(&state);if(entry_revoke)gm_speech_session_revoke(&state);return play_error;}
GM_SPEECH_SESSION state;GM_SPEECH_LIBRARY library;GM_SPEECH_ENGINE engine;
GM_U32 fault,loads,resolves,frees,creates,closes,engine_closes,device_seen,name_ok,out,runs,run_handle,run_error,reentry,revoke_run,run_current,run_close,run_engine,run_duplicate,stop_mode,stop_error,stops,stop_handle,stop_result,locks,unlocks,held,gate_fault,gate_violation,stop_reentry,stop_close;
GM_U32 Create(GM_U32 device,const char*name,GM_U32*handle){const char*expected="MainMenuVAD";GM_U32 i;creates++;device_seen=device;name_ok=1;for(i=0;name[i]||expected[i];i++)if(name[i]!=expected[i])name_ok=0;if(fault!=5)*handle=199;return fault==6?31:0;}
GM_U32 Close(GM_U32*handle){closes++;if(fault!=7)*handle=0;return fault==8?31:0;}
GM_U32 Enter(void*c){(void)c;locks++;if(gate_fault)return GM_BUSY;if(held)gate_violation=1;held=1;return GM_OK;}
void Leave(void*c){(void)c;unlocks++;if(!held)gate_violation=2;held=0;}
GM_U32 Stop(GM_U32 handle){stops++;stop_handle=handle;if(held)gate_violation=3;stop_reentry=gm_speech_session_stop(&state,7);stop_close=gm_speech_session_close_dialogue(&state);return stop_error;}
GM_U32 Run(GM_U32 handle){if(held)gate_violation=4;if(stop_mode)stop_result=gm_speech_session_stop(&state,7);runs++;run_handle=handle;if(reentry){GM_U32 token=0;run_current=gm_speech_session_current(&state,&token)==GM_OK&&token==handle;if(revoke_run)gm_speech_session_revoke(&state);run_close=gm_speech_session_close_dialogue(&state);run_engine=gm_speech_session_engine_close(&state);run_duplicate=gm_speech_session_run(&state);}return run_error;}
void*LoadLibraryW(const unsigned short*p){(void)p;loads++;return fault==1?0:(void*)(fault==2?88:77);}
void*GetProcAddressW(void*m,const unsigned short*p){(void)m;resolves++;if(p[7]=='P')return fault==9?0:(void*)Play;if(fault==3)return 0;return p[8]=='e'?(void*)Create:p[10]=='R'?(void*)Run:p[10]=='S'?(void*)Stop:(void*)Close;}
int FreeLibrary(void*m){(void)m;frees++;return fault!=4;}
GM_U32 GetLastError(void){return 31;}
GM_U32 gm_speech_engine_close(GM_SPEECH_ENGINE*e){GM_U32 i;engine_closes++;for(i=0;i<sizeof *e;i++)((GM_U8*)e)[i]=0;return GM_OK;}
void Entry(void){GM_U32 i;gm_speech_entry_init(&entry);plays=play_error=play_abi=entry_reentry=entry_run=entry_close=entry_engine=entry_revoke=0;gm_speech_session_init(&state);for(i=0;i<sizeof engine;i++)((GM_U8*)&engine)[i]=0;for(i=0;i<sizeof library;i++)((GM_U8*)&library)[i]=0;library.phase=GM_LIBRARY_READY;library.module=(void*)77;library.owner=&engine;fault=loads=resolves=frees=creates=closes=engine_closes=device_seen=name_ok=runs=run_handle=run_error=reentry=revoke_run=run_current=run_close=run_engine=run_duplicate=stop_mode=stop_error=stops=stop_handle=stop_result=locks=unlocks=held=gate_fault=gate_violation=stop_reentry=stop_close=0;out=1;}
GM_U32 Open(GM_U32 epoch){return gm_speech_session_open(&state,&library,(const unsigned short*)L"\\DiskB\\speech.dll",epoch);}
GM_U32 Relative(void){return gm_speech_session_open(&state,&library,(const unsigned short*)L"speech.dll",7);}
void Ready(void){engine.phase=GM_ENGINE_READY;engine.step=GM_ENGINE_DONE;engine.root=99;engine.vad=88;engine.cnc=66;engine.ppl=55;}
GM_U32 CreateMain(void){return gm_speech_qdc_phone_main(&state);}
GM_U32 Current(void){out=1;return gm_speech_session_current(&state,&out);}
GM_U32 Control(void){return gm_speech_session_control(&state,(void*)1,Enter,Leave);}
GM_U32 StopMain(GM_U32 epoch){return gm_speech_session_stop(&state,epoch);}
void StopMode(GM_U32 error){stop_mode=1;stop_error=error;}
void GateFault(GM_U32 value){gate_fault=value;}
GM_U32 RunMain(void){return gm_speech_session_run(&state);}
void RunMode(GM_U32 error,GM_U32 revoke){run_error=error;revoke_run=revoke;reentry=1;}
GM_U32 CloseDialogue(void){return gm_speech_session_close_dialogue(&state);}
GM_U32 CloseModule(void){return gm_speech_session_close(&state);}
GM_U32 CloseEngine(void){return gm_speech_session_engine_close(&state);}
void Revoke(void){gm_speech_session_revoke(&state);}
void Fault(GM_U32 n){fault=n;}
void EngineFault(GM_U32 n){if(n==1)engine.phase=GM_ENGINE_STARTING;if(n==2)engine.root=0;if(n==3)engine.cnc=0;if(n==4)engine.orphaned=1;if(n==5)library.module=(void*)88;}
GM_U32 PlayEntry(GM_U32 epoch){return gm_speech_entry_phone_main(&entry,&state,epoch);}
void PlayError(GM_U32 e){play_error=e;}
void EntryRevoke(void){entry_revoke=1;}
void EntryFault(GM_U32 n){if(n==1)engine.ppl=0;if(n==2)state.run_active=1;if(n==3)state.stop_active=1;if(n==4)state.result_live=1;if(n==5)state.completed=1;}
GM_U32 EntryPhase(void){return entry.phase;}
GM_U32 EntryError(void){return entry.error;}
GM_U32 Handle(void){return state.handle;}
GM_U32 Phase(void){return state.phase;}
GM_U32 Module(void){return (GM_U32)state.module;}
GM_U32 Cause(void){return state.cause_error;}
''')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
for cmd in ([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-ffreestanding','-fno-builtin','-fshort-wchar','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')],
 [str(zig),'build-exe',str(BUILD/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')]):
 r=subprocess.run(cmd,capture_output=True,text=True);assert r.returncode==0,r.stdout+r.stderr
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
for a,d in sections:cpu.mem_write(a,d)
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def call(n,*args):
 for r,v in zip(regs,args):cpu.reg_write(r,v)
 cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0);cpu.emu_start(symbols[n],0x8fff0,count=1000000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0,n
 return cpu.reg_read(UC_ARM_REG_R0)
def value(n):return struct.unpack('<I',bytes(cpu.mem_read(symbols[n],4)))[0]
cases=[]
def check(n,ok):assert ok,n;cases.append(n)
def begin():call('Entry');assert call('Open',7)==0;call('Ready')
call('Entry');check('relative path refused before loader',call('Relative')==3 and not value('loads'))
check('zero epoch refused',call('Open',0)==3 and not value('loads'))
check('unbound source clears output',call('Current')==2 and value('out')==0)
check('exact module pinned and two exports resolved',call('Open',7)==0 and call('Module')==77 and value('resolves')==4)
check('double open refused',call('Open',7)==4 and value('loads')==1)
check('incomplete engine cannot create dialogue',call('CreateMain')==2 and not value('creates'))
for fault in range(1,6):
 begin();call('EngineFault',fault);check('invalid engine or module prevents creation '+str(fault),call('CreateMain')==2 and not value('creates'))
begin();check('factory CNC and exact QDC phone dialogue ABI',call('CreateMain')==0 and value('device_seen')==66 and value('name_ok')==1 and call('Handle')==199)
check('source lends dialogue rather than root',call('Current')==0 and value('out')==199)
check('duplicate creation refused',call('CreateMain')==4 and value('creates')==1)
check('armed close cannot retire dialogue',call('CloseDialogue')==4 and not value('closes'))
check('live session prevents engine close',call('CloseEngine')==4 and not value('engine_closes'))
check('live module cannot unload',call('CloseModule')==4 and not value('frees'))
call('Revoke');check('revoked name source clears output',call('Current')==2 and value('out')==0)
check('revoked live session still prevents engine close',call('CloseEngine')==4 and not value('engine_closes'))
check('dialogue closes and clears owned handle',call('CloseDialogue')==0 and call('Handle')==0 and value('closes')==1)
check('dialogue close idempotent',call('CloseDialogue')==0 and value('closes')==1)
check('engine reference blocks premature unload',call('CloseModule')==4 and not value('frees'))
check('coordinated engine close follows dialogue',call('CloseEngine')==0 and value('engine_closes')==1)
check('module releases after engine close',call('CloseModule')==0 and call('Module')==0 and value('frees')==1)
check('closed source cannot lend stale handle',call('Current')==2 and value('out')==0 and call('CloseModule')==0 and value('frees')==1)
for fault in (1,2,3):
 call('Entry');call('Fault',fault);check('loader/export fault cleanup '+str(fault),call('Open',7)==2 and not call('Module') and value('frees')==(fault!=1))
call('Entry');call('Fault',4);library_address=symbols['library'];cpu.mem_write(library_address+12,struct.pack('<I',88))
check('failed mismatch unload retains reference',call('Open',7)==7 and call('Module')==77)
check('ambiguous reference never double unloads',call('CloseModule')==7 and value('frees')==1)
for fault in (5,6):
 begin();call('Fault',fault);check('creation uncertainty retained '+str(fault),call('CreateMain')==7 and call('Phase')==4)
 check('unknown current never lends token '+str(fault),call('Current')==7 and value('out')==0)
 check('creation never retried '+str(fault),call('CreateMain')==7 and value('creates')==1)
 call('Revoke')
 if fault==5:check('no output forbids guessed cleanup',call('CloseDialogue')==7 and not value('closes'))
 else:check('unknown returned token cannot be guessed closed',call('CloseDialogue')==7 and call('Handle')==199 and not value('closes'))
for fault in (7,8):
 begin();call('CreateMain');call('Revoke');call('Fault',fault)
 check('uncertain close retains token '+str(fault),call('CloseDialogue')==7 and call('Handle')==199 and call('Phase')==4)
 check('uncertain close prevents engine release '+str(fault),call('CloseEngine')==7 and not value('engine_closes'))
 check('uncertain close is never replayed '+str(fault),call('CloseDialogue')==7 and value('closes')==1)
begin();call('Revoke');call('CloseDialogue');call('CloseEngine');call('Fault',4)
check('failed final unload retained',call('CloseModule')==7 and call('Module')==77)
check('failed final unload never replayed',call('CloseModule')==7 and value('frees')==1)
begin();check('uncreated session cannot run',call('RunMain')==4 and not value('runs'))
call('CreateMain');call('RunMode',0,0)
check('run receives owned dialogue',call('RunMain')==0 and value('run_handle')==199 and value('runs')==1)
check('name token available during SDK run',value('run_current')==1)
check('run forbids duplicate invocation and close',value('run_close')==4 and value('run_engine')==4 and value('run_duplicate')==4)
call('RunMode',0,1);check('revoked running session cannot close under callback',call('RunMain')==0 and value('run_close')==4 and value('run_engine')==4)
check('returned revoked run no longer lends token',call('Current')==2 and value('out')==0)
check('returned known run can close after revoke',call('CloseDialogue')==0)
begin();call('CreateMain');call('RunMode',31,0)
check('SDK run error retains handle and cause',call('RunMain')==7 and call('Handle')==199 and call('Cause')==31)
check('unknown run is never replayed',call('RunMain')==7 and value('runs')==1)
call('Revoke');check('unknown run cannot be guessed released',call('CloseDialogue')==7 and not value('closes') and call('CloseEngine')==7)
call('Entry');call('Open',7);check('stop requires bound control gate',call('StopMain',7)==2 and not value('stops'))
check('control gate binds before live dialogue',call('Control')==0)
check('control gate cannot rebind',call('Control')==4)
check('stale stop epoch refused',call('StopMain',8)==8 and not value('stops'))
call('Ready');call('CreateMain');check('not-running stop refused',call('StopMain',7)==4 and not value('stops'))
call('StopMode',0);check('gate is released across SDK Run and Stop',call('RunMain')==0 and value('stop_result')==0 and value('gate_violation')==0 and value('held')==0 and value('locks')==value('unlocks'))
check('stop receives owned dialogue and forbids replay',value('stop_handle')==199 and value('stops')==1 and value('stop_reentry')==4)
check('active stop cannot close dialogue',value('stop_close')==4)
check('returned stop cannot be repeated',call('StopMain',7)==4 and value('stops')==1)
call('Revoke');call('CloseDialogue');call('CloseEngine');check('final close clears control lifetime',call('CloseModule')==0)
before_locks=value('locks');check('closed stop avoids stale gate',call('StopMain',7)==2 and value('locks')==before_locks)
for error in (31,):
 call('Entry');call('Open',7);call('Control');call('Ready');call('CreateMain');call('StopMode',error)
 check('failed stop cannot be overwritten by successful Run',call('RunMain')==7 and call('Phase')==4 and call('Cause')==error and value('stop_result')==7)
 check('failed stop cannot be replayed',call('StopMain',7)==7 and value('stops')==1)
 call('Revoke');check('failed stop retains dialogue and module',call('CloseDialogue')==7 and call('Handle')==199 and call('CloseModule')==7)
call('Entry');call('Open',7);call('Control');call('Ready');call('CreateMain');call('GateFault',1)
check('gate acquisition failure never invokes Run or Stop',call('RunMain')==4 and call('StopMain',7)==4 and not value('runs') and not value('stops') and not value('held'))

begin();check('entry before dialogue refused',call('PlayEntry',7)==4 and not value('plays'))
call('CreateMain');check('stale entry epoch refused',call('PlayEntry',8)==8 and not value('plays'))
check('zero entry epoch refused',call('PlayEntry',0)==3 and not value('plays'))
check('factory configured PPL prompt ABI',call('PlayEntry',7)==0 and value('play_abi') and value('plays')==1 and call('EntryPhase')==2)
check('SDK prompt excludes reentry and Run',value('entry_reentry')==4 and value('entry_run')==4)
check('SDK prompt excludes dialogue and engine close',value('entry_close')==4 and value('entry_engine')==4)
check('prompt restores live dialogue',call('Phase')==3 and call('Handle')==199)
check('duplicate entry prompt refused',call('PlayEntry',7)==4 and value('plays')==1)
for n in range(1,6):
 begin();call('CreateMain');call('EntryFault',n)
 check('entry readiness/active-use refusal '+str(n),call('PlayEntry',7)==(2 if n==1 else 4) and not value('plays'))
begin();call('CreateMain');call('Revoke');check('revoked entry refused',call('PlayEntry',7)==2 and not value('plays'))
begin();call('CreateMain');call('Fault',9);check('missing prompt export fails before SDK call',call('PlayEntry',7)==2 and not value('plays') and call('EntryError')==127 and call('Phase')==3)
call('Fault',0);check('missing export permits later valid resolution',call('PlayEntry',7)==0 and value('plays')==1)
begin();call('CreateMain');call('PlayError',31);check('prompt failure retains ambiguous session',call('PlayEntry',7)==7 and call('Phase')==4 and call('EntryPhase')==3 and call('Cause')==31)
check('failed prompt cannot replay',call('PlayEntry',7)==7 and value('plays')==1)
call('Revoke');check('failed prompt forbids guessed teardown',call('CloseDialogue')==7 and call('CloseEngine')==7)
begin();call('CreateMain');call('EntryRevoke');check('revocation during SDK playback remains revoked',call('PlayEntry',7)==0 and call('Current')==2)
call('Revoke');call('CloseDialogue');call('CloseEngine');check('successful prompt leaves normal cleanup available',call('CloseModule')==0)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'sourceFilesSHA256':hashes,'producerSHA256':digest(Path(__file__)),
 'scope':'Compiled production entry/session owner with fixture loader, SDK playback, reentrant Run/close probes and engine-close. Ownership/refusal/ambiguous resource lifetime only; no native recognition, running dialogue or physical proof.',
 'physicalHardwareTested':False,'recognitionExecuted':False}
OUT=HERE.parent/'GMarket-replacement-v1-candidate';(OUT/'speech-entry-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'passed':True,'caseCount':len(cases)},indent=2))

