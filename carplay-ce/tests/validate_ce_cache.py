"""Run native CE cache extraction as actual ARM with explicit live-object fixtures."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;BUILD=HERE/'build/cache-tests';BUILD.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
pins={str(p.relative_to(ROOT)):sha(p) for p in [HERE/'ce-cache.c',HERE/'ce-cache.h',Path(__file__)]}
(BUILD/'harness.c').write_text('#include "'+(HERE/'ce-cache.c').as_posix()+'"\nvoid Entry(void){}\n_Static_assert(sizeof(CP_CE_BULK_PAIR)==24,"fixed ARM pair");\n')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
for cmd in [[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-c',BUILD/'harness.c','-o',BUILD/'harness.o'],[zig,'build-exe',BUILD/'harness.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',BUILD/'layout.ld','-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')]]:
 r=subprocess.run([str(x) for x in cmd],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
D,C,I,E,M,O=0x710000,0x711000,0x712000,0x713000,0x714000,0x715000
IN=bytes.fromhex('07058502000200');OUT=bytes.fromhex('07050402000200');MATCH=[0x05ac,0x12af,0x7ffe,6,1,0,255,254,2,0x85,4]
class VM:
 def __init__(self):
  self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);self.u.mem_map(0x10000,0x500000);self.u.mem_map(0x700000,0x20000)
  for p,data in sections:self.u.mem_write(p,data)
  self.put(D,32);self.u.mem_write(D+4,bytes.fromhex('1201000200000040ac05af12fe7f01020306'));self.put(D+28,C)
  self.put(C,32);self.u.mem_write(C+4,bytes.fromhex('090220000106008032'));self.put(C+20,1);self.put(C+24,I)
  self.put(I,28);self.u.mem_write(I+4,bytes.fromhex('0904010002fffe0200'));self.put(I+20,E)
  self.put(E,20);self.u.mem_write(E+4,IN);self.put(E+20,20);self.u.mem_write(E+24,OUT)
  self.match(MATCH)
 def put(self,p,v):self.u.mem_write(p,struct.pack('<I',v&0xffffffff))
 def match(self,values):self.u.mem_write(M,struct.pack('<11I',*values))
 def call(self,d=D,m=M,o=O):
  self.u.mem_write(O-16,b'\xa5'*56)
  for reg,value in [(UC_ARM_REG_R0,d),(UC_ARM_REG_R1,m),(UC_ARM_REG_R2,o),(UC_ARM_REG_SP,0x71ff00),(UC_ARM_REG_LR,0x50fff0)]:self.u.reg_write(reg,value)
  self.u.emu_start(symbols['cp_ce_cache_bulk'],0x50fff0,count=100000);assert self.u.reg_read(UC_ARM_REG_PC)==0x50fff0
  result=self.u.reg_read(UC_ARM_REG_R0);raw=bytes(self.u.mem_read(O,24))
  assert bytes(self.u.mem_read(O-16,16))==bytes(self.u.mem_read(O+24,16))==b'\xa5'*16
  if result and o:assert raw==bytes(24)
  return result,raw
cases=[];v=VM();rc,raw=v.call();assert rc==0 and raw==struct.pack('<II',1,0)+IN+OUT+bytes(2)
v=VM();v.u.mem_write(E+4,OUT);v.u.mem_write(E+24,IN);assert v.call()==(0,raw);cases.append('Exact identity/config/interface/endpoint match copies 7-byte descriptors in canonical direction order')
for position,value in [(0,0),(1,0x12ae),(2,0),(3,4),(4,2),(5,1),(6,0),(7,0),(8,0),(9,0x86),(10,5)]:
 v=VM();m=MATCH[:];m[position]=value;v.match(m);assert v.call()[0]!=0
cases.append('All eleven identity/config/interface/class/address match fields reject mismatches without partial output')
for position,value in [(0,65536),(1,65536),(2,65536),(3,256),(4,256),(5,256),(6,256),(7,256),(8,256),(9,256),(10,256),(3,0)]:
 v=VM();m=MATCH[:];m[position]=value;v.match(m);assert v.call()[0]==1
cases.append('Out-of-range requested fields are refused before native object traversal')
for address,value in [(D,31),(C,28),(I,24),(E,16),(E+20,16),(C+20,0),(C+20,65),(D+28,0),(C+24,0),(I+20,0),(C+24,0xfffffff0),(I+20,0xfffffff0)]:
 v=VM();v.put(address,value);assert v.call()[0]==1
cases.append('Wrong CE ABI sizes, null/overflow pointers and zero/oversized alternate-record counts are refused')
for address,data in [(D+4,b'\x11'),(D+5,b'\x02'),(D+21,b'\x00'),(D+21,b'\x09'),(C+4,b'\x08'),(C+5,b'\x03'),(I+4,b'\x08'),(I+5,b'\x05'),(I+8,b'\x03'),(E+4,b'\x06'),(E+5,b'\x04'),(E+6,b'\x95'),(E+7,b'\x03'),(E+8,b'\x00\x04')]:
 v=VM();v.u.mem_write(address,data);assert v.call()[0]!=0
cases.append('Malformed device/config/interface headers and endpoint type/size/reserved bits refuse extraction')
v=VM();v.put(C+20,2);v.u.mem_write(I+28,bytes(v.u.mem_read(I,28)));assert v.call()[0]==1
v=VM();v.u.mem_write(E+24,IN);assert v.call()[0]==1
cases.append('Duplicate requested interfaces and duplicate directions reject the whole pair')
v=VM();assert v.call(d=0)[0]==1 and v.call(m=0)[0]==1 and v.call(o=0)[0]==1
cases.append('Null inputs are refused, outputs are always cleared on failure and surrounding guards remain intact')
assert all(sha(ROOT/path)==value for path,value in pins.items())
report=dict(passed=True,compiledARM=True,cases=cases,sourceSHA256=pins,
 scope='Actual cache extractor ARM code with explicit original-CE6 object-layout fixtures. Pointers belong to trusted live native objects; this is not a parser for arbitrary untrusted pointers or proof of device ownership.')
(BUILD/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
