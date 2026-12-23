"""Execute the actual CE USB DLL's optional Wi-Fi service in Unicorn.
CE handles, scheduling and USB completion are explicit fixtures, not real radios.
"""
from pathlib import Path
import contextlib,importlib.util,io,json,struct,zlib,hashlib
ROOT=Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location('driver',ROOT/'phone-bridge/tests/driver_arm_test.py')
base=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(base)
spec=importlib.util.spec_from_file_location('wire',ROOT/'phone-bridge/tools/wifi_control.py')
wire=importlib.util.module_from_spec(spec);spec.loader.exec_module(wire)

def status(revision=1,count=2):
 p=bytearray(32);p[:8]=b'AZWS\1\1'+bytes((count,0));struct.pack_into('<I',p,24,revision);struct.pack_into('<I',p,28,zlib.crc32(p[:28]));return bytes(p)
def ap(index,revision):
 name=f'net-{revision}-{index}'.encode();p=bytearray(48);p[:9]=b'AZWA\1\3\6\xd8'+bytes((len(name),));p[12:12+len(name)]=name;struct.pack_into('<I',p,44,zlib.crc32(p[:44]));return bytes(p)

class VM(base.VM):
 def __init__(self,case):
  self.case=case;self.radio=[];self.closed=[];self.sent=False;self.revision=1;self.snapshots=[];self.command=wire.packet(2,b'lab',b'12345678',99)
  super().__init__('good');self.wifi=0x730000
 def hook(self,u,a,size,ctx):
  if a==0x50fff0:return super().hook(u,a,size,ctx)
  name=self.shims[a]
  v=[u.reg_read(r) for r in base.REGS]+list(struct.unpack('<4I',u.mem_read(u.reg_read(base.UC_ARM_REG_SP),16)))
  r=None
  if name=='vendor':
   req=struct.unpack('<BBHHH',u.mem_read(v[4],8))
   if req[1] in (0x44,0x45,0x46):
    self.req=req;self.expected=req[4];self.radio.append(req);self.aborted=False;r=20
    assert req[4]<=64,('2.0.8: no multi-packet control transfer',req)
    if req[1]!=0x45 or req[2]<=1:self.dma=v[5]
    if req[1]==0x44:
     p=status(self.revision)
     if self.case=='legacy':p=b'\0'*32
     if self.case=='corrupt-status':p=p[:-1]+bytes((p[-1]^1,))
     if self.case=='bad-count':p=bytearray(p);p[6]=9;struct.pack_into('<I',p,28,zlib.crc32(p[:28]));p=bytes(p)
     u.mem_write(v[5],p)
    elif req[1]==0x46:
     if self.case=='revision' and self.revision==1 and req[2]==1:self.revision=2
     p=ap(req[2],self.revision)
     if self.case=='corrupt-ap':p=p[:-1]+bytes((p[-1]^1,))
     u.mem_write(v[5],p)
    else:   # the 112-byte command as chunks 1 (64 bytes) and 2 (48 bytes), in order
     assert req[2] in (1,2) and req[4]==(64 if req[2]==1 else 48),req
     if req[2]==1:self.cmd_parts=b'';self.transmitted=bytes(u.mem_read(v[5],112));assert self.transmitted==self.command
     else:assert len(self.cmd_parts)==64
     self.cmd_parts+=bytes(u.mem_read(v[5],req[4]))
     if req[2]==2:assert self.cmd_parts==self.command
    if self.case=='short-status' and req[1]==0x44:self.expected-=1
  elif name=='complete' and getattr(self,'req',(0,0))[1]==0x44:
   if self.case=='stuck':r=0
   elif self.case=='cancel-status':r=int(self.aborted)
  elif name=='MapViewOfFile' and v[0]==13 and self.case=='mapping-failure':r=0
  elif name=='close':
   self.closed.append(getattr(self,'req',(0,0)))
   if self.case=='command-close-failure' and self.req[1]==0x45:r=0
  if r is not None:
   u.reg_write(base.UC_ARM_REG_R0,r);u.reg_write(base.UC_ARM_REG_PC,u.reg_read(base.UC_ARM_REG_LR));return
  super().hook(u,a,size,ctx)
  if name=='vendor' and self.req[1]==0x40 and self.case=='no-phone':
   u.mem_write(v[5]+6,b'\0')
  if name=='Sleep':
   snapshot=bytes(u.mem_read(0x730000,572));self.snapshots.append(snapshot)
   if self.case in ('command','invalid-command','command-close-failure') and not self.sent and self.get(0x730000+12)==2:
    p=self.command if self.case!='invalid-command' else self.command[:-1]+bytes((self.command[-1]^1,))
    u.mem_write(0x730000+460,p);self.put(0x730000+32,99);self.put(0x730000+24,1);self.sent=True
   if self.case=='revision' and self.tick>1700:self.put(self.stopaddr,0)
   if self.case=='revision' and self.tick>3200:self.put(self.stopaddr,1)

cases=[]
for case in ['normal','no-phone','legacy','corrupt-status','bad-count','short-status','corrupt-ap','revision','command','invalid-command','command-close-failure','cancel-status','stuck','mapping-failure']:
 v=VM(case);assert v.attach()==1;v.call(v.worker,[0])
 if case=='mapping-failure':assert not v.radio and 0x42 in v.calls
 elif case=='stuck':
  assert v.get(v.mail+12)==3
  assert 'abort' in v.calls and v.attach()==0
  assert all(r[1]!=0x44 for r in v.closed) and bytes(v.u.mem_read(v.dma,32))==status(1)
 elif case=='command-close-failure':
  assert v.transmitted==v.command and v.get(v.mail+12)==3 and v.get(v.mail+16)==0x1007
  assert bytes(v.u.mem_read(v.dma,112))==v.command and v.radio[-1][1]==0x45 and v.attach()==0
  assert not any(v.u.mem_read(v.wifi+460,112))
 elif case in ('legacy','corrupt-status','bad-count','short-status','cancel-status'):
  assert len(v.radio)==1 and 0x42 in v.calls,case
  assert any(struct.unpack_from('<I',s,12)[0]==3 for s in v.snapshots),case
 elif case=='corrupt-ap':
  assert all(struct.unpack_from('<I',s,36)[0]==0 for s in v.snapshots)
 else:
  assert any(struct.unpack_from('<I',s,36)[0]==2 for s in v.snapshots),case
  for s in v.snapshots:
   count=struct.unpack_from('<I',s,36)[0]
   if count:
    revision=struct.unpack_from('<I',s,40)[0]
    assert count==2
    assert s[76:124]==ap(0,revision) and s[124:172]==ap(1,revision),(case,revision)
  if case=='no-phone':assert 0x41 not in v.calls and 0x43 not in v.calls
  if case=='command':
   assert v.transmitted==v.command and [r[2] for r in v.radio if r[1]==0x45]==[1,2]
   assert any(struct.unpack_from('<I',s,28)[0]==1 for s in v.snapshots)
   assert bytes(v.u.mem_read(v.wifi+460,112))==b'\0'*112
  if case=='invalid-command':assert v.sent and not any(r[1]==0x45 for r in v.radio)
  if case=='revision':assert any(struct.unpack_from('<I',s,40)[0]==2 for s in v.snapshots)
 if case not in ('stuck','command-close-failure'):
  old=v.get(v.wifi+8);attached=v.attach();assert attached==1,(case,'reattach',attached)
  if case!='mapping-failure':assert v.get(v.wifi+8)==old+1 and v.get(v.wifi+24)==0,(case,'generation',old,v.get(v.wifi+8))
 cases.append(case)
files=['phone-bridge/ce/driver.c','phone-bridge/ce/ce_abi.h','phone-bridge/ce/mailbox.h','phone-bridge/ce/wifi_mailbox.h','phone-bridge/ce/wifi_worker.h','phone-bridge/shared/wifi_control.h','phone-bridge/shared/bridge_protocol.h','phone-bridge/tests/driver_arm_test.py','phone-bridge/tests/wifi_driver_arm_test.py','phone-bridge/tools/wifi_control.py']
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
report=dict(passed=True,cases=cases,driverSHA256=sha(base.PATH),sourceSHA256={n:sha(ROOT/n) for n in files},scope='Actual compiled ARM CE DLL executes; CE scheduler, USB completions and Wi-Fi replies are fixtures. No original-ROM runtime, firmware execution, RF or physical USB.')
out=ROOT/'phone-bridge/tests/build-wifi-driver';out.mkdir(exist_ok=True);(out/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
