"""Owned ARM screen receiver versus independent HKDF/ChaCha phone bytes."""
from pathlib import Path
import hashlib,json,random,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/screen-offer-tests';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
crypto_path=HERE/'build/crypto/build.json';crypto=json.loads(crypto_path.read_text());assert crypto['passed'];archive=Path(crypto['archive']);assert sha(archive)==crypto['archiveSHA256'];pins=dict(crypto['sourceSHA256'])
sources=[HERE/'bplist-view.c',HERE/'screen-offer.c',HERE/'screen-stream.c',HERE/'tests/screen-offer-arm.c']
for p in [*sources,HERE/'screen-stream.h',HERE/'bplist-view.h',HERE/'bplist.h',HERE/'screen-offer.h',HERE/'control-channel.h',HERE/'rtsp.h',HERE/'receiver-info.h',HERE/'control-cipher.h',HERE/'pair-verify.h',HERE/'pair-setup.h',HERE/'tlv8.h',Path(__file__),crypto_path,archive]:pins[str(p.relative_to(ROOT))]=sha(p)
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
import plistlib,datetime
cases=[];call(5);view_size=word('meta');ids_size=struct.unpack('<I',raw('meta',8)[4:])[0]
def put_offer(identifier=71,**extra):
 p=plistlib.dumps(dict(streams=[dict(type=110,streamConnectionID=identifier)],**extra),fmt=plistlib.FMT_BINARY,sort_keys=False);put('input',p);put('input_bytes',len(p));return p
def output_id():call(5);n=struct.unpack('<6I',raw('meta',24))[5];return raw('offer',104)[8:8+n]
def state():call(5);return list(struct.unpack('<12I',raw('meta',48)))
def erased():assert raw('offer',104)==bytes(104) and raw('key',32)==bytes(32)
valid=[]
for identifier in [0,1,71,255,65536,2**32,2**53,2**64-1,-1,'71','id-with spaces', 'a'*96,71.0,float(2**53),float(2**63)]:
 p=put_offer(identifier,extra=dict(name='A\U0001f680',blob=bytes(range(32)),night=True,date=datetime.datetime(2020,1,1),real=1.5));assert call(0)==0;expected=(str(min(int(identifier),0x7fffffffffffffff)) if isinstance(identifier,float) else str(identifier&0xffffffffffffffff) if isinstance(identifier,int) else identifier).encode();assert output_id()==expected and raw('parsed',view_size)==bytes(view_size);valid.append(p)
cases.append('fifteen independently encoded offers accept uint64, exact real and printable IDs, including Unicode/data/bool/date extras, with retired borrowed input')
for identifier in [True,None,b'71','', 'a'*97,'x\0y','\u00e9',71.5,float(2**64),float('inf'),float('nan'),-0.0,datetime.datetime(2020,1,1)]:
 p=put_offer(identifier);assert call(0) in [2,6],repr(identifier);assert raw('offer',104)==bytes(104) and raw('parsed',view_size)==bytes(view_size)
for root in [[],{},dict(streams=[]),dict(streams=[dict(type=111,streamConnectionID=71)]),dict(streams=[dict(type=110)]),dict(streams=[dict(type=110,streamConnectionID=71)]*2)]:
 p=plistlib.dumps(root,fmt=plistlib.FMT_BINARY);put('input',p);put('input_bytes',len(p));assert call(0)==2
cases.append('missing, multiple or unsupported streams and mistyped/fractional/nonprintable IDs reject the whole offer')
# Truncation, trailer/offset/reference mutations and duplicate known keys.
p=put_offer();rejected=0
for n in range(len(p)):
 put('input',p[:n]);put('input_bytes',n);assert call(0)!=0;rejected+=1
for at in [0,len(p)-26,len(p)-25,len(p)-24,len(p)-16,len(p)-8]:
 b=bytearray(p);b[at]=255;put('input',b);put('input_bytes',len(b));assert call(0)!=0;rejected+=1
# Repoint both root dictionary keys to the same string object.
p=plistlib.dumps(dict(streams=[dict(type=110,streamConnectionID=71)],another=1),fmt=plistlib.FMT_BINARY,sort_keys=False);b=bytearray(p);ow,ref=p[-26:-24];root=int.from_bytes(p[-16:-8],'big');table=int.from_bytes(p[-8:],'big');off=int.from_bytes(p[table+root*ow:table+(root+1)*ow],'big');assert b[off]==0xd2;b[off+1+ref:off+1+2*ref]=b[off+1:off+1+ref];put('input',b);put('input_bytes',len(b));assert call(0)==2
cases.append('all truncations, malformed trailers and duplicate dictionary keys fail before field lookup')
# Hand-built cyclic object, overlapping object entries and malformed Unicode.
def binary(objects,offsets,top=0,ref=1):
 table=8+len(objects);ow=2 if table>255 else 1;return b'bplist00'+objects+b''.join(n.to_bytes(ow,'big') for n in offsets)+bytes(6)+bytes([ow,ref])+struct.pack('>QQQ',len(offsets),top,table)
for b in [binary(b'\xa1\0',[8]),binary(b'\x51a\x08',[8,8]),binary(b'\x61\xd8\0',[8]),binary(b'\x61\xdc\0',[8]),binary(b'\x51\xff',[8]),binary(b'\xa1\xff',[8])]:
 put('input',b);put('input_bytes',len(b));assert call(11)==2;assert raw('parsed',view_size)==bytes(view_size)
cases.append('cycles, offset aliasing, invalid references, high-bit ASCII and lone UTF16 surrogates are rejected')
nested=0
for _ in range(33):nested=[nested]
p=put_offer(extra=nested);assert call(0)==6
p=put_offer(extra=list(range(1100)));assert call(0)==6
cases.append('object/reference and graph-depth budgets prevent excessive nesting or allocation')
assert call(4)==0;put_offer();assert call(1)==0 and call(2)==0;expected=HKDF(hashes.SHA512(),32,b'DataStream-Salt71',b'DataStream-Output-Encryption-Key').derive(bytes(range(32)));assert raw('key',32)==expected and state()[3]==1
put_offer('71');assert call(2)==3;erased();assert state()[3]==1
call(3);assert call(1)==0 and call(2)==3;erased();assert state()[3]==1
cases.append('numeric/string-equivalent IDs reserve one key; stop/rebegin preserves the same-secret nonce barrier')
for i in range(31):put_offer('next-'+str(i));assert call(2)==0
put_offer('overflow');assert call(2)==6;erased();assert state()[3]==32
cases.append('all 32 stream reservations are bounded and never recycled after later setup failure')
call(3);call(7);assert call(1)==0;put_offer();assert call(2)==0 and state()[3]==1 and raw('key',32)!=expected
call(7);assert call(2)==3;erased();assert state()[2]==0
cases.append('fresh verified secrets start a new ID namespace; secret replacement invalidates a live old binding')
for op in [6,8,9,10]:
 call(4);call(op);assert call(1)==4
call(4);assert call(1)==0;call(10);put_offer();assert call(2)==3;erased()
cases.append('plaintext, uncommitted M4, unclaimed pairing and retired control cannot authorize a screen key')
# Deterministic parser-only corruption corpus; acceptance must remain fully bounded.
rng=random.Random(20261114);p=put_offer();fuzz=500
for _ in range(fuzz):
 b=bytearray(p)
 for _ in range(rng.randint(1,4)):b[rng.randrange(len(b))]=rng.randrange(256)
 put('input',b);put('input_bytes',len(b));assert call(0) in [0,2,6];assert raw('parsed',view_size)==bytes(view_size)
cases.append('500 deterministic corruptions complete within ARM bounds and retain no borrowed input')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,viewBytes=view_size,ledgerBytes=ids_size,reservationLimit=32,validOffers=len(valid),truncationAndTrailerRejections=rejected,corruptionCases=fuzz,sourceSHA256=pins,armSHA256=sha(OUT/'harness.elf'),actualPairHandshakeInThisProof=False,RTSPIntegrated=False,nativeCETested=False,physicalPhoneTested=False)
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
