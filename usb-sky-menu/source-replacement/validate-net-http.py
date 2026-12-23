"""Run runtime/net-http.c (G Market's HTTP/1.0 client for the ESP32 gateway) as
actual ARM code against a fixture socket peer (tests/net-http-arm.c): request
format and X-Car-Key, non-blocking connect, select() timeouts, chunked and
truncated bodies, 429 retry_after, .part-then-rename downloads with SHA-256,
POST from memory and file, URL encoding, UTF-8, version order and key checks."""
from pathlib import Path
import hashlib,json,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];OUT=HERE/'build/net-http';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
(OUT/'layout.ld').write_text('ENTRY(Run)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
for cmd in [[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-fshort-wchar','-c',HERE/'tests/net-http-arm.c','-o',OUT/'harness.o'],
            [zig,'build-exe',OUT/'harness.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')]]:
 r=subprocess.run(list(map(str,cmd)),capture_output=True);assert not r.returncode,r.stderr.decode()[-4000:]
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x800000)
with (OUT/'harness.elf').open('rb') as f:
 e=ELFFile(f);symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
def call(name):
 u.reg_write(UC_ARM_REG_SP,0x7ff000);u.reg_write(UC_ARM_REG_LR,0x800000);u.emu_start(symbols[name],0x800000,count=50000000);assert u.reg_read(UC_ARM_REG_PC)==0x800000,name;return u.reg_read(UC_ARM_REG_R0)
import struct
result=call('Run')
if result:print('dbg status,error,bytes,sys,retry,clen,has=',struct.unpack('<7I',u.mem_read(symbols['dbg'],28)))
assert result==0,('Failed check at tests/net-http-arm.c line',result)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
report=dict(passed=True,compiledARM=True,checks=call('Count'),fixtureSocketPeer=True,selectTimeoutsNotSO_RCVTIMEO=True,nonBlockingConnect=True,
 carKeyHeader=True,partThenRename=True,sha256BeforeRename=True,retryAfter=True,postFromMemoryAndFile=True,deviceTested=False,
 sourceSHA256={str(p.relative_to(ROOT)).replace('\\','/'):sha(p) for p in [Path(__file__),HERE/'tests/net-http-arm.c',HERE/'runtime/net-http.c']})
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
