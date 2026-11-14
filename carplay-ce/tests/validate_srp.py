"""Actual ARM SRP-3072 against independent Python integers and SHA-512."""
from pathlib import Path
import hashlib,json,random,re,struct,subprocess,sys,time
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/srp-tests';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
pins={};archives=[]
for folder in ['crypto','srp']:
 p=HERE/'build'/folder/'build.json';m=json.loads(p.read_text());assert m['passed'];pins.update(m['sourceSHA256']);pins[str(p.relative_to(ROOT))]=sha(p);a=Path(m['archive']);assert sha(a)==m['archiveSHA256'];pins[str(a.relative_to(ROOT))]=sha(a);archives.append(a)
ref=ROOT/'analysis/carplay-research/projection-reference';manifest=ref/'manifest.json';m=json.loads(manifest.read_text());rp=ref/'native/crates/livi-cp/src/srp.rs';assert sha(rp)==m['files']['native/crates/livi-cp/src/srp.rs']['sha256']
for p in [rp,manifest,HERE/'tests/srp-arm.c',Path(__file__)]:pins[str(p.relative_to(ROOT))]=sha(p)
for name,digest in pins.items():assert sha(ROOT/name)==digest,name
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
def run(args):
 r=subprocess.run(list(map(str,args)),capture_output=True);assert r.returncode==0,r.stderr.decode(errors='replace')
obj=OUT/'harness.o';run([zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-I',HERE,'-c',HERE/'tests/srp-arm.c','-o',obj])
(OUT/'layout.ld').write_text('ENTRY(Run)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
run([zig,'build-exe',obj,*reversed(archives),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')])
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x500000);u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=ELFFile(f);sym={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
def put(name,p):u.mem_write(sym[name],struct.pack('<I',p) if isinstance(p,int) else bytes(p))
def raw(name,n):return bytes(u.mem_read(sym[name],n))
def word(name):return struct.unpack('<I',raw(name,4))[0]
def call(op):
 u.reg_write(UC_ARM_REG_R0,op);u.reg_write(UC_ARM_REG_SP,0x7ff000);u.reg_write(UC_ARM_REG_LR,0x500000);u.emu_start(sym['Run'],0x500000,count=2000000000);assert u.reg_read(UC_ARM_REG_PC)==0x500000,op;return u.reg_read(UC_ARM_REG_R0)
hex_n=''.join(re.findall(r'[0-9A-F]{20,}',rp.read_text().split('const N_BYTES')[0]));N=int(hex_n,16);assert N.bit_length()==3072
H=lambda *p:hashlib.sha512(b''.join(p)).digest();integer=lambda p:int.from_bytes(p,'big');minimal=lambda n:n.to_bytes(max(1,(n.bit_length()+7)//8),'big');pad=lambda n:n.to_bytes(384,'big');g=5;k=integer(H(pad(N),pad(g)))
def vector(salt,b,a,username=b'Pair-Setup',password=b'3939',server_public=None):
 x=integer(H(salt,H(username,b':',password)));v=pow(g,x,N);B=(k*v+pow(g,integer(b),N))%N if server_public is None else integer(server_public);A=pow(g,a,N);scramble=integer(H(pad(A),pad(B)));S=pow((B-k*pow(g,x,N))%N,a+scramble*x,N);K=H(minimal(S));xor=bytes(x^y for x,y in zip(H(pad(N)),H(minimal(g))));proof=H(xor,H(username),salt,pad(A),pad(B),K);server=H(pad(A),proof,K)
 return dict(salt=salt,b=b,A=pad(A),B=pad(B),proof=proof,key=K,server=server,username=username,password=password,sharedBytes=len(minimal(S)))
def setup(v):
 call(3);put('identity',v['username']);put('identity_bytes',len(v['username']));put('password',v['password']);put('password_bytes',len(v['password']));put('salt',v['salt']);put('secret',v['b']);put('client',v['A']);put('client_bytes',384);put('proof',v['proof']);assert call(0)==0;call(7);assert bytes(u.mem_read(word('observed'),384))==v['B']
cases=[];rng=random.Random(0xa2e4);size=call(4);started=time.monotonic();v=vector(bytes(range(16)),bytes(range(1,33)),int.from_bytes(b'\x42'*32,'big'));setup(v);ready=raw('owner',size)
assert call(2)==1 and raw('key',64)==b'\0'*64;assert call(1)==0 and call(6)==1;assert call(2)==0 and call(5)==1 and raw('key',64)==v['key'] and raw('server',64)==v['server'];assert call(2)==1 and raw('key',64)==b'\0'*64 and raw('server',64)==b'\0'*64
cases.append('independent SRP-3072 challenge, client proof, session key and server proof match on ARM; one-time claim erases all state')
print('SRP ARM initial exchange passed in %.2fs'%(time.monotonic()-started),flush=True)
put('owner',ready);before=raw('owner',size);assert call(0)==1 and raw('owner',size)==before;call(3);assert call(5)==1
cases.append('active begin is refused without changing challenge; explicit stop wipes every verifier/secret/workspace byte')
for n in [0,N,N+1]:
 put('owner',ready);put('client',pad(n));assert call(1)==2 and call(5)==1
for n in [0,385]:put('owner',ready);put('client_bytes',n);assert call(1)==1 and call(5)==1
put('client_bytes',384)
cases.append('zero, N and out-of-range client public values and oversized/empty encodings retire the exchange')
put('owner',ready);put('client',v['A']);bad=bytearray(v['proof']);bad[-1]^=1;put('proof',bad);assert call(1)==2 and call(5)==1 and call(1)==1
cases.append('incorrect proof retires state and forbids retrying the same challenge')
wrong=vector(v['salt'],v['b'],int.from_bytes(b'\x42'*32,'big'),password=b'0000',server_public=v['B']);put('owner',ready);put('proof',wrong['proof']);assert call(1)==2 and call(5)==1
cases.append('a client using the wrong setup password cannot authenticate')
for name,n in [('identity_bytes',0),('identity_bytes',65),('password_bytes',0),('password_bytes',65)]:
 call(3);put('identity_bytes',10);put('password_bytes',4);put(name,n);assert call(0)==1 and call(5)==1
put('identity_bytes',10);put('password_bytes',4);put('secret',b'\0'*32);assert call(0)==1 and call(5)==1
cases.append('empty/oversized identity or password and zero ephemeral secret never start a challenge')
for i in range(2):
 v2=vector(rng.randbytes(16),rng.randbytes(32),rng.getrandbits(256),username=b'U'*64,password=b'P'*64);setup(v2);assert call(1)==0 and call(6)==1 and call(2)==0 and raw('key',64)==v2['key'] and raw('server',64)==v2['server'] and call(5)==1
cases.append('two further independent randomized exchanges with maximum identity/password lengths match and retire correctly')
# A=5 (client private a=1) exercises the accepted short unpadded encoding.
v3=vector(rng.randbytes(16),rng.randbytes(32),1);setup(v3);put('client',b'\5');put('client_bytes',1);assert call(1)==0 and call(2)==0 and raw('key',64)==v3['key'] and raw('server',64)==v3['server']
cases.append('short valid client public encoding is normalized to 384 bytes for both proofs')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,contextBytes=size,independentSuccessfulExchanges=4,sourceSHA256=pins,armSHA256=sha(OUT/'harness.elf'),elapsedSeconds=round(time.monotonic()-started,3),heapUsed=False,constantTimeTargetProven=False,realCredentialsUsed=False,pairSetupTLVImplemented=False,physicalPhoneTested=False,scope='Production bounded SRP-3072/SHA512 server and unchanged BearSSL i15 arithmetic on ARM, independently compared with Python integers/hashlib. Deterministic test entropy, valid and invalid proofs, minimal and padded encodings, state retirement. No enrollment TLV, storage, RTSP, USB, native CE or physical phone in this test.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
