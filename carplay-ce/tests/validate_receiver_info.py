"""Production receiver-info profile plus bplist compatibility under ARM."""
from pathlib import Path
import hashlib,json,random,re,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/receiver-info-tests';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
manifest_path=ROOT/'analysis/carplay-research/projection-reference/manifest.json';manifest=json.loads(manifest_path.read_text());reference=manifest_path.parent/'native/crates/livi-cp/src/bplist.rs'
assert sha(reference)==manifest['files']['native/crates/livi-cp/src/bplist.rs']['sha256']
files=[HERE/'bplist.c',HERE/'bplist.h',HERE/'receiver-info.c',HERE/'receiver-info.h',HERE/'tests/bplist-oracle.rs',Path(__file__),manifest_path,reference];pins={str(p.relative_to(ROOT)):sha(p) for p in files}
def run(cmd):
 r=subprocess.run([str(x) for x in cmd],capture_output=True);assert r.returncode==0,r.stderr.decode(errors='replace')
(OUT/'oracle.rs').write_text((HERE/'tests/bplist-oracle.rs').read_text().replace('@@BPLIST@@',reference.as_posix()))
run(['rustc','--edition=2024','-Awarnings','-O',OUT/'oracle.rs','-o',OUT/'oracle.exe'])
def expand(p):return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1]),p.read_text(),flags=re.M)
(OUT/'harness.c').write_text(expand(HERE/'bplist.c')+'\n'+expand(HERE/'receiver-info.c')+'\nCP_BP_BUILD build;CP_RECEIVER_INFO config;\nuint32_t Seed(void){return sizeof(CP_BP_VALUE);}\nuint32_t NodeSize(void){return sizeof(CP_BP_NODE);}\nuint32_t Data(void){return (uint32_t)(uintptr_t)build.data;}\n')
(OUT/'layout.ld').write_text('ENTRY(Seed)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
run([zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O1','-ffreestanding','-fno-builtin','-c',OUT/'harness.c','-o',OUT/'harness.o'])
run([zig,'build-exe',OUT/'harness.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Seed','-femit-bin='+str(OUT/'harness.elf')])
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x500000);u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=ELFFile(f);symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
def call(name,a=0,b=0):
 u.reg_write(UC_ARM_REG_R0,a);u.reg_write(UC_ARM_REG_R1,b);u.reg_write(UC_ARM_REG_SP,0x7ff000);u.reg_write(UC_ARM_REG_LR,0x500000);u.emu_start(symbols[name],0x500000,count=20000000);assert u.reg_read(UC_ARM_REG_PC)==0x500000,name;return u.reg_read(UC_ARM_REG_R0)
assert call('Seed')==24 and call('NodeSize')==48
builder=symbols['build'];data=call('Data');assert data-builder==53264
def word(at):return struct.unpack('<I',u.mem_read(at,4))[0]
arena=0x710000
def alloc(p):
 global arena
 at=arena;arena=(at+len(p)+7)&~7;assert arena<0x7e0000
 if p:u.mem_write(at,p)
 return at
def leaf(kind,n=0,p=b''):return struct.pack('<IIQI4x',kind,len(p),n,alloc(p) if p else 0)
def ctree(v):
 kind,p=v
 if kind==0:return leaf(0,int(p))
 if kind==1:return leaf(1,p)
 if kind==2:return leaf(2,p)
 if kind in [3,4]:return leaf(kind,p=p.encode() if kind==3 else p)
 if kind==5:items=b''.join(ctree(item) for item in p);return struct.pack('<IIQI4x',5,len(p),0,alloc(items) if items else 0)
 entries=[]
 for key,item in p:
  k=key.encode();entries.append(struct.pack('<II',alloc(k) if k else 0,len(k))+ctree(item))
 return struct.pack('<IIQI4x',6,len(p),0,alloc(b''.join(entries)) if entries else 0)
def wiretree(v):
 kind,p=v
 if kind==0:return bytes([0,int(p)])
 if kind in [1,2]:return bytes([kind])+struct.pack('>Q',p)
 if kind in [3,4]:b=p.encode() if kind==3 else p;return bytes([kind])+struct.pack('>I',len(b))+b
 if kind==5:return b'\5'+struct.pack('>I',len(p))+b''.join(wiretree(item) for item in p)
 return b'\6'+struct.pack('>I',len(p))+b''.join(struct.pack('>I',len(key.encode()))+key.encode()+wiretree(item) for key,item in p)
def encode(v):
 global arena
 arena=0x710000;root=alloc(ctree(v));r=call('cp_bplist_encode',builder,root);return r,bytes(u.mem_read(data,word(builder)))
rng=random.Random(0xb1157)
def random_value(depth=0):
 kind=rng.randrange(7 if depth<3 else 5)
 if kind==0:p=bool(rng.randrange(2))
 elif kind in [1,2]:p=rng.getrandbits(64)
 elif kind==3:p=rng.choice(['Azera','日本語','microphone 🎤','Café','\0inside','', 'é'*16, 'a'*256])
 elif kind==4:p=rng.randbytes(rng.randrange(40))
 elif kind==5:p=[random_value(depth+1) for _ in range(rng.randrange(6))]
 else:p=[(f'key-{i}-'+rng.choice(['α','settings','']),random_value(depth+1)) for i in range(rng.randrange(6))]
 return kind,p
vectors=[random_value() for _ in range(360)]
vectors += [(1,n) for n in [0,255,256,65535,65536,0xffffffff,0x100000000,0xffffffffffffffff]]
vectors += [(2,n) for n in [0,0x8000000000000000,0x3ff0000000000000,0xbff8000000000000,0x7ff0000000000000,0x7ff8000000000042]]
vectors += [(3,'a'*n) for n in [0,14,15,255,256]]
vectors += [(5,[(0,True)]*n) for n in [0,14,15,254,255,256,1023]]
vectors += [(6,[(f'key-{i}',(1,i)) for i in range(130)]),(4,b'x'*65490)]
maximum_depth=(0,False)
for _ in range(32):maximum_depth=(5,[maximum_depth])
vectors.insert(-1,maximum_depth)
r=subprocess.run([str(OUT/'oracle.exe')],input=('\n'.join(wiretree(v).hex() for v in vectors)+'\n').encode(),capture_output=True);assert r.returncode==0,r.stderr.decode();expected=[bytes.fromhex(s) for s in r.stdout.decode().splitlines()];assert len(expected)==len(vectors)
for index,(v,want) in enumerate(zip(vectors,expected)):
 result,actual=encode(v);assert result==0 and actual==want,(index,result,len(actual),len(want))
 objects=word(builder+8);refs=word(builder+12);assert not any(u.mem_read(builder+16,objects*48));assert not any(u.mem_read(builder+16+1024*48,refs*4))
assert len(expected[-1])==65536
failures=[]
for n in [65491,65536,65537]:failures.append((4,b'x'*n))
failures += [(5,[(0,True)]*1024),(6,[(f'k{i}',(0,False)) for i in range(512)])]
deep=(0,False)
for _ in range(33):deep=(5,[deep])
failures.append(deep)
for v in failures:
 r,p=encode(v);assert r==3 and not p and word(builder+8)==word(builder+12)==0
for invalid in [b'\xff',b'\xc0\xaf',b'\xed\xa0\x80',b'\xf4\x90\x80\x80',b'\xf0\x9f']:
 arena=0x710000;root=alloc(leaf(3,p=invalid));assert call('cp_bplist_encode',builder,root)==2 and word(builder)==0
# Trusted-tree cycles and invalid scalar layouts fail without retaining pointers.
arena=0x710000;root=alloc(bytes(24));u.mem_write(root,struct.pack('<IIQI4x',5,1,0,root));assert call('cp_bplist_encode',builder,root)==3 and word(builder)==0
for value in [struct.pack('<IIQI4x',99,0,0,0),struct.pack('<IIQI4x',0,0,2,0),struct.pack('<IIQI4x',4,1,0,0)]:
 root=alloc(value);assert call('cp_bplist_encode',builder,root)==2 and word(builder)==0
profiles=[]
for i in range(128):
 profile=[['Azera Headunit','日本語 🎵','Café'][i%3],f'AzeraCE-{i}','Community',f'AZERA-LAB-{i}',f'0.1-{i}']
 night=i%2;rhd=(i//2)%2
 expected_tree=(6,[('sourceVersion',(3,profile[4])),('features',(1,0)),('statusFlags',(1,4)),('model',(3,profile[1])),('manufacturer',(3,profile[2])),('deviceID',(3,profile[3])),('name',(3,profile[0])),('bluetoothIDs',(5,[])),('nightMode',(0,bool(night))),('rightHandDrive',(0,bool(rhd))),('displays',(5,[])),('hidDevices',(5,[]))])
 profiles.append((profile,night,rhd,expected_tree))
r=subprocess.run([str(OUT/'oracle.exe')],input=('\n'.join(wiretree(p[3]).hex() for p in profiles)+'\n').encode(),capture_output=True);assert r.returncode==0,r.stderr.decode();expected_profiles=[bytes.fromhex(s) for s in r.stdout.decode().splitlines()]
config=symbols['config']
for (profile,night,rhd,_),expected in zip(profiles,expected_profiles):
 raw=b''.join(s.encode()+b'\0'*(cap-len(s.encode())) for s,cap in zip(profile,[96,96,96,96,64]))+struct.pack('<II',night,rhd);assert len(raw)==456;u.mem_write(config,raw)
 assert call('cp_receiver_info',builder,config)==0 and bytes(u.mem_read(data,word(builder)))==expected
 import plistlib
 info=plistlib.loads(expected);assert info['features']==0 and info['displays']==info['hidDevices']==info['bluetoothIDs']==[] and 'audioFormats' not in info and 'hevcInfo' not in info
for raw in [b'\0'*456,b'x'*456,bytes(448)+struct.pack('<II',2,0)]:
 u.mem_write(config,raw);assert call('cp_receiver_info',builder,config)==2 and word(builder)==0
assert call('cp_receiver_info',builder,0)==2 and word(builder)==0
report=dict(passed=True,compiledARM=True,referenceComparisons=len(vectors),receiverInfoComparisons=len(profiles),upstreamCommit=manifest['commit'],maximumOutputBytes=65536,objectLimit=1024,depthLimit=32,referenceEnginesUnmodified=True,sourceSHA256=pins,armSHA256=sha(OUT/'harness.elf'),oracleSHA256=sha(OUT/'oracle.exe'),scope='Production control-only receiver-info profile, exact Rust bplist bytes and independent Python plist decode. Identity/Unicode/night/RHD fields, zero media/HID/Bluetooth claims, invalid config rejection. Includes base encoder compatibility/boundary checks. No real pairing/media or native RTSP test here.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
