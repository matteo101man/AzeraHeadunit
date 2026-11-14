"""ARM tests of the production CE frame bridge, scatter/gather and OID bounds.
Native NDIS/TCPIP evidence is separate in run_ce_net_native.py.
"""
from pathlib import Path
import hashlib,json,re,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;BUILD=HERE/'build/net-arm';BUILD.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
REGS=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
pins={str(p.relative_to(ROOT)):sha(p) for p in [HERE/'ce-net.c',HERE/'ce-net.h',Path(__file__)]}
(BUILD/'harness.c').write_text('#include "'+(HERE/'ce-net.c').as_posix()+'"\nvoid Seed(CP_NET_SHARED*s){cpn_zero(&a,sizeof a);a.shared=s;a.mutex=(void*)11;a.epoch=23;a.lookahead=1500;cpn_copy(a.mac,s->mac,6);}\nint TestPut(CP_NET_RING*r,const void*f,uint32_t n){return cpn_put(r,f,n); }\nvoid Entry(void){}\n')
names=re.findall(r'extern\s+[^;\n]*?\b(\w+)\s*\(', (HERE/'ce-net.h').read_text())
names+=['TestIndicate','TestStatus','TestLink','TestLinkComplete']
with (BUILD/'harness.c').open('a') as f:f.write('''
extern void TestIndicate(CPNH,CPNH*,uint32_t);
extern void TestStatus(CPNH,uint32_t);
extern void TestLink(CPNH,uint32_t,void*,uint32_t);
extern void TestLinkComplete(CPNH);
uint32_t StopAddress(void){return (uint32_t)&a.stop;}
void SeedWorker(CPNH m,CPNH p,CPNH b){a.miniport=m;a.packet=p;a.buffer=b;a.event=(void*)12;a.filter=0x20;a.link=1;
 ((CP_NDIS_BUFFER*)b)->data=a.receive;*(void**)((uint8_t*)m+0x108)=TestIndicate;
 a.packet_status=TestStatus;a.indicate_status=TestLink;a.status_complete=TestLinkComplete;}
''')
(BUILD/'imports.s').write_text('.syntax unified\n.arm\n.text\n'+'\n'.join('.global '+n+'\n'+n+': bx lr' for n in names)+'\n')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe';common=[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-fshort-wchar','-ffreestanding','-fno-builtin']
for cmd in [common+['-c',BUILD/'harness.c','-o',BUILD/'harness.o'],common+['-c',BUILD/'imports.s','-o',BUILD/'imports.o'],[zig,'build-exe',BUILD/'harness.o',BUILD/'imports.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',BUILD/'layout.ld','-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')]]:
 r=subprocess.run([str(x) for x in cmd],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
SHARED,RING,FRAME,OUT,WRITTEN,NEEDED,PACKET,B1,B2=0x710000,0x710048,0x730000,0x740000,0x741000,0x741004,0x742000,0x743000,0x743020
class VM:
 def __init__(self):
  self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);self.u.mem_map(0x10000,0x100000);self.u.mem_map(0x700000,0x100000)
  for at,data in sections:self.u.mem_write(at,data)
  self.clock=10000;self.lock_result=0;self.releases=0;self.worker=False;self.wakes=0;self.received=[];self.statuses=[];self.yields=0;self.u.hook_add(UC_HOOK_CODE,self.hook)
  self.u.mem_write(SHARED,struct.pack('<6I8s',0x4e435041,48728,1,23,1,self.clock,b'\x02\0\0\0\0\x02\0\0'))
  self.call('Seed',SHARED)
 def put(self,p,*n):self.u.mem_write(p,struct.pack('<'+'I'*len(n),*n))
 def word(self,p):return struct.unpack('<I',self.u.mem_read(p,4))[0]
 def hook(self,u,pc,size,data):
  for name in names:
   if pc!=symbols[name]:continue
   if name=='WaitForSingleObject':
    handle=u.reg_read(UC_ARM_REG_R0)
    if self.worker and handle==12:
     self.wakes+=1;value=0
     if self.wakes==2:self.put(self.stop,1)
    else:assert handle==11;value=self.lock_result
   elif name=='ReleaseMutex':self.releases+=1;value=1
   elif name=='GetTickCount':value=self.clock
   elif name=='Sleep':assert self.worker and u.reg_read(UC_ARM_REG_R0)==0;self.yields+=1;value=0
   elif name=='TestStatus':assert u.reg_read(UC_ARM_REG_R1)==0xc000009a;self.statuses.append(u.reg_read(UC_ARM_REG_R0));value=0
   elif name=='TestIndicate':
    assert u.reg_read(UC_ARM_REG_R2)==1
    packet=self.word(u.reg_read(UC_ARM_REG_R1));buffer=self.word(packet+8);assert self.word(packet+12)==buffer and self.statuses[-1]==packet
    assert self.word(buffer)==0 and self.u.mem_read(packet+28,1)==b'\0'
    self.received.append(bytes(u.mem_read(self.word(buffer+4),self.word(buffer+8))));value=0
   else:raise AssertionError('Unexpected OS call: '+name)
   u.reg_write(UC_ARM_REG_R0,value);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR));return
 def call(self,name,*args):
  for reg in REGS:self.u.reg_write(reg,0)
  for reg,n in zip(REGS,args):self.u.reg_write(reg,n)
  sp=0x7ff000
  for i,n in enumerate(args[4:]):self.put(sp+4*i,n)
  self.u.reg_write(UC_ARM_REG_SP,sp);self.u.reg_write(UC_ARM_REG_LR,0x500000)
  self.u.emu_start(symbols[name],0x500000,count=2000000);assert self.u.reg_read(UC_ARM_REG_PC)==0x500000,name
  return self.u.reg_read(UC_ARM_REG_R0)
 def query(self,oid,n=4):
  self.u.mem_write(OUT,b'\xa5'*256);r=self.call('cpn_query',0,oid,OUT,n,WRITTEN,NEEDED)
  return r,self.word(WRITTEN),self.word(NEEDED),bytes(self.u.mem_read(OUT,256))
 def set(self,oid,data):self.u.mem_write(FRAME,data);return self.call('cpn_set',0,oid,FRAME,len(data),WRITTEN,NEEDED)
cases=[]
x=VM();oracle=[]
for i in range(500):
 frame=bytes([i%256])*((i*13)%1501+14);x.u.mem_write(FRAME,frame)
 if i%3 or not oracle:
  ok=x.call('TestPut',RING,FRAME,len(frame));assert ok==(len(oracle)<16)
  if ok:oracle.append(frame)
 else:
  n=x.call('cpn_get',RING,OUT);expected=oracle.pop(0);assert n==len(expected) and bytes(x.u.mem_read(OUT,n))==expected
while oracle:
 expected=oracle.pop(0);n=x.call('cpn_get',RING,OUT);assert n==len(expected) and bytes(x.u.mem_read(OUT,n))==expected
assert x.call('cpn_get',RING,OUT)==0
for n in [0,13,1515,65535]:assert x.call('TestPut',RING,FRAME,n)==0
x.put(RING,0xfffffff8,0xfffffff8)
for i in range(16):assert x.call('TestPut',RING,FRAME,14)==1
assert x.word(RING+4)==8 and not x.call('TestPut',RING,FRAME,14)
for i in range(16):assert x.call('cpn_get',RING,OUT)==14
x.put(RING,0,17);assert not x.call('cpn_get',RING,OUT) and not x.call('TestPut',RING,FRAME,14)
cases.append('500 independent FIFO operations, capacity, no overwrite, invalid lengths, counter wrap and corrupt queue refusal')
x=VM();frame=bytes(range(100));x.u.mem_write(FRAME,frame);x.put(PACKET+8,B1);x.put(B1,B2,FRAME,37);x.put(B2,0,FRAME+37,63)
assert x.call('cpn_send',0,PACKET,0)==0 and x.word(RING+4)==1
x.u.mem_write(FRAME,b'\xff'*100);assert x.call('cpn_get',RING,OUT)==100 and bytes(x.u.mem_read(OUT,100))==frame
for fault,status in [('full',0xc000009a),('cycle',0xc0010014),('oversize',0xc0010014),('short',0xc0010014),('offline',0xc0010011),('epoch',0xc0010011),('stale',0xc0010011),('busy',0xc000009a),('abandoned',0xc000009a)]:
 x=VM();x.put(PACKET+8,B1);x.put(B1,0,FRAME,100)
 if fault=='full':x.put(RING,0,16)
 if fault=='cycle':x.put(B1,B1,FRAME,14)
 if fault=='oversize':x.put(B1,0,FRAME,1515)
 if fault=='short':x.put(B1,0,FRAME,13)
 if fault=='offline':x.put(SHARED+16,0)
 if fault=='epoch':x.put(SHARED+12,24)
 if fault=='stale':x.clock+=3001
 if fault=='busy':x.lock_result=258
 if fault=='abandoned':x.lock_result=128
 before=x.word(RING+4);assert x.call('cpn_send',0,PACKET,0)==status,fault;assert x.word(RING+4)==before
 if fault=='abandoned':assert x.releases==1
cases.append('CE scatter/gather packets are copied before synchronous completion; full/busy/stale/epoch/offline/cycle/length failures never publish a frame')
x=VM()
for oid,expected in [(0x10106,1500),(0x10111,1514),(0x10113,15),(0x10114,0)]:
 status,w,n,data=x.query(oid);assert (status,w,n)==(0,4,0) and struct.unpack('<I',data[:4])[0]==expected and data[4:]==b'\xa5'*252
status,w,n,data=x.query(0x1010102,5);assert (status,w,n)==(0xc0010016,0,6) and data==b'\xa5'*256
status,w,n,data=x.query(0x10110,2);assert (status,w,n)==(0,2,0) and data[:2]==b'\0\x04' and data[2:]==b'\xa5'*254
assert x.query(0xdeadbeef)[0]==0xc00000bb
assert x.set(0x1010e,struct.pack('<I',0x100))==0xc00000bb
assert x.set(0x1010e,b'\x01')==0xc0010014
assert x.set(0x1010f,struct.pack('<I',1501))==0xc0010015
assert x.set(0x1010103,b'bad')==0xc0010014
assert x.set(0x1010103,b'\x01\0\x5e\0\0\x01')==0
for filt,frame,accepted in [(1,b'\x02\0\0\0\0\x02',1),(1,b'\xff'*6,0),(8,b'\xff'*6,1),(2,b'\x01\0\x5e\0\0\x01',1),(2,b'\x01\0\x5e\0\0\x02',0),(4,b'\x01\0\x5e\0\0\x02',1),(32,b'\x02\0\0\0\0\x09',1)]:
 assert x.set(0x1010e,struct.pack('<I',filt))==0;x.u.mem_write(FRAME,frame);assert x.call('cpn_accept',FRAME)==accepted
x.clock+=3001;assert struct.unpack('<I',x.query(0x10114)[3][:4])[0]==1
cases.append('OID byte counts and output sentinels, unsupported values, MAC/version, directed/broadcast/multicast/promiscuous filtering and heartbeat link expiry')
x=VM();expected=[];rx=SHARED+72+24328
for i in range(16):
 frame=bytes([i+1])*(14+i*50);x.u.mem_write(FRAME,frame);assert x.call('TestPut',rx,FRAME,len(frame));expected.append(frame)
x.call('SeedWorker',0x750000,0x751000,0x752000);x.stop=x.call('StopAddress');x.worker=True
x.call('cpn_worker',0);assert x.received==expected and x.wakes==2 and x.yields==1 and len(x.statuses)==16
assert x.word(rx)==x.word(rx+4)==16 and x.word(SHARED+52)==16
cases.append('One coalesced wake drains all 16 receive frames without per-frame sleeps, uses synchronous RESOURCES indications, yields once and stops before another indication')
report=dict(passed=True,compiledARM=True,producerSHA256=sha(Path(__file__)),sourceSHA256=pins,cases=cases,scope='Production ARM bridge and miniport callbacks with explicit mutex/time fixtures; native NDIS proof is separate.')
(BUILD/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
