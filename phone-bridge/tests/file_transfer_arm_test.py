"""Compile and run identical production file transfer tests on host and ARM."""
from pathlib import Path
import hashlib, json, subprocess, sys
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0, UC_ARM_REG_SP, UC_ARM_REG_LR, UC_ARM_REG_PC
build = ROOT / 'phone-bridge/tests/build-file-transfer'
build.mkdir(exist_ok=True)
zig = ROOT / 'analysis/collector-tools/ziglang/zig.exe'
source = ROOT / 'phone-bridge/tests/file_transfer_test.c'
subprocess.run([str(zig),'cc','-O1','-DAF_HOST_TEST',str(source),'-o',str(build/'test.exe')],check=True)
subprocess.run([str(build/'test.exe')],check=True)
(build/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
common=[str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O1','-ffreestanding','-fno-builtin']
subprocess.run(common+['-c',str(source),'-o',str(build/'test.o')],check=True)
subprocess.run([str(zig),'build-exe',str(build/'test.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(build/'layout.ld'),'-fentry=Entry','-femit-bin='+str(build/'test.elf')],check=True)
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
with (build/'test.elf').open('rb') as f:
    elf=ELFFile(f);symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
    for section in elf.iter_sections():
        if section['sh_flags']&2 and section['sh_type']!='SHT_NOBITS':cpu.mem_write(section['sh_addr'],section.data())
for case in range(23):
    cpu.reg_write(UC_ARM_REG_R0,case);cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0)
    cpu.emu_start(symbols['Test'],0x8fff0,count=2000000)
    assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0
    assert cpu.reg_read(UC_ARM_REG_R0)==0, (case,cpu.reg_read(UC_ARM_REG_R0))
report={'passed':True,'hostCases':23,'compiledARMCases':23,
        'sharedHeaderSHA256':hashlib.sha256((ROOT/'phone-bridge/shared/file_transfer.h').read_bytes()).hexdigest(),
        'scope':'Production portable file receiver and bridge framing; callbacks are memory fixtures, not CE storage or physical BLE'}
(build/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
