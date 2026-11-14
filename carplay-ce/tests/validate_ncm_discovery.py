"""Execute descriptor discovery as ARM, including original-cache ABI fixtures.
The USB control API and device-info calls are explicit hooks, not a native HCD.
"""
from pathlib import Path
import hashlib,json,random,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;BUILD=HERE/'build/ncm-discovery-tests';BUILD.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
REGS=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3];ANY=0xffffffff
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
files=[HERE/n for n in ['ncm-discovery.c','ncm-discovery.h','ce-ncm-discovery.c','ce-ncm-discovery.h','ce-cache.c','ce-cache.h','ce-io.h']]+[Path(__file__)]
pins={str(p.relative_to(ROOT)):sha(p) for p in files}
(BUILD/'harness.c').write_text('\n'.join('#include "'+(HERE/n).as_posix()+'"' for n in ['ce-cache.c','ncm-discovery.c','ce-ncm-discovery.c'])+r'''
CP_CE_IO io;extern void*GetInfo(void*);extern void*FindInterface(const void*,uint8_t,uint8_t);
void Entry(void){}void Init(void){io.device=(void*)11;io.api.bytes=172;io.api.fn[12]=(void*)GetInfo;io.api.fn[6]=(void*)FindInterface;}
_Static_assert(sizeof(CP_NCM_FUNCTION)==56,"function ABI");
_Static_assert(sizeof(CP_CE_NCM_DISCOVERY)==100,"discovery ABI");
''')
(BUILD/'imports.s').write_text('.syntax unified\n.arm\n.text\n.global cp_ceio_control\ncp_ceio_control: bx lr\n.global GetInfo\nGetInfo: bx lr\n.global FindInterface\nFindInterface: bx lr\n')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
common=[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-Wall','-Wextra','-Werror']
for cmd in [common+['-c',BUILD/'harness.c','-o',BUILD/'harness.o'],[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-c',BUILD/'imports.s','-o',BUILD/'imports.o'],[zig,'build-exe',BUILD/'harness.o',BUILD/'imports.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',BUILD/'layout.ld','-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')]]:
 r=subprocess.run([str(x) for x in cmd],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
RAW,OUT,ID,D,C,I,E=0x710000,0x720000,0x721000,0x750000,0x751000,0x752000,0x753000
def iface(number,alt,count,klass,sub=0,proto=0):return bytes([9,4,number,alt,count,klass,sub,proto,0])
def endpoint(address,attr=2,size=512,interval=0):return struct.pack('<BBBBHB',7,5,address,attr,size,interval)
def block(control=2,data=3,alt=1,proto=0,caps=17,frame=1514,notify=0x87,inp=0x86,out=5):
 cb=iface(control,0,1 if notify else 0,2,13,proto)+bytes.fromhex('0524001001')+bytes([5,0x24,6,control,data])+struct.pack('<BBBBIHHB',13,0x24,15,4,0,frame,0,0)+bytes([6,0x24,26,0,1,caps])
 if notify:cb+=endpoint(notify,3,16,9)
 return [cb,iface(data,0,0,10,0,proto),iface(data,alt,2,10,0,proto)+endpoint(inp)+endpoint(out)]
def config(blocks,value=6):
 body=b''.join(blocks);numbers={b[2] for b in blocks};return struct.pack('<BBHBBBBB',9,2,9+len(body),len(numbers),value,0,0x80,50)+body
BASE=config(block());OTHER=config([iface(9,0,0,255)],3)
class VM:
 def __init__(self,raw=BASE,fault=None):
  self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);self.u.mem_map(0x10000,0x500000);self.u.mem_map(0x700000,0x100000)
  for at,data in sections:self.u.mem_write(at,data)
  self.raw=raw;self.configs=[OTHER,raw];self.fault=fault;self.events=[];self.gets=0;self.interfaces={}
  for name in ['GetInfo','FindInterface','cp_ceio_control']:self.u.hook_add(UC_HOOK_CODE,self.hook,begin=symbols[name],end=symbols[name])
  self.call('Init');self.native(raw)
 def put(self,p,n):self.u.mem_write(p,struct.pack('<I',n))
 def word(self,p):return struct.unpack('<I',self.u.mem_read(p,4))[0]
 def ret(self,n):self.u.reg_write(UC_ARM_REG_R0,n);self.u.reg_write(UC_ARM_REG_PC,self.u.reg_read(UC_ARM_REG_LR))
 def native(self,raw):
  self.put(D,32);self.u.mem_write(D+4,bytes.fromhex('1201000200000040ac05af12fe7f01020302'));self.put(D+28,C)
  self.put(C,32);self.u.mem_write(C+4,raw[:9]);self.put(C+24,I)
  pos=9;index=0;ep_index=0;current=None
  while pos<len(raw):
   size,kind=raw[pos:pos+2]
   if kind==4:
    current=I+28*index;index+=1;self.put(current,28);self.u.mem_write(current+4,raw[pos:pos+9]);self.put(current+20,E+ep_index*20)
    self.interfaces[(raw[pos+2],raw[pos+3])]=current
   elif kind==5:
    self.put(E+ep_index*20,20);self.u.mem_write(E+ep_index*20+4,raw[pos:pos+7]);ep_index+=1
   pos+=size
  self.put(C+20,index)
 def hook(self,u,pc,size,data):
  a=[u.reg_read(r) for r in REGS]
  if pc==symbols['GetInfo']:
   assert a[0]==11;self.gets+=1
   if self.fault=='identity-changes' and self.gets==2:self.u.mem_write(D+16,b'\0\0')
   self.ret(D);return
  if pc==symbols['FindInterface']:
   assert a[0]==D;self.ret(self.interfaces.get((a[1],a[2]),0));return
  if pc!=symbols['cp_ceio_control']:return
  assert a[0]==symbols['io'];q=struct.unpack('<BBHHH',u.mem_read(a[1],8));sp=u.reg_read(UC_ARM_REG_SP)
  assert self.word(sp)==1234 and q[:2]==(0x80,6) and q[3]==0 and q[2]>>8==2 and a[3]==4096
  self.events.append(q);index=q[2]&255;assert index<len(self.configs);reply=self.configs[index][:q[4]]
  if self.fault==len(self.events):self.ret(5);return
  if self.fault=='retained' and len(self.events)==2:self.ret(6);return
  if self.fault=='short-header' and q[4]==9:reply=reply[:8]
  if self.fault=='short-full' and q[4]!=9:reply=reply[:-1]
  if self.fault=='full-changes' and q[4]!=9:reply=reply[:5]+b'\x07'+reply[6:]
  u.mem_write(a[2],reply);self.put(self.word(sp+4),len(reply));self.ret(0)
 def call(self,name,*args):
  for reg in REGS:self.u.reg_write(reg,0)
  for reg,n in zip(REGS,args):self.u.reg_write(reg,n)
  for index,n in enumerate(args[4:]):self.put(0x7fff00+index*4,n)
  self.u.reg_write(UC_ARM_REG_SP,0x7fff00);self.u.reg_write(UC_ARM_REG_LR,0x500000)
  self.u.emu_start(symbols[name],0x500000,count=2000000);assert self.u.reg_read(UC_ARM_REG_PC)==0x500000,name
  return self.u.reg_read(UC_ARM_REG_R0)
 def pure(self,raw=None,control=ANY,alt=ANY,configuration=6):
  raw=self.raw if raw is None else raw;self.u.mem_write(RAW,raw);self.u.mem_write(OUT-8,b'\xa5'*72)
  r=self.call('cp_ncm_find',RAW,len(raw),configuration,control,alt,OUT)
  assert bytes(self.u.mem_read(OUT-8,8))==b'\xa5'*8 and bytes(self.u.mem_read(OUT+56,8))==b'\xa5'*8
  if r:assert bytes(self.u.mem_read(OUT,56))==bytes(56)
  return r
 def discover(self):
  self.u.mem_write(ID,struct.pack('<6I',0x05ac,0x12af,0x7ffe,6,ANY,ANY));self.u.mem_write(OUT-8,b'\xa5'*116)
  r=self.call('cp_ce_ncm_discover',symbols['io'],ID,OUT,1234)
  assert bytes(self.u.mem_read(OUT-8,8))==b'\xa5'*8 and bytes(self.u.mem_read(OUT+100,8))==b'\xa5'*8
  if r:assert bytes(self.u.mem_read(OUT,88))==bytes(88) and self.word(OUT+96)==0
  return r
cases=[];rng=random.Random(0x434443);v=VM()
for trial in range(300):
 control,data=rng.sample(range(1,256),2);alt=rng.randrange(1,8);proto=rng.randrange(2);caps=rng.randrange(32);frame=rng.choice([576,1500,1514,4096]);inp=0x80|rng.randrange(1,15);out=rng.randrange(1,16);cfg=rng.randrange(1,256)
 parts=block(control,data,alt,proto,caps,frame,notify=0x8f,inp=inp,out=out)
 if trial&1:parts[2]=parts[2][:9]+parts[2][16:]+parts[2][9:16]
 rng.shuffle(parts);raw=config(parts,cfg);assert v.pure(raw,configuration=cfg)==0
 assert struct.unpack('<8I',v.u.mem_read(OUT,32))==(control,data,alt,caps,frame,4,proto,proto)
 assert bytes(v.u.mem_read(OUT+32,21))==endpoint(0x8f,3,16,9)+endpoint(inp)+endpoint(out)
 assert v.pure(raw,control,alt,cfg)==0
cases.append('300 renumbered/reordered functions and endpoint orders/addresses, configuration values, nonzero alternates, protocols0/1, capabilities and MTUs select the union-associated interfaces with copied endpoints')
multi=config(block()+block(7,8,2,notify=0x8f,inp=0x8e,out=13));assert v.pure(multi)==4 and v.pure(multi,7)==0 and v.word(OUT)==7
parts=block();parts.append(iface(3,2,2,10)+endpoint(0x86)+endpoint(5));raw=config(parts)
assert v.pure(raw)==4 and v.pure(raw,2,2)==0 and v.word(OUT+8)==2
assert v.pure(BASE,7)==3 and v.pure(BASE,2,7)==3 and v.pure(BASE,ANY,0)==1
no_notify=config(block(notify=0));assert v.pure(no_notify)==0 and bytes(v.u.mem_read(OUT+32,7))==bytes(7)
cases.append('Multiple functions/usable alternates refuse ambiguity; explicit hints select exactly; missing notification endpoint remains explicitly absent')
for cut in range(len(BASE)):assert v.pure(BASE[:cut])!=0
bad=[]
for offset,value in [(0,8),(1,3),(2,len(BASE)-1),(4,3),(5,7),(9,8),(13,2),(19,0),(24,2),(25,2),(42,0)]:
 raw=bytearray(BASE);raw[offset]=value;bad.append(bytes(raw))
bad += [config(block()+[block()[0]]),config([iface(3,1,2,10)+endpoint(0x86)+endpoint(5)]),config(block(2,2))]
# Duplicate endpoint direction/address; invalid data union or missing functional descriptor.
parts=block();parts[2]=iface(3,1,2,10)+endpoint(0x86)+endpoint(0x86);bad.append(config(parts))
parts=block();parts[0]=parts[0][:14]+parts[0][19:];bad.append(config(parts))
parts=block();parts[0]=parts[0]+bytes.fromhex('06241a000111');bad.append(config(parts))
bad.append(config(block()+[iface(9,0,1,255)+endpoint(0x87,3,16,9)]))
parts=block();second=block(7,3,1,notify=0x8f,inp=0x86,out=5);bad.append(config(parts+[second[0]]))
for index,raw in enumerate(bad):assert v.pure(raw)!=0,index
for _ in range(600):
 raw=bytearray(BASE);raw[rng.randrange(len(raw))]=rng.randrange(256);v.pure(bytes(raw))
assert v.pure(config(block()+[iface(i,0,0,255) for i in range(4,65)]))==0
assert v.pure(config(block()+[iface(i,0,0,255) for i in range(4,66)]))!=0
cases.append('Every prefix truncation, malformed counts/lengths/unions, duplicate functional descriptors/interfaces/endpoints, missing idle alternates, active endpoint collisions and600 deterministic mutations are bounded and fail without partial output')
v=VM();assert v.discover()==0 and struct.unpack('<5I',v.u.mem_read(OUT+80,20))==(1,6,0,3,1)
assert v.events==[(0x80,6,0x200,0,9),(0x80,6,0x201,0,9),(0x80,6,0x201,0,len(BASE))]
for fault in [1,2,3,'retained','identity-changes','short-header','short-full','full-changes']:
 v=VM(fault=fault);assert v.discover()!=0,fault
 if fault in [1,2,3,'retained']:assert v.word(OUT+88)==(6 if fault=='retained' else 5)
for kind in ['identity','active-config','native-bulk','native-notify','native-control']:
 v=VM()
 if kind=='identity':v.u.mem_write(D+16,b'\0\0')
 if kind=='active-config':v.u.mem_write(C+9,b'\x03')
 if kind=='native-bulk':v.u.mem_write(E+20+4+6,b'\x01')
 if kind=='native-notify':v.u.mem_write(E+4+6,b'\x08')
 if kind=='native-control':v.u.mem_write(I+10,b'\x06')
 assert v.discover()!=0,kind
v=VM();v.configs=[BASE,BASE];assert v.discover()!=0 and len(v.events)==2
v=VM();v.configs=[OTHER,BASE[:2]+struct.pack('<H',4097)+BASE[4:]];assert v.discover()==2 and len(v.events)==2
v=VM();v.configs=[OTHER[:2]+struct.pack('<H',65535)+OTHER[4:],BASE];assert v.discover()==0
cases.append('CE wrapper scans headers by configuration value, reads only the selected body, checks identity/active configuration and exact native control/notification/bulk agreement; IO, retained, short, changed and oversized replies refuse metadata')
assert all(sha(ROOT/path)==value for path,value in pins.items())
report=dict(passed=True,compiledARM=True,renumberedLayoutCases=300,mutationCases=600,cases=cases,sourceSHA256=pins,
 nativeHCDDiscoveryTested=False,wholeDeviceOwnershipImplemented=False,NCMIPImplemented=False,
 scope='Production discovery C as ARM with explicit USB control/device-info and native CE object fixtures. No real phone, native HCD session, ownership or IP network claim.')
(BUILD/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
