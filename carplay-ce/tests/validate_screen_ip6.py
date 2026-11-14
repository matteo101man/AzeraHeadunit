"""Owned ARM screen receiver versus independent HKDF/ChaCha phone bytes."""
from pathlib import Path
import hashlib,json,random,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/screen-ip6-tests';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
crypto_path=HERE/'build/crypto/build.json';crypto=json.loads(crypto_path.read_text());assert crypto['passed'];archive=Path(crypto['archive']);assert sha(archive)==crypto['archiveSHA256'];pins=dict(crypto['sourceSHA256'])
sources=[HERE/'screen-stream.c',HERE/'screen-stream-ip6.c',HERE/'tests/screen-ip6-arm.c']
for p in [*sources,HERE/'screen-stream.h',HERE/'screen-stream-ip6.h',HERE/'ip6.h',HERE/'tests/screen-stream-arm.c',Path(__file__),crypto_path,archive]:pins[str(p.relative_to(ROOT))]=sha(p)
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
cases=[];owner_size=call(45)
def state():call(47);return list(struct.unpack('<24I',raw('netmeta',96)))
def start(wire=b'',limit=4096):
 call(50);put('now',1000);put('epoch',71);put('capacity',262144);put('key',key);put('read_limit',limit);put('tcp_input',wire);put('tcp_bytes',len(wire));assert call(40)==0
def poll():
 for i in range(300000):
  r=call(41)
  if r!=1:return r
 raise AssertionError('no bounded completion')
def output():
 assert call(42)==0;return bytes(u.mem_read(word('view'),word('view_bytes'))),word('view_token')
def consumed(t):put('token',t);return call(43)
call(50);put('tcp_state',5);assert call(40)==1 and not any(state()[:2]) and state()[11:14]==[0,0,0]
put('tcp_state',2);assert call(51)==2 and not any(state()[:2])
cases.append('begin requires an accepted socket and refuses lease/buffer overlap before claiming or reading TCP')
p=bytes(range(256))*513;wire=sealed(p);start(wire,97);assert poll()==0;actual,t=output();assert actual==p and state()[6:11]==[1,1,1,0,len(wire)];reads=state()[11]
for i in range(20):assert call(41)==0 and output()==(p,t) and state()[11]==reads
assert consumed(t+1)==3 and output()==(p,t) and consumed(t)==0
cases.append('131328-byte authenticated frame survives partial TCP reads; decoder backpressure retains output and stops further reads')
config=b'\0\0\0\x10avcCconfig';parts=[message(1,config),sealed(b'first'),sealed(b'second',1)];start(b''.join(parts),4096);seen=[]
for part in parts:
 assert poll()==0;p,t=output();seen.append(p);assert consumed(t)==0
assert seen==[b'config',b'first',b'second'] and state()[7:10]==[3,2,1]
put('tcp_state',3);assert poll()==7 and state()[:3]==[0,0,7] and state()[12:14]==[1,0] and call(46)==1
cases.append('coalesced config/frame suffixes remain owned until consumed, then clean EOF closes without abort')
for wire in [b'x',sealed(b'partial')[:-1]]:
 start(wire);put('tcp_state',3);assert poll()==2 and state()[13]==1 and call(46)==1
cases.append('EOF during header or encrypted body aborts and erases every retained buffer/key')
wire=bytearray(sealed(b'invalid'));wire[-1]^=1;start(wire);assert poll()==4 and state()[13]==1 and call(46)==1
cases.append('tampered authenticated frame cannot reach decoder output and aborts its owned connection')
start(sealed(b'old'));assert poll()==0;put('lease',2);assert call(42)==3 and state()[:3]==[0,0,3] and state()[13]==0 and word('tcp_state')==2 and call(46)==1
call(44);assert state()[13]==0
cases.append('stale-generation output/stop erases old state without aborting the replacement socket')
start();put('tcp_state',3);put('close_result',1);assert call(41)==1;put('now',10999);assert call(41)==1;put('now',11000);assert call(41)==5 and state()[13]==1 and call(46)==1
cases.append('TCP close backpressure has a finite deadline and aborts only its owned generation on expiry')
for fault,value in [('read_result',4),('bad_read',1)]:
 start(sealed(b'data'));put(fault,value);assert poll()==8 and state()[13]==1 and call(46)==1
cases.append('TCP errors and impossible read lengths terminate without exposing buffered bytes')
start(sealed(b'slow'));assert poll()==0;put('now',11000);assert call(42)==5 and call(46)==1 and state()[13]==1
cases.append('decoder output timeout retires network ownership as well as plaintext and key')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,contextBytes=owner_size,protocolContextBytes=248,sourceSHA256=pins,armSHA256=sha(OUT/'harness.elf'),nativeTCPTested=False,RTSPIntegrated=False,hardwareDecoderTested=False,physicalPhoneTested=False)
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
