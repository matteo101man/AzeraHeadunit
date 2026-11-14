"""Production ARM flow planner against original factory ARM row lookup."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
import pefile
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
names=('runtime/speech-history.c','runtime/speech-history.h','runtime/speech-flow.c','runtime/speech-flow.h','runtime/speech-flow-table.h','runtime/speech-result.h','runtime/speech-session.h','runtime/speech-library.h','runtime/speech-engine.h','runtime/speech-assets.h','runtime/protocol.h')
hashes={n:digest(HERE/n) for n in names};BUILD=HERE/'build/speech-history-tests';BUILD.mkdir(parents=True,exist_ok=True)
partition_path=HERE.parent/'GMarket-replacement-v1-candidate/speech-flow-partition.json';partition=json.loads(partition_path.read_text());rows=partition['rows']
assert partition['producerSHA256']==digest(HERE/'prepare-speech-flow.py') and partition['headerSHA256']==hashes['runtime/speech-flow-table.h']
(BUILD/'harness.c').write_text(r'''
#include "../../runtime/speech-flow.c"
#include "../../runtime/speech-history.c"
GM_SPEECH_HISTORY history;GM_SPEECH_FRAME frame,out;GM_SPEECH_CHOICE choice;
void Entry(void){gm_speech_history_init(&history,7);gm_history_zero(&frame,sizeof frame);}
GM_U32 Make(GM_U32 n){const char*text=n==0?">main_menu_with_phone<":n==1?">dial_number<":n==2?">s.track<":n==3?">next_page<":">map<";GM_U32 i;gm_history_zero(&frame,sizeof frame);choice.valid=1;choice.epoch=7;for(i=0;text[i];i++)choice.choice[i]=text[i];choice.choice[i]=0;choice.length=i;frame.arguments.valid=1;frame.arguments.epoch=7;return gm_speech_flow_plan(&choice,7,GM_FLOW_MENU,&frame.plan);}
GM_U32 Push(void){return gm_speech_history_push(&history,&frame);}
GM_U32 Restore(GM_U32 epoch,GM_U32 back){return gm_speech_history_restore(&history,epoch,back,&out);}
GM_U32 Count(void){return history.count;}
GM_U32 Index(void){return out.plan.index;}
void Clear(void){gm_speech_history_clear(&history);}
void Fault(GM_U32 n){if(n==1)frame.plan.dialogue[0]='N';if(n==2)frame.arguments.epoch=8;if(n==3)frame.arguments.mask=1024;if(n==4)frame.arguments.lengths[0]=512;if(n==5){frame.arguments.mask=1;frame.arguments.lengths[0]=3;frame.arguments.values[0][1]='a';}if(n==6)frame.arguments.valid=0;}
void Slot(void){frame.arguments.mask=1;frame.arguments.lengths[0]=2;frame.arguments.values[0][0]='4';frame.arguments.values[0][1]='2';}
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
begin();check('empty history refuses repeat',call('Restore',7,0)==2)
call('Make',0);check('root push',call('Push')==0 and call('Count')==1)
check('root cannot be popped by Back',call('Restore',7,1)==2 and call('Count')==1)
call('Make',1);check('phone frame push',call('Push')==0 and call('Count')==2)
check('repeat retains top frame',call('Restore',7,0)==0 and call('Index')==21 and call('Count')==2)
check('Back returns predecessor atomically',call('Restore',7,1)==0 and call('Index')==200 and call('Count')==1)
for n in range(1,7):
 begin();call('Make',1);call('Fault',n);check('invalid frame leaves history unchanged '+str(n),call('Push') in (3,8) and call('Count')==0)
for n in (3,4):
 begin();call('Make',n);check('history reference/navigation cannot enter history '+str(n),call('Push') in (2,8) and call('Count')==0)
begin();call('Make',2);call('Slot');check('slot frame copied',call('Push')==0)
cpu.mem_write(symbols['frame'],b'\0'*6348);check('repeat retains copied slot text after source reset',call('Restore',7,0)==0 and bytes(cpu.mem_read(symbols['out']+1176+52,3))==b'42\0')
check('stale restore clears output without popping',call('Restore',8,1)==8 and call('Count')==1 and not any(cpu.mem_read(symbols['out'],6348)))
begin();call('Make',1)
for n in range(8):check('bounded history push '+str(n),call('Push')==0)
check('full history refuses without dropping prior frames',call('Push')==4 and call('Count')==8)
for n in range(7):check('Back sequence '+str(n),call('Restore',7,1)==0 and call('Count')==7-n)
call('Clear');check('clear revokes and erases all stored frames',not any(cpu.mem_read(symbols['history'],12+8*6348)) and call('Push')==8 and call('Restore',7,0)==8)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'sourceFilesSHA256':hashes,'producerSHA256':digest(Path(__file__)),'partitionSHA256':digest(partition_path),'scope':'Bounded owned non-navigation history and slot copies, canonical-plan refusal and atomic Back/Repeat behavior. Factory sequence derived from recovered 0x45730/0x468c0/0x46978; no original history ARM execution, SDK action dispatch or hardware proof.','originalHistoryExecuted':False,'physicalHardwareTested':False,'controllerIntegrated':False}
OUT=HERE.parent/'GMarket-replacement-v1-candidate';(OUT/'speech-history-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({'passed':True,'caseCount':len(cases)},indent=2))

