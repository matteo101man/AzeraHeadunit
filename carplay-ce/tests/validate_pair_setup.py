"""Production M1..M6 plus durable store and subsequent pair verification on ARM."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys,time
from cryptography.hazmat.primitives.asymmetric import x25519,ed25519
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
from pair_setup_vectors import vectors,tlv,decode,public,hkdf,REFERENCE
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/pair-setup-tests';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();pins={};archives=[]
for folder in ['srp','crypto']:
 p=HERE/'build'/folder/'build.json';m=json.loads(p.read_text());assert m['passed'];pins.update(m['sourceSHA256']);pins[str(p.relative_to(ROOT))]=sha(p);a=Path(m['archive']);assert sha(a)==m['archiveSHA256'];pins[str(a.relative_to(ROOT))]=sha(a);archives.append(a)
ref=REFERENCE.parents[5];manifest=ROOT/'analysis/carplay-research/projection-reference/manifest.json';rm=json.loads(manifest.read_text());pins[str(manifest.relative_to(ROOT))]=sha(manifest)
for name in ['pair_setup.rs','srp.rs']:
 p=REFERENCE.parent/name;assert sha(p)==rm['files']['native/crates/livi-cp/src/'+name]['sha256'];pins[str(p.relative_to(ROOT))]=sha(p)
sources=[HERE/n for n in ['pair-setup.c','pair-store.c','pair-verify.c','tlv8.c','tests/pair-setup-arm.c']]
for p in [*sources,*[HERE/n for n in ['pair-setup.h','pair-store.h','pair-verify.h','tlv8.h']],HERE/'tests/pair_setup_vectors.py',Path(__file__)]:pins[str(p.relative_to(ROOT))]=sha(p)
for name,digest in pins.items():assert sha(ROOT/name)==digest,name
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe';objects=[]
def run(args):
 r=subprocess.run(list(map(str,args)),capture_output=True);assert r.returncode==0,r.stderr.decode(errors='replace')
for p in sources:
 obj=OUT/(p.stem+'.o');run([zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-I',HERE,'-c',p,'-o',obj]);objects.append(obj)
(OUT/'layout.ld').write_text('ENTRY(Run)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
run([zig,'build-exe',*objects,*archives,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')])
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x500000);u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=ELFFile(f);sym={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
def put(name,p,offset=0):u.mem_write(sym[name]+offset,struct.pack('<I',p) if isinstance(p,int) else bytes(p))
def raw(name,n,offset=0):return bytes(u.mem_read(sym[name]+offset,n))
def word(name,offset=0):return struct.unpack('<I',raw(name,4,offset))[0]
def call(op):
 u.reg_write(UC_ARM_REG_R0,op);u.reg_write(UC_ARM_REG_SP,0x7ff000);u.reg_write(UC_ARM_REG_LR,0x500000);u.emu_start(sym['Run'],0x500000,count=2000000000);assert u.reg_read(UC_ARM_REG_PC)==0x500000,op;return u.reg_read(UC_ARM_REG_R0)
size=call(7);v=vectors();cases=[];started=time.monotonic()
def handle(p):put('request',p);put('request_bytes',len(p));return call(1)
def output():assert call(2)==0;return bytes(u.mem_read(word('observed'),word('observed_bytes')))
def sent():put('token',word('observed_token'));assert call(3)==0
def setup():
 call(6);call(25);put('lengths',b'\xff'*8);put('disk',b'\0'*2560);put('entropy',v['entropy']);put('epoch',71);put('now',1000)
 for n in ['random_fail','save_fail','write_fail','random_calls','save_calls','write_calls']:put(n,0)
 assert call(10)==0 and call(12)==2 and call(0)==0
setup();initial_disk=raw('disk',2560);initial_lengths=raw('lengths',8);initial_store=raw('store',3776);initial_owner=raw('owner',size)
assert handle(v['M1'])==0 and output()==v['M2'] and word('random_calls')==1 and call(12)==2
m2_pending=raw('owner',size);old=word('observed_token');assert handle(v['M3'])==1 and output()==v['M2'];put('token',old+1);assert call(3)==3 and raw('owner',size)==m2_pending;sent();m3_ready=raw('owner',size)
assert handle(v['M3'])==0 and output()==v['M4'] and call(12)==2;assert handle(v['M5'])==1;sent();m5_ready=raw('owner',size)
assert handle(v['M5'])==0 and output()==v['M6'] and word('save_calls')==1 and call(12)==0 and raw('lookup_key',32)==public(v['phone']) and call(14)==1
assert call(4)==3 and raw('key',64)==b'\0'*64;assert output()==v['M6'];m6_pending=raw('owner',size);sent();complete=raw('owner',size);assert call(4)==0 and raw('key',64)==v['key'] and call(8)==1;assert call(4)==3 and raw('key',64)==b'\0'*64
cases.append('independent M2/M4/encrypted signed M6 match; phone is persisted only after verified M5; session-key claim waits for complete M6 delivery and occurs once')
print('ARM enrollment and durable save passed in %.2fs'%(time.monotonic()-started),flush=True)
# Phone independently decrypts/authenticates the accessory long-term identity.
sub=decode(ChaCha20Poly1305(v['encrypt']).decrypt(b'\0'*4+b'PS-Msg06',decode(v['M6'])[5],b''));assert sub[1]==v['identifier']
ed25519.Ed25519PublicKey.from_public_bytes(sub[3]).verify(sub[10],hkdf(v['key'],b'Pair-Setup-Accessory-Sign-Salt',b'Pair-Setup-Accessory-Sign-Info')+sub[1]+sub[3])
assert call(11)==0 and call(12)==0;put('verify_entropy',bytes(range(71,103)));assert call(20)==0
client=x25519.X25519PrivateKey.from_private_bytes(bytes(range(101,133)));own=x25519.X25519PrivateKey.from_private_bytes(bytes(range(71,103)));shared=client.exchange(own.public_key());enc=hkdf(shared,b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info')
def pv_handle(p):put('request',p);put('request_bytes',len(p));return call(21)
def pv_output():assert call(22)==0;return bytes(u.mem_read(word('observed'),word('observed_bytes')))
def pv_sent():put('token',word('observed_token'));assert call(23)==0
assert pv_handle(tlv([(6,b'\1'),(3,public(client))]))==0;pv2=decode(pv_output());acc=decode(ChaCha20Poly1305(enc).decrypt(b'\0'*4+b'PV-Msg02',pv2[5],b''));assert acc[1]==v['identifier'];ed25519.Ed25519PublicKey.from_public_bytes(sub[3]).verify(acc[10],public(own)+v['identifier']+public(client));pv_sent()
signature=v['phone'].sign(public(client)+b'phone'+public(own));assert pv_handle(tlv([(6,b'\3'),(5,ChaCha20Poly1305(enc).encrypt(b'\0'*4+b'PV-Msg03',tlv([(1,b'phone'),(10,signature)]),b''))]))==0 and pv_output()==b'\6\1\4';pv_sent();assert call(24)==0 and raw('verify_keys',64)==hkdf(shared,b'Control-Salt',b'Control-Write-Encryption-Key')+hkdf(shared,b'Control-Salt',b'Control-Read-Encryption-Key');call(25)
cases.append('newly enrolled phone authenticates the accessory signature and completes independent pair verification after store reload')
put('owner',m6_pending);call(6);assert call(11)==0 and call(12)==0 and call(4)==3
cases.append('lost M6/owner stop cannot roll back an already persisted controller or leak a session key')
def restore(owner=m5_ready):
 call(6);put('owner',owner);put('store',initial_store);put('disk',initial_disk);put('lengths',initial_lengths);put('epoch',71);put('now',1000)
 for n in ['save_fail','write_fail','random_fail','save_calls']:put(n,0)
def error_reply(state,error=4):
 assert output()==tlv([(6,bytes([state])),(7,b'\2')]) and word('owner',8)==error and call(8)==1;sent();assert call(9)==1
def altered_m5(items=None,plain=None):
 if plain is None:plain=tlv(items)
 return tlv([(6,b'\5'),(5,ChaCha20Poly1305(v['encrypt']).encrypt(b'\0'*4+b'PS-Msg05',plain,b''))])
good=decode(ChaCha20Poly1305(v['encrypt']).decrypt(b'\0'*4+b'PS-Msg05',decode(v['M5'])[5],b''))
bad=bytearray(v['M5']);bad[-1]^=1
invalid=[bytes(bad),altered_m5(plain=b'\1\x10x')]
for tag,value in [(1,b''),(1,b'x'*97),(1,b'ph\0ne'),(3,b'x'*31),(10,b'x'*63),(10,b'x'*64)]:
 changed=dict(good);changed[tag]=value;invalid.append(altered_m5(list(changed.items())))
for p in invalid:restore();assert handle(p)==0;error_reply(6);assert word('save_calls')==0 and call(12)==2
cases.append('tampered M5, truncated inner TLV, bad ID/key/signature lengths and wrong signatures never reach persistence')
large=vectors(controller=b'X'*96);restore();assert handle(large['M5'])==0 and output()==large['M6'];stored=raw('disk',1280,1280)
assert struct.unpack_from('<I',stored,152)==(96,) and stored[156:252]==b'X'*96 and stored[252:284]==public(v['phone']) and stored[1216:]==hashlib.sha512(stored[:1216]).digest()
cases.append('maximum 96-byte controller ID is independently signed, accepted, and encoded without truncation in durable storage')
for mode in [0,1,2,3]:
 restore();put('save_fail',mode==0);put('write_fail',mode);assert handle(v['M5'])==0;error_reply(6,7);assert word('save_calls')==1
 result=call(11)
 if mode in [0,1]:assert result==0 and call(12)==2
 elif mode==2:assert result==4
 else:assert result==0 and call(12)==0
cases.append('save refusal and writes failing before/during/after complete persistence never emit success; reload resolves committed versus torn state')
restore();put('alternate_key',b'x'*32);assert call(13)==0;before=word('write_calls');assert handle(v['M5'])==0;error_reply(6,7);assert word('write_calls')==before and call(12)==0 and raw('lookup_key',32)==b'x'*32
cases.append('authenticated re-enrollment cannot silently replace an existing controller ID with a different public key')
restore(m3_ready);bad=decode(v['M3']);bad[4]=b'x'*64;assert handle(tlv(list(bad.items())))==0;error_reply(4);assert word('save_calls')==0
for p in [b'\6\1',tlv([(6,b'\3')]),tlv([(6,b'\5')]),tlv([(6,b'\1'),(0,b'\1')]),tlv([(6,b'\1'),(19,b'\x10')])]:
 restore(initial_owner);assert handle(p)==0;state=0 if p==b'\6\1' else (4 if decode(p)[6]==b'\3' else 6 if decode(p)[6]==b'\5' else 2);error_reply(state);assert word('save_calls')==0
cases.append('bad SRP proof, malformed or out-of-order phases, unsupported method and transient mode return bounded failure replies')
restore(initial_owner);put('random_fail',1);assert handle(v['M1'])==0;error_reply(2)
restore(m3_ready);assert handle(v['M1'])==0;error_reply(2)
cases.append('failed entropy and restarting an in-progress handshake cannot reuse a challenge or retain secrets')
restore(m5_ready);before=raw('owner',size);put('epoch',70);assert handle(v['M5'])==3 and call(2)==3 and call(4)==3 and raw('owner',size)==before
put('epoch',71);put('token',old);assert call(3)==3 and raw('owner',size)==before
cases.append('stale connection epochs and previous response tokens leave the current exchange unchanged')
restore(initial_owner);put('now',31000);assert call(5)==5 and call(8)==1
restore(complete);put('now',11000);assert call(4)==5 and raw('key',64)==b'\0'*64 and call(8)==1
restore();call(6);put('now',0xfffffff0);assert call(0)==0;put('now',29984);assert call(5)==5 and call(8)==1
cases.append('handshake/claim deadlines expire with erasure, including 32-bit clock wrap')
restore(initial_owner);call(6);assert call(9)==1;put('owner',0xffffffff,16);assert call(0)==6 and call(8)==1;assert call(0)==6
cases.append('token exhaustion never wraps across retirement or rebind')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,contextBytes=size,sourceSHA256=pins,armSHA256=sha(OUT/'harness.elf'),elapsedSeconds=round(time.monotonic()-started,3),independentSetupMessages=6,persistentEnrollmentIntegrated=True,pairVerifyAfterEnrollmentAndReload=True,standardPersistentOnly=True,transientModeImplemented=False,RTSPIntegrated=False,nativeROMTested=False,physicalPhoneTested=False,scope='Actual production M1..M6 enrollment, durable store and subsequent pair verification on ARM against an independent Python phone. Memory-backed disk/entropy fixtures plus failed saves, corruption, wire errors, deadlines, epoch/token ownership and erasure. No RTSP/USB or physical phone in this test.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
