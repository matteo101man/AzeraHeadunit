"""Execute the production ARM timing core against independently modeled traffic."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
from timing_vectors import create
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/timing-tests';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
sources=[HERE/'timing.c',HERE/'tests/timing-fixture.c'];pins={str(p.relative_to(ROOT)):sha(p) for p in [*sources,HERE/'timing.h',HERE/'tests/timing_vectors.py',Path(__file__),*sorted((HERE/'tests/reference').glob('*timing*'))]}
def run(cmd):
 r=subprocess.run([str(x) for x in cmd],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
objects=[]
for p in sources:
 obj=OUT/(p.stem+'.o');run([zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-I',HERE,'-c',p,'-o',obj]);objects.append(obj)
(OUT/'layout.ld').write_text('ENTRY(Run)\nSECTIONS { . = 0x10000; .text : { *(.text*) } .rodata : { *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } }\n')
run([zig,'build-exe',*objects,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')])
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x500000);u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=ELFFile(f);symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
meta=create(OUT);commands=(OUT/'timing-commands.bin').read_bytes();expected=(OUT/'timing-expected.bin').read_bytes();actual=bytearray()
for i in range(meta['commands']):
 u.mem_write(symbols['timing_command'],commands[i*64:(i+1)*64]);u.reg_write(UC_ARM_REG_R0,0);u.reg_write(UC_ARM_REG_SP,0x7ff000);u.reg_write(UC_ARM_REG_LR,0x600000);u.emu_start(symbols['Run'],0x600000,count=1000000);assert u.reg_read(UC_ARM_REG_PC)==0x600000
 result=bytes(u.mem_read(symbols['timing_result'],128));assert result==expected[i*128:(i+1)*128],(i,result.hex(),expected[i*128:(i+1)*128].hex());actual+=result
(OUT/'actual.bin').write_bytes(actual)
report=dict(passed=True,compiledARM=True,groups=meta['groups'],checks=meta['checks'],contextBytes=144,commands=meta['commands'],vectors=meta,sourceSHA256=pins,armSHA256=sha(OUT/'harness.elf'),actualSHA256=sha(OUT/'actual.bin'),noFloatingPoint=True,OSClockChanged=False,UDPTransportTested=False,RTSPIntegrated=False,physicalPhoneTested=False)
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
