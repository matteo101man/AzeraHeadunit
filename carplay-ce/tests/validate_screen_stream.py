"""Owned ARM screen receiver versus independent HKDF/ChaCha phone bytes."""
from pathlib import Path
import hashlib,json,random,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/screen-stream-tests';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
crypto_path=HERE/'build/crypto/build.json';crypto=json.loads(crypto_path.read_text());assert crypto['passed'];archive=Path(crypto['archive']);assert sha(archive)==crypto['archiveSHA256'];pins=dict(crypto['sourceSHA256'])
sources=[HERE/'screen-stream.c',HERE/'tests/screen-stream-arm.c']
for p in [*sources,HERE/'screen-stream.h',Path(__file__),crypto_path,archive]:pins[str(p.relative_to(ROOT))]=sha(p)
refs={'native/crates/livi-screen-stream/src/lib.rs':'512fe7d15ae087692272f9ea0431bcd981a20e3255ae754c4d9270597c61f366','native/crates/livi-video/src/nal.rs':'c197bf78b52cc259411d980186200c20c84ceef0973c3943ef93e21d46e812e7','native/crates/livi-cp/src/session_keys.rs':'9b8d18baca631be690de874f04b74471fb310f80c495112eb407cd66bccb277c'}
for n,h in refs.items():p=ROOT/'analysis/carplay-research/livi'/n;assert sha(p)==h;pins[str(p.relative_to(ROOT))]=h
for n,h in pins.items():assert sha(ROOT/n)==h,n
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
def run(cmd):
 r=subprocess.run([str(x) for x in cmd],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
objects=[]
for p in sources:
 obj=OUT/(p.stem+'.o');run([zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-I',HERE,'-c',p,'-o',obj]);objects.append(obj)
(OUT/'layout.ld').write_text('ENTRY(Run)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
run([zig,'build-exe',*objects,archive,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')])
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x3000000);u.mem_map(0x4000000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=ELFFile(f);sym={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
def put(n,p):u.mem_write(sym[n],struct.pack('<I',p&0xffffffff) if isinstance(p,int) else bytes(p))
def raw(n,size):return bytes(u.mem_read(sym[n],size))
def word(n):return struct.unpack('<I',raw(n,4))[0]
def call(op):
 u.reg_write(UC_ARM_REG_R0,op);u.reg_write(UC_ARM_REG_SP,0x40ff000);u.reg_write(UC_ARM_REG_LR,0x3000000);u.emu_start(sym['Run'],0x3000000,count=900000000);assert u.reg_read(UC_ARM_REG_PC)==0x3000000,op;return u.reg_read(UC_ARM_REG_R0)
def meta():call(9);return list(struct.unpack('<16I',raw('meta',64)))
def feed(p):put('input',p);put('input_bytes',len(p));return call(1),word('consumed')
def view():
 assert call(2)==0;return bytes(u.mem_read(word('view'),word('view_bytes'))),word('view_token')
def consume(t):put('token',t);return call(3)
shared=bytes(range(32));identifier=b'18446744073709551615';key=HKDF(hashes.SHA512(),32,b'DataStream-Salt'+identifier,b'DataStream-Output-Encryption-Key').derive(shared)
def begin(clock=1000,cap=262144):
 call(6);put('now',clock);put('epoch',71);put('capacity',cap);put('key',key);assert call(0)==0
def message(op,p):h=bytearray(128);struct.pack_into('<I',h,0,len(p));h[4]=op;return bytes(h)+p
def sealed(p,counter=0):
 h=message(0,bytes(len(p)+16))[:128];return h+ChaCha20Poly1305(key).encrypt(bytes(4)+struct.pack('<Q',counter),p,h)
rng=random.Random(9021);cases=[];context=call(8)
put('shared',shared);put('identifier',identifier);put('id_bytes',len(identifier));assert call(7)==0 and raw('derived',32)==key
for bad in [b'',b'x\0y',b'\xff']:
 put('identifier',bad);put('id_bytes',len(bad));assert call(7)==2 and raw('derived',32)==bytes(32)
cases.append('stream ID and SHA512 data-stream HKDF match independent phone derivation; invalid IDs erase output')
begin();total=0
for counter,n in enumerate([0,1,15,16,255,4096,65536,131072]):
 p=rng.randbytes(n);wire=sealed(p,counter);at=0
 while at<len(wire):
  part=wire[at:at+rng.choice([1,7,128,4096,32768])];r,used=feed(part);assert used==len(part) and r==(0 if at+used==len(wire) else 1);at+=used
 actual,t=view();assert actual==p and meta()[5:8]==[1,counter+1,0];assert feed(b'next')==(1,0) and consume(t+1)==3 and view()==(p,t);assert consume(t)==0 and not any(u.mem_read(call(14),262144));total+=1
cases.append('eight independent encrypted frames including 128KiB decrypt exactly through arbitrary fragmentation, backpressure and stale output tokens')
for p,codec,offset in [(b'\0\0\0\x10avcC'+bytes(range(9)),0,8),(b'\0\0\0\x10hvcCabc',1,8),(bytes([1,66,0,30,255,225,0,1,103]),0,0),(b'invalid',1,0)]:
 begin();assert feed(message(1,p))[0]==0;actual,t=view();assert actual==p[offset:] and meta()[3:6]==[1,codec,0] and meta()[6]==0;assert consume(t)==0
cases.append('config atom codec/offset detection matches pinned reference behavior and never consumes an encrypted frame nonce')
begin();assert feed(message(0,b'abc'))[0]==0;actual,t=view();assert actual==b'abc' and meta()[5:7]==[0,0];assert consume(t)==0
cases.append('legacy short clear frames are explicitly distinguished from authenticated picture payloads')
begin();wire=message(9,b'ignored')*5+sealed(b'one')+sealed(b'two',1);at=0;seen=[]
while at<len(wire):
 r,n=feed(wire[at:]);assert n>0;at+=n
 if r==0:p,t=view();seen.append(p);assert consume(t)==0
 else:assert r==1
assert seen==[b'one',b'two'];cases.append('coalesced messages retain unconsumed bytes; unknown opcodes skip within a bounded per-call budget')
for offset in [127,-1,132]:
 begin();p=bytearray(sealed(b'authenticated frame'));p[offset]^=1;assert feed(p)[0]==4 and call(12)==1 and meta()[:3]==[0,4,0]
cases.append('header, ciphertext and tag tampering are terminal and erase both buffers and session key')
begin();wire=sealed(b'replay');assert feed(wire)[0]==0;p,t=view();assert consume(t)==0 and feed(wire)[0]==4 and call(12)==1
cases.append('replayed records cannot rewind the authenticated frame nonce')
begin();assert feed(sealed(b'test'))[0]==0;p,t=view();put('epoch',72);assert consume(t)==3 and call(2)==3;put('epoch',71);assert view()==(p,t)
assert call(5)==1 and consume(t)==7 and call(12)==1
for p in [b'x',message(0,b'1234567890123456')[:-1]]:
 begin();assert feed(p)[0]==1 and call(5)==2 and call(12)==1
cases.append('stale epochs cannot consume output; EOF drains a ready frame and rejects incomplete headers/bodies')
for clock in [1000,0xfffffff0,0xffffd8f0]:
 begin(clock);assert feed(b'x')[0]==1;put('now',clock+9999);assert call(4)==0;put('now',clock+10000);assert call(4)==5 and call(12)==1
begin();assert feed(sealed(b'test'))[0]==0;put('now',11000);assert call(2)==5 and call(12)==1
cases.append('partial input and retained output deadlines expire exactly, including tick wrap')
begin();put('low',0xffffffff);put('high',0xffffffff);call(10);assert feed(sealed(b'no-wrap'))[0]==6 and call(12)==1
begin();put('token',0xffffffff);call(11);assert feed(message(1,b'config'))[0]==6 and call(12)==1;put('token',0);call(11)
cases.append('frame nonce and output token exhaustion terminate without counter wrap or reuse')
begin();assert call(15)==2 and call(12)==1;assert call(16)==2
begin(cap=16);assert feed(message(0,bytes(17))[:128])[0]==6 and call(12)==1
begin(cap=8*1024*1024);assert feed(message(9,b'')[:0]+struct.pack('<I',8*1024*1024)+bytes(124))==(1,128);call(6);assert call(12)==1
begin(cap=8*1024*1024);assert feed(struct.pack('<I',8*1024*1024+1)+bytes(124))[0]==6 and call(12)==1
cases.append('disjoint buffers, configured capacity and the full eight-MiB wire limit are enforced before payload accumulation')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,contextBytes=context,independentEncryptedFrames=total,largestEncryptedPlaintext=131072,maximumBody=8388608,sourceSHA256=pins,armSHA256=sha(OUT/'harness.elf'),upstreamCommit='dc1a302909f754c86be7c3e56bf36871f6aa382b',upstreamReferenceSHA256=refs,nativeCETested=False,RTSPIntegrated=False,hardwareDecoderTested=False,physicalPhoneTested=False)
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
