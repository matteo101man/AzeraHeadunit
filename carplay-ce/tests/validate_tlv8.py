"""Execute production TLV8 ARM code against unchanged Rust on valid wire data."""
from pathlib import Path
import hashlib,json,random,re,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/tlv8-tests';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
manifest_path=ROOT/'analysis/carplay-research/projection-reference/manifest.json';manifest=json.loads(manifest_path.read_text());reference=manifest_path.parent/'native/crates/livi-cp/src/tlv8.rs'
assert sha(reference)==manifest['files']['native/crates/livi-cp/src/tlv8.rs']['sha256']
files=[HERE/'tlv8.c',HERE/'tlv8.h',HERE/'tests/tlv8-oracle.rs',Path(__file__),manifest_path,reference];pins={str(p.relative_to(ROOT)):sha(p) for p in files}
def run(cmd):
 r=subprocess.run([str(x) for x in cmd],capture_output=True);assert r.returncode==0,r.stderr.decode(errors='replace')
(OUT/'oracle.rs').write_text((HERE/'tests/tlv8-oracle.rs').read_text().replace('@@TLV8@@',reference.as_posix()))
run(['rustc','--edition=2024','-Awarnings','-O',OUT/'oracle.rs','-o',OUT/'oracle.exe'])
def expand(p):return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1]),p.read_text(),flags=re.M)
(OUT/'harness.c').write_text(expand(HERE/'tlv8.c')+'\nCP_TLV8 build;\nuint32_t Seed(void){return sizeof(CP_TLV8);}\nuint32_t Data(void){return (uint32_t)(uintptr_t)build.data;}\n')
(OUT/'layout.ld').write_text('ENTRY(Seed)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
run([zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O1','-ffreestanding','-fno-builtin','-c',OUT/'harness.c','-o',OUT/'harness.o'])
run([zig,'build-exe',OUT/'harness.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Seed','-femit-bin='+str(OUT/'harness.elf')])
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x500000);u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=ELFFile(f);symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
def call(name,a=0,b=0,c=0):
 for r,v in [(UC_ARM_REG_R0,a),(UC_ARM_REG_R1,b),(UC_ARM_REG_R2,c),(UC_ARM_REG_SP,0x7ff000),(UC_ARM_REG_LR,0x500000)]:u.reg_write(r,v)
 u.emu_start(symbols[name],0x500000,count=10000000);assert u.reg_read(UC_ARM_REG_PC)==0x500000,name;return u.reg_read(UC_ARM_REG_R0)
size=call('Seed');builder=symbols['build'];data=call('Data');assert size==11272 and data-builder==3080
def word(at):return struct.unpack('<I',u.mem_read(at,4))[0]
def put(p,at=0x710000):
 if p:u.mem_write(at,p)
 return at
def encode(items):
 at=0x720000;raw=[]
 for k,p in items:raw.append(struct.pack('<III',k,len(p),put(p,at) if p else 0));at+=len(p)+8
 result=call('cp_tlv8_encode',builder,put(b''.join(raw)),len(items));return result,bytes(u.mem_read(data,word(builder)))
def decode(p):
 result=call('cp_tlv8_decode',builder,put(p),len(p));values={}
 if not result:
  for k in range(256):
   n=0x7e0000;ptr=call('cp_tlv8_get',builder,k,n)
   if ptr:values[k]=bytes(u.mem_read(ptr,word(n)))
 return result,values
def ref(commands):
 r=subprocess.run([str(OUT/'oracle.exe')],input=('\n'.join(commands)+'\n').encode(),capture_output=True);assert r.returncode==0,r.stderr.decode();return r.stdout.decode().splitlines()
def hexarg(p):return p.hex() if p else '-'
def tree(items):return b''.join(bytes([k])+struct.pack('>I',len(p))+p for k,p in items)
rng=random.Random(0x718);vectors=[]
for _ in range(300):vectors.append([(rng.randrange(16),rng.randbytes(rng.choice([0,1,2,31,254,255,256,510,511,600]))) for _ in range(rng.randrange(9))])
vectors.extend([[(3,b'x'*n)] for n in [0,1,254,255,256,509,510,511,600,8128]])
vectors.extend([[(1,b'a'*n),(1,b'b'*m)] for n in [0,1,255,256,510] for m in [0,1,255,256]])
vectors.extend([[],[(k,bytes([k])) for k in range(256)],[(255,b''),(255,b'')]])
expected=[bytes.fromhex(s) for s in ref(['E '+hexarg(tree(v)) for v in vectors])]
assert len(expected)==len(vectors)
for i,(v,want) in enumerate(zip(vectors,expected)):
 result,actual=encode(v);assert result==0 and actual==want,(i,result,len(actual),len(want));assert not any(u.mem_read(builder+8,3072))
wires=expected+[bytes([1,255])+b'a'*255+bytes([1,0,1,1,9]),bytes([1,1,2,2,0,1,1,3]),bytes([255,0,255,0])]
decoded=ref(['D '+hexarg(w) for w in wires])
assert len(decoded)==len(wires)
for i,(wire,line) in enumerate(zip(wires,decoded)):
 want={int(part[:2],16):bytes.fromhex(part[3:]) for part in line.split(',') if part};result,actual=decode(wire);assert result==0 and actual==want,(i,result)
 # Output owns its bytes: destroying input cannot change any decoded field.
 put(b'\xcc'*len(wire))
 for k,value in want.items():ptr=call('cp_tlv8_get',builder,k,0x7e0000);assert word(0x7e0000)==len(value) and bytes(u.mem_read(ptr,len(value)))==value
# Reject every incomplete prefix of a multi-fragment value except TLV boundaries.
wire=bytes([3,255])+b'a'*255+bytes([3,45])+b'b'*45
malformed=[wire[:n] for n in range(1,len(wire)) if n!=257]+[b'\1',b'\1\2\0',b'\1\0\2']
for p in malformed:
 assert decode(p)[0]==1 and word(builder)==0 and word(builder+4)==1
 assert not any(u.mem_read(builder+8,size-8)) and not call('cp_tlv8_get',builder,3,0x7e0000) and word(0x7e0000)==0
assert decode(b'x'*8193)[0]==2
assert call('cp_tlv8_decode',builder,0,1)==1
assert call('cp_tlv8_encode',builder,0,1)==1
assert call('cp_tlv8_encode',builder,0,257)==2
for item in [struct.pack('<III',256,0,0),struct.pack('<III',1,1,0)]:assert call('cp_tlv8_encode',builder,put(item),1)==1
assert encode([(1,b'x'*8129)])[0]==2
assert encode([(1,b'x'*8192)])[0]==2
assert encode([(1,b'x'*8128)])[1] and word(builder)==8192
assert decode(expected[309])==(0,{3:b'x'*8128})
assert not call('cp_tlv8_get',builder,256,0x7e0000) and word(0x7e0000)==0
call('cp_tlv8_clear',builder);assert not any(u.mem_read(builder,size))
assert call('cp_tlv8_decode',0,0,0)==1 and call('cp_tlv8_encode',0,0,0)==1 and not call('cp_tlv8_get',0,1,0x7e0000)
report=dict(passed=True,compiledARM=True,encodeReferenceComparisons=len(vectors),decodeReferenceComparisons=len(wires),truncatedInputsRejected=len(malformed),maximumWireBytes=8192,contextBytes=size,referenceEnginesUnmodified=True,sourceSHA256=pins,armSHA256=sha(OUT/'harness.elf'),oracleSHA256=sha(OUT/'oracle.exe'),scope='Pairing TLV8 codec only. Exact unchanged Rust valid-wire semantics, fragment and duplicate handling, owned copies, bounds and erasure. Strict rejection of truncated wire deliberately differs from permissive upstream. No pairing state, crypto, credentials or native pairing acceptance.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
