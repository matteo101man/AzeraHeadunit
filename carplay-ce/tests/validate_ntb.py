"""Execute the CE C port as ARM and compare valid builders with pinned Rust.
No USB driver, authentication, video, CarPlay session or physical car proof.
"""
from pathlib import Path
import hashlib,json,random,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;BUILD=HERE/'build/ntb-tests';BUILD.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_MEM_READ
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
up=ROOT/'analysis/carplay-research/livi/native/crates/iap2-usbmux/src/ntb.rs'
manifest=json.loads((ROOT/'analysis/carplay-research/livi-sources.json').read_text());entry=manifest['files']['native/crates/iap2-usbmux/src/ntb.rs'];assert entry['sha256']==sha(up)
sources={str(p.relative_to(ROOT)):sha(p) for p in [HERE/'ntb.h',HERE/'ntb.c',HERE/'LICENSE',HERE/'NOTICE',up,Path(__file__)]}
(BUILD/'harness.c').write_text(f'#include "{(HERE/"ntb.c").as_posix()}"\n'+r'''
typedef struct{uint8_t before[16],bytes[65536],after[16];} Guarded;
Guarded src,block;CP_NTB_VIEW view;uint32_t written;
_Static_assert(sizeof(CP_NTB_VIEW)==268,"fixed ARM view layout");
void Entry(void){}
uint32_t Source(void){return (uint32_t)src.bytes;}uint32_t Block(void){return (uint32_t)block.bytes;}
uint32_t Build(uint32_t n,uint32_t seq,uint32_t cap){return cp_ntb_build(src.bytes,n,seq,block.bytes,cap,&written);}
uint32_t Parse(uint32_t n){return cp_ntb_parse(block.bytes,n,&view);}
uint32_t Overlap(uint32_t shift){return cp_ntb_build(src.bytes,64,1,src.bytes+shift,100,&written);}
uint32_t Nulls(void){uint32_t n;
 if(cp_ntb_parse(0,12,&view)!=CP_NTB_INVALID||cp_ntb_parse(block.bytes,12,0)!=CP_NTB_INVALID)return 1;
 if(cp_ntb_build(0,1,0,block.bytes,65536,&n)!=CP_NTB_INVALID||cp_ntb_build(src.bytes,1,0,0,65536,&n)!=CP_NTB_INVALID||cp_ntb_build(src.bytes,1,0,block.bytes,65536,0)!=CP_NTB_INVALID)return 2;
 return 0;
}
''')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
def run(args,**kwargs):
 r=subprocess.run([str(a) for a in args],capture_output=True,**kwargs)
 if r.returncode:raise RuntimeError(r.stderr.decode(errors='replace')[-4000:])
 return r.stdout
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
run([zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-c',BUILD/'harness.c','-o',BUILD/'harness.o'])
run([zig,'build-exe',BUILD/'harness.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',BUILD/'layout.ld','-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')])
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x500000);cpu.mem_map(0x700000,0x20000)
for at,data in sections:cpu.mem_write(at,data)
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def call(name,*args):
 for reg,arg in zip(regs,args):cpu.reg_write(reg,arg&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71ff00);cpu.reg_write(UC_ARM_REG_LR,0x50fff0);cpu.emu_start(symbols[name],0x50fff0,count=4000000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x50fff0,'incomplete ARM '+name
 return cpu.reg_read(UC_ARM_REG_R0)
source=call('Source');block=call('Block');declared=None
def check_reads(u,access,at,size,value,data):
 if declared is not None and block<=at<block+65536:assert at+size<=block+declared,'read past declared transfer'
cpu.hook_add(UC_HOOK_MEM_READ,check_reads)
def view():return struct.unpack('<67I',cpu.mem_read(symbols['view'],268))
def parse(raw,n=None):
 global declared
 raw=bytes(raw);assert len(raw)<=65536;cpu.mem_write(block-16,b'\xa5'*65568);cpu.mem_write(block,raw);cpu.mem_write(symbols['view'],b'\xa5'*268)
 declared=min(len(raw) if n is None else n,65536);result=call('Parse',len(raw) if n is None else n);declared=None
 assert bytes(cpu.mem_read(block-16,16))==b'\xa5'*16 and bytes(cpu.mem_read(block+65536,16))==b'\xa5'*16
 if result:assert view()==(0,)*67
 return result,view()
def independent_view(raw,v):
 count,seq,length=v[:3];assert length<=len(raw) and seq==struct.unpack_from('<H',raw,6)[0] and count<=32
 ranges=[(0,12)];idx=struct.unpack_from('<H',raw,10)[0];seen=set()
 while idx:
  assert idx not in seen;seen.add(idx);size,next_idx=struct.unpack_from('<HH',raw,idx+4);ranges.append((idx,idx+size));idx=next_idx
 for i in range(count):
  start,size=v[3+i],v[35+i];end=start+size;assert start>=12 and size and end<=length
  assert all(end<=a or start>=b for a,b in ranges);ranges.append((start,end))
 return [raw[v[3+i]:v[3+i]+v[35+i]] for i in range(count)]
rng=random.Random(0x4e434d48);vectors=[];goldens=[];cases=[]
for n in [1,4,10,14,64,484,485,996,1500,1514,16384,65507]+[rng.randint(1,8192) for _ in range(64)]:
 seq=rng.choice([0,1,7,65535]);frame=bytes(rng.randrange(256) for _ in range(n));cpu.mem_write(source,frame);cpu.mem_write(block-16,b'\xa5'*65568)
 assert call('Build',n,seq,65536)==0
 written=struct.unpack('<I',cpu.mem_read(symbols['written'],4))[0];raw=bytes(cpu.mem_read(block,written))
 assert raw==struct.pack('<IHHHHIHHHHI',0x484d434e,12,seq,28+n,12,0x304d434e,16,0,28,n,0)+frame+(b'\0' if (28+n)%512==0 else b'')
 assert bytes(cpu.mem_read(block-16,16))==b'\xa5'*16 and bytes(cpu.mem_read(block+65536,16))==b'\xa5'*16
 result,v=parse(raw);assert result==0 and independent_view(raw,v)==[frame]
 vectors.append(struct.pack('<IH',n,seq)+frame);goldens.append(raw)
cases.append('76 valid ARM builders match independent bytes and parse exact borrowed datagrams, including maximum length and USB512 padding')
rust=Path.home()/'.cargo/bin/rustc.exe'
run([rust,'--edition=2021','--test',up,'-o',BUILD/'upstream-tests.exe']);upstream_result=run([BUILD/'upstream-tests.exe']).decode();assert '5 passed' in upstream_result
(BUILD/'oracle.rs').write_text(f'#[path={json.dumps(up.as_posix())}] mod ntb;\n'+r'''
use std::io::{self,Read,Write};fn main(){let mut b=Vec::new();io::stdin().read_to_end(&mut b).unwrap();let mut at=0;let mut out=io::stdout().lock();while at<b.len(){let n=u32::from_le_bytes(b[at..at+4].try_into().unwrap()) as usize;let seq=u16::from_le_bytes(b[at+4..at+6].try_into().unwrap());at+=6;let raw=ntb::build_ntb(&b[at..at+n],seq);assert_eq!(ntb::parse_ntb(&raw),vec![b[at..at+n].to_vec()]);out.write_all(&(raw.len() as u32).to_le_bytes()).unwrap();out.write_all(&raw).unwrap();at+=n;}}
''')
run([rust,'--edition=2021','-O',BUILD/'oracle.rs','-o',BUILD/'oracle.exe'])
answer=run([BUILD/'oracle.exe'],input=b''.join(vectors));at=0
for golden in goldens:
 n=struct.unpack_from('<I',answer,at)[0];at+=4;assert answer[at:at+n]==golden;at+=n
assert at==len(answer);cases.append('Actual pinned Rust5 tests pass; all76 reference builders/roundtrips agree byte-for-byte with CE ARM port')
def valid_table(count=2):
 ndp=8+4*(count+1);start=12+ndp;payload=b''.join(bytes([i+1])*10 for i in range(count));raw=bytearray(struct.pack('<IHHHHIHH',0x484d434e,12,0,start+len(payload),12,0x304d434e,ndp,0))
 for i in range(count):raw+=struct.pack('<HH',start+i*10,10)
 raw+=bytes(4)+payload;return raw
raw=valid_table();result,v=parse(raw);assert result==0 and independent_view(raw,v)==[b'\1'*10,b'\2'*10]
raw32=valid_table(32);result,v=parse(raw32);assert result==0 and len(independent_view(raw32,v))==32
chain=bytearray(struct.pack('<IHHHH',0x484d434e,12,0,74,12))
chain+=struct.pack('<IHHHHI',0x304d434e,16,28,44,10,0)
chain+=struct.pack('<IHHHHI',0x304d434e,16,0,54,20,0)+b'\1'*10+b'\2'*20
result,v=parse(chain);assert result==0 and independent_view(chain,v)==[b'\1'*10,b'\2'*20]
tables=bytearray(struct.pack('<IHHHH',0x484d434e,12,0,204,12))
for idx in range(16):tables+=struct.pack('<IHHI',0x304d434e,12,12+(idx+1)*12 if idx<15 else 0,0)
assert parse(tables)[0]==0
cases.append('Chained NDPs,32-frame bound and16-table bound parse complete views')
named=[]
def bad(name,p,expected=1,n=None):assert parse(bytes(p),n)[0]==expected,name;named.append(name)
changed=bytearray(chain);struct.pack_into('<H',changed,34,12);bad('multi-table cycle rejects all earlier frames',changed)
changed=bytearray(chain);changed[31]=ord('1');bad('later CRC table rejects earlier frames',changed,3)
changed=bytearray(chain);struct.pack_into('<H',changed,36,12);bad('later data overlapping metadata rejects earlier frames',changed)
changed=bytearray(tables);struct.pack_into('<H',changed,8,216);struct.pack_into('<H',changed,198,204);changed+=struct.pack('<IHHI',0x304d434e,12,0,0);bad('more than16 tables',changed,2)
base=bytearray(goldens[4])
for name,offset,value in [('NTH header length',4,11),('block exceeds transfer',8,65535),('NDP points into header',10,2),('NDP truncated',10,len(base)-8),('NDP length short',16,8),('NDP length unaligned',16,13),('NDP length outside block',16,65532),('NDP self cycle',18,12),('data points into table',20,12),('data outside block',20,65535),('one-zero terminator',24,1)]:
 changed=bytearray(base);struct.pack_into('<H',changed,offset,value);bad(name,changed)
changed=bytearray(base);changed[15]=ord('1');bad('CRC mode explicitly unsupported',changed,3)
changed=bytearray(base);changed[15]=ord('2');bad('foreign NDP signature',changed)
changed=bytearray(base);changed[0]=0;bad('foreign NTH signature',changed)
bad('truncated transfer',base[:11]);bad('length65537',base,n=65537);bad('u32 length overflow',base,n=0xffffffff)
changed=valid_table();struct.pack_into('<H',changed,24,32);bad('overlapping datagrams',changed)
changed=bytearray(base);struct.pack_into('<I',changed,24,0x0001001c);bad('missing terminator',changed)
bad('more than32 datagrams',valid_table(33),2)
bad('nonzero USB pad',goldens[5][:-1]+b'\1');bad('extra pad on nonboundary',base+b'\0')
empty=struct.pack('<IHHHH',0x484d434e,12,65535,12,0);assert parse(empty)[0]==0 and view()[:3]==(0,65535,12)
cases.append('Named malformed/capability cases: '+str(len(named)))
for n,seq,cap in [(0,0,100),(65508,0,65536),(65507,65536,65536),(484,1,512),(64,1,91)]:
 cpu.mem_write(block,b'\xa5'*65536);assert call('Build',n,seq,cap)!=0 and bytes(cpu.mem_read(block,65536))==b'\xa5'*65536
 assert struct.unpack('<I',cpu.mem_read(symbols['written'],4))[0]==0
for shift in [0,1,63]:assert call('Overlap',shift)==1
assert call('Nulls')==0;cases.append('Builder capacity/overflow/alias refusal and null arguments')
for iteration in range(500):
 mutated=bytearray(rng.choice(goldens[:-1]));limit=min(28,len(mutated))
 for _ in range(rng.randint(1,4)):mutated[rng.randrange(limit)]^=rng.randint(1,255)
 result,v=parse(mutated)
 if result==0:independent_view(mutated,v)
cases.append('500 mutation cases: no read past declared transfer, guard corruption, partial failure output or unsafe accepted frame views')
assert all(sha(ROOT/p)==h for p,h in sources.items())
report=dict(passed=True,compiledARM=True,upstreamCommit=manifest['commit'],upstreamRustTests=5,referenceVectors=len(vectors),mutationCases=500,namedMalformedCases=named,cases=cases,
 attribution='Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)',sourceSHA256=sources,
 scope='Actual CE ARM NTB16 framing port versus pinned upstream Rust plus malformed-input tests. No USB, NCM/IP driver, iAP2, authentication, video or CarPlay session tested.',nativeCarPlaySessionEstablished=False,normalAppIntegrated=False,physicalReadiness=False)
(BUILD/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
