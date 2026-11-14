"""Production ARM flow planner against original factory ARM row lookup."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
import pefile
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
names=('runtime/speech-render.c','runtime/speech-render.h','runtime/speech-history.c','runtime/speech-history.h','runtime/speech-flow.c','runtime/speech-flow.h','runtime/speech-flow-table.h','runtime/speech-result.h','runtime/speech-session.h','runtime/speech-library.h','runtime/speech-engine.h','runtime/speech-assets.h','runtime/protocol.h')
hashes={n:digest(HERE/n) for n in names};BUILD=HERE/'build/speech-render-tests';BUILD.mkdir(parents=True,exist_ok=True)
partition_path=HERE.parent/'GMarket-replacement-v1-candidate/speech-flow-partition.json';partition=json.loads(partition_path.read_text());rows=partition['rows']
assert partition['producerSHA256']==digest(HERE/'prepare-speech-flow.py') and partition['headerSHA256']==hashes['runtime/speech-flow-table.h']
(BUILD/'harness.c').write_text(r'''
#include "../../runtime/speech-flow.c"
#include "../../runtime/speech-render.c"
GM_SPEECH_FRAME frame;GM_SPEECH_RENDER rendered;GM_SPEECH_CHOICE choice;
void Entry(void){gm_render_zero(&frame,sizeof frame);}
GM_U32 Make(GM_U32 n){const char*text=n==0?">radio<":n==1?">s.AM_frequency<":n==2?">s1.CD_changer_disc_track<":n==3?">s.XM_category<":n==4?">map<":">back<";GM_U32 i;gm_render_zero(&frame,sizeof frame);choice.valid=1;choice.epoch=7;for(i=0;text[i];i++)choice.choice[i]=text[i];choice.choice[i]=0;choice.length=i;frame.arguments.valid=1;frame.arguments.epoch=7;return gm_speech_flow_plan(&choice,7,GM_FLOW_MENU,&frame.plan);}
GM_U32 Render(GM_U32 epoch){return gm_speech_render_prepare(&frame,epoch,&rendered);}
void Slot(GM_U32 n,GM_U32 mode){const char*text=mode==0?"9 100":mode==1?"2":mode==2?"": "Jazz";GM_U32 i;frame.arguments.mask|=1u<<n;for(i=0;text[i];i++)frame.arguments.values[n][i]=text[i];frame.arguments.values[n][i]=0;frame.arguments.lengths[n]=i;}
GM_U32 MakeRow(GM_U32 n){GM_U32 i;gm_render_zero(&frame,sizeof frame);choice.valid=1;choice.epoch=7;for(i=0;gm_flow_rows[n].event[i];i++)choice.choice[i]=gm_flow_rows[n].event[i];choice.choice[i]=0;choice.length=i;frame.arguments.valid=1;frame.arguments.epoch=7;frame.arguments.mask=1023;for(i=0;i<10;i++){frame.arguments.lengths[i]=1;frame.arguments.values[i][0]='2';}return gm_speech_flow_plan(&choice,7,GM_FLOW_MENU,&frame.plan);}
void Fault(GM_U32 n){if(n==1)frame.plan.prompt[0]='X';if(n==2)frame.arguments.epoch=8;if(n==3)frame.arguments.mask=1024;if(n==4)frame.arguments.lengths[0]=512;if(n==5){frame.arguments.mask=1;frame.arguments.lengths[0]=3;frame.arguments.values[0][1]='x';}}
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
def text(offset):return bytes(cpu.mem_read(symbols['rendered']+offset,512)).split(b'\0')[0].decode()
def word(offset):return struct.unpack('<I',bytes(cpu.mem_read(symbols['rendered']+offset,4)))[0]
def zero():return not any(cpu.mem_read(symbols['rendered'],12+8*5640))
call('Entry');call('Make',0);check('fixed prompt preserved',call('Render',7)==0 and word(0)==1 and word(8)==1 and word(12)==1 and text(20)=='<F_radio>')
call('Make',1);check('missing referenced slot rejects entire output',call('Render',7)==2 and zero())
call('Slot',0,0);check('factory placeholder and number normalization',call('Render',7)==0 and text(20)=='<F_AM_frequency_(d.00)>' and word(16)==1 and text(532)=='900')
call('Make',2);call('Slot',0,1);call('Slot',1,3);check('two arguments preserve per-segment order',call('Render',7)==0 and text(20)=='<F_CD_changer_disc_(d.00)_track_(d.01)>' and word(16)==2 and text(532)=='2' and text(1044)=='Jazz')
call('Make',3);call('Slot',0,3);check('standalone text then prompt',call('Render',7)==0 and word(8)==2 and word(12)==2 and text(20)=='Jazz' and text(5660)=='<F_selectLine>')
call('Make',3);call('Slot',0,2);check('empty present standalone slot skips speech call',call('Render',7)==0 and word(8)==1 and text(20)=='<F_selectLine>')
call('Make',1);call('Slot',0,2);check('empty present embedded value stays empty',call('Render',7)==0 and word(16)==1 and text(532)=='')
for n in range(1,6):
 call('Make',1);call('Fault',n);check('bad canonical/argument data clears output '+str(n),call('Render',7) in (3,8) and zero())
call('Make',0);check('stale epoch clears output',call('Render',8)==8 and zero())
call('Make',4);check('navigation cannot render',call('Render',7)==8 and zero())
call('Make',5);check('control event has zero segments',call('Render',7)==0 and word(8)==0)
call('Make',2);call('Slot',0,1);check('missing later argument clears partial work',call('Render',7)==2 and zero())
call('Slot',1,3);check('render owns both argument strings',call('Render',7)==0);before=bytes(cpu.mem_read(symbols['rendered'],45132));cpu.mem_write(symbols['frame'],b'\0'*6348);check('source reset cannot alter rendered output',bytes(cpu.mem_read(symbols['rendered'],45132))==before)
for row in rows:
 if row['allowed']:
  check('factory non-navigation template supported '+str(row['index']),call('MakeRow',row['index'])==0 and call('Render',7)==0 and word(0)==1 and word(8)<=8)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'sourceFilesSHA256':hashes,'producerSHA256':digest(Path(__file__)),'partitionSHA256':digest(partition_path),'scope':'Compiled canonical non-navigation prompt segment/argument preparation derived from factory 0x44520. No original helper ARM replay or SDK playback in this validator. Missing referenced values reject instead of factory empty substitution.','originalHelperExecuted':False,'physicalHardwareTested':False,'controllerIntegrated':False}
OUT=HERE.parent/'GMarket-replacement-v1-candidate';(OUT/'speech-render-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({'passed':True,'caseCount':len(cases)},indent=2))
