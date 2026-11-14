"""Production ARM crypto primitives against independent Python/OpenSSL results."""
from pathlib import Path
import hashlib,hmac,json,random,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/crypto-tests';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
import cryptography
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import ed25519,x25519
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
manifest_path=HERE/'third_party/monocypher/manifest.json';manifest=json.loads(manifest_path.read_text());assert manifest['version']=='4.0.3' and manifest['commit']=='ab2b16dd619ad5f6979a4fbe69cfa324a6fcc35f'
files=[HERE/'crypto.c',HERE/'crypto.h',HERE/'tests/crypto-arm.c',Path(__file__),HERE/'fetch-crypto.py',manifest_path]
for name,record in manifest['files'].items():
 p=manifest_path.parent/name;assert sha(p)==record['sha256'],name;files.append(p)
pins={str(p.relative_to(ROOT)):sha(p) for p in files}
def run(cmd):
 r=subprocess.run([str(x) for x in cmd],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe';backend=HERE/'third_party/monocypher/src'
sources=[HERE/'crypto.c',backend/'monocypher.c',backend/'optional/monocypher-ed25519.c',HERE/'tests/crypto-arm.c'];objects=[]
for p in sources:
 obj=OUT/(p.stem+'.o');run([zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-ffunction-sections','-fdata-sections','-I',HERE,'-I',backend,'-c',p,'-o',obj]);objects.append(obj)
(OUT/'layout.ld').write_text('ENTRY(Run)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
run([zig,'build-exe',*objects,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')])
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x500000);u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=ELFFile(f);symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
def put(name,p):
 if isinstance(p,int):p=struct.pack('<I',p)
 if p:u.mem_write(symbols[name],p)
def word(name):return struct.unpack('<I',u.mem_read(symbols[name],4))[0]
def call(op):
 u.reg_write(UC_ARM_REG_R0,op);u.reg_write(UC_ARM_REG_SP,0x7ff000);u.reg_write(UC_ARM_REG_LR,0x500000);u.emu_start(symbols['Run'],0x500000,count=200000000);assert u.reg_read(UC_ARM_REG_PC)==0x500000,op;return u.reg_read(UC_ARM_REG_R0),bytes(u.mem_read(symbols['output'],word('output_bytes')))
def setup(message=b'',secret=bytes(32),ad=b'',inf=b'',non=bytes(12)):
 for n,p in [('msg',message),('key',secret),('salt',ad),('info',inf),('nonce',non)]:put(n,p);put(n+'_bytes',len(p)) if n!='nonce' else None
 put('nulls',0);put('capacity',65552)
rng=random.Random(0xc7a);counts=dict(sha512=0,hmac=0,hkdf=0,xPublic=0,xShared=0,edPublic=0,edSign=0,edVerify=0,seal=0,open=0,tampered=0,invalid=0)
def check(op,want,key):
 r,p=call(op);assert r==0 and p==want,(key,r,len(p),len(want));counts[key]+=1
def public(key):return key.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw)
for n in [0,1,3,63,64,111,112,127,128,129,255,256,1024,65536]:
 m=rng.randbytes(n);k=rng.randbytes(rng.choice([0,1,32,127,128,129,300]));salt=rng.randbytes(17);info=rng.randbytes(31);setup(m,k,salt,info)
 check(1,hashlib.sha512(m).digest(),'sha512');check(2,hmac.digest(k,m,'sha512'),'hmac');check(3,HKDF(hashes.SHA512(),32,salt,info).derive(k),'hkdf')
# Empty optional spans and pairing/control derivation labels.
for salt,info in [(b'',b''),(b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info'),(b'Control-Salt',b'Control-Write-Encryption-Key'),(b'Control-Salt',b'Control-Read-Encryption-Key')]:
 k=rng.randbytes(32);setup(secret=k,ad=salt,inf=info);check(3,HKDF(hashes.SHA512(),32,salt,info).derive(k),'hkdf')
for _ in range(6):
 seed=rng.randbytes(32);peer=x25519.X25519PrivateKey.from_private_bytes(rng.randbytes(32));ours=x25519.X25519PrivateKey.from_private_bytes(seed);setup(secret=seed);put('pub',public(peer))
 check(4,public(ours),'xPublic');check(5,ours.exchange(peer.public_key()),'xShared')
for n in [0,1,32,255,1024]:
 seed=rng.randbytes(32);m=rng.randbytes(n);ours=ed25519.Ed25519PrivateKey.from_private_bytes(seed);sig=ours.sign(m);setup(m,seed);put('pub',public(ours));put('signature',sig)
 check(6,public(ours),'edPublic');check(7,sig,'edSign');check(8,b'','edVerify');assert bytes(u.mem_read(symbols['key'],32))==seed
 bad=bytearray(sig);bad[0]^=1;put('signature',bytes(bad));assert call(8)==(2,b'');counts['tampered']+=1
for n in [0,1,15,16,63,64,65,255,1024,16384,65536]:
 m=rng.randbytes(n);k=rng.randbytes(32);nonce=rng.randbytes(12);ad=rng.randbytes(n%31);want=ChaCha20Poly1305(k).encrypt(nonce,m,ad);setup(m,k,ad,non=nonce)
 check(9,want,'seal');setup(want,k,ad,non=nonce);check(10,m,'open')
 for part in ['tag','body','ad','nonce']:
  setup(want,k,ad,non=nonce)
  if part in ['tag','body']:bad=bytearray(want);bad[-1 if part=='tag' else 0]^=1;put('msg',bytes(bad))
  elif part=='ad':put('salt',ad+b'x');put('salt_bytes',len(ad)+1)
  else:bad=bytearray(nonce);bad[0]^=1;put('nonce',bytes(bad))
  assert call(10)==(2,b'') and not any(u.mem_read(symbols['output'],65552));counts['tampered']+=1
# Low-order X25519 inputs cannot yield usable keys.
for p in [bytes(32),b'\1'+bytes(31)]:
 setup(secret=rng.randbytes(32));put('pub',p);assert call(5)==(2,b'') and not any(u.mem_read(symbols['output'],32));counts['invalid']+=1
for op,field,value,erased in [(1,'msg_bytes',65537,64),(2,'key_bytes',65537,64),(3,'info_bytes',65537,32),(7,'msg_bytes',65537,64),(9,'capacity',15,15),(9,'capacity',16,16),(10,'msg_bytes',15,65552),(10,'capacity',0,0)]:
 setup(b'x'*17);put('output',b'\xcc'*65552);put(field,value);assert call(op)==(1,b'');assert not any(u.mem_read(symbols['output'],erased));counts['invalid']+=1
for op,mask,erased in [(1,1,64),(2,2,64),(3,4,32),(4,2,32),(5,16,32),(6,2,32),(7,2,64),(8,32,0),(9,64,65552),(10,1,65552)]:
 setup(b'x'*17,ad=b'a');put('output',b'\xcc'*65552);put('nulls',mask);assert call(op)==(1,b'');assert not any(u.mem_read(symbols['output'],erased));counts['invalid']+=1
setup(secret=b'');put('nulls',1|2|4|8);check(1,hashlib.sha512(b'').digest(),'sha512');check(2,hmac.digest(b'',b'','sha512'),'hmac');check(3,HKDF(hashes.SHA512(),32,b'',b'').derive(b''),'hkdf')
put('output',b'\xcc'*65552);assert call(11)==(0,b'') and not any(u.mem_read(symbols['output'],65552))
report=dict(passed=True,compiledARM=True,comparisons=counts,backendVersion=manifest['version'],backendCommit=manifest['commit'],cryptographyVersion=cryptography.__version__,sourceSHA256=pins,armSHA256=sha(OUT/'harness.elf'),armELFBytes=(OUT/'harness.elf').stat().st_size,backendSourcesUnmodified=True,scope='Raw pairing primitives on ARM, independently checked with Python cryptography/OpenSSL, hashlib and hmac. IETF AEAD bytes/AD/tags, Ed25519 SHA-512, X25519 zero-secret refusal, HKDF labels, bounds and erasure. Deterministic test inputs only; no entropy backend, persistent identity, pairing state or native CE acceptance.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
