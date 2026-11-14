"""Compiled ARM CE thread adapter with deterministic thread/session fixtures."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import *
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
names=('runtime/speech-worker-ce.c','runtime/speech-worker-ce.h','runtime/speech-worker.h','runtime/speech-session.h','runtime/speech-library.h','runtime/speech-engine.h','runtime/speech-assets.h','runtime/protocol.h')
hashes={n:digest(HERE/n) for n in names};BUILD=HERE/'build/speech-worker-ce-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text(r'''
#include "../../runtime/speech-worker-ce.c"
GM_SPEECH_THREADS api;GM_U32 wait_result,wait_calls,wait_timeout,close_result,close_calls,start_calls,start_ok,args_ok;
GM_U32 Task(void*p){return 0;}
void*CreateThread(void*a,GM_U32 stack,GM_U32(*f)(void*),void*p,GM_U32 flags,GM_U32*id){start_calls++;args_ok=!a&&!stack&&f==Task&&p==(void*)77&&!flags&&!id;return start_ok?(void*)99:0;}
GM_U32 WaitForSingleObject(void*h,GM_U32 timeout){wait_calls++;wait_timeout=timeout;return h==(void*)99?wait_result:0xffffffffu;}
int CloseHandle(void*h){close_calls++;return close_result;}
void Entry(void){gm_speech_threads_ce(&api);wait_result=258;wait_calls=wait_timeout=close_calls=start_calls=args_ok=0;close_result=start_ok=1;}
GM_U32 Start(void){return (GM_U32)api.start(api.context,Task,(void*)77);}
GM_U32 NoEntry(void){return (GM_U32)api.start(api.context,0,0);}
GM_U32 Poll(GM_U32 h){return api.poll(api.context,(void*)h);}
GM_U32 Close(GM_U32 h){return api.close(api.context,(void*)h);}
void WaitResult(GM_U32 n){wait_result=n;}
void CloseResult(GM_U32 n){close_result=n;}
void StartResult(GM_U32 n){start_ok=n;}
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
call('Entry');check('CE CreateThread passes exact entry argument and defaults',call('Start')==99 and value('args_ok')==1 and value('start_calls')==1)
check('null entry never reaches CreateThread',call('NoEntry')==0 and value('start_calls')==1)
call('StartResult',0);check('launch failure preserves null no-worker contract',call('Start')==0)
check('timeout is busy and all waits nonblocking',call('Poll',99)==4 and value('wait_timeout')==0)
check('live thread close refused before CloseHandle',call('Close',99)==4 and value('close_calls')==0)
call('WaitResult',0);check('terminal wait confirmed',call('Poll',99)==0 and value('wait_timeout')==0)
check('terminal handle rechecked then closed',call('Close',99)==0 and value('close_calls')==1)
call('CloseResult',0);check('failed CloseHandle uncertain',call('Close',99)==7 and value('close_calls')==2)
for n in (128,0xffffffff,1,13):
 call('WaitResult',n);before=value('close_calls');check('unexpected wait status retains handle '+str(n),call('Poll',99)==7 and call('Close',99)==7 and value('close_calls')==before)
before=value('wait_calls');check('null handle rejected without kernel wait',call('Poll',0)==3 and call('Close',0)==3 and value('wait_calls')==before)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'sourceFilesSHA256':hashes,'producerSHA256':digest(Path(__file__)),'scope':'Production ARM CE adapter with deterministic kernel API fixtures. Native thread checks are separate.','nativeThreadTested':False,'physicalHardwareTested':False,'controllerIntegrated':False}
OUT=HERE.parent/'GMarket-replacement-v1-candidate';(OUT/'speech-worker-ce-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({'passed':True,'caseCount':len(cases)},indent=2))
