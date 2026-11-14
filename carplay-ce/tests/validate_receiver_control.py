"""Execute production iAP2/USB adapter as ARM with explicit local API fixtures."""
from pathlib import Path
import hashlib,json,re,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;BUILD=HERE/'build/receiver-control-arm';BUILD.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
files=[HERE/n for n in ['receiver-control.c','receiver-control.h','ce-iap.h','ce-io.h','iap-link.h','csm-iap.h','csm-control.h','csm.h','mfi-control.h','mfi-client.h','tests/receiver-control-arm.c']]+[Path(__file__)]
pins={str(p.relative_to(ROOT)):sha(p) for p in files}
def expand(p):return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).is_file() else HERE/m[1]),p.read_text(),flags=re.M)
(BUILD/'harness.c').write_text(expand(HERE/'tests/receiver-control-arm.c'))
(BUILD/'layout.ld').write_text('ENTRY(Run)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
commands=[[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O1','-fshort-wchar','-ffreestanding','-fno-builtin','-c',BUILD/'harness.c','-o',BUILD/'harness.o'],[zig,'build-exe',BUILD/'harness.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',BUILD/'layout.ld','-fentry=Run','-femit-bin='+str(BUILD/'harness.elf')]]
for cmd in commands:
 r=subprocess.run([str(x) for x in cmd],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x500000);u.mem_map(0x700000,0x100000)
with (BUILD/'harness.elf').open('rb') as f:
 e=ELFFile(f);entry=e.header['e_entry']
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
u.reg_write(UC_ARM_REG_SP,0x7ff000);u.reg_write(UC_ARM_REG_LR,0x500000);u.emu_start(entry,0x500000,count=20000000)
bits=u.reg_read(UC_ARM_REG_R0);assert u.reg_read(UC_ARM_REG_PC)==0x500000 and bits==131071,hex(bits)
report=dict(passed=True,compiledARM=True,invariants=17,resultMask=bits,sourceSHA256=pins,scope='Production combined receiver coordinator as ARM with child/network boundaries: bounded call order, idle backpressure, pre/post network failure, USB/control/provider failure, peer cancellation before IO, epoch isolation, cross-wiring refusal and ordered reference retirement.')
(BUILD/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
