"""Execute CE NCM negotiation/layout as ARM with explicit USB API fixtures.
Wire bytes are checked against an independent Python layout oracle. This is not
a native HCD peer or an established IP/CarPlay network.
"""
from pathlib import Path
import hashlib,json,random,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;BUILD=HERE/'build/ncm-tests';BUILD.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
REGS=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
files=[HERE/n for n in ['ncm.c','ncm.h','ce-ncm.c','ce-ncm.h','ce-io.h','ntb.c','ntb.h']]+[Path(__file__)]
pins={str(p.relative_to(ROOT)):sha(p) for p in files}
(BUILD/'harness.c').write_text('\n'.join('#include "'+(HERE/n).as_posix()+'"' for n in ['ntb.c','ncm.c','ce-ncm.c'])+'\nCP_CE_IO io;void Entry(void){}\n_Static_assert(sizeof(CP_NCM_PARAMS)==44,"ARM params");\n_Static_assert(sizeof(CP_CE_NCM_STATE)==60,"ARM state");\n')
(BUILD/'imports.s').write_text('.syntax unified\n.arm\n.text\n.global cp_ceio_control\ncp_ceio_control: bx lr\n.global cp_ceio_set_alt\ncp_ceio_set_alt: bx lr\n')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
common=[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-Wall','-Wextra','-Werror']
for cmd in [common+['-c',BUILD/'harness.c','-o',BUILD/'harness.o'],[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-c',BUILD/'imports.s','-o',BUILD/'imports.o'],[zig,'build-exe',BUILD/'harness.o',BUILD/'imports.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',BUILD/'layout.ld','-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')]]:
 r=subprocess.run([str(x) for x in cmd],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
PARAM,WIRE,FRAME,NTB,COUNT,VIEW,PLAN,STATE=0x710000,0x711000,0x720000,0x730000,0x740000,0x741000,0x742000,0x743000
def wire(formats=3,rx=32768,tx=32768,div=4,rem=0,align=4,rxdiv=None,rxrem=None,rxalign=None):
 return struct.pack('<HHIHHHHIHHHH',28,formats,rx,div if rxdiv is None else rxdiv,rem if rxrem is None else rxrem,align if rxalign is None else rxalign,0,tx,div,rem,align,0)
class VM:
 def __init__(self,fault=None,reply=None,io_result=5):
  self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);self.u.mem_map(0x10000,0x500000);self.u.mem_map(0x700000,0x100000)
  for at,data in sections:self.u.mem_write(at,data)
  self.events=[];self.fault=fault;self.reply=wire() if reply is None else reply;self.io_result=io_result
  self.u.hook_add(UC_HOOK_CODE,self.hook)
 def put(self,p,n):self.u.mem_write(p,struct.pack('<I',n))
 def word(self,p):return struct.unpack('<I',self.u.mem_read(p,4))[0]
 def ret(self,r):self.u.reg_write(UC_ARM_REG_R0,r);self.u.reg_write(UC_ARM_REG_PC,self.u.reg_read(UC_ARM_REG_LR))
 def hook(self,u,pc,size,data):
  if pc not in [symbols['cp_ceio_control'],symbols['cp_ceio_set_alt']]:return
  a=[u.reg_read(r) for r in REGS];assert a[0]==symbols['io']
  if pc==symbols['cp_ceio_set_alt']:
   assert a[1]==3 and a[2] in [0,1] and a[3]==1234;event=('alt',a[1],a[2]);dest=None
  else:
   q=struct.unpack('<BBHHH',u.mem_read(a[1],8));sp=u.reg_read(UC_ARM_REG_SP);timeout=self.word(sp);dest=self.word(sp+4)
   assert timeout==1234 and q[3]==2 and a[3]>=q[4]
   payload=bytes(u.mem_read(a[2],q[4])) if q[4] and not q[0]&128 else b''
   event=('control',q,payload)
  self.events.append(event)
  if self.fault==len(self.events):self.ret(self.io_result);return
  if dest:
   if q[0]&128:
    assert q==(0xa1,0x80,0,2,28);u.mem_write(a[2],self.reply);self.put(dest,len(self.reply))
   else:self.put(dest,q[4])
  self.ret(0)
 def call(self,name,*args):
  for reg in REGS:self.u.reg_write(reg,0)
  for reg,n in zip(REGS,args):self.u.reg_write(reg,n)
  for i,n in enumerate(args[4:]):self.put(0x7fff00+i*4,n)
  self.u.reg_write(UC_ARM_REG_SP,0x7fff00);self.u.reg_write(UC_ARM_REG_LR,0x500000)
  self.u.emu_start(symbols[name],0x500000,count=3000000)
  assert self.u.reg_read(UC_ARM_REG_PC)==0x500000,name
  return self.u.reg_read(UC_ARM_REG_R0)
 def params(self,data=None,frame_max=1514):
  data=wire() if data is None else data;self.u.mem_write(WIRE,data);self.u.mem_write(PARAM-8,b'\xa5'*60)
  r=self.call('cp_ncm_parameters',WIRE,len(data),frame_max,PARAM)
  assert bytes(self.u.mem_read(PARAM-8,8))==b'\xa5'*8 and bytes(self.u.mem_read(PARAM+44,8))==b'\xa5'*8
  if r:assert bytes(self.u.mem_read(PARAM,44))==bytes(44)
  return r
 def configure(self,caps=17):
  self.u.mem_write(PLAN,struct.pack('<5I',2,3,1,caps,1514));self.u.mem_write(STATE-8,b'\xa5'*76);self.u.mem_write(STATE,bytes(60))
  r=self.call('cp_ce_ncm_configure',symbols['io'],PLAN,STATE,1234)
  assert bytes(self.u.mem_read(STATE-8,8))==b'\xa5'*8 and bytes(self.u.mem_read(STATE+60,8))==b'\xa5'*8
  if r:assert self.word(STATE+52)==0 and bytes(self.u.mem_read(STATE,44))==bytes(44)
  return r
cases=[];v=VM();assert v.params()==0;assert struct.unpack('<11I',v.u.mem_read(PARAM,44))== (3,16384,32768,4,0,4,4,0,4,1514,0)
for pos,value,width in [(0,27,2),(2,0,2),(2,2,2),(4,0,4),(4,2047,4),(16,0,4),(16,2047,4),(8,0,2),(8,3,2),(8,6,2),(8,65535,2),(10,4,2),(12,0,2),(12,2,2),(14,1,2),(20,0,2),(22,4,2),(24,3,2)]:
 b=bytearray(wire());b[pos:pos+width]=value.to_bytes(width,'little');assert v.params(bytes(b))!=0
for data in [wire()[:n] for n in [0,1,12,27]]+[wire()+b'\0']:
 assert v.params(data)!=0
for frame in [0,13,32741,0xffffffff]:assert v.params(frame_max=frame)!=0
assert v.params(wire(rxalign=16384))==0 and v.word(PARAM+4)==32768
assert v.params(wire(rx=16384,rxalign=16384))!=0
cases.append('Parameter lengths, NTB16 support, minimum block sizes, reserved fields, power-of-two constraints, remainders, frame limits and local bounds')
rng=random.Random(0x4e434d);wire_bytes=0
for i in range(600):
 div=rng.choice([4,8,16,32,64,128,256,512,1024]);rem=rng.randrange(div);align=rng.choice([4,8,16,32,64,128,256,512])
 assert v.params(wire(div=div,rem=rem,align=align))==0
 frame=bytes(rng.randrange(256) for _ in range(rng.randrange(14,1515)));v.u.mem_write(FRAME,frame);v.u.mem_write(NTB-8,b'\xa5'*32784)
 seq=i%65536;assert v.call('cp_ncm_build',PARAM,FRAME,len(frame),seq,NTB,32768,COUNT)==0
 n=v.word(COUNT);b=bytes(v.u.mem_read(NTB,n));ndp=((12+align-1)//align)*align;at=ndp+16
 while (at+14)%div!=rem:at+=1
 block=at+len(frame);expected=bytearray(block+(block%512==0));struct.pack_into('<IHHHH',expected,0,0x484d434e,12,seq,block,ndp)
 struct.pack_into('<IHHHHI',expected,ndp,0x304d434e,16,0,at,len(frame),0);expected[at:at+len(frame)]=frame
 assert b==expected and bytes(v.u.mem_read(NTB-8,8))==b'\xa5'*8 and bytes(v.u.mem_read(NTB+n,8))==b'\xa5'*8
 assert v.call('cp_ncm_parse',PARAM,NTB,n,VIEW)==0 and v.word(VIEW)==1 and v.word(VIEW+12)==at and v.word(VIEW+140)==len(frame)
 wire_bytes+=n
 # The requested capacity is an exact upper bound; errors publish no bytes.
 v.u.mem_write(NTB, b'\xa5'*n);assert v.call('cp_ncm_build',PARAM,FRAME,len(frame),seq,NTB,block-1,COUNT)==3 and v.word(COUNT)==0
 assert bytes(v.u.mem_read(NTB,n))==b'\xa5'*n
cases.append('600 randomized negotiated layouts compared byte-for-byte with an independent Ethernet-payload alignment oracle, roundtrip parsing and untouched capacity refusals')
v=VM();assert v.params()==0;frame=bytes(range(60));v.u.mem_write(FRAME,frame)
assert v.call('cp_ncm_build',PARAM,FRAME,len(frame),65535,NTB,32768,COUNT)==0;n=v.word(COUNT);good=bytes(v.u.mem_read(NTB,n))
for pos,value in [(0,0),(4,0),(10,0xff),(12,0),(20,0xff),(22,0xff),(24,1)]:
 b=bytearray(good);b[pos]=value;v.u.mem_write(NTB,bytes(b));assert v.call('cp_ncm_parse',PARAM,NTB,n,VIEW)!=0 and bytes(v.u.mem_read(VIEW,268))==bytes(268)
v.u.mem_write(NTB,good);v.put(PARAM+16,1);assert v.call('cp_ncm_parse',PARAM,NTB,n,VIEW)!=0
cases.append('Malformed NTH/NDP/data spans and mismatched negotiated receive alignment reject the whole block without publishing frames')
v=VM();assert v.params()==0;v.u.mem_write(FRAME,bytes(482))
assert v.call('cp_ncm_build',PARAM,FRAME,482,65535,NTB,32768,COUNT)==0 and v.word(COUNT)==513
assert v.call('cp_ncm_parse',PARAM,NTB,513,VIEW)==0 and v.word(VIEW+4)==65535
assert v.call('cp_ncm_build',PARAM,FRAME,482,0,NTB,512,COUNT)==0 and v.word(COUNT)==512
assert v.call('cp_ncm_parse',PARAM,NTB,512,VIEW)==0 and v.word(VIEW+4)==0
for length,seq in [(13,0),(1515,0),(482,65536)]:
 v.u.mem_write(NTB,b'\xa5'*2048);assert v.call('cp_ncm_build',PARAM,FRAME,length,seq,NTB,2048,COUNT)!=0 and v.word(COUNT)==0
 assert bytes(v.u.mem_read(NTB,2048))==b'\xa5'*2048
assert v.call('cp_ncm_build',PARAM,FRAME,482,0,FRAME+1,2048,COUNT)==1
assert v.call('cp_ncm_parse',PARAM,NTB,16385,VIEW)==3 and bytes(v.u.mem_read(VIEW,268))==bytes(268)
cases.append('Exact 512-byte block with optional padding versus exact caller capacity, sequence wrap, frame/sequence/receive limits and overlapping frame-output rejection')
v=VM();assert v.configure()==0
expected=[('alt',3,0),('control',(0xa1,0x80,0,2,28),b''),('control',(0x21,0x8a,0,2,0),b''),('control',(0x21,0x84,0,2,0),b''),('control',(0x21,0x86,0,2,4),struct.pack('<I',16384)),('alt',3,1),('control',(0x21,0x43,14,2,0),b'')]
assert v.events==expected and struct.unpack('<4I',v.u.mem_read(STATE+44,16))==(8,0,1,1)
for fail in range(1,8):
 v=VM(fault=fail);assert v.configure()==4 and len(v.events)==fail and v.word(STATE+48)==5 and v.word(STATE+56)==1
 before=bytes(v.u.mem_read(STATE,60));assert v.call('cp_ce_ncm_configure',symbols['io'],PLAN,STATE,1234)==1 and len(v.events)==fail and bytes(v.u.mem_read(STATE,60))==before
v=VM(reply=wire(formats=1));assert v.configure(caps=0)==0 and len(v.events)==4
v=VM(reply=wire()[:27]);assert v.configure()!=0 and len(v.events)==2
v=VM(fault=4,io_result=6);assert v.configure()==4 and v.word(STATE+48)==6
for values in [(256,3,1,17,1514),(2,2,1,17,1514),(2,3,0,17,1514),(2,3,256,17,1514),(2,3,1,256,1514),(2,3,1,17,13)]:
 v=VM();v.u.mem_write(PLAN,struct.pack('<5I',*values));assert v.call('cp_ce_ncm_configure',symbols['io'],PLAN,STATE,1234)==1 and not v.events and bytes(v.u.mem_read(STATE,60))==bytes(60)
for timeout in [0,30001]:
 v=VM();v.u.mem_write(PLAN,struct.pack('<5I',2,3,1,17,1514));assert v.call('cp_ce_ncm_configure',symbols['io'],PLAN,STATE,timeout)==1 and not v.events
cases.append('Actual ARM setup sequence: alt0, GET parameters, optional CRC/format, exact LE input-size payload, alt1, optional filter; every fault stops without retries/readiness or parameters publication')
assert all(sha(ROOT/path)==value for path,value in pins.items())
report=dict(passed=True,compiledARM=True,layoutOracleCases=600,oracleWireBytes=wire_bytes,setupFailureStages=7,cases=cases,
 sourceSHA256=pins,nativeHCDNegotiationTested=False,NCMIPImplemented=False,nativeCarPlaySessionEstablished=False,
 scope='Production C executed as ARM, with explicit class-control/alternate-setting fixtures. No native NCM enumeration, Ethernet/IP interface, phone authentication or physical tests.')
(BUILD/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
