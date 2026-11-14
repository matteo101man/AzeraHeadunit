"""Compiled ARM collection worker with deterministic thread/session fixtures."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import *
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
names=tuple(n for n in ('runtime/speech-collection.c','runtime/speech-collection.h','runtime/speech-worker.h','runtime/speech-turn.h','runtime/speech-frame.h','runtime/speech-result.h','runtime/speech-history.h','runtime/speech-flow.h','runtime/speech-session.h','runtime/speech-library.h','runtime/speech-engine.h','runtime/speech-assets.h','runtime/protocol.h'))
hashes={n:digest(HERE/n) for n in names};BUILD=HERE/'build/speech-collection-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text(r'''
#include "../../runtime/speech-collection.c"
GM_SPEECH_COLLECTION collection;GM_SPEECH_WORKER worker;GM_SPEECH_RESULT result;GM_SPEECH_SESSION session;
GM_U32 launches,closes,collects,terminal,fault;GM_U32(*task)(void*);void*arg;
GM_U32 gm_speech_turn_collect(GM_SPEECH_TURN*t,GM_SPEECH_RESULT*r,GM_U32 epoch,GM_U32 context,GM_SPEECH_SLOT*s){collects++;t->phase=fault==4?GM_TURN_UNKNOWN:GM_TURN_READY;return fault==4?GM_UNKNOWN:(fault==5?GM_UNAVAILABLE:GM_OK);}
void*Start(void*c,GM_U32(*f)(void*),void*p){if(fault==1)return 0;launches++;task=f;arg=p;return (void*)99;}
GM_U32 Poll(void*c,void*h){return fault==2?GM_UNKNOWN:(terminal?GM_OK:GM_BUSY);}
GM_U32 Close(void*c,void*h){closes++;return fault==3?GM_UNKNOWN:GM_OK;}
void Entry(void){GM_U32 i;gm_speech_collection_init(&collection);for(i=0;i<sizeof worker;i++)((GM_U8*)&worker)[i]=0;worker.phase=GM_WORKER_JOINED;worker.epoch=7;worker.session=&session;worker.threads.start=Start;worker.threads.poll=Poll;worker.threads.close=Close;result.session=&session;result.epoch=7;launches=closes=collects=terminal=fault=0;}
GM_U32 StartJob(void){return gm_speech_collection_start(&collection,&worker,&result,GM_FLOW_MENU);}
GM_U32 Tick(void){return gm_speech_collection_poll(&collection);}
GM_U32 Clear(void){return gm_speech_collection_clear(&collection);}
GM_U32 Handle(void){return (GM_U32)collection.thread;}
void Execute(void){task(arg);}
void Terminal(void){terminal=1;}
void Fault(GM_U32 n){fault=n;}
void Inflight(void){worker.run_thread=(void*)11;}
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
begin();check('start schedules collection without owner SDK calls',call('StartJob')==1 and value('collects')==0)
check('duplicate launch and active clear refused',call('StartJob')==4 and call('Clear')==4)
call('Execute');check('worker done cannot substitute for terminal thread',call('Tick')==4 and value('closes')==0)
call('Terminal');check('terminal collection joined and closed exactly once',call('Tick')==0 and value('collects')==1 and value('closes')==1 and call('Handle')==0)
check('joined poll cannot replay or reclose',call('Tick')==0 and value('closes')==1 and call('StartJob')==4)
check('clear erases result storage after join',call('Clear')==0)
begin();call('Inflight');check('unjoined Run prevents collection',call('StartJob')==4 and not value('launches'))
begin();call('Stale');check('stale result prevents collection',call('StartJob')==8 and not value('launches'))
begin();call('Fault',1);check('known launch failure can retry',call('StartJob')==2);call('Fault',0);check('retry creates one worker',call('StartJob')==1 and value('launches')==1)
for n in (2,3):
 begin();call('StartJob');call('Execute');call('Terminal');call('Fault',n);check('uncertain kernel operation retains token '+str(n),call('Tick')==7 and call('Handle')==99 and call('Clear')==7 and call('StartJob')==7)
begin();call('StartJob');call('Fault',4);call('Execute');call('Terminal');check('SDK uncertainty remains unknown after thread join',call('Tick')==7 and call('Handle')==0 and call('Clear')==7)
begin();call('StartJob');call('Fault',5);call('Execute');call('Terminal');check('known SDK failure preserved after join',call('Tick')==2 and call('Handle')==0 and call('Clear')==0)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'sourceFilesSHA256':hashes,'producerSHA256':digest(Path(__file__)),'scope':'Production ARM asynchronous collection with deterministic thread and turn fixtures. Native SDK coverage separate.','physicalHardwareTested':False,'controllerIntegrated':False}
OUT=HERE.parent/'GMarket-replacement-v1-candidate';(OUT/'speech-collection-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({'passed':True,'caseCount':len(cases)},indent=2))
