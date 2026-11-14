"""Execute production owner as ARM, explicit loader/thread/USB fixtures."""
from pathlib import Path
import hashlib,json,re,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;BUILD=HERE/'build/owner-tests';BUILD.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
pins={}
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def expand(p):
 pins[str(p.relative_to(ROOT))]=sha(p);return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).is_file() else HERE/m[1]),p.read_text(),flags=re.M)
(BUILD/'harness.c').write_text(expand(HERE/'tests/owner-arm.c'));pins[str(Path(__file__).relative_to(ROOT))]=sha(Path(__file__))
(BUILD/'layout.ld').write_text('ENTRY(Run)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
for cmd in [[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fshort-wchar','-fno-builtin','-c',BUILD/'harness.c','-o',BUILD/'harness.o'],[zig,'build-exe',BUILD/'harness.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',BUILD/'layout.ld','-fentry=Run','-femit-bin='+str(BUILD/'harness.elf')]]:
 r=subprocess.run([str(a) for a in cmd],capture_output=True);assert r.returncode==0,r.stderr.decode(errors='replace')
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x300000)
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);entry=elf.header['e_entry']
 for s in elf.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
u.reg_write(UC_ARM_REG_SP,0x2ff000);u.reg_write(UC_ARM_REG_LR,0x2f0000);u.emu_start(entry,0x2f0000,count=80000000);value=u.reg_read(UC_ARM_REG_R0)
assert u.reg_read(UC_ARM_REG_PC)==0x2f0000 and value==16383,(hex(value),hex(u.reg_read(UC_ARM_REG_PC)))
assert all(sha(ROOT/name)==digest for name,digest in pins.items())
report=dict(passed=True,compiledARM=True,invariants=14,resultMask=value,sourceSHA256=pins,threadSchedulingAndUSBFixtures=True,nativeOwnerTested=False,scope='Actual owner ARM with explicit kernel/loader/thread/USB boundaries. Covers startup rollback, pin/handle lifetime, all-channel quiescence before join, guarded cleanup, retained failures, callback/worker wait errors, worker entry, stop/epoch isolation, final disposal and invalid/duplicate channels. Native scheduling and original USB APIs are tested separately.')
(BUILD/'arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
