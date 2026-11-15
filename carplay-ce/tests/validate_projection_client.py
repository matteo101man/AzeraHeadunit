"""ARM CE-client ownership and contention tests with injected OS failures."""
from pathlib import Path
import hashlib,json,re,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/projection-client-tests';OUT.mkdir(exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();pins={}
def expand(p):
 pins[str(p.relative_to(ROOT))]=sha(p);return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).is_file() else HERE/m[1]),p.read_text(),flags=re.M)
(OUT/'fixture.c').write_text(expand(HERE/'tests/projection-client-arm.c'));pins[str(Path(__file__).relative_to(ROOT))]=sha(Path(__file__))
(OUT/'layout.ld').write_text('ENTRY(Run)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
for cmd in [[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-fshort-wchar','-ffreestanding','-fno-builtin','-c',OUT/'fixture.c','-o',OUT/'fixture.o'],[zig,'build-exe',OUT/'fixture.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')]]:
 r=subprocess.run(list(map(str,cmd)),capture_output=True);assert not r.returncode,r.stderr.decode()
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x500000);u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=ELFFile(f);symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
def put(n,v):u.mem_write(symbols[n],struct.pack('<I',v))
def call(op):
 u.reg_write(UC_ARM_REG_R0,op);u.reg_write(UC_ARM_REG_SP,0x7ff000);u.reg_write(UC_ARM_REG_LR,0x500000);u.emu_start(symbols['Run'],0x500000,count=2000000);assert u.reg_read(UC_ARM_REG_PC)==0x500000;return u.reg_read(UC_ARM_REG_R0)
def meta():call(5);return list(struct.unpack('<24I',u.mem_read(symbols['meta'],96)))
def shared(word,value):u.mem_write(symbols['mapping']+word*4,struct.pack('<I',value))
def start():call(0);assert call(1)==0
checks=[]
start();assert meta()[:8]==[1,0,0,0,0,1,1,1] and meta()[10]==77;assert call(2)==0 and meta()[8]==1 and meta()[11]==1;put('now',1200);assert call(3)==0 and meta()[14]==1200;assert call(4)==0 and meta()[:8]==[0]*8 and meta()[9]==1 and meta()[10]==0 and meta()[15:18]==[1,2,64]
checks.append('open/claim, input enqueue, idle lease refresh and leave/close retire both handles and view with identity preserved until release')
start();put('lock_result',258);assert call(2)==1 and meta()[3]==1 and meta()[8]==0;assert call(3)==1;put('lock_result',0);assert call(3)==0 and meta()[3]==0 and meta()[13]==1;assert call(2)==0
checks.append('mutex contention never blocks; dropped input requests cancellation and refresh retries it before new input')
for flag,index in [('release_ok',2),('unmap_ok',5),('close_ok',7)]:
 start();put(flag,0);assert call(4)==1 and meta()[1]==1 and meta()[index]==1;put(flag,1);assert call(4)==0 and meta()[:8]==[0]*8
checks.append('failed mutex release, unmap and handle close each retain the owned resource and complete on a later close retry')
start();before=bytes(u.mem_read(symbols['mapping'],480));shared(3,901);replacement=bytes(u.mem_read(symbols['mapping'],480));assert call(3)==3 and meta()[1]==1;assert call(4)==0 and bytes(u.mem_read(symbols['mapping'],480))==replacement
checks.append('a replacement publisher invalidates the client and is not mutated during stale close')
start();put('lock_result',128);assert call(2)==3 and meta()[4]==1 and meta()[2]==0;put('lock_result',0);assert call(4)==0 and meta()[13]==0
checks.append('abandoned mutex marks the mapping untrusted, releases the lock and closes without publishing a cancellation into untrusted data')
for flag in ['create_ok','map_ok']:
 call(0);put(flag,0);assert call(1)==1 and meta()[:8]==[0]*8
call(0);shared(7,0);assert call(1)==1 and meta()[:8]==[0]*8
checks.append('creation/map failure and absent receiver readiness close partial acquisitions without claiming a surface')
report=dict(passed=True,compiledARM=True,groups=len(checks),checks=checks,contextBytes=64,sourceSHA256=pins,armSHA256=sha(OUT/'harness.elf'),OSFailuresInjected=True,nativeOSInThisProof=False,normalProjectionUIWired=False)
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
