"""Production ARM file backend under explicit OS failure fixtures."""
from pathlib import Path
import hashlib,json,re,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;OUT=HERE/'build/faults';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def expand(p):return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1]),p.read_text(),flags=re.M)
(OUT/'harness.c').write_text(expand(HERE/'files-fault-test.c'))
(OUT/'layout.ld').write_text('ENTRY(Run)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
for cmd in [[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O1','-ffreestanding','-fshort-wchar','-fno-builtin','-c',OUT/'harness.c','-o',OUT/'harness.o'],[zig,'build-exe',OUT/'harness.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')]]:
 r=subprocess.run([str(x) for x in cmd],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x500000);u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=ELFFile(f);entry=e.header['e_entry']
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
u.reg_write(UC_ARM_REG_SP,0x7ff000);u.reg_write(UC_ARM_REG_LR,0x500000);u.emu_start(entry,0x500000,count=10000000)
bits=u.reg_read(UC_ARM_REG_R0);assert bits==16383 and u.reg_read(UC_ARM_REG_PC)==0x500000,hex(bits)
files=[HERE/'ce-files.c',HERE/'ce-files.h',HERE/'files-fault-test.c',Path(__file__)];report=dict(passed=True,compiledARM=True,groups=14,resultMask=bits,sourceSHA256={str(p.relative_to(ROOT)):sha(p) for p in files},armSHA256=sha(OUT/'harness.elf'),scope='CE file API fault fixtures: input paths/limits, retained find/file handles, read/short-write/flush/close/rename/delete failure, retry/abort and exact job token/size. Native actual filesystem is tested separately; no remote transport.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
