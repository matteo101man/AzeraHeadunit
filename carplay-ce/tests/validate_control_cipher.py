"""Execute the owned ARM record cipher versus an independent cryptographic peer."""
from pathlib import Path
import hashlib,json,random,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/control-cipher-tests';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import x25519,ed25519
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
meta_path=HERE/'build/crypto/build.json';meta=json.loads(meta_path.read_text());assert meta['passed'];pins=dict(meta['sourceSHA256']);archive=Path(meta['archive']);assert sha(archive)==meta['archiveSHA256']
manifest_path=ROOT/'analysis/carplay-research/projection-reference/manifest.json';manifest=json.loads(manifest_path.read_text());pins[str(manifest_path.relative_to(ROOT))]=sha(manifest_path)
for name in ['control_cipher.rs','session_keys.rs','pair_verify.rs']:
 p=manifest_path.parent/'native/crates/livi-cp/src'/name;assert sha(p)==manifest['files']['native/crates/livi-cp/src/'+name]['sha256'];pins[str(p.relative_to(ROOT))]=sha(p)
sources=[HERE/'control-cipher.c',HERE/'pair-verify.c',HERE/'tlv8.c',HERE/'tests/control-cipher-arm.c']
for p in sources+[HERE/'control-cipher.h',HERE/'pair-verify.h',HERE/'tlv8.h',Path(__file__),meta_path,archive]:pins[str(p.relative_to(ROOT))]=sha(p)
for name,digest in pins.items():assert sha(ROOT/name)==digest,name
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe';objects=[]
def run(cmd):
 r=subprocess.run([str(x) for x in cmd],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
for p in sources:
 obj=OUT/(p.stem+'.o');run([zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-I',HERE,'-c',p,'-o',obj]);objects.append(obj)
(OUT/'layout.ld').write_text('ENTRY(Run)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
run([zig,'build-exe',*objects,archive,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')])
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x500000);u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=ELFFile(f);symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
def put(name,p):
 if isinstance(p,int):p=struct.pack('<I',p&0xffffffff)
 if p:u.mem_write(symbols[name],p)
def word(name):return struct.unpack('<I',u.mem_read(symbols[name],4))[0]
def call(op):
 u.reg_write(UC_ARM_REG_R0,op);u.reg_write(UC_ARM_REG_SP,0x7ff000);u.reg_write(UC_ARM_REG_LR,0x500000);u.emu_start(symbols['Run'],0x500000,count=100000000);assert u.reg_read(UC_ARM_REG_PC)==0x500000,op;return u.reg_read(UC_ARM_REG_R0)
def load(p):put('input',p);put('input_bytes',len(p))
def view(op):
 assert call(op)==0;return bytes(u.mem_read(word('view'),word('view_bytes'))),word('view_token')
def consume(token):put('token',token);assert call(3)==0
def advance(token,n):put('token',token);put('amount',n);return call(6)
rng=random.Random(0xc19e);cases=[];size=call(10)
def begin(clock=1000):
 call(9);put('now',clock);put('epoch',71);read=rng.randbytes(32);write=rng.randbytes(32);put('read_key',read);put('write_key',write);assert call(0)==0;return read,write
def nonce(counter):return b'\0'*4+struct.pack('<Q',counter)
def record(key,p,counter):header=struct.pack('<H',len(p));return header+ChaCha20Poly1305(key).encrypt(nonce(counter),p,header)
def erased():assert call(13)==1
read,write=begin();outgoing=0
for counter,n in enumerate([0,1,15,16,63,64,255,1024,16383,16384]*4):
 p=rng.randbytes(n);load(p);assert call(4)==0;wire,token=view(5);assert wire==record(write,p,counter);outgoing+=1
 assert call(4)==1 and view(5)==(wire,token);assert advance(token+1,1)==3 and advance(token,len(wire)+1)==2
 at=0
 while at<len(wire):
  tail,tok=view(5);assert tail==wire[at:] and tok==token;amount=min(len(tail),rng.choice([1,7,4096]));assert advance(token,amount)==0;at+=amount
 assert call(5)==1 and not any(u.mem_read(call(16),16402))
cases.append('forty exact output records, empty/max payload, retained partial sends, backpressure and stale token refusal')
read,write=begin();incoming=0
for counter,n in enumerate([0,1,15,16,255,256,1024,16384,16385,32768,65535]*3):
 p=rng.randbytes(n);wire=record(read,p,counter);at=0
 while at<len(wire):
  part=wire[at:at+rng.choice([1,2,31,512,8192])];load(part);r=call(1);used=word('consumed');assert used==len(part);at+=used;assert r==(0 if at==len(wire) else 1)
 actual,token=view(2);assert actual==p;incoming+=1;load(b'junk');assert call(1)==1 and word('consumed')==0
 put('token',token+1);assert call(3)==3 and view(2)==(p,token);consume(token);assert call(2)==1 and not any(u.mem_read(call(15),65535)) and not any(u.mem_read(call(14),65553))
cases.append('thirty-three independently encrypted fragmented records, full 16-bit incoming lengths, owned plaintext and erasure')
read,write=begin();a=record(read,b'first',0);b=record(read,b'second',1);load(a+b);assert call(1)==0 and word('consumed')==len(a);p,t=view(2);assert p==b'first';consume(t);load(b);assert call(1)==0 and view(2)[0]==b'second';cases.append('pipelined ciphertext consumes exactly one record and retains the caller suffix')
for fault in ['body','tag','length','replay','reorder']:
 read,write=begin();wire=record(read,b'0123456789abcdef',1 if fault=='reorder' else 0)
 if fault=='replay':load(wire);assert call(1)==0;consume(view(2)[1])
 elif fault in ['body','tag']:bad=bytearray(wire);bad[2 if fault=='body' else -1]^=1;wire=bytes(bad)
 elif fault=='length':wire=bytes([17,0])+wire[2:]+b'x'
 load(wire);assert call(1)==4;erased()
cases.append('body/tag/length forgery, replay and reordered nonce reject and erase the whole connection')
read,write=begin();load(record(read,b'last request',0));assert call(1)==0;assert call(7)==1;p,t=view(2);assert p==b'last request';consume(t);load(b'half-close response');assert call(4)==0;wire,token=view(5);assert wire==record(write,b'half-close response',0);assert advance(token,len(wire))==0;assert call(7)==0;load(b'new data');assert call(1)==2;erased()
cases.append('authenticated EOF drains plaintext and allows response output; post-EOF input is terminal')
for prefix in [b'\1',b'\1\0',b'\1\0'+bytes(16)]:
 begin();load(prefix);assert call(1)==1;assert call(7)==2;erased()
cases.append('truncated header/body/tag at EOF erases keys and partial data')
for phase,delay in [('partial',8000),('plain',10000),('output',10000)]:
 read,write=begin(0xfffffff0)
 if phase=='partial':load(b'\1');assert call(1)==1
 elif phase=='plain':load(record(read,b'waiting',0));assert call(1)==0
 else:load(b'waiting');assert call(4)==0
 put('now',0xfffffff0+delay-1);assert call(8)==0;put('now',0xfffffff0+delay);assert call(8)==5;erased()
cases.append('partial input, ready plaintext and output deadlines are exact across clock wrap')
read,write=begin();load(b'pending');assert call(4)==0;wire,t=view(5);before=bytes(u.mem_read(symbols['cipher'],size));put('epoch',70);load(b'x');assert call(1)==3 and word('consumed')==0;put('token',t);assert call(3)==3 and call(6)==3;assert bytes(u.mem_read(symbols['cipher'],size))==before;put('epoch',71);assert view(5)==(wire,t)
call(9);erased();assert call(0)==0;load(b'new');assert call(4)==0;new,nt=view(5);assert nt>t and advance(t,1)==3
cases.append('stale epochs cannot mutate current records; stop/rebind preserves monotonic output tokens')
for direction in ['read','write']:
 read,write=begin();put('counter_low',0xffffffff);put('counter_high',0xffffffff);assert call(11)==0
 if direction=='write':load(b'last nonce');assert call(4)==0;wire,t=view(5);assert wire==record(write,b'last nonce',0xffffffffffffffff);assert advance(t,len(wire))==0;assert call(4)==6
 else:load(record(read,b'last nonce',0xffffffffffffffff));assert call(1)==0;p,t=view(2);assert p==b'last nonce';consume(t);load(b'x');assert call(1)==6
 erased()
cases.append('last 64-bit nonce usable once in either direction; exhausted counters never wrap')
for base_counter in [0xfffffffe,0x0102030405060708]:
 read,write=begin();put('counter_low',base_counter&0xffffffff);put('counter_high',base_counter>>32);assert call(11)==0
 for offset in range(3):
  p=rng.randbytes(23);load(record(read,p,base_counter+offset));assert call(1)==0;actual,t=view(2);assert actual==p;consume(t)
  load(p);assert call(4)==0;wire,t=view(5);assert wire==record(write,p,base_counter+offset);assert advance(t,len(wire))==0
cases.append('full-duplex counters preserve high-word byte order and carry across the 32-bit boundary')
for direction in ['read','write']:
 read,write=begin();assert call(12)==0;load(record(read,b'x',0) if direction=='read' else b'x');assert call(1 if direction=='read' else 4)==6;erased();assert call(0)==6
 # Only fixture reset models fresh storage, never a production counter reset.
 u.mem_write(symbols['cipher']+28,bytes(4))
cases.append('record completion token exhaustion is terminal and survives rebind')
begin();load(bytes(16385));assert call(4)==2;load(b'valid afterwards');assert call(4)==0;cases.append('oversized outbound chunk rejected without consuming a nonce or corrupting a live connection')
# Full independent pair-verify -> committed M4 -> cipher handoff, no state assignment.
call(9);put('epoch',71);put('now',1000);assert call(20)==0;phone=ed25519.Ed25519PrivateKey.from_private_bytes(rng.randbytes(32));put('controller_key',phone.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw));client=x25519.X25519PrivateKey.from_private_bytes(rng.randbytes(32));client_pub=client.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw)
def tlv(items):return b''.join(bytes([k,len(v)])+v for k,v in items)
def untlv(p):
 d={};at=0
 while at<len(p):k,n=p[at:at+2];at+=2;d[k]=p[at:at+n];at+=n
 return d
load(tlv([(6,b'\1'),(3,client_pub)]));assert call(21)==0;m2,t=view(22);fields=untlv(m2);shared=client.exchange(x25519.X25519PublicKey.from_public_bytes(fields[3]));hkdf=lambda salt,info:HKDF(hashes.SHA512(),32,salt,info).derive(shared);key=hkdf(b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info')
sub=untlv(ChaCha20Poly1305(key).decrypt(b'\0'*4+b'PV-Msg02',fields[5],b''));assert sub[1]==b'AZERA-CIPHER';ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(1,33))).public_key().verify(sub[10],fields[3]+sub[1]+client_pub)
assert call(24)==3;put('token',t);assert call(23)==0;signature=phone.sign(client_pub+b'phone'+fields[3]);body=ChaCha20Poly1305(key).encrypt(b'\0'*4+b'PV-Msg03',tlv([(1,b'phone'),(10,signature)]),b'');load(tlv([(6,b'\3'),(5,body)]));assert call(21)==0;m4,t=view(22);assert m4==b'\6\1\4' and call(24)==3;put('token',t);assert call(23)==0 and call(24)==0
read=hkdf(b'Control-Salt',b'Control-Write-Encryption-Key');write=hkdf(b'Control-Salt',b'Control-Read-Encryption-Key');load(record(read,b'GET /info RTSP/1.0\r\nCSeq: 5\r\n\r\n',0));assert call(1)==0;p,t=view(2);assert p.startswith(b'GET /info');consume(t);load(b'RTSP/1.0 200 OK\r\nCSeq: 5\r\nContent-Length: 0\r\n\r\n');assert call(4)==0;wire,t=view(5);assert wire==record(write,b'RTSP/1.0 200 OK\r\nCSeq: 5\r\nContent-Length: 0\r\n\r\n',0)
cases.append('actual independent pair-verify handshake hands off directional cipher keys only after M4 commit')
call(9);erased();assert call(24)==3;load(b'\6\1\1');assert call(21)==2
cases.append('claimed handshake cannot export keys or restart a cipher with reset nonces after stop')
call(9);erased()
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,contextBytes=size,independentOutputRecords=outgoing,independentInputRecords=incoming,maximumIncomingPayload=65535,maximumOutgoingPayload=16384,coupledPairVerifyHandshake=True,sourceSHA256=pins,armSHA256=sha(OUT/'harness.elf'),RTSPTransportIntegrated=False,nativeUSBEncryptedControlTested=False,persistentPairingsImplemented=False,physicalPhoneTested=False,scope='Production owned record cipher and actual pair-verify handoff on ARM versus independent Python ChaCha20-Poly1305/Ed25519/X25519/HKDF peer. Exact framing/keys, fragmentation, backpressure, EOF, tamper, counters, epochs and erasure. Deterministic fixture identity/RNG/lookup; no RTSP TCP upgrade or real/native USB phone session.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
