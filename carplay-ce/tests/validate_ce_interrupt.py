"""Extend the full owned-IO ARM fixture suite with actual interrupt-mode calls."""
from pathlib import Path
import hashlib,json,struct
import validate_ce_io as base
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;BUILD=HERE/'build/interrupt-tests';BUILD.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
pins={str(p.relative_to(ROOT)):sha(p) for p in [HERE/'ce-io.c',HERE/'ce-io.h',Path(__file__),Path(base.__file__),ROOT/'analysis/firmware/os-extracted/fs/Windows/usbd.dll']}
DESC=bytes.fromhex('07058703100009')
class VM(base.VM):
 def __init__(self,*args,**kwargs):
  super().__init__(*args,**kwargs);self.interrupt_calls=0;self.put(base.TABLE+30*4,0x500000+30*4);self.shims[0x500000+30*4]='interrupt'
 def hook(self,u,pc,size,data):
  if self.shims.get(pc)=='interrupt':
   self.interrupt_calls+=1;self.shims[pc]='bulk'
   try:super().hook(u,pc,size,data)
   finally:self.shims[pc]='interrupt'
  else:super().hook(u,pc,size,data)
 def irqready(self):
  assert self.bind()==0;self.u.mem_write(base.EP_IN,DESC);assert self.call('cp_ceio_open_interrupt',self.ctx,base.EP_IN)==0;return self
 def irqread(self,cap=16,timeout=1000):
  self.u.mem_write(base.OUTPUT,b'\xa5'*32768);self.put(base.COUNT,99)
  r=self.call('cp_ceio_interrupt_read',self.ctx,base.OUTPUT,cap,timeout,base.COUNT)
  return r,self.word(base.COUNT),bytes(self.u.mem_read(base.OUTPUT,32768))
cases=[];v=VM().irqready();v.payload=bytes.fromhex('a100010002000000');r,n,data=v.irqread();assert r==0 and n==8 and data[:8]==v.payload and data[8:]==b'\xa5'*(32768-8) and v.interrupt_calls==1
assert v.read()[0]==7 and v.write(b'x')==7;assert v.close()==0;v.clean();cases.append('Dedicated interrupt mode calls original function30 and only publishes a closed successful IN transfer; bulk operations refuse mode2')
for fault,expected in [('timeout',5),('usb-error',3),('oversized-count',3),('status-fails',3),('transfer-close-fails',6),('abort-never',6)]:
 v=VM(fault).irqready();r,n,data=v.irqread(timeout=20);assert r==expected and n==0 and data==b'\xa5'*32768
 if expected==6:v.fault=None;v.forced_complete=True;v.call('cp_ceio_cancel',v.ctx);assert v.call('cp_ceio_reap',v.ctx)==0
 else:assert v.close()==0
 v.clean()
cases.append('Timeout, USB/status/count errors and unresolved abort/closure publish no data and preserve owned buffers/handles until explicit reap')
for raw in [bytes.fromhex('07050703100009'),bytes.fromhex('07058702100009'),bytes.fromhex('07058003100009'),bytes.fromhex('07059703100009'),bytes.fromhex('07058703000009'),bytes.fromhex('07058703100000'),bytes.fromhex('07058703001809')]:
 v=VM();assert v.bind()==0;v.u.mem_write(base.EP_IN,raw);assert v.call('cp_ceio_open_interrupt',v.ctx,base.EP_IN)==1 and not v.pipes;assert v.close()==0
v=VM();v.put(base.TABLE+30*4,0);assert v.bind()==0;v.u.mem_write(base.EP_IN,DESC);assert v.call('cp_ceio_open_interrupt',v.ctx,base.EP_IN)==1;assert v.close()==0
v=VM().ready();assert v.irqread()[0]==7;assert v.close()==0
v=VM().irqready()
for cap,timeout in [(0,1000),(1025,1000),(16,0),(16,30001)]:assert v.irqread(cap,timeout)[0]==1
assert v.close()==0;cases.append('Descriptor type/direction/number/packet/interval checks, missing function30, mode crossover and bounded capacity/timeouts refuse before IO')
rom=base.pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/usbd.dll'));address=struct.unpack('<I',rom.get_data(0x60d0+30*4,4))[0];assert address==0xc0632a28
assert all(sha(ROOT/p)==value for p,value in pins.items())
report=dict(passed=True,compiledARM=True,cases=cases,originalInterruptAPI=hex(address),sourceSHA256=pins,USBAPIsAreExplicitFixtures=True,nativeHCDInterruptTested=False,contextBytes=69884)
(BUILD/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
