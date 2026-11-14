"""Compiled ARM session ownership/fault checks; fixture loader and SDK APIs."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import *
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
names=('runtime/speech-next.c','runtime/speech-next.h','runtime/speech-flow.c','runtime/speech-flow.h','runtime/speech-flow-table.h','runtime/speech-result.h','runtime/speech-qdc.c','runtime/speech-qdc.h','runtime/speech-session.c','runtime/speech-session.h','runtime/speech-library.h','runtime/speech-engine.h','runtime/speech-assets.h','runtime/protocol.h')
hashes={n:digest(HERE/n) for n in names};BUILD=HERE/'build/speech-next-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text(r'''
#include "../../runtime/speech-session.c"
#include "../../runtime/speech-qdc.c"
#include "../../runtime/speech-flow.c"
#include "../../runtime/speech-next.c"
GM_SPEECH_CHOICE next_choice;GM_SPEECH_FLOW next_plan;GM_U32 next_inflight,next_close_seen,next_run_seen,next_reentry;
GM_SPEECH_SESSION state;GM_SPEECH_LIBRARY library;GM_SPEECH_ENGINE engine;
GM_U32 fault,loads,resolves,frees,creates,closes,engine_closes,device_seen,name_ok,out,runs,run_handle,run_error,reentry,revoke_run,run_current,run_close,run_engine,run_duplicate,stop_mode,stop_error,stops,stop_handle,stop_result,locks,unlocks,held,gate_fault,gate_violation,stop_reentry,stop_close;
extern GM_U32 next_inflight,next_reentry,next_run_seen,next_close_seen;extern GM_SPEECH_SESSION state;extern GM_SPEECH_FLOW next_plan;
GM_U32 Create(GM_U32 device,const char*name,GM_U32*handle){const char*expected=next_inflight?"DialogDialNumber":"MainMenuVAD";GM_U32 i;creates++;next_reentry=gm_speech_next_apply(&state,&next_plan,7);next_run_seen=gm_speech_session_run(&state);next_close_seen=gm_speech_session_close_dialogue(&state);device_seen=device;name_ok=1;for(i=0;name[i]||expected[i];i++)if(name[i]!=expected[i])name_ok=0;if(fault!=5)*handle=199;return fault==6?31:0;}
GM_U32 Close(GM_U32*handle){closes++;if(fault!=7)*handle=0;return fault==8?31:0;}
GM_U32 Enter(void*c){(void)c;locks++;if(gate_fault)return GM_BUSY;if(held)gate_violation=1;held=1;return GM_OK;}
void Leave(void*c){(void)c;unlocks++;if(!held)gate_violation=2;held=0;}
GM_U32 Stop(GM_U32 handle){stops++;stop_handle=handle;if(held)gate_violation=3;stop_reentry=gm_speech_session_stop(&state,7);stop_close=gm_speech_session_close_dialogue(&state);return stop_error;}
GM_U32 Run(GM_U32 handle){if(held)gate_violation=4;if(stop_mode)stop_result=gm_speech_session_stop(&state,7);runs++;run_handle=handle;if(reentry){GM_U32 token=0;run_current=gm_speech_session_current(&state,&token)==GM_OK&&token==handle;if(revoke_run)gm_speech_session_revoke(&state);run_close=gm_speech_session_close_dialogue(&state);run_engine=gm_speech_session_engine_close(&state);run_duplicate=gm_speech_session_run(&state);}return run_error;}
void*LoadLibraryW(const unsigned short*p){(void)p;loads++;return fault==1?0:(void*)(fault==2?88:77);}
void*GetProcAddressW(void*m,const unsigned short*p){(void)m;resolves++;if(fault==3)return 0;return p[8]=='e'?(void*)Create:p[10]=='R'?(void*)Run:p[10]=='S'?(void*)Stop:(void*)Close;}
int FreeLibrary(void*m){(void)m;frees++;return fault!=4;}
GM_U32 GetLastError(void){return 31;}
GM_U32 gm_speech_engine_close(GM_SPEECH_ENGINE*e){GM_U32 i;engine_closes++;for(i=0;i<sizeof *e;i++)((GM_U8*)e)[i]=0;return GM_OK;}
void Entry(void){GM_U32 i;next_inflight=next_reentry=next_run_seen=next_close_seen=0;gm_speech_session_init(&state);for(i=0;i<sizeof engine;i++)((GM_U8*)&engine)[i]=0;for(i=0;i<sizeof library;i++)((GM_U8*)&library)[i]=0;library.phase=GM_LIBRARY_READY;library.module=(void*)77;library.owner=&engine;fault=loads=resolves=frees=creates=closes=engine_closes=device_seen=name_ok=runs=run_handle=run_error=reentry=revoke_run=run_current=run_close=run_engine=run_duplicate=stop_mode=stop_error=stops=stop_handle=stop_result=locks=unlocks=held=gate_fault=gate_violation=stop_reentry=stop_close=0;out=1;}
GM_U32 Open(GM_U32 epoch){return gm_speech_session_open(&state,&library,(const unsigned short*)L"\\DiskB\\speech.dll",epoch);}
GM_U32 Relative(void){return gm_speech_session_open(&state,&library,(const unsigned short*)L"speech.dll",7);}
void Ready(void){engine.phase=GM_ENGINE_READY;engine.step=GM_ENGINE_DONE;engine.root=99;engine.vad=88;engine.cnc=66;}
GM_U32 CreateMain(void){GM_U32 i;const char*text=">main_menu_with_phone<";next_choice.valid=1;next_choice.epoch=7;for(i=0;text[i];i++)next_choice.choice[i]=text[i];next_choice.choice[i]=0;next_choice.length=i;gm_speech_flow_plan(&next_choice,7,GM_FLOW_MENU,&next_plan);return gm_speech_next_apply(&state,&next_plan,7);}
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
GM_U32 NextPhone(void){GM_U32 i;const char*text=">dial_number<";next_inflight=1;next_choice.valid=1;next_choice.epoch=7;for(i=0;text[i];i++)next_choice.choice[i]=text[i];next_choice.choice[i]=0;next_choice.length=i;gm_speech_flow_plan(&next_choice,7,GM_FLOW_MENU,&next_plan);return gm_speech_next_apply(&state,&next_plan,7);}
GM_U32 NextFault(GM_U32 n){if(n==1)next_plan.dialogue[0]='N';if(n==2)next_plan.index=4;if(n==3)next_plan.flags|=GM_FLOW_HISTORY;if(n==4)next_plan.prompt[0]='N';if(n==5)next_plan.valid=0;if(n==6)next_plan.domain=0;if(n==7)next_plan.epoch=8;return gm_speech_next_apply(&state,&next_plan,7);}
GM_U32 NextEvent(GM_U32 n){GM_U32 i;const char*text=n==1?">radio<":n==2?">next_page<":n==3?">back<":n==4?">s.XM_category<":">map<";next_choice.valid=1;next_choice.epoch=7;for(i=0;text[i];i++)next_choice.choice[i]=text[i];next_choice.choice[i]=0;next_choice.length=i;gm_speech_flow_plan(&next_choice,7,GM_FLOW_MENU,&next_plan);return gm_speech_next_apply(&state,&next_plan,7);}
void Active(GM_U32 n){if(n==1)state.run_active=1;if(n==2)state.stop_active=1;if(n==3)state.result_live=1;}
void NoVad(void){engine.vad=0;}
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
begin();check('factory CNC plan creates exact menu',call('CreateMain')==0 and value('device_seen')==66 and value('name_ok')==1 and call('Handle')==199)
check('SDK Create excludes reentry and Run/close',value('next_reentry')==4 and value('next_run_seen')==4 and value('next_close_seen')==4)
check('replacement closes previous dialogue',call('CreateMain')==0 and value('closes')==1 and value('creates')==2 and call('Phase')==3)
for fault in range(1,6):
 begin();call('EngineFault',fault);check('invalid engine/module refuses before resource changes '+str(fault),call('CreateMain')==2 and not value('creates') and not value('closes'))
for fault in (5,6):
 begin();call('Fault',fault);check('failed create retains UNKNOWN '+str(fault),call('CreateMain')==7 and call('Phase')==4)
 check('unknown create forbids replay '+str(fault),call('CreateMain')==7 and value('creates')==1)
for fault in (7,8):
 begin();call('CreateMain');call('Fault',fault);check('failed old close prevents next creation '+str(fault),call('CreateMain')==7 and call('Handle')==199 and value('creates')==1 and call('Phase')==4)
 check('failed old close cannot replay '+str(fault),call('CreateMain')==7 and value('closes')==1)
begin();call('Revoke');check('revocation refuses resource calls',call('CreateMain')==2 and not value('creates'))

begin();check('factory VAD selection for phone dialogue',call('NextPhone')==0 and value('device_seen')==88 and value('name_ok')==1)
call('NoVad');check('missing VAD refuses before close',call('NextPhone')==2 and not value('closes'))
for n in range(1,8):
 begin();call('CreateMain');check('tampered plan rejected before resource calls '+str(n),call('NextFault',n) in (2,3,8) and value('creates')==1 and not value('closes'))
for n in range(1,6):
 begin();call('CreateMain');check('terminal/history/slot/control/navigation transition refused '+str(n),call('NextEvent',n) in (2,8) and value('creates')==1 and not value('closes'))
for n in range(1,4):
 begin();call('CreateMain');call('Active',n);check('active resource prevents replacement '+str(n),call('CreateMain')==4 and value('creates')==1 and not value('closes'))
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'sourceFilesSHA256':hashes,'producerSHA256':digest(Path(__file__)),'scope':'Compiled next-dialogue owner against fixture SDK create/close; validates factory CNC and VAD device selection, canonical plan validation, ownership and failure retention. No transition Run, command dispatch or physical proof.','physicalHardwareTested':False,'controllerIntegrated':False}
OUT=HERE.parent/'GMarket-replacement-v1-candidate';(OUT/'speech-next-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({'passed':True,'caseCount':len(cases)},indent=2))
