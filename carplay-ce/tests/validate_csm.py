"""Execute production CSM ARM code; compare wire bytes with unchanged Rust."""
from pathlib import Path
import hashlib,json,random,re,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;BUILD=HERE/'build/csm-tests';BUILD.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
meta=json.loads((BUILD/'oracle-build.json').read_text());assert meta['passed'];pins=dict(meta['sourceSHA256'])
for p in [HERE/n for n in ['csm.c','csm.h','csm-control.c','csm-control.h','tests/csm-fixture.c']]+[Path(__file__),BUILD/'csm-oracle.exe',BUILD/'oracle-build.json']:pins[str(p.relative_to(ROOT))]=sha(p)
for name,digest in pins.items():assert sha(ROOT/name)==digest,name
assert sha(BUILD/'csm-oracle.exe')==meta['executableSHA256']
def expand(p):return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).is_file() else HERE/m[1]),p.read_text(),flags=re.M)
(BUILD/'harness.c').write_text(expand(HERE/'tests/csm-fixture.c'))
(BUILD/'layout.ld').write_text('ENTRY(Seed)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
for cmd in [[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O1','-ffreestanding','-fno-builtin','-c',BUILD/'harness.c','-o',BUILD/'harness.o'],[zig,'build-exe',BUILD/'harness.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',BUILD/'layout.ld','-fentry=Seed','-femit-bin='+str(BUILD/'harness.elf')]]:
 r=subprocess.run([str(x) for x in cmd],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
with (BUILD/'harness.elf').open('rb') as f:
 e=ELFFile(f);symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()};sections=[(s['sh_addr'],s.data()) for s in e.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS']
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x500000);u.mem_map(0x700000,0x100000)
for at,data in sections:u.mem_write(at,data)
DATA,OUT,N,USED=0x710000,0x720000,0x730000,0x730004
def word(p):return struct.unpack('<I',u.mem_read(p,4))[0]
def call(name,*args):
 for reg,n in zip([UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3],list(args)+[0]*4):u.reg_write(reg,n)
 for i,n in enumerate(args[4:]):u.mem_write(0x7ff000+i*4,struct.pack('<I',n))
 u.reg_write(UC_ARM_REG_SP,0x7ff000);u.reg_write(UC_ARM_REG_LR,0x500000);u.emu_start(symbols[name],0x500000,count=10000000);assert u.reg_read(UC_ARM_REG_PC)==0x500000,name
 return u.reg_read(UC_ARM_REG_R0)
def oracle(lines):
 r=subprocess.run([str(BUILD/'csm-oracle.exe')],input=('\n'.join(lines)+'\n').encode(),capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace');return [bytes.fromhex(s) for s in r.stdout.decode().splitlines()]
def frame():return bytes(u.mem_read(symbols['build']+8,word(symbols['build'])))
assert call('ControlTests')==65535
assert call('StreamTests')==255
typed=[]
for name,length in [('id_frame','id_bytes'),('certificate_frame','certificate_bytes'),('signature_frame','signature_bytes')]:typed.append(bytes(u.mem_read(symbols[name],word(symbols[length]))))
typed += [bytes.fromhex('40400006'+hex(i)[2:]) for i in [0x1d00,0x1d02,0xaa00,0xaa04,0xaa05]]
assert oracle(['typed '+p.hex() for p in typed])==typed
rng=random.Random(0xc5a2);commands=[];expected=[];vectors=[]
for i in range(512):
 message=rng.randrange(65536);params=[(rng.randrange(65536),rng.randbytes(rng.randrange(513))) for _ in range(i%11)]
 vectors.append((message,params));commands.append('frame '+format(message,'x')+' '+ ' '.join(f'{pid:x}:'+(p.hex() if p else '-') for pid,p in params))
expected=oracle(commands)
for index,((message,params),wire) in enumerate(zip(vectors,expected)):
 assert call('cp_csm_begin',symbols['build'],message)==0
 for pid,p in params:
  if p:u.mem_write(DATA,p)
  assert call('cp_csm_add',symbols['build'],pid,DATA,len(p))==0
 assert frame()==wire;u.mem_write(DATA,wire);assert call('cp_csm_parse',DATA,len(wire),symbols['view'])==0 and call('ViewCount')==len(params)
 at=6
 for j,(pid,p) in enumerate(params):
  item=struct.unpack('<3I',u.mem_read(symbols['view']+12+j*12,12));assert item==(pid,at+4,len(p));at+=len(p)+4
 if index<64:
  call('cp_csm_stream_init',symbols['stream'],23);at=0
  while at<len(wire):
   n=min([1,2,7,19,257,511,4086][at%7],len(wire)-at);u.mem_write(DATA,wire[at:at+n]);r=call('cp_csm_feed',symbols['stream'],23,DATA,n,100,USED);assert word(USED)==n and r==(0 if at+n==len(wire) else 1);at+=n
  assert call('cp_csm_take',symbols['stream'],OUT,8192,N)==0 and word(N)==len(wire) and bytes(u.mem_read(OUT,len(wire)))==wire
# Exact maximum, sticky builder overflow, and structural rejection differ
# deliberately from the reference's permissive/truncating malformed behavior.
call('cp_csm_begin',symbols['build'],0xaa01);u.mem_write(DATA,b'x'*8182);assert call('cp_csm_add',symbols['build'],0,DATA,8182)==0 and len(frame())==8192
assert call('cp_csm_add',symbols['build'],1,DATA,0)==3 and word(symbols['build'])==8192 and call('cp_csm_add',symbols['build'],1,DATA,0)==3
bad=[]
for i in range(600):
 p=bytearray(bytes.fromhex('4040000bAA020005000078'))
 if i%6==0:p[0]=rng.randrange(0x40)
 elif i%6==1:p[2:4]=struct.pack('>H',rng.randrange(6))
 elif i%6==2:p+=rng.randbytes(i%50+1)
 elif i%6==3:p[6:8]=struct.pack('>H',rng.randrange(4))
 elif i%6==4:p[6:8]=struct.pack('>H',rng.randrange(6,65536))
 else:p=p[:10];p[2:4]=b'\0\x0a'
 bad.append(bytes(p))
for p in bad:u.mem_write(DATA,p);assert call('cp_csm_parse',DATA,len(p),symbols['view'])!=0
for count in [64,65]:
 p=b'\0\4\0\1'*count;u.mem_write(DATA,p);r=call('cp_csm_params',DATA,len(p),symbols['view']);assert r==(0 if count==64 else 3)
for p in [b'hello', '車 🎵'.encode(),b'\xf4\x8f\xbf\xbf']:
 u.mem_write(DATA,p);assert call('cp_csm_utf8',DATA,len(p))==0
for p in [b'\xc0\x80',b'\xed\xa0\x80',b'\xf4\x90\x80\x80',b'\xe2\x82',b'\xff']:
 u.mem_write(DATA,p);assert call('cp_csm_utf8',DATA,len(p))==2
for name,digest in pins.items():assert sha(ROOT/name)==digest,name
report=dict(passed=True,compiledARM=True,oracleWireVectors=512,typedReferenceRoundtrips=len(typed),fragmentedMessages=64,malformedVectors=600,controlFaultInvariants=16,streamFaultInvariants=8,maximumFrame=8192,parameterLimitBoundaryTested=True,contextBytes=call('Size'),sourceSHA256=pins,realCredentialsUsed=False,accessoryAuthenticationEstablished=False,scope='Production CSM framing, wired identity and control state as ARM against unchanged Rust wire/typed codec; provider/job/phone notifications are explicit synthetic fixtures.')
(BUILD/'arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
