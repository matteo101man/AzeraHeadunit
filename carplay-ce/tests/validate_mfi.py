"""Execute production iAP2/USB adapter as ARM with explicit local API fixtures."""
from pathlib import Path
import hashlib,json,re,subprocess,sys,struct,random
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;BUILD=HERE/'build/mfi-tests';BUILD.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
files=[HERE/n for n in ['mfi-client.c','mfi-client.h','mfi-ip6.c','mfi-ip6.h','ip6.h','tests/mfi-arm.c']]+[Path(__file__)]
pins={str(p.relative_to(ROOT)):sha(p) for p in files}
def expand(p):return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).is_file() else HERE/m[1]),p.read_text(),flags=re.M)
(BUILD/'harness.c').write_text(expand(HERE/'tests/mfi-arm.c'))
(BUILD/'layout.ld').write_text('ENTRY(Run)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
commands=[[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O1','-fshort-wchar','-ffreestanding','-fno-builtin','-c',BUILD/'harness.c','-o',BUILD/'harness.o'],[zig,'build-exe',BUILD/'harness.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',BUILD/'layout.ld','-fentry=Run','-femit-bin='+str(BUILD/'harness.elf')]]
for cmd in commands:
 r=subprocess.run([str(x) for x in cmd],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x500000);u.mem_map(0x700000,0x100000)
with (BUILD/'harness.elf').open('rb') as f:
 e=ELFFile(f);entry=e.header['e_entry'];symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
u.reg_write(UC_ARM_REG_SP,0x7ff000);u.reg_write(UC_ARM_REG_LR,0x500000);u.emu_start(entry,0x500000,count=20000000)
bits=u.reg_read(UC_ARM_REG_R0);assert u.reg_read(UC_ARM_REG_PC)==0x500000 and bits==65535,hex(bits)
meta_path=BUILD/'reference-build.json';meta=json.loads(meta_path.read_text());assert meta['passed'];pins.update(meta['sourceSHA256'])
for p in [meta_path,BUILD/'mfi-reference.exe']:pins[str(p.relative_to(ROOT))]=sha(p)
assert sha(BUILD/'mfi-reference.exe')==meta['executableSHA256']
DATA,OUT,N=0x710000,0x720000,0x730000
REGS=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]
def call(name,*args):
 for reg,n in zip(REGS,list(args)+[0]*4):u.reg_write(reg,n)
 for i,n in enumerate(args[4:]):u.mem_write(0x7ff000+4*i,struct.pack('<I',n))
 u.reg_write(UC_ARM_REG_SP,0x7ff000);u.reg_write(UC_ARM_REG_LR,0x500000);u.emu_start(symbols[name],0x500000,count=4000000);assert u.reg_read(UC_ARM_REG_PC)==0x500000,name
 return u.reg_read(UC_ARM_REG_R0)
rng=random.Random(0x6d66);vectors=[(3,b''),(1,b'')]+[(2,rng.randbytes(1+i%128)) for i in range(256)]
requests=[bytes([op]) if op!=2 else bytes([2])+len(p).to_bytes(2,'big')+p for op,p in vectors]
r=subprocess.run([str(BUILD/'mfi-reference.exe'),'--oracle'],input=('\n'.join('request '+p.hex() for p in requests)+'\n').encode(),capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace');replies=[bytes.fromhex(s) for s in r.stdout.decode().splitlines()];assert len(replies)==258
for token,((op,p),request,reply) in enumerate(zip(vectors,requests,replies),1):
 assert call('Seed')==0;ctx=call('Ctx')
 if p:u.mem_write(DATA,p)
 assert call('cp_mfi_start',ctx,23,token,op,DATA,len(p),0)==0;call('Connected');u.mem_write(DATA,reply);call('Reply',DATA,len(reply))
 for _ in range(2000):
  status=call('cp_mfi_step',ctx,23,1)
  if status!=1:break
 assert status==(5 if reply[0] else 0),(token,status)
 assert call('TxSize')==len(request) and bytes(u.mem_read(call('Tx'),len(request)))==request
 if not status:
  assert call('cp_mfi_take',ctx,23,token,OUT,8182,N)==0 and struct.unpack('<I',u.mem_read(N,4))[0]==len(reply)-3 and bytes(u.mem_read(OUT,len(reply)-3))==reply[3:]
 assert call('Guards')==1
for name,digest in pins.items():assert sha(ROOT/name)==digest,name
report=dict(passed=True,compiledARM=True,invariants=16,resultMask=bits,referenceExchanges=258,upstreamHandlerUnmodified=True,realCredentialsUsed=False,sourceSHA256=pins,scope='Production asynchronous MFi client and IPv6 transport as ARM with explicit TCP boundaries: partial writes/header/body, remote error, truncation, timeout/wrap, maximum length refusal, no automatic replay, generation isolation, destination retention, teardown and occupied-slot refusal.')
(BUILD/'arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
