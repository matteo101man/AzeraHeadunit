"""Production TCP owner and real pairing/cipher/RTSP, with explicit network fixture."""
from pathlib import Path
import contextlib,hashlib,importlib.util,io,json,random,struct,subprocess
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/control-channel-ip6-tests';OUT.mkdir(parents=True,exist_ok=True)
spec=importlib.util.spec_from_file_location('channel_core',HERE/'tests/validate_control_channel.py');base=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(base)
pins=dict(base.pins);sources=[p for p in base.sources if p.name!='control-channel-arm.c']+[HERE/'control-channel-ip6.c',HERE/'tests/control-channel-ip6-arm.c']
for p in [HERE/'control-channel-ip6.c',HERE/'control-channel-ip6.h',HERE/'ip6.h',HERE/'tests/control-channel-ip6-arm.c',Path(__file__),HERE/'build/control-channel-tests/validation.json']:pins[str(p.relative_to(ROOT))]=base.sha(p)
objects=[]
for p in sources:
 obj=OUT/(p.stem+'.o');base.run([base.zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-I',HERE,'-c',p,'-o',obj]);objects.append(obj)
(OUT/'layout.ld').write_text((base.OUT/'layout.ld').read_text());base.run([base.zig,'build-exe',*objects,base.srp_archive,base.archive,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')])
u=base.Uc(base.UC_ARCH_ARM,base.UC_MODE_ARM);u.mem_map(0x10000,0x500000);u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=base.ELFFile(f);symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
def put(name,p):
 if isinstance(p,int):p=struct.pack('<I',p&0xffffffff)
 if p:u.mem_write(symbols[name],p)
def word(name):return struct.unpack('<I',u.mem_read(symbols[name],4))[0]
def call(op):
 u.reg_write(base.UC_ARM_REG_R0,op);u.reg_write(base.UC_ARM_REG_SP,0x7ff000);u.reg_write(base.UC_ARM_REG_LR,0x500000);u.emu_start(symbols['Run'],0x500000,count=100000000);assert u.reg_read(base.UC_ARM_REG_PC)==0x500000,op;return u.reg_read(base.UC_ARM_REG_R0)
def meta():call(20);return list(struct.unpack('<16I',u.mem_read(symbols['meta'],64)))
def captured():return bytes(u.mem_read(symbols['output'],word('out_bytes')))
def push(p):n=word('in_bytes');assert n+len(p)<=32768;u.mem_write(symbols['input']+n,p);put('in_bytes',n+len(p))
def pump_until(predicate,maximum=5000):
 for _ in range(maximum):
  if predicate():return
  r=call(1);assert r in [0,1,7],(r,meta())
 raise AssertionError(('No fixture progress',meta()))
def setup():
 call(2);call(5)
 for name,value in [('epoch',71),('now',1000),('lease',1),('in_at',0),('in_bytes',0),('out_bytes',0),('read_limit',1024),('write_limit',1024),('write_budget',32768),('read_error',0),('write_error',0),('close_wait',0),('aborts',0),('closes',0),('missing_info',0)]:put(name,value)
 assert call(0)==0
 phone=base.ed25519.Ed25519PrivateKey.from_private_bytes(rng.randbytes(32));client=base.x25519.X25519PrivateKey.from_private_bytes(rng.randbytes(32));put('controller_key',base.public(phone));return phone,client
rng=random.Random(0x6c4a);cases=[];before_comparisons=base.wire_comparisons;context_bytes=call(8)
def begin_pair():
 phone,client=setup();m1=base.req('POST','/pair-verify',2,base.tlv([(6,b'\1'),(3,base.public(client))]));push(m1);pump_until(lambda:meta()[8]==1);reply=captured();body=reply.split(b'\r\n\r\n',1)[1];assert reply==base.expected(m1,200,body,'application/pairing+tlv8');fields=base.untlv(body);shared=client.exchange(base.x25519.X25519PublicKey.from_public_bytes(fields[3]));hkdf=lambda salt,info:base.HKDF(base.hashes.SHA512(),32,salt,info).derive(shared);key=hkdf(b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info');sub=base.untlv(base.ChaCha20Poly1305(key).decrypt(b'\0'*4+b'PV-Msg02',fields[5],b''));assert sub[1]==b'AZERA-CIPHER';base.ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(1,33))).public_key().verify(sub[10],fields[3]+sub[1]+base.public(client))
 sig=phone.sign(base.public(client)+b'phone'+fields[3]);m3=base.req('POST','/pair-verify',3,base.tlv([(6,b'\3'),(5,base.ChaCha20Poly1305(key).encrypt(b'\0'*4+b'PV-Msg03',base.tlv([(1,b'phone'),(10,sig)]),b''))]));return reply,m3,hkdf(b'Control-Salt',b'Control-Write-Encryption-Key'),hkdf(b'Control-Salt',b'Control-Read-Encryption-Key')
def handshake():
 m2,m3,read,write=begin_pair();push(m3);pump_until(lambda:meta()[8]==2);assert captured()==m2+base.expected(m3,200,b'\6\1\4','application/pairing+tlv8');assert meta()[3]==1 and meta()[9]==1;return read,write
setup();put('read_limit',1);put('write_limit',1);p=base.req('OPTIONS','*',1);push(p);pump_until(lambda:meta()[8]==1);assert captured()==base.expected(p,200) and meta()[5:9]==[len(captured()),len(p),1,1]
cases.append('one-byte TCP reads and writes preserve complete unpaired RTSP replies and wire counters')
m2,m3,read,write=begin_pair();p=base.req('GET','/info',4);wire=base.record(read,p,0);push(m3+wire);put('write_limit',0)
for _ in range(12):assert call(1) in [0,1]
assert captured()==m2 and meta()[3]==0 and meta()[4]>0
m4=base.expected(m3,200,b'\6\1\4','application/pairing+tlv8');put('write_limit',64);put('write_budget',len(m4)-1);pump_until(lambda:word('write_budget')==0);assert captured()==m2+m4[:-1] and meta()[3]==0
put('write_budget',32768);pump_until(lambda:meta()[8]==3);assert captured()==m2+m4+base.record(write,base.expected(p,200,base.info_body,'application/x-apple-binary-plist'),0);assert meta()[3:4]==[1] and meta()[7:10]==[3,3,1]
cases.append('prefetched M3 plus ciphertext survives raw TCP buffering; final plaintext byte alone enables encryption')
first=base.req('OPTIONS','*',5);second=base.req('SETUP','rtsp://headunit/session',6,b'bplist00');offset=word('out_bytes');push(base.record(read,first+second,1));pump_until(lambda:meta()[8]==5);assert captured()[offset:]==base.record(write,base.expected(first,200),1)+base.record(write,base.expected(second,500),2)
cases.append('two encrypted RTSP requests in one TCP record produce ordered authenticated replies without plaintext fallback')
read,write=handshake();offset=word('out_bytes');p=base.req('OPTIONS','*',9);push(base.record(read,p,0));call(4);pump_until(lambda:not meta()[0]);assert captured()[offset:]==base.record(write,base.expected(p,200),0);assert meta()[1]==7 and meta()[7:10]==[3,3,1] and meta()[11:13]==[0,1] and call(9)==1
cases.append('half-closed TCP drains encrypted input/output then re-arms listener and erases protocol state')
for encrypted in [False,True]:
 if encrypted:handshake();push(b'\1')
 else:setup();push(b'OPTIONS * RTSP/1.0\r\n')
 call(4)
 for _ in range(12):
  if not meta()[0]:break
  call(1)
 assert meta()[1]==2 and meta()[11]==1 and call(9)==1
cases.append('truncated plaintext or encrypted input at TCP EOF aborts and erases ownership')
begin_pair();call(3);assert call(1)==3 and meta()[11]==0 and call(9)==1;call(5);put('epoch',72);assert call(0)==0 and meta()[15]==72
cases.append('stale network generation never aborts a replacement slot; stopped owner can rebind')
for fault in ['read_error','write_error']:
 setup();put(fault,1)
 if fault=='write_error':push(base.req('OPTIONS','*',1))
 for _ in range(8):
  if not meta()[0]:break
  call(1)
 assert meta()[1]==8 and meta()[11]==1 and call(9)==1
cases.append('TCP read/write errors retire the owned slot and all protocol secrets')
m2,m3,read,write=begin_pair();push(m3);put('write_limit',0)
for _ in range(12):call(1)
put('now',11000);assert call(1)==5 and call(9)==1 and meta()[11]==1
cases.append('M4 send backpressure expires without ever enabling an encrypted session')
setup();put('close_wait',1);call(4);assert call(1)==1 and meta()[0];put('now',11000);assert call(1)==5 and meta()[11]==1 and call(9)==1
cases.append('bounded close retries retain ownership until timeout and final abort')
handshake();call(2);n=meta()[11];assert n==1 and call(9)==1;call(2);assert meta()[11]==n
cases.append('explicit stop is idempotent and clears callbacks, identity, cipher and raw TCP buffers')
setup();assert call(0)==2;call(2);call(5);put('missing_info',1);assert call(0)==2 and not meta()[0] and meta()[2]==0
cases.append('invalid config or double bind cannot acquire or replace an active connection')
report=dict(passed=True,compiledARM=True,groups=len(cases),coreGroups=14,checks=cases,contextBytes=context_bytes,referenceResponseComparisons=base.wire_comparisons-before_comparisons,sourceSHA256=pins,armSHA256=base.sha(OUT/'harness.elf'),acceptedTCPAdapterImplemented=True,realPairVerifyAndCipher=True,fullPlaintextM4BoundaryVerified=True,nativeUSBEncryptedControlTested=False,physicalPhoneTested=False,scope='Production TCP lease owner plus actual RTSP/pair/cipher against independent Python and unchanged Rust wire bytes. TCP APIs are explicit fixtures: partial IO, prefetched M4 boundary, encrypted pipeline, half-close, stale generation, errors, close/output timeouts and retirement. No native USB or real phone proof here.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
