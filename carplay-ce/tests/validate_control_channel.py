"""Production RTSP/pair/cipher stream upgrade versus independent phone and Rust wire oracle."""
from pathlib import Path
import hashlib,json,random,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/control-channel-tests';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import x25519,ed25519
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from info_native_vectors import PROFILE,tree
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
meta_path=HERE/'build/crypto/build.json';meta=json.loads(meta_path.read_text());assert meta['passed'];pins=dict(meta['sourceSHA256']);archive=Path(meta['archive']);assert sha(archive)==meta['archiveSHA256']
srp_meta_path=HERE/'build/srp/build.json';srp_meta=json.loads(srp_meta_path.read_text());assert srp_meta['passed'];pins.update(srp_meta['sourceSHA256']);srp_archive=Path(srp_meta['archive']);assert sha(srp_archive)==srp_meta['archiveSHA256'];pins[str(srp_meta_path.relative_to(ROOT))]=sha(srp_meta_path);pins[str(srp_archive.relative_to(ROOT))]=sha(srp_archive)
oracles={}
for name in ['rtsp','bplist']:
 path=HERE/'build'/f'{name}-tests/validation.json';j=json.loads(path.read_text());exe=path.parent/'oracle.exe';assert j['passed'] and sha(exe)==j['oracleSHA256'];oracles[name]=exe
 for p in [path,exe]:pins[str(p.relative_to(ROOT))]=sha(p)
manifest_path=ROOT/'analysis/carplay-research/projection-reference/manifest.json';manifest=json.loads(manifest_path.read_text());pins[str(manifest_path.relative_to(ROOT))]=sha(manifest_path)
for name in ['stack/control.rs','stack.rs','pair_verify.rs']:
 p=manifest_path.parent/'native/crates/livi-cp/src'/name;assert sha(p)==manifest['files']['native/crates/livi-cp/src/'+name]['sha256'];pins[str(p.relative_to(ROOT))]=sha(p)
sources=[HERE/n for n in ['control-channel.c','rtsp.c','receiver-info.c','bplist.c','pair-verify.c','pair-setup.c','tlv8.c','control-cipher.c','tests/control-channel-arm.c']]
for p in sources+[HERE/n for n in ['control-channel.h','rtsp.h','receiver-info.h','bplist.h','pair-verify.h','pair-setup.h','tlv8.h','control-cipher.h','tests/info_native_vectors.py']]+[Path(__file__),meta_path,archive]:pins[str(p.relative_to(ROOT))]=sha(p)
for name,digest in pins.items():assert sha(ROOT/name)==digest,name
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe';objects=[]
def run(cmd):
 r=subprocess.run([str(x) for x in cmd],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
for p in sources:
 obj=OUT/(p.stem+'.o');run([zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-I',HERE,'-c',p,'-o',obj]);objects.append(obj)
(OUT/'layout.ld').write_text('ENTRY(Run)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
run([zig,'build-exe',*objects,srp_archive,archive,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')])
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
def meta():call(20);return list(struct.unpack('<16I',u.mem_read(symbols['meta'],64)))
def load(p):put('input',p);put('input_bytes',len(p))
def feed(p):load(p);r=call(1);return r,word('consumed')
def view():
 assert call(2)==0;return bytes(u.mem_read(word('view'),word('view_bytes'))),word('view_token')
def advance(token,n):put('token',token);put('amount',n);return call(3)
def drain():
 wire=b'';token=meta()[11];assert token
 while meta()[0] and meta()[11]==token:
  p,t=view();assert t==token and view()==(p,t);n=min(len(p),rng.choice([1,17,4096]));wire+=p[:n];r=advance(t,n);assert r in [0,7],r
 return wire
def req(method,path,cseq,body=b''):
 head=f'{method} {path} RTSP/1.0\r\nCSeq: {cseq}\r\n'.encode()
 if body:head+=f'Content-Length: {len(body)}\r\n'.encode()
 return head+b'\r\n'+body
wire_comparisons=0
def expected(request,status,body=b'',ct=None):
 global wire_comparisons
 command=request.hex()+' '+str(status)+' '+(body.hex() if body else '-')
 if ct:command+=' '+b'Content-Type'.hex()+' '+ct.encode().hex()
 r=subprocess.run([str(oracles['rtsp'])],input=(command+'\n').encode(),capture_output=True);assert not r.returncode,r.stderr.decode();wire_comparisons+=1;return bytes.fromhex(r.stdout.decode().split()[-1])
r=subprocess.run([str(oracles['bplist'])],input=(tree(PROFILE).hex()+'\n').encode(),capture_output=True);assert not r.returncode;info_body=bytes.fromhex(r.stdout.decode().strip())
def tlv(items):return b''.join(bytes([k,len(v)])+v for k,v in items)
def untlv(p):
 d={};at=0
 while at<len(p):k,n=p[at:at+2];at+=2;d[k]=p[at:at+n];at+=n
 return d
def record(key,p,counter):head=struct.pack('<H',len(p));return head+ChaCha20Poly1305(key).encrypt(b'\0'*4+struct.pack('<Q',counter),p,head)
public=lambda k:k.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw)
rng=random.Random(0xc4a9);cases=[];context_bytes=call(7)
def setup(clock=1000,missing_identity=False,missing_random=False):
 call(6);put('epoch',71);put('now',clock);put('no_identity',int(missing_identity));put('no_random',int(missing_random));put('random_fail',0);put('lookup_fail',0);assert call(0)==0
 phone=ed25519.Ed25519PrivateKey.from_private_bytes(rng.randbytes(32));client=x25519.X25519PrivateKey.from_private_bytes(rng.randbytes(32));put('controller_key',public(phone));return phone,client
def begin_pair(clock=1000):
 phone,client=setup(clock);m1=req('POST','/pair-verify',2,tlv([(6,b'\1'),(3,public(client))]));assert feed(m1)==(0,len(m1));m2=drain();body=m2.split(b'\r\n\r\n',1)[1];fields=untlv(body);assert m2==expected(m1,200,body,'application/pairing+tlv8')
 shared=client.exchange(x25519.X25519PublicKey.from_public_bytes(fields[3]));hkdf=lambda salt,info:HKDF(hashes.SHA512(),32,salt,info).derive(shared);key=hkdf(b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info');sub=untlv(ChaCha20Poly1305(key).decrypt(b'\0'*4+b'PV-Msg02',fields[5],b''));assert sub[1]==b'AZERA-CIPHER';ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(1,33))).public_key().verify(sub[10],fields[3]+sub[1]+public(client))
 sig=phone.sign(public(client)+b'phone'+fields[3]);m3=req('POST','/pair-verify',3,tlv([(6,b'\3'),(5,ChaCha20Poly1305(key).encrypt(b'\0'*4+b'PV-Msg03',tlv([(1,b'phone'),(10,sig)]),b''))]))
 return m3,hkdf(b'Control-Salt',b'Control-Write-Encryption-Key'),hkdf(b'Control-Salt',b'Control-Read-Encryption-Key')
def handshake(clock=1000):
 m3,read,write=begin_pair(clock);assert feed(m3)==(0,len(m3));assert meta()[3]==0;assert drain()==expected(m3,200,b'\6\1\4','application/pairing+tlv8');assert meta()[3:4]==[1] and meta()[6:9]==[1,6,1];return read,write
setup();a=req('OPTIONS','*',1);b=req('SETUP','rtsp://headunit/session',2,b'bplist00');assert feed(a+b)==(0,len(a));assert feed(b)==(1,0);wire,t=view();assert advance(t+1,1)==3 and advance(t,len(wire)+1)==2;assert drain()==expected(a,200);assert feed(b)==(0,len(b));assert drain()==expected(b,470)
cases.append('unpaired OPTIONS/denied SETUP, exact Rust replies, prefix consumption and output lease backpressure')
for missing_identity,missing_random in [(True,False),(False,True)]:
 setup(missing_identity=missing_identity,missing_random=missing_random);p=req('POST','/pair-verify',1,b'\6\1\1');assert feed(p)==(0,len(p));assert drain()==expected(p,500);assert not meta()[3]
cases.append('missing pairing identity/entropy backend never offers success or encryption')
for _ in range(4):
 m3,read,write=begin_pair();request=req('GET','/info',4);ciphertext=record(read,request,0);assert feed(m3+ciphertext)==(0,len(m3));assert feed(ciphertext)==(1,0);plain,t=view();assert plain==expected(m3,200,b'\6\1\4','application/pairing+tlv8')
 assert advance(t,len(plain)-1)==0 and meta()[3]==0 and meta()[7]==3;assert feed(ciphertext)==(1,0);assert view()[0]==plain[-1:];assert advance(t,1)==0 and meta()[3]==1
 assert feed(ciphertext)==(0,len(ciphertext));assert drain()==record(write,expected(request,200,info_body,'application/x-apple-binary-plist'),0)
cases.append('four real handshakes preserve pipelined raw ciphertext until the entire plaintext M4 RTSP reply is queued')
read,write=handshake();first=req('OPTIONS','*',5);second=req('SETUP','rtsp://headunit/session',6,b'bplist00');wire=record(read,first+second,0);assert feed(wire)==(0,len(wire));assert meta()[12] and meta()[13]>0;assert call(4)==1
assert drain()==record(write,expected(first,200),0);assert drain()==record(write,expected(second,500),1);assert meta()[0]==0 and call(8)==1
cases.append('two RTSP requests in one authenticated record retain plaintext, drain replies and close after EOF; media remains unavailable')
read,write=handshake();p=req('GET','/info',7);wire=record(read,p,0)
for i,b in enumerate(wire):assert feed(bytes([b]))==(0 if i+1==len(wire) else 1,1)
assert drain()==record(write,expected(p,200,info_body,'application/x-apple-binary-plist'),0)
cases.append('one-byte encrypted input produces an independently checked encrypted info response')
read,write=handshake();p=req('OPTIONS','*',42);assert feed(record(read,p,0))[0]==0;large=bytes((i*19+7)&255 for i in range(65536));load(large);assert call(30)==0;expected_plain=expected(p,200,large);want=b''.join(record(write,expected_plain[i:i+16384],i//16384) for i in range(0,len(expected_plain),16384));assert drain()==want
cases.append('synthetic maximum-size backend reply uses five exact retained cipher records under partial output acknowledgements')
read,write=handshake();empty=b''.join(record(read,b'',i) for i in range(5));assert feed(empty)==(1,72);assert feed(empty[72:])==(1,18);assert not meta()[4]-2 and not meta()[10]
cases.append('empty authenticated records are valid and processing is bounded to four records per feed')
read,write=handshake();wire=bytearray(record(read,req('OPTIONS','*',10),0));wire[-1]^=1;assert feed(bytes(wire))[0]==4 and call(8)==1
cases.append('tampered encrypted request retires and erases identity, callbacks, transcript and both key owners')
for partial in [b'POST /',b'OPTIONS * RTSP/1.0\r\nContent-Length: 2\r\n\r\nx']:
 setup();assert feed(partial)[0]==1;assert call(4)==2 and call(8)==1
read,write=handshake();assert feed(b'\1')[0]==1;assert call(4)==2 and call(8)==1
cases.append('truncated plaintext and encrypted streams fail at EOF without retaining secrets')
m3,read,write=begin_pair(0xfffffff0);assert feed(m3)[0]==0;p,t=view();assert advance(t,len(p)-1)==0;put('now',0xfffffff0+10000);assert call(5)==5 and call(8)==1
setup();assert feed(b'O')[0]==1;put('now',9001);assert call(5)==5 and call(8)==1
cases.append('unsent M4 and partial plaintext waits expire with complete erasure, including clock wrap')
setup();p=req('OPTIONS','*',1);assert feed(p)[0]==0;before=bytes(u.mem_read(symbols['channel'],context_bytes));put('epoch',70);assert feed(p)==(3,0) and call(2)==3;assert bytes(u.mem_read(symbols['channel'],context_bytes))==before;put('epoch',71);old=meta()[11];drain();call(6);assert call(0)==0;assert feed(p)[0]==0;assert meta()[11]>old;assert advance(old,1)==3
cases.append('stale connection epochs and old response tokens cannot affect replacement output')
for endpoint,status in [('/auth-setup',500),('/pair-setup',500),('/info',400)]:
 setup();p=req('POST',endpoint,1,b'x');assert feed(p)[0]==0;assert drain()==expected(p,status)
cases.append('unimplemented authentication/enrollment and unsupported info query bodies return explicit errors')
m3,read,write=begin_pair();put('lookup_fail',1);assert feed(m3)[0]==0;assert drain()==expected(m3,200,b'\6\1\4\7\1\2','application/pairing+tlv8');assert not meta()[0] and call(8)==1
cases.append('rejected controller verification flushes its TLV error reply then closes and erases the channel')
setup();assert call(31)==0;p=req('OPTIONS','*',1);assert feed(p)[0]==6 and call(8)==1;assert call(0)==6
cases.append('response token exhaustion never wraps across stop/rebind')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,contextBytes=context_bytes,referenceResponseComparisons=wire_comparisons,sourceSHA256=pins,armSHA256=sha(OUT/'harness.elf'),independentPairVerifyAndEncryptedRTSP=True,fullPlaintextM4BoundaryVerified=True,syntheticLargeReplyFixture=True,TCPAdapterIntegrated=False,nativeUSBEncryptedControlTested=False,persistentPairingsImplemented=False,physicalPhoneTested=False,scope='Actual production stream policy/pair/cipher/RTSP/info on ARM against independent Python crypto and unchanged Rust RTSP/bplist encoders. Partial M4, raw suffix, encrypted pipelines, EOF, bounds, auth refusal and erasure. Deterministic identity/entropy/lookup fixtures, synthetic large backend reply; no socket/USB adapter or physical phone.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
