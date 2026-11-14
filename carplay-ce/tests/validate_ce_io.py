"""Execute production CE transfer code as ARM; explicit USB/clock fixtures.
Exercises ownership and packet bytes, not native HCD enumeration or a phone.
"""
from pathlib import Path
import hashlib,json,re,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;BUILD=HERE/'build/io-tests';BUILD.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
REGS=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
source=(HERE/'ce-io.c').read_text()+'\n'+(HERE/'ce-usbd-detach.c').read_text();names=list(dict.fromkeys(re.findall(r'extern\s+[^;\n]*?\b(\w+)\s*\(',source)))
pins={str(p.relative_to(ROOT)):sha(p) for p in [HERE/'ce-io.c',HERE/'ce-io.h',HERE/'ce-usbd-detach.c',HERE/'ce-usbd-detach.h',HERE/'ntb.c',HERE/'ntb.h',Path(__file__),ROOT/'analysis/firmware/os-extracted/fs/Windows/usbd.dll']}
(BUILD/'harness.c').write_text('#include "'+(HERE/'ce-io.c').as_posix()+'"\n#include "'+(HERE/'ce-usbd-detach.c').as_posix()+'"\n#include "'+(HERE/'ntb.c').as_posix()+'"\n'+r'''
CP_CE_IO io;uint8_t frame[1600],ntb[1700];CP_NTB_VIEW view;uint32_t count;
void Entry(void){}
uint32_t Size(void){return sizeof io;}
uint32_t ReadBuffer(void){return (uint32_t)io.rx;}uint32_t WriteBuffer(void){return (uint32_t)io.tx;}
uint32_t ControlBuffer(void){return (uint32_t)io.control;}
uint32_t WriteNtb(uint32_t size){uint32_t n,r=cp_ntb_build(frame,size,42,ntb,sizeof ntb,&n);return r?r:cp_ceio_write(&io,ntb,n,1000);}
uint32_t ReadNtb(void){uint32_t n,r=cp_ceio_read(&io,ntb,sizeof ntb,1000,&n);return r?r:cp_ntb_parse(ntb,n,&view);}
''')
asm=['.syntax unified','.arm','.section .text.api,"ax",%progbits']
for name in names:asm += [f'.global {name}',f'.type {name},%function',f'{name}:','bx lr']
(BUILD/'imports.s').write_text('\n'.join(asm)+'\n')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe';common=[str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm']
def run(args):
 r=subprocess.run([str(a) for a in args],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
run(common+['-O2','-ffreestanding','-fshort-wchar','-fno-builtin','-c',BUILD/'harness.c','-o',BUILD/'harness.o'])
run(common+['-c',BUILD/'imports.s','-o',BUILD/'imports.o'])
run([zig,'build-exe',BUILD/'harness.o',BUILD/'imports.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',BUILD/'layout.ld','-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')])
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
TABLE=0x710000;INPUT=0x720000;OUTPUT=0x730000;COUNT=0x740000;REQUEST=0x740100;EP_IN=0x740200;EP_OUT=0x740210
IN=bytes.fromhex('07058502000200');OUT=bytes.fromhex('07050402000200')
class VM:
 def __init__(self,fault=None,tick=100):
  self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);self.u.mem_map(0x10000,0x500000);self.u.mem_map(0x700000,0x100000)
  for at,data in sections:self.u.mem_write(at,data)
  self.tick=tick;self.fault=fault;self.last_error=0;self.events=[];self.writes=[];self.payload=b'hello from a phone';self.control_reply=b'\0';self.transfer=None;self.next=900;self.pipes=set();self.close_failed=False;self.forced_complete=False;self.cancel_on=None;self.call_counts={}
  self.shims={symbols[n]:n for n in names};self.put(TABLE,172)
  for index,name in {14:'control',16:'alt',23:'open',26:'closepipe',29:'bulk',32:'complete',33:'status',35:'abort',36:'close'}.items():
   at=0x500000+index*4;self.shims[at]=name;self.put(TABLE+index*4,at)
  self.u.mem_write(EP_IN,IN);self.u.mem_write(EP_OUT,OUT);self.u.hook_add(UC_HOOK_CODE,self.hook)
  self.ctx=symbols['io'];self.context_size=self.call('Size');self.rx=self.call('ReadBuffer');self.tx=self.call('WriteBuffer');self.control=self.call('ControlBuffer')
  self.quiesce_on=None
 def put(self,p,v):self.u.mem_write(p,struct.pack('<I',v&0xffffffff))
 def word(self,p):return struct.unpack('<I',self.u.mem_read(p,4))[0]
 def ret(self,v=0):self.u.reg_write(UC_ARM_REG_R0,v&0xffffffff);self.u.reg_write(UC_ARM_REG_PC,self.u.reg_read(UC_ARM_REG_LR))
 def hook(self,u,pc,size,data):
  name=self.shims.get(pc)
  if name is None:return
  a=[u.reg_read(r) for r in REGS];sp=u.reg_read(UC_ARM_REG_SP);tail=[self.word(sp+i*4) for i in range(4)]
  self.call_counts[name]=self.call_counts.get(name,0)+1
  if name==self.cancel_on:self.put(self.ctx+8,1)
  if name==self.quiesce_on:self.put(self.ctx+8,2)
  if name=='GetTickCount':self.ret(self.tick);return
  if name=='Sleep':self.tick=(self.tick+a[0])&0xffffffff;self.ret();return
  if name=='GetLastError':self.ret(self.last_error);return
  if name=='SetLastError':self.last_error=a[0];self.ret();return
  if name=='InterlockedCompareExchange':
   before=self.word(a[0]);
   if before==a[2]:self.put(a[0],a[1])
   self.ret(before);return
  if name=='InterlockedExchange':before=self.word(a[0]);self.put(a[0],a[1]);self.ret(before);return
  if name=='open':
   assert a[0]==11 and self.ctx<=a[1]<=self.ctx+self.context_size-7
   desc=bytes(u.mem_read(a[1],7));assert desc[0:2]==b'\x07\x05';self.events.append(('open',desc))
   if self.fault=='open-first' or (self.fault in ['open-second','open-second-close-fails'] and len(self.pipes)==1):self.ret(0);return
   self.next+=1;self.pipes.add(self.next);self.ret(self.next);return
  if name=='closepipe':
   assert not self.transfer,'pipe closed while a transfer remains owned';assert a[0] in self.pipes;self.events.append(('closepipe',a[0]))
   if self.fault in ['pipe-close-fails','open-second-close-fails']:self.ret(0);return
   self.pipes.remove(a[0]);self.ret(1);return
  if name in ['bulk','control','alt']:
   assert self.transfer is None,'overlapping transfer / ZLP before prior retirement';self.events.append((name,a,tail));self.next+=1
   if self.fault=='issue-fails':self.last_error=123;self.ret(0);return
   if name=='bulk':
    assert a[0] in self.pipes and a[1:3]==[0,0] and tail[2]==0
    length,buffer=tail[:2];assert buffer==(self.rx if a[3]&128 else self.tx);assert a[3] in [0x100,0x380]
    payload=self.payload[:length] if a[3]&128 else bytes(u.mem_read(buffer,length))
    if not a[3]&128:self.writes.append(payload)
   elif name=='control':
    assert a[:3]==[11,0,0] and tail[2]==0;setup=struct.unpack('<BBHHH',u.mem_read(tail[0],8));length=setup[-1];buffer=tail[1]
    assert buffer==(self.control if length else 0);payload=self.control_reply[:length] if setup[0]&128 else bytes(u.mem_read(buffer,length));self.events.append(('setup',setup,payload,a[3]));assert a[3]==0x100|(0x80 if setup[0]&128 else 0)
   else:
    assert a==[11,0,0,0x100];assert tail[:2]==[3,1];length=0;buffer=0;payload=b''
   if a[3]&128 and payload:u.mem_write(buffer,payload)
   self.transfer=dict(handle=self.next,length=length,buffer=buffer,count=len(payload),aborted=False)
   self.ret(self.next);return
  t=self.transfer;assert t and a[0]==t['handle'],('invalid transfer',name,a[0],t)
  if name=='complete':
   pending=self.fault in ['timeout','abort-never','abort-fails','cancel-pending'] and not t['aborted']
   if self.fault in ['abort-never','abort-fails'] and not self.forced_complete:pending=True
   self.ret(not pending);return
  if name=='status':
   count=t['count']
   if self.fault=='oversized-count':count=t['length']+1
   if self.fault=='partial-write':count=max(0,count-1)
   self.put(a[1],count);self.put(a[2],55 if self.fault=='usb-error' else 0);self.events.append(('status',count));self.ret(self.fault!='status-fails');return
  if name=='abort':assert a[1]==0x100;t['aborted']=True;self.events.append(('abort',));self.ret(self.fault!='abort-fails');return
  if name=='close':
   assert t['aborted'] or self.fault not in ['timeout','abort-never','abort-fails'];self.events.append(('close',))
   if self.fault=='transfer-close-fails':self.ret(0);return
   self.transfer=None;self.ret(1);return
  raise AssertionError(name)
 def call(self,name,*args):
  for r,v in zip(REGS,args):self.u.reg_write(r,v&0xffffffff)
  for n,v in enumerate(args[4:]):self.put(0x7fff00+n*4,v)
  self.u.reg_write(UC_ARM_REG_SP,0x7fff00);self.u.reg_write(UC_ARM_REG_LR,0x50fff0);self.u.emu_start(symbols[name],0x50fff0,count=4000000)
  assert self.u.reg_read(UC_ARM_REG_PC)==0x50fff0,('ARM timeout',name)
  return self.u.reg_read(UC_ARM_REG_R0)
 def bind(self,epoch=1):return self.call('cp_ceio_bind',self.ctx,11,TABLE,epoch)
 def open(self):return self.call('cp_ceio_open',self.ctx,EP_IN,EP_OUT)
 def ready(self):assert self.bind()==self.open()==0;return self
 def write(self,raw,timeout=1000):self.u.mem_write(INPUT,raw);return self.call('cp_ceio_write',self.ctx,INPUT,len(raw),timeout)
 def read(self,capacity=512,timeout=1000):
  self.u.mem_write(OUTPUT,b'\xa5'*32768);self.put(COUNT,0xdeadbeef);rc=self.call('cp_ceio_read',self.ctx,OUTPUT,capacity,timeout,COUNT);return rc,self.word(COUNT),bytes(self.u.mem_read(OUTPUT,32768))
 def close(self):return self.call('cp_ceio_close',self.ctx)
 def clean(self):assert not self.transfer and not self.pipes
cases=[]
for boundary in ['bulk','complete','Sleep','status','abort','close']:
 v=VM('timeout' if boundary in ['Sleep','abort'] else None).ready();v.quiesce_on=boundary
 rc,n,raw=v.read();assert rc==(4 if boundary=='close' else 6) and n==0 and raw==b'\xa5'*32768
 v.call('cp_ceio_cancel',v.ctx);assert v.word(v.ctx+8)==2
 if boundary!='close':assert v.transfer is not None
 if boundary in ['bulk','complete','Sleep','status']:assert not any(e[0] in ['abort','close'] for e in v.events)
 v.quiesce_on=None;v.fault=None;v.forced_complete=True;assert v.close()==0;v.clean()
v=VM().ready();v.call('cp_ceio_quiesce',v.ctx);assert v.read()[0]==4 and not v.transfer;assert v.close()==0
cases.append('Early-removal quiescence retains active transfers at six API boundaries, never publishes payload, and ordinary cancellation cannot downgrade the handoff')
v=VM();assert v.bind()==0 and v.bind(2)==6;assert v.close()==0 and v.bind(1)==1 and v.bind(2)==0;assert v.close()==0;v.clean();cases.append('Copied CE table/device/epoch ownership blocks rebind until close and rejects epoch reuse')
for index in [14,16,23,26,29,32,33,35,36]:
 v=VM();v.put(TABLE+index*4,0);assert v.bind()==1 and not v.events
v=VM();v.put(TABLE,147);assert v.bind()==1
cases.append('Short tables and every missing required CE function rejected before IO')
for raw in [b'\0'*7,bytes.fromhex('07050502000200'),bytes.fromhex('07058002000200'),bytes.fromhex('07058503000200'),bytes.fromhex('070585fe000200'),bytes.fromhex('07058502000400'),bytes.fromhex('07059502000200')]:
 v=VM();assert v.bind()==0;v.u.mem_write(EP_IN,raw);assert v.open()==1 and not v.events;assert v.close()==0
cases.append('Invalid endpoint type/direction/number/reserved bits/max-packet rejected before opening pipes')
for fault,rc in [('open-first',3),('open-second',3),('open-second-close-fails',6)]:
 v=VM(fault);assert v.bind()==0 and v.open()==rc;v.fault=None;assert v.close()==0;v.clean()
cases.append('Both partial-open failures close only acquired pipes; failed closure retains ownership for explicit cleanup')
sent=[]
for mps in [8,16,32,64,512]:
 for n in [1,mps-1,mps,mps+1,484,512,1514,32768]:
  v=VM();v.u.mem_write(EP_OUT,OUT[:4]+struct.pack('<H',mps)+OUT[6:]);v.ready();raw=bytes(i%251 for i in range(n));assert v.write(raw)==0
  assert v.writes==[raw]+([b''] if n%mps==0 else []);assert v.close()==0;v.clean();sent.append([mps,n])
cases.append('40 full-byte write vectors across all supported packet sizes include exactly one post-retirement ZLP at boundaries')
for fault in ['partial-write','issue-fails','status-fails','usb-error','oversized-count']:
 v=VM(fault).ready();assert v.write(b'x'*512)==3 and len(v.writes)<=1;assert v.close()==0;v.clean()
cases.append('Partial, oversized, status/error and failed-issue writes fail without ZLP or automatic retry')
for payload in [b'',b'\x00',bytes(range(256))*128]:
 v=VM().ready();v.payload=payload;rc,n,raw=v.read(32768);assert rc==0 and n==len(payload) and raw[:n]==payload and raw[n:]==b'\xa5'*(32768-n);assert v.close()==0
cases.append('Read direction/short-transfer flags, exact bytes, zero/maximum lengths and output bounds verified')
for fault in ['timeout','cancel-pending','status-fails','usb-error','oversized-count','issue-fails','transfer-close-fails']:
 v=VM(fault).ready()
 if fault=='cancel-pending':v.cancel_on='Sleep'
 rc,n,raw=v.read(timeout=10);assert rc==({'timeout':5,'cancel-pending':4,'transfer-close-fails':6}.get(fault,3)) and n==0 and raw==b'\xa5'*32768
 v.fault=None;v.cancel_on=None;assert v.close()==0;v.clean()
cases.append('No read payload escapes timeout, cancellation, IO/status failure, oversized completion or failed transfer closure')
for when in ['bulk','status','close']:
 v=VM().ready();v.cancel_on=when;rc,n,raw=v.read();assert rc==4 and n==0 and raw==b'\xa5'*32768;v.cancel_on=None;assert v.close()==0
cases.append('Cancellation at issue, status and closure boundaries suppresses delivery')
for fault in ['abort-never','abort-fails']:
 v=VM(fault).ready();before=bytes(range(128))*4;assert v.write(before,10)==6;owned=bytes(v.u.mem_read(v.tx,512));events=len(v.events)
 assert v.write(b'other')==6 and v.read()[0]==6 and v.bind(2)==6;assert bytes(v.u.mem_read(v.tx,512))==owned and len(v.events)==events
 assert v.close()==6 and v.call('cp_ceio_reap',v.ctx)==6
 v.forced_complete=True;v.fault=None;assert v.call('cp_ceio_reap',v.ctx)==0;v.clean();assert v.bind(2)==0 and v.close()==0
cases.append('Unresolved/failed abort retains buffers, transfer, pipes and old API; late completion permits explicit reap then new epoch')
v=VM('pipe-close-fails').ready();assert v.close()==6 and v.bind(2)==6;v.fault=None;assert v.call('cp_ceio_reap',v.ctx)==0;v.clean();cases.append('Failed pipe closure retains old binding and is explicitly reaped without losing handles')
v=VM(tick=0xfffffffc).ready();v.fault='timeout';assert v.read(timeout=10)[0]==5 and v.tick<1000;assert v.close()==0;cases.append('Timeout and abort grace handle local tick wrap')
v=VM();assert v.bind()==0;assert v.call('cp_ceio_expose_carplay',v.ctx,1000,COUNT)==0 and v.word(COUNT)==0
assert ('setup',(0xc0,0x52,0,4,1),b'\0',0x180) in v.events
v.control_reply=b'';assert v.call('cp_ceio_expose_carplay',v.ctx,1000,COUNT)==3 and v.word(COUNT)==0xffffffff
v.control_reply=b'\x07';assert v.call('cp_ceio_expose_carplay',v.ctx,1000,COUNT)==0 and v.word(COUNT)==7
assert v.call('cp_ceio_set_alt',v.ctx,3,1,1000)==0;assert v.close()==0;cases.append('Exact upstream vendor exposure request and byte reply; truncated reply fails; alternate setting uses CE table index16')
v=VM();assert v.bind()==0
for setup in [(0,9,6,0,0),(1,11,1,3,0)]:
 v.u.mem_write(REQUEST,struct.pack('<BBHHH',*setup));assert v.call('cp_ceio_control',v.ctx,REQUEST,0,0,1000,COUNT)==1
assert not v.events
v.u.mem_write(INPUT,struct.pack('<I',16384));v.u.mem_write(REQUEST,struct.pack('<BBHHH',0x21,0x86,0,2,4));assert v.call('cp_ceio_control',v.ctx,REQUEST,INPUT,4,1000,COUNT)==0
assert ('setup',(0x21,0x86,0,2,4),struct.pack('<I',16384),0x100) in v.events
assert v.close()==0;cases.append('Raw standard SET_CONFIGURATION/SET_INTERFACE refused; NCM class OUT preserves exact payload and interface index')
v=VM().ready();assert v.call('cp_ceio_write',v.ctx,v.tx,100,1000)==1;assert v.call('cp_ceio_read',v.ctx,v.rx,512,1000,COUNT)==1
assert v.call('cp_ceio_read',v.ctx,OUTPUT,512,1000,v.rx)==1
v.u.mem_write(OUTPUT,b'\xa5'*512);assert v.call('cp_ceio_read',v.ctx,OUTPUT,512,1000,OUTPUT+100)==1 and bytes(v.u.mem_read(OUTPUT,512))==b'\xa5'*512
v.u.mem_write(REQUEST,struct.pack('<BBHHH',0xc0,0x52,0,4,1));setup=bytes(v.u.mem_read(REQUEST,8));assert v.call('cp_ceio_control',v.ctx,REQUEST,INPUT,1,1000,REQUEST)==1 and bytes(v.u.mem_read(REQUEST,8))==setup
for n,t in [(0,1000),(32769,1000),(10,0),(10,30001)]:assert v.call('cp_ceio_write',v.ctx,INPUT,n,t)==1
assert v.call('cp_ceio_set_alt',v.ctx,3,1,1000)==1
assert v.call('cp_ceio_expose_carplay',v.ctx,1000,COUNT)==1
v.put(v.ctx+4,1);assert v.write(b'x')==2;v.put(v.ctx+4,0);assert v.close()==0
cases.append('Internal asynchronous buffers cannot alias caller IO; bad sizes/timeouts, mode changes with open pipes and overlapping worker calls are refused')
v=VM().ready();frame=bytes(range(251))*6;v.u.mem_write(symbols['frame'],frame);assert v.call('WriteNtb',len(frame))==0;block=v.writes[0]
assert block[:4]==b'NCMH';v.payload=block;assert v.call('ReadNtb')==0
view=struct.unpack('<67I',v.u.mem_read(symbols['view'],268));assert view[:2]==(1,42) and bytes(v.u.mem_read(symbols['ntb']+view[3],view[35]))==frame;assert v.close()==0
cases.append('Production NTB builder -> CE bulk write -> read -> production parser preserves an Ethernet frame exactly')
rom=pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/usbd.dll'));base=rom.OPTIONAL_HEADER.ImageBase
table={str(n):hex(struct.unpack('<I',rom.get_data(0xc06360d0-base+n*4,4))[0]) for n in [14,16,23,26,29,32,33,35,36]}
assert table=={'14':'0xc06323e8','16':'0xc0633918','23':'0xc0632248','26':'0xc0633694','29':'0xc0632848','32':'0xc0633038','33':'0xc0633158','35':'0xc0632ee8','36':'0xc0633c0c'},table
assert all(sha(ROOT/p)==value for p,value in pins.items())
report=dict(passed=True,compiledARM=True,sourceSHA256=pins,cases=cases,writeVectors=sent,originalTableAddresses=table,contextBytes=v.context_size,
 USBAPIsAreExplicitFixtures=True,actualHCDEnumerationTested=False,nativeCarPlaySessionEstablished=False,normalAppIntegrated=False,
 scope='Actual CE owned transfer and NTB codec ARM code. USB API, device packets and time are fixtures; device claim, native descriptors, reset/re-enumeration and detach callback lifetime are not supplied by this layer.')
(BUILD/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','writeVectors']},indent=2))
