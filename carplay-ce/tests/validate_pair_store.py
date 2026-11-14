"""ARM store, failure recovery, CE I/O ownership, and independently paired peer."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys,uuid
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/pair-store-tests';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import ed25519,x25519
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
meta_path=HERE/'build/crypto/build.json';meta=json.loads(meta_path.read_text());archive=Path(meta['archive']);assert meta['passed'] and sha(archive)==meta['archiveSHA256'];pins=dict(meta['sourceSHA256'])
sources=[HERE/n for n in ['pair-store.c','ce-pair-store.c','pair-verify.c','tlv8.c','tests/pair-store-arm.c']]
for p in [*sources,*[HERE/n for n in ['pair-store.h','ce-pair-store.h','pair-verify.h','tlv8.h','crypto.h']],Path(__file__),meta_path,archive]:pins[str(p.relative_to(ROOT))]=sha(p)
for name,digest in pins.items():assert sha(ROOT/name)==digest,name
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe';objects=[]
def run(args):
 r=subprocess.run(list(map(str,args)),capture_output=True);assert r.returncode==0,r.stderr.decode(errors='replace')
for p in sources:
 obj=OUT/(p.stem+'.o');run([zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-I',HERE,'-c',p,'-o',obj]);objects.append(obj)
(OUT/'layout.ld').write_text('ENTRY(Run)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
run([zig,'build-exe',*objects,archive,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')])
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x500000);u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=ELFFile(f);sym={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
def put(name,p,offset=0):u.mem_write(sym[name]+offset,struct.pack('<I',p) if isinstance(p,int) else p)
def raw(name,n,offset=0):return bytes(u.mem_read(sym[name]+offset,n))
def word(name,offset=0):return struct.unpack('<I',raw(name,4,offset))[0]
def call(op):
 u.reg_write(UC_ARM_REG_R0,op);u.reg_write(UC_ARM_REG_SP,0x7ff000);u.reg_write(UC_ARM_REG_LR,0x500000);u.emu_start(sym['Run'],0x500000,count=100000000);assert u.reg_read(UC_ARM_REG_PC)==0x500000,op;return u.reg_read(UC_ARM_REG_R0)
size=call(6);cases=[];entropy=bytes(range(1,49));pub=lambda k:k.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw)
phone=ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(33,65)));phone_key=pub(phone)
def reset():
 call(5);call(12);put('lengths',b'\xff'*8);put('disk',b'\0'*2562);put('random_seed',entropy);put('id',b'phone'+b'\0'*92);put('id_bytes',5);put('key',phone_key)
 for n in ['write_fail','read_fail','random_fail','read_calls','write_calls','random_calls']:put(n,0)
def disk(slot):return raw('disk',1280,slot*1281)
def patch(slot,p):put('disk',p,slot*1281);put('lengths',len(p),slot*4)
def repaired(p):return bytes(p[:1216])+hashlib.sha512(p[:1216]).digest()
def provision():reset();assert call(1)==0;return disk(0)
def loaded():assert call(5)==0 and call(13)==1 and call(0)==0
def check_wire(p,g,count):
 assert p[:8]==b'AZCPDB01' and struct.unpack_from('<4I',p,8)==(1,g,count,36)
 identity=p[24:60].decode();assert str(uuid.UUID(identity))==identity and uuid.UUID(identity).version==4 and uuid.UUID(identity).variant==uuid.RFC_4122
 assert p[120:152]==entropy[:32] and p[1216:]==hashlib.sha512(p[:1216]).digest()
 return identity.encode()
initial=provision();identity=check_wire(initial,1,0);assert word('write_calls')==1 and word('random_calls')==1;loaded();assert call(4)==2 and raw('out',32)==b'\0'*32
call(5);assert call(1)==5 and word('random_calls')==1 and disk(0)==initial
cases.append('explicit first-use provision persists a v4 UUID and seed; reload preserves identity; existing stores never reprovision')
assert call(2)==0;enrolled=disk(1);check_wire(enrolled,2,1);assert enrolled[152:156]==struct.pack('<I',5) and enrolled[156:161]==b'phone' and enrolled[252:284]==phone_key
loaded();assert call(4)==0 and raw('out',32)==phone_key;writes=word('write_calls');assert call(2)==0 and word('write_calls')==writes
put('key',b'x'*32);assert call(2)==5 and word('write_calls')==writes;put('key',phone_key)
cases.append('controller authorization is durable before lookup; repeat enrollment is idempotent; replacement key is refused')
assert call(3)==0;check_wire(disk(0),3,0);loaded();assert call(4)==2 and raw('out',32)==b'\0'*32 and call(3)==2
cases.append('persisted revocation is selected after reopen and does not leave a controller in memory')
provision()
for i in range(8):put('id',bytes([65+i]));put('id_bytes',1);assert call(2)==0
assert word('store',12)==8;put('id',b'Z');assert call(2)==6;put('id',b'D');assert call(3)==0;loaded();assert call(4)==2
for i in [0,1,2,4,5,6,7]:put('id',bytes([65+i]));assert call(4)==0
cases.append('eight-controller bound, middle deletion compaction and all remaining lookups survive reopening')
for mode in [1,2,3]:
 provision();put('write_fail',mode);assert call(2)==3 and call(13)==1 and call(4)==7;put('write_fail',0)
 result=call(0)
 if mode==1:assert result==0 and call(4)==2
 elif mode==2:assert result==4 and call(13)==1 and call(1)==4 and word('random_calls')==1
 else:assert result==0 and call(4)==0
cases.append('failed writes before, during or after complete persistence retire authorization; reload resolves complete writes and rejects torn records')
for slot in [0,1]:
 provision();put('read_fail',slot+1);call(5);assert call(0)==3 and call(13)==1 and call(1)==3 and word('random_calls')==1
reset();put('random_fail',1);assert call(1)==3 and call(13)==1 and word('write_calls')==0
cases.append('I/O errors never mean absent; entropy failure never persists a partial identity')
bad=[]
for offset in [0,8,12,16,20,24,120,1208,1216]:
 p=bytearray(initial);p[offset]^=1;bad.append(bytes(p))
for n in [0,1,1279,1281]:bad.append((initial+b'x')[:n])
for p in bad:
 reset();patch(0,p);assert call(0)==4 and call(13)==1;assert call(1)==4 and word('random_calls')==0
reset();patch(0,initial);damaged=bytearray(enrolled);damaged[1216]^=1;patch(1,bytes(damaged));assert call(0)==4 and call(13)==1
cases.append('malformed, truncated, oversized and checksum-damaged slots fail closed without identity regeneration')
provision();assert call(2)==0;valid=disk(1)
for offset,value in [(8,2),(12,0),(16,9),(20,97)]:
 p=bytearray(valid);struct.pack_into('<I',p,offset,value);reset();patch(0,repaired(p));assert call(0)==4
for mutate in ['padding','duplicate','unused','nul']:
 p=bytearray(valid)
 if mutate=='padding':p[61]=1
 if mutate=='duplicate':struct.pack_into('<I',p,16,2);p[284:416]=p[152:284]
 if mutate=='unused':p[284]=1
 if mutate=='nul':p[157]=0
 reset();patch(0,repaired(p));assert call(0)==4
cases.append('even checksum-correct records reject unknown version, generation zero, bad counts/lengths, hidden padding, duplicate and malformed IDs')
for kind in ['identity','gap','same-generation-different']:
 reset();patch(0,initial);p=bytearray(initial)
 if kind=='identity':p[120]^=1;struct.pack_into('<I',p,12,2)
 elif kind=='gap':struct.pack_into('<I',p,12,3)
 else:struct.pack_into('<I',p,16,1);p[152:284]=valid[152:284]
 patch(1,repaired(p));assert call(0)==5 and call(13)==1
reset();patch(0,initial);patch(1,initial);assert call(0)==0
reset();patch(1,valid);assert call(0)==0 and call(4)==0
cases.append('conflicting identities, generation gaps and divergent equal generations are refused; identical copies and one surviving valid slot load')
provision();assert call(2)==0;call(5);p=bytearray(valid);struct.pack_into('<I',p,12,0xffffffff);patch(0,repaired(p));put('lengths',0xffffffff,4);assert call(0)==0;put('id',b'new');put('id_bytes',3);assert call(2)==6;put('id',b'phone');put('id_bytes',5);assert call(3)==6 and call(4)==0
cases.append('generation exhaustion never wraps or loses a committed authorization')
provision()
for n in [0,97]:put('id_bytes',n);assert call(2)==1 and call(3)==1 and call(4)==1 and raw('out',32)==b'\0'*32
put('id_bytes',5);put('id',b'a\0bcd');assert call(2)==1
cases.append('invalid controller IDs cannot be inserted, revoked or looked up; failures clear lookup output')
def tlv(items):return b''.join(bytes([k,len(v)])+v for k,v in items)
def decode(p):
 d={};at=0
 while at<len(p):k,n=p[at:at+2];at+=2;d[k]=p[at:at+n];at+=n
 return d
def handle(p):put('request',p);put('request_bytes',len(p));return call(8)
def output():assert call(9)==0;return bytes(u.mem_read(word('observed'),word('observed_bytes')))
def sent():put('token',word('observed_token'));assert call(10)==0
handshakes=0
for iteration in range(3):
 provision();assert call(2)==0;loaded();assert call(7)==0
 client=x25519.X25519PrivateKey.from_private_bytes(bytes([iteration+90])*32);own=x25519.X25519PrivateKey.from_private_bytes(entropy[:32]);shared=client.exchange(own.public_key());hkdf=lambda salt,info:HKDF(hashes.SHA512(),32,salt,info).derive(shared)
 enc=hkdf(b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info');assert handle(tlv([(6,b'\1'),(3,pub(client))]))==0;m2=decode(output());assert m2[6]==b'\2' and m2[3]==pub(own)
 sub=decode(ChaCha20Poly1305(enc).decrypt(b'\0'*4+b'PV-Msg02',m2[5],b''));assert sub[1]==identity
 ed25519.Ed25519PrivateKey.from_private_bytes(entropy[:32]).public_key().verify(sub[10],pub(own)+identity+pub(client));sent()
 signature=phone.sign(pub(client)+b'phone'+pub(own));m3=tlv([(6,b'\3'),(5,ChaCha20Poly1305(enc).encrypt(b'\0'*4+b'PV-Msg03',tlv([(1,b'phone'),(10,signature)]),b''))]);assert handle(m3)==0 and output()==b'\6\1\4';sent();assert call(11)==0
 assert raw('read_key',32)==hkdf(b'Control-Salt',b'Control-Write-Encryption-Key') and raw('write_key',32)==hkdf(b'Control-Salt',b'Control-Read-Encryption-Key');handshakes+=1
cases.append('three real pair-verify handshakes after durable reload match independent Python signatures, shared secrets and control keys')
call(12);assert call(3)==0;loaded();assert call(7)==0 and handle(tlv([(6,b'\1'),(3,pub(client))]))==0;output();sent()
assert handle(m3)==0 and output()==b'\6\1\4\7\1\2' and call(11)!=0 and raw('read_key',32)==b'\0'*32 and raw('write_key',32)==b'\0'*32
cases.append('revoked controller still holding its valid signing key cannot complete pair verification after reload')
# CE API adapter tests use the same production code with explicit ROM-call faults.
call(5);call(23);reset();assert call(20)==0;assert call(21)==2 and word('observed_bytes')==0
put('api_open_fail',3);assert call(21)==3;put('api_open_fail',0);patch(0,initial);put('api_chunk',7);assert call(21)==0 and word('observed_bytes')==1280 and raw('out',1280)==initial
assert call(22)==0 and disk(1)==initial and word('api_flushes')==1 and word('api_live')==0
patch(0,initial+b'x');assert call(21)==0 and word('observed_bytes')==1281
cases.append('CE exclusive files support repeated short reads/writes, exact length and extra-byte detection; missing parent is an I/O error')
for fault,op in [('api_read_fail',21),('api_write_fail',22),('api_flush_fail',22)]:
 put(fault,1);assert call(op)==3 and word('api_live')==0;put(fault,0)
patch(0,initial);put('api_close_fail',1);assert call(21)==3 and word('api_live')!=0 and raw('out',1280)==b'\0'*1280
assert call(21)==3 and call(22)==3 and call(23)==3;put('api_close_fail',0);assert call(23)==0 and word('api_live')==0 and call(20)==0
put('api_close_fail',1);assert call(22)==3 and word('api_live')!=0;put('api_close_fail',0);assert call(23)==0 and call(20)==0
cases.append('CE read/write/flush errors propagate; close failures retain the handle and block replacement until cleanup succeeds')
assert call(24)==0 and raw('out',48)==bytes(range(17,65));put('api_rng_fail',1);assert call(24)==3 and raw('out',48)==b'\0'*48;put('api_rng_fail',0)
cases.append('CE entropy adapter uses the OS API and wipes failed output without a fallback')
call(5);put('lengths',b'\xff'*8);assert call(26)==0 and call(2)==0;loaded_result=call(5);assert loaded_result==0 and call(25)==0 and call(4)==0 and raw('out',32)==phone_key
call(5);assert call(13)==1;call(12);call(23)
cases.append('store and CE file callbacks compose across provision, enrollment, complete retirement and reload')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,contextBytes=size,slotBytes=1280,controllers=8,independentPairVerifyHandshakes=handshakes,sourceSHA256=pins,armSHA256=sha(OUT/'harness.elf'),nativeROMTested=False,normalAppIntegrated=False,physicalPhoneTested=False,secureStorageAtRest=False,scope='Production two-slot identity/controller store, CE file and RNG adapters on ARM with explicit I/O faults. Independent Python format/SHA512/UUID and actual pair-verify interoperability. Deterministic test entropy; CE APIs mocked here, not native filesystem durability or physical power-loss proof.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
