"""Compiled ARM SDK retirement worker with deterministic thread/session fixtures."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import *
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
names=tuple(n for n in ('runtime/speech-retire.c','runtime/speech-retire.h','runtime/speech-controller.h','runtime/speech-collection.h','runtime/speech-collection.h','runtime/speech-worker.h','runtime/speech-turn.h','runtime/speech-frame.h','runtime/speech-result.h','runtime/speech-history.h','runtime/speech-flow.h','runtime/speech-session.h','runtime/speech-library.h','runtime/speech-engine.h','runtime/speech-assets.h','runtime/protocol.h'))
hashes={n:digest(HERE/n) for n in names};BUILD=HERE/'build/speech-retire-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text(r'''
#include "../../runtime/speech-retire.c"
GM_SPEECH_RETIRE job;GM_SPEECH_CONTROLLER ctl;GM_SPEECH_SESSION session;GM_SPEECH_RESULT result;GM_SPEECH_LIBRARY library;
GM_U32 calls,mask,fault,terminal,closes,launches,kernel_fault;GM_U32(*task)(void*);void*argument;
GM_U32 Step(GM_U32 n){calls++;mask|=1u<<n;return fault==n?GM_UNKNOWN:GM_OK;}
GM_U32 gm_speech_session_close_dialogue(GM_SPEECH_SESSION*s){GM_U32 e=Step(1);if(!e)s->handle=0;return e;}
GM_U32 gm_speech_session_engine_close(GM_SPEECH_SESSION*s){return Step(2);}
GM_U32 gm_speech_result_clear(GM_SPEECH_RESULT*r){GM_U32 e=Step(3);if(!e)session.result_owner=0;return e;}
GM_U32 gm_speech_session_close(GM_SPEECH_SESSION*s){GM_U32 e=Step(4);if(!e)s->module=0;return e;}
void*Start(void*c,GM_U32(*f)(void*),void*p){if(kernel_fault==1)return 0;task=f;argument=p;launches++;return (void*)99;}
GM_U32 Poll(void*c,void*h){return kernel_fault==2?GM_UNKNOWN:(terminal?GM_OK:GM_BUSY);}
GM_U32 Close(void*c,void*h){closes++;return kernel_fault==3?GM_UNKNOWN:GM_OK;}
void Entry(void){GM_U32 i;gm_speech_retire_init(&job);for(i=0;i<sizeof ctl;i++)((GM_U8*)&ctl)[i]=0;for(i=0;i<sizeof session;i++)((GM_U8*)&session)[i]=0;for(i=0;i<sizeof result;i++)((GM_U8*)&result)[i]=0;ctl.phase=GM_VC_QUIESCED;ctl.epoch=7;ctl.session=&session;ctl.result=&result;ctl.threads.start=Start;ctl.threads.poll=Poll;ctl.threads.close=Close;session.epoch=7;session.phase=GM_SESSION_LIVE;session.handle=88;session.module=(void*)77;session.library=&library;session.result_owner=&result;library.phase=GM_LIBRARY_READY;library.module=(void*)77;result.epoch=7;result.phase=GM_RESULT_BOUND;result.session=&session;calls=mask=fault=terminal=closes=launches=kernel_fault=0;}
GM_U32 StartJob(void){return gm_speech_retire_start(&job,&ctl);}
GM_U32 Tick(void){return gm_speech_retire_poll(&job);}
GM_U32 Clear(void){return gm_speech_retire_clear(&job);}
GM_U32 Handle(void){return (GM_U32)job.thread;}
GM_U32 JobStep(void){return job.step;}
void Execute(void){task(argument);}
void Terminal(void){terminal=1;}
void Fault(GM_U32 n){fault=n;}
void KernelFault(GM_U32 n){kernel_fault=n;}
void Unquiesced(void){ctl.phase=GM_VC_LISTENING;}
void Armed(void){session.armed=1;}
void Stale(void){result.epoch=8;}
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
begin();check('SDK closes scheduled without owner call',call('StartJob')==1 and not value('calls'))
check('duplicate start and active clear refused',call('StartJob')==4 and call('Clear')==4)
call('Execute');check('dialogue engine result session close order completed',value('calls')==4 and value('mask')==30 and call('JobStep')==5)
check('task done alone cannot release thread',call('Tick')==4 and call('Handle')==99 and not value('closes'))
call('Terminal');check('terminal retirement worker joined once',call('Tick')==0 and call('Handle')==0 and value('closes')==1)
check('joined poll never repeats SDK closes',call('Tick')==0 and value('calls')==4 and value('closes')==1)
check('completed job explicitly clears',call('Clear')==0)
for n in range(1,5):
 begin();call('StartJob');call('Fault',n);call('Execute');call('Terminal');check('partial close stops at failed step '+str(n),call('Tick')==7 and value('calls')==n and value('mask')==sum(1<<i for i in range(1,n+1)) and call('JobStep')==n)
 check('partial retirement cannot replay or clear '+str(n),call('StartJob')==7 and call('Clear')==7 and call('Tick')==7 and value('calls')==n)
for n in (2,3):
 begin();call('StartJob');call('Execute');call('Terminal');call('KernelFault',n);check('uncertain wait or close retains thread '+str(n),call('Tick')==7 and call('Handle')==99 and call('Clear')==7)
begin();call('KernelFault',1);check('known no-thread launch failure permits retry',call('StartJob')==2);call('KernelFault',0);check('retry starts exactly once',call('StartJob')==1 and value('launches')==1)
begin();call('Unquiesced');check('live controller prevents SDK retirement',call('StartJob')==4 and not value('launches'))
begin();call('Armed');check('armed callbacks prevent SDK retirement',call('StartJob')==4 and not value('launches'))
begin();call('Stale');check('stale binding prevents SDK retirement',call('StartJob')==8 and not value('launches'))
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'sourceFilesSHA256':hashes,'producerSHA256':digest(Path(__file__)),'scope':'Production ARM retirement sequencing with deterministic SDK close/thread fixtures. Native SDK and CE worker validation separate.','controllerIntegrated':False,'physicalHardwareTested':False}
OUT=HERE.parent/'GMarket-replacement-v1-candidate';(OUT/'speech-retire-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({'passed':True,'caseCount':len(cases)},indent=2))
