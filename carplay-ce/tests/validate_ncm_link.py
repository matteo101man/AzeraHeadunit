"""Actual ARM MAC/CDC state and CE MAC-control code; USB controls are fixtures."""
from pathlib import Path
import hashlib,json,random,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;BUILD=HERE/'build/ncm-link-tests';BUILD.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
REGS=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
files=[HERE/n for n in ['ncm-link.c','ncm-link.h','ce-ncm-mac.c','ce-ncm-mac.h','ncm-discovery.h','ce-io.h']]+[Path(__file__)]
pins={str(p.relative_to(ROOT)):sha(p) for p in files}
(BUILD/'harness.c').write_text('\n'.join('#include "'+(HERE/n).as_posix()+'"' for n in ['ncm-link.c','ce-ncm-mac.c'])+'\nCP_CE_IO io;void Entry(void){}\n_Static_assert(sizeof(CP_NCM_LINK)==68,"link ABI");\n_Static_assert(sizeof(CP_CE_NCM_MAC)==24,"MAC ABI");\n')
(BUILD/'imports.s').write_text('.syntax unified\n.arm\n.text\n.global cp_ceio_control\ncp_ceio_control: bx lr\n')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe';common=[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-Wall','-Wextra','-Werror']
for cmd in [common+['-c',BUILD/'harness.c','-o',BUILD/'harness.o'],[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-c',BUILD/'imports.s','-o',BUILD/'imports.o'],[zig,'build-exe',BUILD/'harness.o',BUILD/'imports.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',BUILD/'layout.ld','-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')]]:
 r=subprocess.run([str(x) for x in cmd],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
RAW,OUT,LINK,FUNC=0x710000,0x720000,0x730000,0x740000
MAC=bytes.fromhex('02a0b0c0d0e0')
def string(text):b=text.encode('utf-16le');return bytes([len(b)+2,3])+b
UP=struct.pack('<BBHHH',0xa1,0,1,37,0);DOWN=struct.pack('<BBHHH',0xa1,0,0,37,0)
SPEED=struct.pack('<BBHHHII',0xa1,0x2a,0,37,8,480000000,12000000)
class VM:
 def __init__(self,fault=None,languages=b'\x06\x03\x11\x04\x09\x04',text=None):
  self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);self.u.mem_map(0x10000,0x500000);self.u.mem_map(0x700000,0x100000)
  for at,data in sections:self.u.mem_write(at,data)
  self.fault=fault;self.languages=languages;self.text=string('02A0b0C0d0E0') if text is None else text;self.events=[]
  self.u.hook_add(UC_HOOK_CODE,self.hook,begin=symbols['cp_ceio_control'],end=symbols['cp_ceio_control'])
 def put(self,p,n):self.u.mem_write(p,struct.pack('<I',n))
 def word(self,p):return struct.unpack('<I',self.u.mem_read(p,4))[0]
 def hook(self,u,pc,size,data):
  a=[u.reg_read(r) for r in REGS];q=struct.unpack('<BBHHH',u.mem_read(a[1],8));sp=u.reg_read(UC_ARM_REG_SP)
  assert a[0]==symbols['io'] and self.word(sp)==1234;self.events.append(q)
  r=5 if self.fault==len(self.events) else 0
  if self.fault=='retained' and len(self.events)==2:r=6
  if not r:
   reply=self.languages if q==(0x80,6,0x300,0,254) else MAC if q==(0xa1,0x81,0,37,6) else self.text
   assert a[3]==254 and len(reply)<=q[-1];u.mem_write(a[2],reply);self.put(self.word(sp+4),len(reply))
  u.reg_write(UC_ARM_REG_R0,r);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
 def call(self,name,*args):
  for reg in REGS:self.u.reg_write(reg,0)
  for reg,n in zip(REGS,args):self.u.reg_write(reg,n)
  for i,n in enumerate(args[4:]):self.put(0x7fff00+i*4,n)
  self.u.reg_write(UC_ARM_REG_SP,0x7fff00);self.u.reg_write(UC_ARM_REG_LR,0x500000)
  self.u.emu_start(symbols[name],0x500000,count=300000);assert self.u.reg_read(UC_ARM_REG_PC)==0x500000,name
  return self.u.reg_read(UC_ARM_REG_R0)
 def mac(self,raw):
  self.u.mem_write(RAW,raw);self.u.mem_write(OUT-8,b'\xa5'*22);r=self.call('cp_ncm_mac_string',RAW,len(raw),OUT)
  assert bytes(self.u.mem_read(OUT-8,8))==b'\xa5'*8 and bytes(self.u.mem_read(OUT+6,8))==b'\xa5'*8
  if r:assert bytes(self.u.mem_read(OUT,6))==bytes(6)
  return r
 def reset(self,epoch=7):
  self.u.mem_write(LINK-8,b'\xa5'*84);assert self.call('cp_ncm_link_reset',LINK,37,epoch)==0
 def feed(self,data,epoch=7,now=100):
  self.u.mem_write(RAW,data);r=self.call('cp_ncm_link_feed',LINK,epoch,RAW,len(data),now)
  assert bytes(self.u.mem_read(LINK-8,8))==b'\xa5'*8 and bytes(self.u.mem_read(LINK+68,8))==b'\xa5'*8
  return r
 def state(self):return struct.unpack('<13I',self.u.mem_read(LINK,52))
 def readmac(self,index=4,caps=17):
  self.u.mem_write(FUNC,struct.pack('<8I',37,38,1,caps,1514,index,0,0)+bytes(24));self.u.mem_write(OUT-8,b'\xa5'*40)
  r=self.call('cp_ce_ncm_read_mac',symbols['io'],FUNC,OUT,1234)
  assert bytes(self.u.mem_read(OUT-8,8))==b'\xa5'*8 and bytes(self.u.mem_read(OUT+24,8))==b'\xa5'*8
  if r:assert self.word(OUT)==0 and bytes(self.u.mem_read(OUT+16,6))==bytes(6)
  return r
cases=[];v=VM();rng=random.Random(0x4e434d4c)
for _ in range(400):
 mac=bytes([rng.randrange(128)*2])+bytes(rng.randrange(256) for _ in range(5));text=mac.hex();text=''.join(c.upper() if rng.randrange(2) else c for c in text)
 assert v.mac(string(text+('\0' if rng.randrange(2) else '')))==0 and bytes(v.u.mem_read(OUT,6))==mac
for raw in [string('000000000000'),string('FFFFFFFFFFFF'),string('01a0b0c0d0e0'),string('02A0b0C0d0EG'),string('02a0b0c0d0e'),string('02a0b0c0d0e00'),string('02a0b0c0d0e0\0\0'),string('02a0b0c0d0é0'),b'\0\3']:
 assert v.mac(raw)==1
for raw,expected in [(b'\x06\x03\x11\x04\x09\x04',0x409),(b'\x04\x03\x11\x04',0x411)]:
 v.u.mem_write(RAW,raw);assert v.call('cp_ncm_language',RAW,len(raw),OUT)==0 and v.word(OUT)==expected
for raw in [b'\x02\x03',b'\x04\x03\0\0',b'\x06\x03\x09\x04\x09\x04',b'\x05\x03\x09\x04\0']:
 v.u.mem_write(RAW,raw);assert v.call('cp_ncm_language',RAW,len(raw),OUT)==1 and v.word(OUT)==0
cases.append('400 mixed-case UTF16 MAC vectors, optional NUL, multicast/zero/bad Unicode refusal, advertised language selection and malformed language lists')
for cut in range(17):
 v.reset();assert v.feed(SPEED[:cut]) in [0,2,3]
 if cut<16:assert v.feed(SPEED[cut:],now=101)==0
 assert v.state()[5:11]==(0,0,1,480000000,12000000,1)
v.reset();assert v.feed(UP+SPEED+DOWN)==0 and v.state()[5:11]==(1,0,0,0,0,3)
v.reset();assert v.feed(UP)==0;before=v.state();assert v.call('cp_ncm_link_tick',LINK,7,50000)==0 and v.state()==before
snapshot=bytes(v.u.mem_read(LINK,68));assert v.feed(DOWN,epoch=6)==4 and bytes(v.u.mem_read(LINK,68))==snapshot
v.reset();assert v.feed(SPEED[:8],now=0xfffffff0)==2
assert v.call('cp_ncm_link_tick',LINK,7,0x100)==0 and v.call('cp_ncm_link_tick',LINK,7,0x500)==1 and v.state()[5:10]==(0,0,0,0,0)
for pos,value in [(0,0x81),(2,2),(4,38),(6,1)]:
 v.reset();bad=bytearray(UP);bad[pos]=value;assert v.feed(UP+bytes(bad))==1 and v.state()[5:11]==(0,0,0,0,0,0)
v.reset();unknown=struct.pack('<BBHHH',0xa1,0x77,0,37,3)+b'abc';assert v.feed(unknown+UP)==0 and v.state()[5:8]==(1,1,0) and v.state()[11]==1
v.reset();assert v.feed(SPEED[:9])==2;assert v.call('cp_ncm_link_reset',LINK,37,8)==0 and v.feed(SPEED[9:],epoch=7)==4 and v.state()[2]==0
for _ in range(600):
 v.reset();b=bytearray(SPEED);b[rng.randrange(len(b))]=rng.randrange(256);v.feed(bytes(b));s=v.state();assert s[2]<s[3]<=16 and s[5] in [0,1] and s[6] in [0,1] and s[7] in [0,1]
cases.append('Every speed-fragment boundary, batched notifications, atomic malformed-call refusal, unknown reports, epoch rejection/reset,1000ms partial expiry including clock wrap, idle channel preserves link state and600 bounded mutations')
v=VM();assert v.readmac()==0 and v.events==[(0x80,6,0x300,0,254),(0x80,6,0x304,0x409,254)] and bytes(v.u.mem_read(OUT+16,6))==MAC
v=VM(languages=b'\x04\x03\x11\x04');assert v.readmac()==0 and v.events[-1][3]==0x411
v=VM();assert v.readmac(index=0,caps=2)==0 and v.word(OUT+12)==1 and len(v.events)==1
v=VM();assert v.readmac(index=0,caps=0)==6 and not v.events
for fault in [1,2,'retained']:
 v=VM(fault=fault);assert v.readmac()==5 and v.word(OUT+8)==(6 if fault=='retained' else 5) and len(v.events)==(2 if fault=='retained' else fault)
v=VM(text=string('000000000000'));assert v.readmac()==1
cases.append('CE control wrapper requests LANGIDs and reported MAC, supports declared GET_NET_ADDRESS fallback and never publishes MAC/language after short/malformed/failed/retained IO')
assert all(sha(ROOT/path)==value for path,value in pins.items())
report=dict(passed=True,compiledARM=True,macVectors=400,notificationMutations=600,cases=cases,sourceSHA256=pins,nativeInterruptTested=False,
 scope='Production MAC and notification C as ARM; CE control APIs are explicit fixtures. No native interrupt, IP interface or phone session established.')
(BUILD/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
