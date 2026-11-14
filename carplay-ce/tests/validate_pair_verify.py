"""Production pairing verification on ARM against an independent phone peer."""
from pathlib import Path
import hashlib,json,random,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/pair-verify-tests';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import ed25519,x25519
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
meta_path=HERE/'build/crypto/build.json';meta=json.loads(meta_path.read_text());assert meta['passed'];pins=dict(meta['sourceSHA256']);archive=Path(meta['archive']);assert sha(archive)==meta['archiveSHA256']
reference_manifest=ROOT/'analysis/carplay-research/projection-reference/manifest.json';reference=json.loads(reference_manifest.read_text());pins[str(reference_manifest.relative_to(ROOT))]=sha(reference_manifest)
for n in ['pair_verify.rs','session_keys.rs','tlv8.rs']:
 p=reference_manifest.parent/'native/crates/livi-cp/src'/n;assert sha(p)==reference['files']['native/crates/livi-cp/src/'+n]['sha256'];pins[str(p.relative_to(ROOT))]=sha(p)
for p in [HERE/'pair-verify.c',HERE/'pair-verify.h',HERE/'tlv8.c',HERE/'tlv8.h',HERE/'tests/pair-verify-arm.c',Path(__file__),meta_path,archive]:pins[str(p.relative_to(ROOT))]=sha(p)
for name,digest in pins.items():assert sha(ROOT/name)==digest,name
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe';objects=[]
def run(cmd):
 r=subprocess.run([str(x) for x in cmd],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
for p in [HERE/'pair-verify.c',HERE/'tlv8.c',HERE/'tests/pair-verify-arm.c']:
 obj=OUT/(p.stem+'.o');run([zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-I',HERE,'-c',p,'-o',obj]);objects.append(obj)
(OUT/'layout.ld').write_text('ENTRY(Run)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
run([zig,'build-exe',*objects,archive,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')])
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x500000);u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=ELFFile(f);symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
def put(name,p):
 if isinstance(p,int):p=struct.pack('<I',p)
 if p:u.mem_write(symbols[name],p)
def word(name,offset=0):return struct.unpack('<I',u.mem_read(symbols[name]+offset,4))[0]
def call(op):
 u.reg_write(UC_ARM_REG_R0,op);u.reg_write(UC_ARM_REG_SP,0x7ff000);u.reg_write(UC_ARM_REG_LR,0x500000);u.emu_start(symbols['Run'],0x500000,count=100000000);assert u.reg_read(UC_ARM_REG_PC)==0x500000,op;return u.reg_read(UC_ARM_REG_R0)
size=call(7);owner=symbols['owner'];rng=random.Random(0x9a17)
def encode(items):
 p=b'';last=None
 for k,v in items:
  if k==last:p+=b'\xff\0'
  for at in range(0,max(1,len(v)),255):q=v[at:at+255];p+=bytes([k,len(q)])+q
  last=k
 return p
def decode(p):
 out={};last=None;at=0
 while at<len(p):
  k,n=p[at:at+2];at+=2;assert at+n<=len(p);v=p[at:at+n];at+=n
  out[k]=out.get(k,b'')+v if last==(k,255) else v;last=k,n
 return out
def public(key):return key.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw)
def hkdf(k,s,i):return HKDF(hashes.SHA512(),32,s,i).derive(k)
def handle(p):put('request',p);put('request_bytes',len(p));return call(1)
def output():
 assert call(2)==0
 return bytes(u.mem_read(word('observed'),word('observed_bytes')))
def sent():put('token',word('observed_token'));assert call(3)==0
def setup(clock=1000):
 call(6);put('epoch',41);put('now',clock);put('random_fail',0);put('lookup_fail',0);put('random_calls',0);put('lookup_calls',0)
 seed=rng.randbytes(32);put('identity',struct.pack('<I',14)+b'AZERA-LAB-ONLY'.ljust(96,b'\0')+seed);eph=rng.randbytes(32);put('random_seed',eph)
 phone=ed25519.Ed25519PrivateKey.from_private_bytes(rng.randbytes(32));put('controller_key',public(phone));client=x25519.X25519PrivateKey.from_private_bytes(rng.randbytes(32));assert call(0)==0
 return seed,eph,phone,client
def m1(client):return encode([(6,b'\1'),(3,public(client))])
def start(clock=1000):
 seed,eph,phone,client=setup(clock);request=m1(client);assert handle(request)==0;reply=output();fields=decode(reply);assert fields[6]==b'\2'
 own=x25519.X25519PrivateKey.from_private_bytes(eph);assert fields[3]==public(own);shared=client.exchange(own.public_key());key=hkdf(shared,b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info')
 signature=ed25519.Ed25519PrivateKey.from_private_bytes(seed).sign(public(own)+b'AZERA-LAB-ONLY'+public(client));sub=encode([(1,b'AZERA-LAB-ONLY'),(10,signature)])
 want=encode([(6,b'\2'),(3,public(own)),(5,ChaCha20Poly1305(key).encrypt(b'\0'*4+b'PV-Msg02',sub,b''))]);assert reply==want
 assert call(4)==3 and not any(u.mem_read(symbols['read_key'],64))
 put('token',word('observed_token')+1);assert call(3)==3 and output()==reply
 assert handle(request)==1;sent()
 ctrl_sig=phone.sign(public(client)+b'phone-controller'+public(own));sub=encode([(1,b'phone-controller'),(10,ctrl_sig)])
 encrypted=ChaCha20Poly1305(key).encrypt(b'\0'*4+b'PV-Msg03',sub,b'');msg=encode([(6,b'\3'),(5,encrypted)])
 return dict(seed=seed,eph=eph,phone=phone,client=client,shared=shared,key=key,own=public(own),request=request,reply=reply,msg=msg,sub=sub,encrypted=encrypted)
def no_secrets():
 # All persistent keys, controller identity, scratch and transcript wiped.
 assert not any(u.mem_read(owner+36,size-36))
def error(state):
 assert output()==encode([(6,bytes([state])),(7,b'\2')]);assert call(4)==3;assert word('owner',4)==5
 assert not any(u.mem_read(owner+36,32*6+96));sent();assert word('owner')==0;no_secrets()
passed=[]
for i in range(8):
 flow=start(0xfffffff0 if i==7 else 1000);assert handle(flow['msg'])==0;reply=output();assert reply==b'\6\1\4';assert call(4)==3
 transcript=bytes(u.mem_read(call(8),word('owner',28)));assert transcript==flow['request']+flow['reply']+flow['msg']+reply
 sent();assert call(4)==0;assert bytes(u.mem_read(symbols['read_key'],32))==hkdf(flow['shared'],b'Control-Salt',b'Control-Write-Encryption-Key');assert bytes(u.mem_read(symbols['write_key'],32))==hkdf(flow['shared'],b'Control-Salt',b'Control-Read-Encryption-Key')
 assert handle(flow['msg'])==2;call(6);no_secrets()
passed.append('eight independent full handshakes, exact M2/M4/transcript/keys, wrap clock, commit boundary')
for wire,state in [(b'',0),(b'\6',0),(b'\6\2\1\0',0),(encode([(6,b'\1')]),2),(encode([(6,b'\1'),(3,b'x'*31)]),1),(encode([(6,b'\1'),(3,bytes(32))]),1),(encode([(6,b'\3')]),4),(encode([(6,b'\7')]),7),(b'x'*8193,0)]:
 setup();assert handle(wire)==0;error(state)
passed.append('malformed and out-of-order requests fail closed')
for fault in ['tag','signature','unknown','lookup','short_signature','empty_id','truncated_sub','no_data']:
 flow=start();encrypted=flow['encrypted']
 if fault=='tag':encrypted=encrypted[:-1]+bytes([encrypted[-1]^1])
 elif fault=='lookup':put('lookup_fail',1)
 elif fault=='no_data':assert handle(encode([(6,b'\3')]))==0;error(4);continue
 else:
  sub=decode(flow['sub'])
  if fault=='signature':sub[10]=bytes(64)
  elif fault=='short_signature':sub[10]=b'x'
  elif fault=='empty_id':sub[1]=b''
  elif fault=='unknown':sub[1]=b'not-paired'
  raw=b'\1' if fault=='truncated_sub' else encode(list(sub.items()));encrypted=ChaCha20Poly1305(flow['key']).encrypt(b'\0'*4+b'PV-Msg03',raw,b'')
 assert handle(encode([(6,b'\3'),(5,encrypted)]))==0;error(3 if fault=='tag' else 4)
passed.append('tamper, unknown controller, lookup failure and malformed authenticated fields rejected')
setup();put('random_fail',1);assert handle(m1(x25519.X25519PrivateKey.generate()))==0;error(1);assert word('random_calls')==1
passed.append('partial entropy callback failure leaves no secrets')
flow=start();old_epoch=word('epoch');put('epoch',40);assert handle(flow['msg'])==3 and call(4)==3;put('epoch',old_epoch);assert handle(flow['msg'])==0;output();sent();assert call(4)==0
passed.append('stale epoch cannot complete or read current keys')
for stage in ['idle','m3','m4']:
 if stage=='idle':setup()
 else:
  flow=start()
  if stage=='m4':assert handle(flow['msg'])==0
 put('now',11000);assert call(5)==5;assert word('owner')==0;no_secrets()
passed.append('idle, M3 and unsent M4 expire and erase keys')
flow=start();old_token=word('observed_token');new_eph=rng.randbytes(32);put('random_seed',new_eph);assert handle(m1(flow['client']))==0;reply=output();assert decode(reply)[3]==public(x25519.X25519PrivateKey.from_private_bytes(new_eph));assert word('observed_token')>old_token
sent();assert handle(flow['msg'])==0;error(3)
passed.append('restart changes ephemeral exchange and rejects old M3')
setup();put('owner',struct.pack('<9I',0,0,0,0,0xffffffff,0,0,0,0));assert call(0)==6;no_secrets()
passed.append('completion token exhaustion never wraps')
report=dict(passed=True,compiledARM=True,groups=len(passed),checks=passed,contextBytes=size,independentPhoneHandshakes=8,sourceSHA256=pins,armSHA256=sha(OUT/'harness.elf'),realCredentialsUsed=False,pairVerifyProtocolImplemented=True,protocolOutputCommitRequired=True,RTSPIntegrated=False,persistentPairingsImplemented=False,entropyBackendImplemented=False,nativePairingTested=False,physicalPhoneTested=False,scope='Production pair-verify state and cryptography on ARM versus independent Python phone. Deterministic keys and synchronous entropy/pair lookup fixtures. Exact handshake/key/transcript bytes, auth refusal, reply commit, stale epochs, expiry, restart and erasure; no actual pairing enrollment, RTSP cipher upgrade or native USB pairing.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
