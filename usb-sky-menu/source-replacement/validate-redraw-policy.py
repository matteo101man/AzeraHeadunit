"""Execute production redraw policy on ARM, including wrap and visibility edges."""
from pathlib import Path
import hashlib,json,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
BUILD=HERE/'build/redraw-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text(r'''
#include "../../ui/redraw-policy.h"
static GM_REDRAW_POLICY policy;
void Reset(void){policy.at=policy.valid=policy.visible=policy.mode=0;}
int Tick(unsigned now,unsigned flags,unsigned mode){return gm_redraw_due(&policy,now,(int)mode,flags&1,flags&2,flags&4);}
void Paint(unsigned now,unsigned mode){gm_redraw_mark(&policy,now,(int)mode);}
void Entry(void){}
''')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
subprocess.run([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O1','-ffreestanding','-fno-builtin','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'test.o')],check=True)
subprocess.run([str(zig),'build-exe',str(BUILD/'test.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'test.elf')],check=True)
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
with (BUILD/'test.elf').open('rb') as f:
 elf=ELFFile(f);symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
 for section in elf.iter_sections():
  if section['sh_flags']&2 and section['sh_type']!='SHT_NOBITS':cpu.mem_write(section['sh_addr'],section.data())
def call(name,*args):
 for r,a in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2),args):cpu.reg_write(r,a&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0);cpu.emu_start(symbols[name],0x8fff0,count=100000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0
 return cpu.reg_read(UC_ARM_REG_R0)
cases=[]
for animated,expected in ((False,5),(True,25)):
 call('Reset');requests=sum(call('Tick',t,3 if animated else 1,0) for t in range(40,1001,40));assert requests==expected
 cases.append({'case':'animation' if animated else 'static','timerTicks':25,'redrawRequests':requests})
call('Reset');assert call('Tick',10,1,1);assert not call('Tick',20,1,1)
assert call('Tick',21,5,1);assert not call('Tick',22,1,1);assert call('Tick',23,1,2)
cases.append({'case':'forced feedback and page changes bypass static cadence'})
assert not call('Tick',24,0,2);assert call('Tick',24,1,2)
cases.append({'case':'hidden pages skip painting; becoming visible is immediate'})
call('Reset');call('Paint',0xfffffff0,14);assert not call('Tick',0xb7,1,14);assert call('Tick',0xb8,1,14)
cases.append({'case':'unsigned tick wrap preserves the exact 200 ms boundary'})
call('Paint',1000,14);assert not call('Tick',1199,1,14);assert call('Tick',1200,1,14)
cases.append({'case':'a real paint resets the periodic refresh deadline'})
report={'passed':True,'compiledARM':True,'cases':cases,'sourceSHA256':hashlib.sha256((HERE/'ui/redraw-policy.h').read_bytes()).hexdigest(),
        'scope':'Paint-admission policy, not measured physical FPS or CPU savings'}
(BUILD/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
