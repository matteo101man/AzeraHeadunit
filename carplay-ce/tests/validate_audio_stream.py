"""Production ARM duplex packets versus Python AEAD and unchanged Rust packet code."""
from pathlib import Path
import hashlib,json,random,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/audio-stream-tests';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
crypto_path=HERE/'build/crypto/build.json';crypto=json.loads(crypto_path.read_text());assert crypto['passed'];archive=Path(crypto['archive']);assert sha(archive)==crypto['archiveSHA256'];pins=dict(crypto['sourceSHA256'])
reference_path=HERE/'build/audio-oracle/build.json';reference=json.loads(reference_path.read_text());assert reference['passed'] and reference['upstreamPacketCodeUnmodified'];pins.update(reference['sourceSHA256']);oracle_exe=reference_path.parent/'target/release/audio-oracle.exe';assert sha(oracle_exe)==reference['executableSHA256']
sources=[HERE/'audio-stream.c',HERE/'tests/audio-stream-arm.c']
for p in [*sources,HERE/'audio-stream.h',Path(__file__),crypto_path,archive,reference_path,oracle_exe]:pins[str(p.relative_to(ROOT))]=sha(p)
for n,h in pins.items():assert sha(ROOT/n)==h,n
def checked(cmd):
 r=subprocess.run([str(x) for x in cmd],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace');return r
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe';objects=[]
for p in sources:
 obj=OUT/(p.stem+'.o');checked([zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-I',HERE,'-c',p,'-o',obj]);objects.append(obj)
(OUT/'layout.ld').write_text('ENTRY(Run)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
checked([zig,'build-exe',*objects,archive,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')])
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x300000);u.mem_map(0x4000000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=ELFFile(f);sym={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
def put(n,p):u.mem_write(sym[n],struct.pack('<I',p&0xffffffff) if isinstance(p,int) else bytes(p))
def raw(n,size):return bytes(u.mem_read(sym[n],size))
def word(n):return struct.unpack('<I',raw(n,4))[0]
def call(op):
 u.reg_write(UC_ARM_REG_R0,op);u.reg_write(UC_ARM_REG_SP,0x40ff000);u.reg_write(UC_ARM_REG_LR,0x300000);u.emu_start(sym['Run'],0x300000,count=10000000);assert u.reg_read(UC_ARM_REG_PC)==0x300000,op;return u.reg_read(UC_ARM_REG_R0)
def meta():call(9);return list(struct.unpack('<24I',raw('meta',96)))
def oracle(lines):
 r=subprocess.run([str(oracle_exe)],input=('\n'.join(lines)+'\n').encode(),capture_output=True,timeout=20);assert not r.returncode,r.stderr.decode(errors='replace');return r.stdout.decode().splitlines()
shared=bytes(range(32));identifier=b'18446744073709551615'
def key(label):return HKDF(hashes.SHA512(),32,b'DataStream-Salt'+identifier,label).derive(shared)
read_key=key(b'DataStream-Output-Encryption-Key');write_key=key(b'DataStream-Input-Encryption-Key');keys=read_key+write_key
def begin(clock=1000,capacity=8192,direction_keys=keys):
 call(6);put('epoch',71);put('now',clock);put('capacity',capacity);put('keys',direction_keys);put('token',0);assert call(0)==0
def packet(p,nonce=0,sample=100,sequence=7,ssrc=0x12345678,marker=False,k=read_key):
 h=struct.pack('>BBHII',0x80,96|int(marker)*128,sequence,sample,ssrc);return h+ChaCha20Poly1305(k).encrypt(bytes(4)+struct.pack('<Q',nonce),p,h[4:])+struct.pack('<Q',nonce)
def receive(p):put('input',p);put('input_bytes',len(p));return call(1)
def view():
 assert call(2)==0;return bytes(u.mem_read(word('view'),word('view_bytes'))),word('view_token')
def consume(t):put('token',t);return call(3)
cases=[];rng=random.Random(81042);context=call(8)
put('shared',shared);put('identifier',identifier);put('id_bytes',len(identifier));assert call(7)==0 and raw('keys',64)==keys and read_key!=write_key
for bad in [b'\0',b'\xff',b'a\0b']:
 put('identifier',bad);put('id_bytes',len(bad));assert call(7)==2 and raw('keys',64)==bytes(64)
put('keys',keys);assert call(21)==2 and raw('keys',64)==keys
cases.append('paired stream ID derives distinct downlink/uplink HKDF keys; malformed IDs and overlapping derivation outputs cannot corrupt input')
checks=[];expected=[]
for i,n in enumerate([0,1,16,640,1408,1764,3840,8192]):
 begin();p=rng.randbytes(n);wire=packet(p,i,0xfffffffe-i,0xfffe-i,marker=bool(i&1));assert receive(wire)==0;actual,t=view();assert actual==p and meta()[3:6]==[0xfffffffe-i,0x12345678,0xfffe-i];assert consume(t+1)==3 and view()==(p,t);assert consume(t)==0 and raw('plain',8192)==bytes(8192)
 checks.append(f'open {read_key.hex()} {wire.hex()}');expected.append(f'{0xfffffffe-i} '+(wire[:12]+p).hex())
assert oracle(checks)==expected
cases.append('eight authenticated payload sizes through 8KiB match Python encryption and unchanged Rust decryption, including empty frames and RTP marker')
begin();checks=[];expected=[];all_wires=[]
for i,n in enumerate([2,640,1408,1764,3840,8192]*3):
 p=rng.randbytes(n);samples=320+i;put('payload',p);put('payload_bytes',n);put('samples',samples);m=meta();assert call(5)==0;wire=raw('output',word('output_bytes'));assert len(wire)==n+36
 expected_wire=packet(p,m[13]|m[14]<<32,m[16],m[15],0,k=write_key);assert wire==expected_wire;assert ChaCha20Poly1305(write_key).decrypt(bytes(4)+wire[-8:],wire[12:-8],wire[4:12])==p
 checks.append(f'seal {write_key.hex()} {m[15]} {m[16]} {m[13]|m[14]<<32} {samples} {p.hex()}');expected.append(wire.hex()+f' {(m[15]+1)&65535} {(m[16]+samples)&0xffffffff} {(m[13]|m[14]<<32)+1}');all_wires.append(hashlib.sha256(wire).hexdigest())
assert oracle(checks)==expected
put('low',65535);put('high',0xfffffff0);call(19);put('payload_bytes',2);put('samples',320);assert call(5)==0 and meta()[15:17]==[0,304]
cases.append('18 microphone/uplink payloads are byte-identical to unchanged Rust sealing and independent Python AEAD; sequence/sample counters wrap at RTP widths')
begin()
for counter,want in [(100,0),(102,0),(101,0),(101,8),(165,0),(103,0),(102,8),(100,8),(166,0),(104,0)]:
 assert receive(packet(b'pcm',counter))==want,(counter,want)
 if want==0:assert consume(view()[1])==0
before=meta();forged=bytearray(packet(b'future',10000));forged[-9]^=1;assert receive(forged)==4 and meta()==before
assert receive(packet(b'fresh',167))==0
cases.append('authenticated 64-packet replay window accepts bounded reordering and loss; duplicate/expired packets and forged future nonces never advance state')
for index in [4,8,12,-9,-1]:
 begin();wire=bytearray(packet(b'hello'));wire[index]^=1;assert receive(wire)==4 and not meta()[8] and raw('plain',8192)==bytes(8192) and call(2)==1
begin();wire=bytearray(packet(b'advisory sequence'));wire[2]^=1;assert receive(wire)==0 and view()[0]==b'advisory sequence'
for first in [0,0x81,0x90,0xa0,0xc0]:
 begin();wire=bytearray(packet(b'a'));wire[0]=first;assert receive(wire)==2
begin();wire=bytearray(packet(b'a'));wire[1]=97;assert receive(wire)==2
cases.append('timestamp/SSRC/ciphertext/tag/nonce tampering fails authentication; unauthenticated sequence is advisory; unsupported RTP headers/types are rejected structurally')
begin(clock=0xffffff80);assert receive(packet(b'held',0))==0;p,t=view();snapshot=meta();assert receive(packet(b'next',1))==1 and meta()==snapshot
assert call(17)==2 and view()==(p,t);put('now',0x79);assert view()==(p,t);put('now',0x7a);assert call(2)==5 and not meta()[1] and raw('plain',8192)==bytes(8192)
assert receive(packet(b'held',0))==8 and receive(packet(b'next',1))==0 and view()[0]==b'next'
cases.append('pending output applies backpressure; 250ms expiry works across clock rollover, wipes PCM and preserves replay history and live stream keys')
begin();assert receive(packet(b'epoch'))==0;p,t=view();snapshot=raw('stream',context);put('epoch',72);assert call(1)==3 and call(2)==3 and consume(t)==3 and call(5)==3 and raw('stream',context)==snapshot;put('epoch',71);assert view()==(p,t);call(6);assert call(12)==1 and call(2)==3
old=meta()[7];new_keys=HKDF(hashes.SHA512(),64,b'new-session',b'test-only-distinct-directions').derive(shared);begin(direction_keys=new_keys);assert receive(packet(b'previous-key'))==4;assert receive(packet(b'new-key-lifetime',k=new_keys[:32]))==0 and view()[1]>old
cases.append('epoch mismatch cannot mutate a live owner; stop erases keys and full plaintext buffer while retaining monotonically increasing output tokens')
begin();put('payload',b'abcd');put('payload_bytes',4);assert call(16)==2 and call(18)==2
put('input_bytes',8229);assert call(1)==2
for n in [0,1,35]:put('input_bytes',n);assert call(1)==2
put('low',0xffffffff);put('high',0xffffffff);call(10);put('output',bytes([0xa5])*8228);assert call(5)==6 and word('output_bytes')==0 and raw('output',8228)==bytes(8228) and meta()[13:15]==[0xffffffff]*2
put('token',0xffffffff);call(11);assert receive(packet(b'exhausted'))==6;call(6);assert call(0)==6
put('token',0);call(11)
cases.append('buffer aliases, invalid lengths and exhausted tokens/nonces reject without wrapping or leaking a previous packet')
pcm_samples=[-32768,-16384,-1,0,1,16384,32767]*80;pcm=struct.pack('<'+'h'*len(pcm_samples),*pcm_samples);wire=struct.pack('>'+'h'*len(pcm_samples),*pcm_samples)
put('payload',pcm);put('payload_bytes',len(pcm));assert call(13)==0 and raw('pcm',len(pcm))==wire;assert call(14)==0 and raw('payload',len(pcm))==wire;assert call(14)==0 and raw('payload',len(pcm))==pcm
assert oracle([f'pcm {write_key.hex()} {pcm.hex()}'])==[wire.hex()]
before=raw('payload',len(pcm));assert call(15)==2 and raw('payload',len(pcm))==before;put('payload_bytes',3);assert call(14)==2 and raw('payload',len(pcm))==before
cases.append('560 signed PCM16 samples convert both directions and in-place exactly like Rust; interleaving is preserved, odd bytes/partial overlap reject unchanged')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,contextBytes=context,maxPayload=8192,plaintextFreshnessMS=250,replayWindowPackets=64,pairedDirectionKeys=True,independentRustPackets=True,referenceBuildSHA256=sha(reference_path),ARM_SHA256=sha(OUT/'harness.elf'),producerSHA256=sha(Path(__file__)),sourceSHA256=pins,uplinkPacketSHA256=all_wires,nativeCETested=False,physicalPhoneTested=False,audioSessionNegotiationImplemented=False,audioDevicePlaybackImplemented=False,microphoneDeviceCaptureImplemented=False,scope='Production ARM duplex RTP cryptography, replay window, buffer lifecycle and PCM endian conversion. Independent Python and unchanged Rust packet code. No sockets, SETUP negotiation, jitter scheduling, compressed decoder or CE audio device in this proof.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','uplinkPacketSHA256']},indent=2))
