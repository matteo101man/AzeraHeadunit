"""Exercise the same USB stream reliability code on Windows and compiled ARM."""
from pathlib import Path
import ctypes,hashlib,json,subprocess,sys,time
ROOT=Path(__file__).resolve().parents[2];HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
out=HERE/'tests'/str(time.time_ns());out.mkdir(parents=True)
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe';source=HERE/'usb-stream-test.c';dll=out/'stream-test.dll'
subprocess.run([str(zig),'cc','-shared','-O1','-DHOST_TEST',str(source),'-o',str(dll)],check=True)
host=ctypes.CDLL(str(dll));host.Test.argtypes=[ctypes.c_uint];host.Test.restype=ctypes.c_uint
for case in range(7):assert host.Test(case)==0,(case,host.Test(case))
(out/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
subprocess.run([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O1','-ffreestanding','-fno-builtin','-c',str(source),'-o',str(out/'test.o')],check=True)
subprocess.run([str(zig),'build-exe',str(out/'test.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(out/'layout.ld'),'-fentry=Entry','-femit-bin='+str(out/'test.elf')],check=True)
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
with (out/'test.elf').open('rb') as f:
    elf=ELFFile(f);symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
    for section in elf.iter_sections():
        if section['sh_flags']&2 and section['sh_type']!='SHT_NOBITS':cpu.mem_write(section['sh_addr'],section.data())
for case in range(7):
    cpu.reg_write(UC_ARM_REG_R0,case);cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0)
    cpu.emu_start(symbols['Test'],0x8fff0,count=20000000)
    assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0 and cpu.reg_read(UC_ARM_REG_R0)==0,(case,cpu.reg_read(UC_ARM_REG_R0))
files=[source,HERE/'usb-stream.h',HERE.parent/'shared/bridge_protocol.h',Path(__file__)]
report=dict(passed=True,hostCases=7,compiledARMCases=7,sourceSHA256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in files},
    scope='Portable network USB framing, duplicate/reordered/stale/corrupt packets, bounded queues, short-peek ACK pinning, ring wrap, overflow and sequence exhaustion; no physical USB, ESP scheduler or Wi-Fi RF')
(out/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(HERE/'usb-stream-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
