"""Compiled ARM session ownership/fault checks; fixture loader and SDK APIs."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import *
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
names=('runtime/speech-play.c','runtime/speech-play.h','runtime/speech-render.c','runtime/speech-render.h','runtime/speech-history.h','runtime/speech-flow.c','runtime/speech-flow.h','runtime/speech-flow-table.h','runtime/speech-result.h','runtime/speech-entry.c','runtime/speech-entry.h','runtime/speech-qdc.c','runtime/speech-qdc.h','runtime/speech-session.c','runtime/speech-session.h','runtime/speech-library.h','runtime/speech-engine.h','runtime/speech-assets.h','runtime/protocol.h')
hashes={n:digest(HERE/n) for n in names};BUILD=HERE/'build/speech-play-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text(r'''
#include "../../runtime/speech-session.c"
#include "../../runtime/speech-qdc.c"
#include "../../runtime/speech-entry.c"
#include "../../runtime/speech-flow.c"
#include "../../runtime/speech-render.c"
#include "../../runtime/speech-play.c"
GM_SPEECH_PLAY playback;GM_SPEECH_FRAME frame;GM_SPEECH_CHOICE fixture;GM_U32 play_kind,play_count,play_slot_ok,play_reentry,play_clear,play_fail_at,play_revoke;
GM_SPEECH_ENTRY entry;GM_U32 plays,play_error,play_abi,entry_reentry,entry_run,entry_close,entry_engine,entry_revoke;
extern GM_SPEECH_SESSION state;
GM_U32 Play(GM_U32 ppl,const char*text,const char**slots,GM_U32 count){plays++;play_kind=play_kind*10+1;play_abi=ppl==55;play_count=count;if(count)play_slot_ok=slots&&slots[0]&&slots[0][0]=='9'&&slots[0][1]=='0'&&slots[0][2]=='0'&&!slots[0][3];play_reentry=gm_speech_play_frame(&playback,&state,&frame,7);play_clear=gm_speech_play_clear(&playback);entry_run=gm_speech_session_run(&state);entry_close=gm_speech_session_close_dialogue(&state);if(play_revoke)gm_speech_session_revoke(&state);return plays==play_fail_at?31:0;}
GM_U32 Speak(GM_U32 ppl,const char*text){(void)text;plays++;play_kind=play_kind*10+2;play_abi=ppl==55;play_reentry=gm_speech_play_frame(&playback,&state,&frame,7);play_clear=gm_speech_play_clear(&playback);if(play_revoke)gm_speech_session_revoke(&state);return plays==play_fail_at?31:0;}
GM_SPEECH_SESSION state;GM_SPEECH_LIBRARY library;GM_SPEECH_ENGINE engine;
GM_U32 fault,loads,resolves,frees,creates,closes,engine_closes,device_seen,name_ok,out,runs,run_handle,run_error,reentry,revoke_run,run_current,run_close,run_engine,run_duplicate,stop_mode,stop_error,stops,stop_handle,stop_result,locks,unlocks,held,gate_fault,gate_violation,stop_reentry,stop_close;
GM_U32 Create(GM_U32 device,const char*name,GM_U32*handle){const char*expected="MainMenuVAD";GM_U32 i;creates++;device_seen=device;name_ok=1;for(i=0;name[i]||expected[i];i++)if(name[i]!=expected[i])name_ok=0;if(fault!=5)*handle=199;return fault==6?31:0;}
GM_U32 Close(GM_U32*handle){closes++;if(fault!=7)*handle=0;return fault==8?31:0;}
GM_U32 Enter(void*c){(void)c;locks++;if(gate_fault)return GM_BUSY;if(held)gate_violation=1;held=1;return GM_OK;}
void Leave(void*c){(void)c;unlocks++;if(!held)gate_violation=2;held=0;}
GM_U32 Stop(GM_U32 handle){stops++;stop_handle=handle;if(held)gate_violation=3;stop_reentry=gm_speech_session_stop(&state,7);stop_close=gm_speech_session_close_dialogue(&state);return stop_error;}
GM_U32 Run(GM_U32 handle){if(held)gate_violation=4;if(stop_mode)stop_result=gm_speech_session_stop(&state,7);runs++;run_handle=handle;if(reentry){GM_U32 token=0;run_current=gm_speech_session_current(&state,&token)==GM_OK&&token==handle;if(revoke_run)gm_speech_session_revoke(&state);run_close=gm_speech_session_close_dialogue(&state);run_engine=gm_speech_session_engine_close(&state);run_duplicate=gm_speech_session_run(&state);}return run_error;}
void*LoadLibraryW(const unsigned short*p){(void)p;loads++;return fault==1?0:(void*)(fault==2?88:77);}
void*GetProcAddressW(void*m,const unsigned short*p){(void)m;resolves++;if(p[7]=='P')return fault==9?0:p[10]=='S'?(void*)Speak:(void*)Play;if(fault==3)return 0;return p[8]=='e'?(void*)Create:p[10]=='R'?(void*)Run:p[10]=='S'?(void*)Stop:(void*)Close;}
int FreeLibrary(void*m){(void)m;frees++;return fault!=4;}
GM_U32 GetLastError(void){return 31;}
GM_U32 gm_speech_engine_close(GM_SPEECH_ENGINE*e){GM_U32 i;engine_closes++;for(i=0;i<sizeof *e;i++)((GM_U8*)e)[i]=0;return GM_OK;}
void Entry(void){GM_U32 i;gm_speech_entry_init(&entry);gm_speech_play_init(&playback);play_kind=play_count=play_slot_ok=play_reentry=play_clear=play_fail_at=play_revoke=0;plays=play_error=play_abi=entry_reentry=entry_run=entry_close=entry_engine=entry_revoke=0;gm_speech_session_init(&state);for(i=0;i<sizeof engine;i++)((GM_U8*)&engine)[i]=0;for(i=0;i<sizeof library;i++)((GM_U8*)&library)[i]=0;library.phase=GM_LIBRARY_READY;library.module=(void*)77;library.owner=&engine;fault=loads=resolves=frees=creates=closes=engine_closes=device_seen=name_ok=runs=run_handle=run_error=reentry=revoke_run=run_current=run_close=run_engine=run_duplicate=stop_mode=stop_error=stops=stop_handle=stop_result=locks=unlocks=held=gate_fault=gate_violation=stop_reentry=stop_close=0;out=1;}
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
GM_U32 MakeFrame(GM_U32 n){GM_U32 i;const char*key=n==0?">s.AM_frequency<":n==1?">s.XM_category<":n==2?">radio<":">map<";gm_play_zero(&frame,sizeof frame);fixture.valid=1;fixture.epoch=7;for(i=0;key[i];i++)fixture.choice[i]=key[i];fixture.choice[i]=0;fixture.length=i;frame.arguments.valid=1;frame.arguments.epoch=7;frame.arguments.mask=1;frame.arguments.lengths[0]=3;frame.arguments.values[0][0]='9';frame.arguments.values[0][1]='0';frame.arguments.values[0][2]='0';return gm_speech_flow_plan(&fixture,7,GM_FLOW_MENU,&frame.plan);}
GM_U32 Playback(GM_U32 epoch){return gm_speech_play_frame(&playback,&state,&frame,epoch);}
GM_U32 PlayClear(void){return gm_speech_play_clear(&playback);}
GM_U32 PlayPhase(void){return playback.phase;}
GM_U32 PlayCompleted(void){return playback.completed;}
void PlaybackFault(GM_U32 n){if(n==1)frame.arguments.mask=0;if(n==2)state.run_active=1;if(n==3)state.stop_active=1;if(n==4)state.result_live=1;if(n==5)engine.ppl=0;}
void FailureAt(GM_U32 n){play_fail_at=n;}
void RevokePlayback(void){play_revoke=1;}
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
 cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0);cpu.emu_start(symbols[n],0x8fff0,count=5000000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0,n
 return cpu.reg_read(UC_ARM_REG_R0)
def value(n):return struct.unpack('<I',bytes(cpu.mem_read(symbols[n],4)))[0]
cases=[]
def check(n,ok):assert ok,n;cases.append(n)
def begin(n=0):call('Entry');assert call('Open',7)==0;call('Ready');call('CreateMain');call('MakeFrame',n)
begin();check('owned prompt argument dispatch',call('Playback',7)==0 and value('play_kind')==1 and value('play_abi') and value('play_count')==1 and value('play_slot_ok') and call('PlayCompleted')==1)
check('SDK playback excludes duplicate clear Run and close',value('play_reentry')==4 and value('play_clear')==4 and value('entry_run')==4 and value('entry_close')==4)
check('duplicate completed playback refused',call('Playback',7)==4 and value('plays')==1)
check('joined clear permits a new explicit job',call('PlayClear')==0 and call('Playback',7)==0 and value('plays')==2)
begin(1);check('SpeakText precedes following PlayPrompt',call('Playback',7)==0 and value('play_kind')==21 and call('PlayCompleted')==2)
begin(2);check('fixed prompt has zero arguments',call('Playback',7)==0 and value('play_count')==0)
for n in range(1,6):
 begin();call('PlaybackFault',n);check('unready or missing argument refuses before SDK '+str(n),call('Playback',7) in (2,3,4) and not value('plays'))
begin();check('stale playback epoch refused',call('Playback',8)==8 and not value('plays'))
call('Revoke');check('revoked session refused before SDK',call('Playback',7)==2 and not value('plays'))
begin();call('Fault',9);check('missing required export refuses before SDK',call('Playback',7)==2 and not value('plays') and call('PlayPhase')==0)
call('Fault',0);check('later export resolution remains possible',call('Playback',7)==0)
begin(1);call('FailureAt',2);check('partial playback failure retains cause and UNKNOWN ownership',call('Playback',7)==7 and call('PlayCompleted')==1 and call('PlayPhase')==3 and call('Phase')==4 and call('Cause')==31)
check('failed playback cannot clear or replay',call('PlayClear')==7 and call('Playback',7)==7 and value('plays')==2)
call('Revoke');check('uncertain playback forbids guessed dialogue close',call('CloseDialogue')==7)
begin(1);call('RevokePlayback');check('revocation stops next segment after synchronous return',call('Playback',7)==8 and value('plays')==1 and call('PlayCompleted')==1 and call('PlayPhase')==2 and call('Current')==2)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'sourceFilesSHA256':hashes,'producerSHA256':digest(Path(__file__)),'scope':'Compiled owned render/play/session with fixture SDK prompt/text calls. Ordered dispatch, bounded copied arguments, reentry guards and uncertain failure lifetime. No original SDK playback or physical proof in this validator.','physicalHardwareTested':False,'controllerIntegrated':False}
OUT=HERE.parent/'GMarket-replacement-v1-candidate';(OUT/'speech-play-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({'passed':True,'caseCount':len(cases)},indent=2))

