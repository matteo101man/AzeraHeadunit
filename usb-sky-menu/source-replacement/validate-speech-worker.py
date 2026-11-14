"""Compiled ARM worker lifecycle with deterministic thread/session fixtures."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import *
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
names=('runtime/speech-worker.c','runtime/speech-worker.h','runtime/speech-session.h','runtime/speech-library.h','runtime/speech-engine.h','runtime/speech-assets.h','runtime/protocol.h')
hashes={n:digest(HERE/n) for n in names};BUILD=HERE/'build/speech-worker-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text(r'''
#include "../../runtime/speech-worker.c"
GM_SPEECH_WORKER worker;GM_SPEECH_SESSION session;GM_SPEECH_THREADS api;
GM_U32 launches,closes,fail_start,fail_poll,fail_close,run_terminal,stop_terminal,run_calls,stop_calls;
GM_U32(*entry[2])(void*);void*args[2];
GM_U32 gm_speech_session_run(GM_SPEECH_SESSION*s){run_calls++;s->run_active=1;return GM_ACCEPTED;}
GM_U32 gm_speech_session_stop(GM_SPEECH_SESSION*s,GM_U32 epoch){stop_calls++;s->stop_active=1;return GM_OK;}
GM_U32 Gate(void*p){return GM_OK;}void Leave(void*p){}
GM_U32 Sdk(GM_U32 h){return 0;}
void*Start(void*c,GM_U32(*f)(void*),void*p){GM_U32 i=launches;if(fail_start)return 0;if(i>1)return 0;entry[i]=f;args[i]=p;launches++;return (void*)(i+1);}
GM_U32 Poll(void*c,void*h){if(fail_poll)return GM_UNAVAILABLE;return ((GM_U32)h==1?run_terminal:stop_terminal)?GM_OK:GM_BUSY;}
GM_U32 Close(void*c,void*h){closes++;return fail_close?GM_UNAVAILABLE:GM_OK;}
void Entry(void){gm_speech_worker_init(&worker);GM_U32 i;for(i=0;i<sizeof session;i++)((GM_U8*)&session)[i]=0;session.phase=GM_SESSION_LIVE;session.armed=1;session.epoch=7;session.handle=99;session.enter=Gate;session.leave=Leave;session.run=Sdk;session.stop=Sdk;api.context=0;api.start=Start;api.poll=Poll;api.close=Close;launches=closes=fail_start=fail_poll=fail_close=run_terminal=stop_terminal=run_calls=stop_calls=0;}
GM_U32 StartJob(void){return gm_speech_worker_start(&worker,&session,&api);}
GM_U32 Cancel(GM_U32 epoch){return gm_speech_worker_cancel(&worker,epoch);}
GM_U32 Tick(void){return gm_speech_worker_poll(&worker);}
GM_U32 Clear(void){return gm_speech_worker_clear(&worker);}
GM_U32 Phase(void){return worker.phase;}
GM_U32 RunHandle(void){return (GM_U32)worker.run_thread;}
GM_U32 StopHandle(void){return (GM_U32)worker.stop_thread;}
void EnterRun(void){entry[0](args[0]);worker.run_done=0;}
void EnterStop(void){entry[1](args[1]);worker.stop_done=0;}
void FinishRun(void){session.run_active=0;worker.run_done=1;run_terminal=1;if(!session.stop_active)session.completed=1;}
void FinishStop(void){session.stop_active=0;worker.stop_done=1;stop_terminal=1;if(!session.run_active)session.completed=1;}
void DoneBeforeTerminal(void){worker.run_done=1;session.run_active=0;session.completed=1;}
void Fault(GM_U32 n){if(n==1)fail_start=1;if(n==2)fail_poll=1;if(n==3)fail_close=1;if(n==4)session.phase=GM_SESSION_UNKNOWN;if(n==5)session.armed=0;if(n==6)session.enter=0;}
void RepairStart(void){fail_start=0;}
void FailedRun(void){worker.run_result=GM_UNAVAILABLE;worker.run_done=1;run_terminal=1;session.completed=1;}
void StopRace(void){worker.stop_result=GM_BUSY;worker.stop_done=1;stop_terminal=1;session.stop_active=0;}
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
def begin():call('Entry')
begin();check('start queues Run without calling SDK on owner',call('StartJob')==1 and value('launches')==1 and value('run_calls')==0)
check('duplicate start and clear refused',call('StartJob')==4 and call('Clear')==4)
check('stale cancellation rejected',call('Cancel',8)==8)
check('early cancellation queued',call('Cancel',7)==1 and call('Tick')==4 and value('launches')==1)
call('EnterRun');check('poll launches separate Stop without calling SDK',call('Tick')==4 and value('launches')==2 and value('stop_calls')==0)
check('repeated cancellation starts one control worker',call('Cancel',7)==1 and call('Tick')==4 and value('launches')==2)
call('EnterStop');call('FinishRun');check('Run joined while Stop remains pinned',call('Tick')==4 and call('RunHandle')==0 and call('StopHandle')==2 and value('closes')==1)
call('FinishStop');check('both terminal workers joined before ready',call('Tick')==0 and call('Phase')==2 and value('closes')==2)
check('joined polling never repeats close',call('Tick')==0 and value('closes')==2)
check('explicit clear permits new lifecycle',call('Clear')==0 and call('Phase')==0)
begin();call('StartJob');call('DoneBeforeTerminal');check('done flag alone never joins thread',call('Tick')==4 and call('RunHandle')==1 and value('closes')==0)
call('FinishRun');check('natural completion joins without Stop',call('Tick')==0 and value('launches')==1)
begin();call('Fault',1);check('known Run launch failure allows retry',call('StartJob')==2 and call('Phase')==0);call('RepairStart');check('Run retry launches exactly once',call('StartJob')==1 and value('launches')==1)
begin();call('StartJob');call('EnterRun');call('Cancel',7);call('Fault',1);check('Stop launch failure retains request and live Run',call('Tick')==4 and call('RunHandle')==1 and value('launches')==1);call('RepairStart');check('Stop launch retries on later poll',call('Tick')==4 and value('launches')==2)
for n in (2,3):
 begin();call('StartJob');call('FinishRun');call('Fault',n);check('uncertain wait or close retains handle '+str(n),call('Tick')==7 and call('Phase')==3 and call('RunHandle')==1)
 check('uncertain worker cannot replay or clear '+str(n),call('Tick')==7 and call('StartJob')==7 and call('Clear')==7)
for n in (4,5,6):
 begin();call('Fault',n);check('unknown revoked or missing gate refuses launch '+str(n),call('StartJob') in (2,7) and value('launches')==0)
begin();call('StartJob');call('EnterRun');call('Cancel',7);call('Tick');call('EnterStop');call('FinishStop');check('Stop can join first while Run stays pinned',call('Tick')==4 and call('StopHandle')==0 and call('RunHandle')==1);call('FinishRun');check('reverse join order completes',call('Tick')==0)
begin();call('StartJob');call('FinishRun');call('Fault',4);check('joined unknown SDK lifetime stays retained',call('Tick')==7 and call('Clear')==7)
begin();call('StartJob');call('FailedRun');check('stale completed session cannot promote rejected Run',call('Tick')==2 and call('Phase')==2)
begin();call('StartJob');call('EnterRun');call('Cancel',7);call('Tick');call('FinishRun');call('StopRace');check('Run wins Stop race and both threads join',call('Tick')==0 and value('closes')==2)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'sourceFilesSHA256':hashes,'producerSHA256':digest(Path(__file__)),'scope':'Deterministic thread/session fixtures execute production ARM worker scheduling, cancellation and joins. No OS threads, native SDK or recognition proof.','nativeThreadTested':False,'physicalHardwareTested':False,'controllerIntegrated':False}
OUT=HERE.parent/'GMarket-replacement-v1-candidate';(OUT/'speech-worker-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({'passed':True,'caseCount':len(cases)},indent=2))
