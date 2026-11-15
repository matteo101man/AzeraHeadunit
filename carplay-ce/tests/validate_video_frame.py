"""ARM complete-frame IPC and CE reader ownership with injected OS failures."""
from pathlib import Path
import hashlib,json,re,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/video-frame-tests';OUT.mkdir(exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();pins={}
def expand(p):
 pins[str(p.relative_to(ROOT))]=sha(p);return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).is_file() else HERE/m[1]),p.read_text(),flags=re.M)
(OUT/'fixture.c').write_text(expand(HERE/'tests/video-frame-arm.c'));pins[str(Path(__file__).relative_to(ROOT))]=sha(Path(__file__))
(OUT/'layout.ld').write_text('ENTRY(Run)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
for cmd in [[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-fshort-wchar','-ffreestanding','-fno-builtin','-I',HERE,'-c',OUT/'fixture.c','-o',OUT/'fixture.o'],[zig,'build-exe',OUT/'fixture.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')]]:
 r=subprocess.run(list(map(str,cmd)),capture_output=True);assert not r.returncode,r.stderr.decode()
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x600000);u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=ELFFile(f);symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
def put(n,v):u.mem_write(symbols[n],struct.pack('<I',v))
def call(op):
 u.reg_write(UC_ARM_REG_R0,op);u.reg_write(UC_ARM_REG_SP,0x7ff000);u.reg_write(UC_ARM_REG_LR,0x500000);u.emu_start(symbols['Run'],0x500000,count=16000000);assert u.reg_read(UC_ARM_REG_PC)==0x500000;return u.reg_read(UC_ARM_REG_R0)
def meta():call(10);return list(struct.unpack('<32I',u.mem_read(symbols['meta'],128)))
def modify(word,value):u.mem_write(symbols['mapping']+word*4,struct.pack('<I',value))
def reset():call(0);assert call(1)==0
def data():return bytes(u.mem_read(symbols['output'],768000))
pattern=bytes((i*29+i//800)%256 for i in range(768000));u.mem_write(symbols['input'],pattern)
checks=[];reset();assert call(5)==0 and call(4)==1 and call(7)==1 and meta()[5:12]==[0]*7;assert call(2)==0 and call(5)==1 and call(4)==0 and data()==pattern
assert meta()[13:17]==[768128,128,44,48];view=list(struct.unpack('<32I',u.mem_read(symbols['view'],128)));assert view[7:19]==[800,480,1600,768000,1,1,1,1000,80,48,640,384]
put('previous',1);assert call(4)==1;put('now',3000);assert call(5)==0 and call(4)==3;assert call(3)==0 and call(5)==1;assert meta()[3]==1
checks.append('complete WVGA RGB565 copy, exact 128-byte metadata, centered viewport and no readiness before first publication; static image survives fresh producer heartbeat')
for key in ['session','epoch','revision']:
 reset();assert call(2)==0;put(key,72 if key=='epoch' else 901);assert call(4)==3
reset();assert call(2)==0;put('capacity',767999);assert call(4)==4;assert bytes(u.mem_read(symbols['view'],128))==bytes(128)
checks.append('stale receiver/session/stream identities and insufficient destination capacity reject without publishing a borrowed view')
reset();assert call(2)==0;assert call(7)==0 and call(8)==0 and data()==pattern;assert call(8)==1;u.mem_write(symbols['input'],pattern[::-1]);assert call(2)==0 and call(8)==0 and data()==pattern[::-1];u.mem_write(symbols['input'],pattern);assert call(9)==0 and meta()[5:12]==[0]*7 and meta()[3]==2
checks.append('CE reader pins the stream, returns owned new-frame copies and closes its resources without mutating producer storage')
for field,bad in [(0,0),(2,1),(7,801),(9,1599),(10,1),(11,2),(12,2),(19,1)]:
 reset();assert call(2)==0;modify(field,bad);assert call(5)==0 and call(4)==3
reset();assert call(2)==0;modify(12,0);assert call(5)==0 and call(4)==3
reset();assert call(2)==0;modify(7,640);modify(9,1280);modify(10,614400);assert call(3)==2
checks.append('malformed sizes/formats/reserved words, interrupted publication and changed geometry fail closed')
reset();assert call(2)==0;assert call(7)==0;modify(5,2);assert call(8)==3 and meta()[5:7]==[0,1];assert call(9)==0
reset();assert call(2)==0;assert call(7)==0;put('lock_result',258);assert call(8)==1 and meta()[7]==0;put('lock_result',0);assert call(8)==0
reset();assert call(2)==0;assert call(7)==0;put('lock_result',128);assert call(8)==3 and meta()[5:9]==[0,1,0,1];put('lock_result',0);assert call(9)==0
reset();assert call(2)==0 and call(7)==0 and call(8)==0;put('lock_result',258);put('now',2499);assert call(8)==1;put('now',2500);assert call(8)==3 and meta()[5:7]==[0,1];put('lock_result',0);assert call(9)==0
reset();assert call(2)==0 and call(7)==0;put('now',2000);assert call(3)==0 and call(8)==0;put('now',3000);assert call(3)==0 and call(8)==1;put('lock_result',258);put('now',4499);assert call(8)==1;put('now',4500);assert call(8)==3;put('lock_result',0);assert call(9)==0
checks.append('reader stream replacement, nonblocking contention, local freshness expiry and abandoned mutex invalidate or defer cached-frame ownership correctly')
for flag,index in [('release_ok',7),('unmap_ok',9),('close_ok',10)]:
 reset();assert call(2)==0 and call(7)==0
 if flag=='release_ok':put(flag,0);assert call(8)==1
 else:put(flag,0)
 assert call(9)==1 and meta()[index]==1;put(flag,1);assert call(9)==0 and meta()[5:12]==[0]*7
reset();assert call(2)==0 and call(7)==0;put('release_ok',0);assert call(8)==1 and meta()[12]==0 and bytes(u.mem_read(symbols['view'],128))==bytes(128);put('release_ok',1);assert call(8)==0 and data()==pattern and meta()[12]==1;assert call(9)==0
reset();assert call(2)==0;put('release_ok',0);assert call(7)==1 and meta()[5:7]==[0,1];put('release_ok',1);assert call(9)==0
checks.append('failed lock release, view unmap and handle close retain each acquired resource until a successful retry')
reset();assert call(2)==0;call(6);assert call(11)==1 and meta()[1]==1;assert call(1)==0 and call(2)==0 and meta()[3]==2;call(12);assert call(2)==4 and call(11)==1 and meta()[1]==0xffffffff
reset();assert call(2)==0;modify(3,901);before=bytes(u.mem_read(symbols['mapping'],768128));assert call(3)==3 and call(2)==3;call(6);assert bytes(u.mem_read(symbols['mapping'],768128))==before
checks.append('stop erases owned pixels/metadata, preserves monotonic sequence and replacement maps, and never wraps an exhausted counter')
report=dict(passed=True,compiledARM=True,groups=len(checks),checks=checks,sharedBytes=768128,headerBytes=128,ownerBytes=44,readerBytes=48,sourceSHA256=pins,armSHA256=sha(OUT/'harness.elf'),completeRGB565CopyVerified=True,OSFailuresInjected=True,nativeCrossProcessTested=False,normalGMarketWired=False)
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
