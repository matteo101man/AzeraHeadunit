"""The private C/C++ clock matcher follows original ARM register results exactly."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
ROOT=Path(__file__).resolve().parents[2];OUT=ROOT/'carplay-ce/build/audio-clock-model-tests';OUT.mkdir(parents=True,exist_ok=True);sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
proof_path=ROOT/'carplay-ce/build/audio-clock-tests/validation.json';proof=json.loads(proof_path.read_text());assert proof['passed'] and proof['originalARMExecuted'] and proof['nominalPCMRate']==44100
for n,h in proof['sourceSHA256'].items():assert sha(ROOT/n)==h,n
header=ROOT/'carplay-ce/tests/azera-audio-clock.h';(OUT/'model.c').write_text('#include "azera-audio-clock.h"\nuint32_t regs[5],bytes=4,null;uint32_t Run(void){return AzeraAudioPcmRate(null?0:regs,bytes);}\n')
(OUT/'layout.ld').write_text('ENTRY(Run)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
for args in [[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-I',header.parent,'-c',OUT/'model.c','-o',OUT/'model.o'],[zig,'build-exe',OUT/'model.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'model.elf')]]:
 r=subprocess.run([str(x) for x in args],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x100000)
with (OUT/'model.elf').open('rb') as f:
 e=ELFFile(f);symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
def run(regs,size=4,null=False):
 u.mem_write(symbols['regs'],struct.pack('<5I',*regs));u.mem_write(symbols['bytes'],struct.pack('<I',size));u.mem_write(symbols['null'],struct.pack('<I',int(null)));u.reg_write(UC_ARM_REG_SP,0x10f000);u.reg_write(UC_ARM_REG_LR,0x100000);u.emu_start(symbols['Run'],0x100000,count=1000);assert u.reg_read(UC_ARM_REG_PC)==0x100000;return u.reg_read(UC_ARM_REG_R0)
checks=0
for case in proof['device1Configurations']:
 regs=[case['registers'][off] for off in ['0x2c','0x28','0x48','0x24','0x20']]
 for size in [2,4]:assert run(regs,size)==44100;checks+=1
 for field in range(5):
  for bit in range(32):
   bad=regs.copy();bad[field]^=1<<bit;assert run(bad)==0;checks+=1
 for size in [0,1,3,8,0xffffffff]:assert run(regs,size)==0;checks+=1
 assert run(regs,null=True)==0;checks+=1
report=dict(passed=True,compiledARM=True,checks=checks,originalDriverRegisterCases=4,nominalPCMRate=44100,unknownProfilesSelectNoOverride=True,sourceSHA256={str(p.relative_to(ROOT)):sha(p) for p in [Path(__file__),header,proof_path]},ARM_SHA256=sha(OUT/'model.elf'),physicalClockMeasured=False,scope='Exact register tuples come from unchanged original driver ARM, not the matcher. Every single register bit mutation, invalid element size and null configuration selects no Azera clock override. Native transmitter/host interaction is tested separately.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
