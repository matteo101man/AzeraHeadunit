"""Compiled ARM event table ordering, saturation and session retirement checks."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import *
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
names=('runtime/speech-events.c','runtime/speech-events.h','runtime/protocol.h','validate-speech-events.py')
hashes={n:digest(HERE/n) for n in names}
BUILD=HERE/'build/speech-event-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text(r'''
#include "../../runtime/speech-events.c"
GM_SPEECH_EVENTS owner;GM_SPEECH_EVENT result;
void Entry(void){gm_speech_events_init(&owner);result.message=result.epoch=result.sequence=0xdeadbeef;}
GM_U32 Bind(GM_U32 epoch){return gm_speech_events_bind(&owner,epoch);}
GM_U32 Op(GM_U32 index){return ((GM_U32(*)(void*,GM_U32))owner.table[index])((void*)owner.table[1],99);}
GM_U32 NullOp(void){return gm_speech_stream_6(0);}
GM_U32 Pop(GM_U32 epoch){return gm_speech_events_pop(&owner,epoch,&result);}
GM_U32 BadPop(GM_U32 n){return n?gm_speech_events_pop(&owner,7,0):gm_speech_events_pop(0,7,&result);}
void Revoke(void){gm_speech_events_revoke(&owner);}
void Limit(void){owner.sequence=0xffffffffu;}
GM_U32 Table(void){return (GM_U32)owner.table;}GM_U32 Context(void){return (GM_U32)&owner;}
GM_U32 Count(void){return owner.count;}GM_U32 Failed(void){return owner.failed;}GM_U32 Error(void){return owner.error;}
GM_U32 Queue(void){return (GM_U32)owner.queue;}
''')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
for cmd in ([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-ffreestanding','-fno-builtin','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')],
 [str(zig),'build-exe',str(BUILD/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')]):
 r=subprocess.run(cmd,capture_output=True,text=True);assert r.returncode==0,r.stdout+r.stderr
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
for a,d in sections:cpu.mem_write(a,d)
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def call(n,*args):
 for r,v in zip(regs,args):cpu.reg_write(r,v)
 cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0);cpu.emu_start(symbols[n],0x8fff0,count=100000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0,n
 return cpu.reg_read(UC_ARM_REG_R0)
def result():return struct.unpack('<3I',bytes(cpu.mem_read(symbols['result'],12)))
cases=[]
def check(n,ok):assert ok,n;cases.append(n)
call('Entry');check('invalid zero epoch bind',call('Bind',0)==3);check('bind stable table',call('Bind',7)==0)
table=struct.unpack('<6I',bytes(cpu.mem_read(call('Table'),24)))
check('24-byte ABI with stable context',table[0]==24 and table[1]==call('Context') and all(table[2:]))
check('rebind denied',call('Bind',8)==4)
check('empty queue leaves destination intact',call('Pop',7)==4 and result()==(0xdeadbeef,)*3)
check('null context callback refused',call('NullOp')==1)
for n in (0,1):check('null pop argument '+str(n),call('BadPop',n)==3)
for index in (2,3,4):check('enqueue message '+str(index),call('Op',index)==0)
check('diagnostic emits nothing',call('Op',5)==0 and call('Count')==3)
check('wrong session cannot consume',call('Pop',8)==8 and call('Count')==3)
check('zero epoch cannot consume',call('Pop',0)==3 and call('Count')==3)
for index in range(3):check('exact ordered value '+str(index),call('Pop',7)==0 and result()==(0x8006+index,7,index+1))
for round in range(4):
 for index in range(16):check('wrap enqueue '+str((round,index)),call('Op',2+index%3)==0)
 for index in range(16):check('wrap drain '+str((round,index)),call('Pop',7)==0 and result()==(0x8006+index%3,7,4+round*16+index))
for index in range(16):assert call('Op',2)==0
check('saturation latches failure without overwriting',call('Op',3)==1 and call('Count')==16 and call('Failed')==1 and call('Error')==111)
check('incomplete lifecycle cannot drain',call('Pop',7)==7 and call('Count')==16)
check('failure prevents later submissions',call('Op',4)==1 and call('Count')==16)
call('Revoke');check('retirement zeroes all queued events',call('Count')==0 and bytes(cpu.mem_read(call('Queue'),16*12))==bytes(16*12))
check('retired table stays stable',struct.unpack('<6I',bytes(cpu.mem_read(call('Table'),24)))==table)
check('retired owner never rebinds',call('Bind',9)==4)
check('retirement preserves fault',call('Failed')==1 and call('Error')==111)
for index in (2,3,4):check('retired callback refused '+str(index),call('Op',index)==1)
check('retired pop refused',call('Pop',7)==8)
call('Entry');call('Bind',7);call('Limit')
check('sequence exhaustion cannot wrap',call('Op',2)==1 and call('Count')==0 and call('Failed')==1)
contract=ROOT/'analysis/bluetooth-re/speech-stream-contract-validation.json';original=json.loads(contract.read_text())
assert original['passed'] and original['originalSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe')
assert original['producerSHA256']==digest(ROOT/'analysis/bluetooth-re/validate_speech_stream_contract.py')
assert hashes=={n:digest(HERE/n) for n in names}
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'sourceFilesSHA256':hashes,
 'producerSHA256':digest(Path(__file__)),'originalContractSHA256':digest(contract),'originalVoiceHandlerSHA256':original['originalSHA256'],
 'scope':'Actual maintained ARM callback table with bounded owner queue; no native SDK callback threading, suppression/dialogue owner integration or physical readiness evidence.',
 'speechEngineInitialized':False,'controllerIntegrated':False,'physicalHardwareTested':False}
OUT=HERE.parent/'GMarket-replacement-v1-candidate';(OUT/'speech-events-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','caseCount','scope')},indent=2))
