"""Reusable actual ARM build/runner for the production music protocol owner."""
from pathlib import Path
import subprocess,sys
ROOT=Path(__file__).resolve().parents[2];OUT=ROOT/'phone-bridge/build/music-wire';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
(OUT/'layout.ld').write_text('ENTRY(Begin)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
for cmd in [[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-c',ROOT/'phone-bridge/tests/music-arm.c','-o',OUT/'harness.o'],[zig,'build-exe',OUT/'harness.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Begin','-femit-bin='+str(OUT/'harness.elf')]]:
 r=subprocess.run(list(map(str,cmd)),capture_output=True);assert not r.returncode,r.stderr.decode()[-4000:]
with (OUT/'harness.elf').open('rb') as f:
 elf=ELFFile(f);symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()};sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS']
class NativeMusic:
 def __init__(self):
  self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);self.u.mem_map(0x10000,0x800000)
  for a,b in sections:self.u.mem_write(a,b)
 def call(self,name,*args):
  for r,a in zip([UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3],args):self.u.reg_write(r,a)
  self.u.reg_write(UC_ARM_REG_SP,0x7ff000);self.u.reg_write(UC_ARM_REG_LR,0x800000);self.u.emu_start(symbols[name],0x800000,count=2000000);assert self.u.reg_read(UC_ARM_REG_PC)==0x800000;return self.u.reg_read(UC_ARM_REG_R0)
 def begin(self):
  n=self.call('Begin',71,4000,0x600000);return bytes(self.u.mem_read(0x600000,n))
 def pcm(self,position,pcm):
  self.u.mem_write(0x610000,pcm);n=self.call('PCM',position,0x610000,len(pcm)//2,0x600000);assert n==36+len(pcm),'ARM PCM rejected';return bytes(self.u.mem_read(0x600000,n))
 def reply(self,p):
  if p:self.u.mem_write(0x620000,p)
  return self.call('Reply',0x620000,len(p))
 def end(self):
  n=self.call('End',0x600000);assert n==36;return bytes(self.u.mem_read(0x600000,n))
