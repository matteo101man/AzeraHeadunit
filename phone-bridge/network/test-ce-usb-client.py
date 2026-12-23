"""Run the combined ARM CE DLL with USB/completion fixtures and C device framing."""
from pathlib import Path
import ctypes,hashlib,json,struct,subprocess,time,types,zlib
ROOT=Path(__file__).resolve().parents[2];HERE=Path(__file__).resolve().parent
ns={'__file__':str(HERE.parent/'tests/driver_arm_test.py')}
exec(compile((HERE.parent/'tests/driver_arm_test.py').read_text().split('results=[]')[0],ns['__file__'],'exec'),ns)
base=types.SimpleNamespace(**ns);ns['PATH']=HERE/'dist/usb-client/AzeraBridgeNet.dll'
out=HERE/'ce-usb-tests'/str(time.time_ns());out.mkdir(parents=True)
subprocess.run([str(ROOT/'analysis/collector-tools/ziglang/zig.exe'),'cc','-O1','-shared',str(HERE/'usb-device-model.c'),'-o',str(out/'device.dll')],check=True)
model=ctypes.CDLL(str(out/'device.dll'))
for name in ['Status','Command','Put','Peek']:getattr(model,name).argtypes=[ctypes.c_void_p]

class VM(base.VM):
 def __init__(self,case):
  self.case=case;self.threads=[];self.dropped=False;self.cancel_done=False;self.network_calls=[];self.network_worker=0;self.net=0x740000;self.target=bytes((i*37+9)&255 for i in range(1024));self.dma=0;self.net_error=0
  model.Reset();super().__init__('good')
 def call(self,address,args):
  sp=0x7ff000
  for i,r in enumerate(base.REGS):self.u.reg_write(r,args[i] if i<len(args) else 0)
  for i,v in enumerate(args[4:]):self.put(sp+i*4,v)
  self.u.reg_write(base.UC_ARM_REG_SP,sp);self.u.reg_write(base.UC_ARM_REG_LR,0x50fff0)
  self.u.emu_start(address,0,count=50000000)
  assert self.u.reg_read(base.UC_ARM_REG_PC)==0x50fff0,'execution limit'
  return self.u.reg_read(base.UC_ARM_REG_R0)
 def hook(self,u,a,size,ctx):
  if a==0x50fff0:return super().hook(u,a,size,ctx)
  name=self.shims[a];v=[u.reg_read(r) for r in base.REGS]+list(struct.unpack('<4I',u.mem_read(u.reg_read(base.UC_ARM_REG_SP),16)));r=None
  if name=='CreateThread':
   self.threads.append(v[2]);r=12 if len(self.threads)==1 else 14
   if len(self.threads)==1:
    self.worker=v[2]
    if self.case=='base-thread-failure':r=0
   else:
    self.network_worker=v[2]
    if self.case=='network-thread-failure':r=0
  elif name=='CreateFileMappingW' and v[4]==17200:r=16
  elif name=='MapViewOfFile' and v[0]==16:r=0 if self.case=='mapping-failure' else self.net
  elif name=='vendor':
   req=struct.unpack('<BBHHH',u.mem_read(v[4],8))
   if 0x47<=req[1]<=0x4a:
    self.req=req;self.expected=req[4];self.aborted=False;self.network_calls.append(req[1]);self.net_error=0;r=20
    value=req[2];assert req[3]==0
    # 2.0.8: frames over 64 bytes come as numbered 64-byte chunks (wValue = chunk + 1), never one multi-packet transfer
    assert req[4]<=64 and (value==0 or req[1] in (0x49,0x4a)),('multi-packet or bad chunk',req)
    if value>1:assert req[1]==self.chunk_op and value==self.chunk_next,('chunk order',req)
    if value<=1:self.dma=v[5]
    if req[1] in [0x47,0x4a]:
     if req[1]==0x4a and value>1:data=self.peek_full[(value-1)*64:(value-1)*64+req[4]];self.chunk_next=value+1
     else:
      full=256 if req[1]==0x4a and value==1 else req[4]
      buffer=ctypes.create_string_buffer(full);ok=model.Status(buffer) if req[1]==0x47 else model.Peek(buffer)
      data=buffer.raw
      if self.case=='legacy' and req[1]==0x47:data=bytes(32)
      if self.case=='corrupt-frame' and req[1]==0x4a and struct.unpack_from('<H',data,6)[0]:data=data[:20]+bytes((data[20]^1,))+data[21:]
      if value==1:self.peek_full=data;self.chunk_op=0x4a;self.chunk_next=2;data=data[:req[4]]
     u.mem_write(v[5],data)
    else:
     if req[1]==0x49 and value:
      if value==1:self.put_parts=b'';self.chunk_op=0x49;self.last_put=bytes(u.mem_read(v[5],256))
      self.put_parts+=bytes(u.mem_read(v[5],req[4]));self.chunk_next=value+1
      if len(self.put_parts)<256:return_early=True
      else:return_early=False
     else:return_early=False
     if return_early:
      pass
     else:
      data=self.put_parts if req[1]==0x49 and value else bytes(u.mem_read(v[5],req[4]))
      assert zlib.crc32(data[:-4])==struct.unpack_from('<I',data,len(data)-4)[0]
      ok=model.Command(data) if req[1]==0x48 else model.Put(data);self.net_error=0 if ok else 1
      if req[1]==0x49 and self.case=='lost-put-completion' and not self.dropped:self.dropped=True;self.net_error=1
      if req[1]==0x48 and data[5]==3 and self.case=='lost-ack-completion' and not self.dropped:self.dropped=True;self.net_error=1
      if req[1]==0x49:self.last_put=data
  elif name=='status' and getattr(self,'req',(0,0))[1]>=0x47:
   self.put(v[1],self.expected);self.put(v[2],self.net_error);r=1
  elif name=='complete' and getattr(self,'req',(0,0))[1]==0x49 and self.case=='stuck':r=0
  elif name=='complete' and getattr(self,'req',(0,0))[1]==0x49 and self.case=='cancel-completes' and not self.cancel_done:r=int(self.aborted)
  elif name=='close' and getattr(self,'req',(0,0))[1]==0x49 and self.case=='cancel-completes' and self.aborted:self.cancel_done=True;r=1
  elif name=='close' and getattr(self,'req',(0,0))[1]==0x49 and self.case=='close-failure':r=0
  elif name=='Sleep':
   self.tick+=v[0]
   done=self.get(self.net+9004)==len(self.target) and self.get(self.net+804)==0
   if done or self.tick>2200:self.put(self.stopaddr,1)
   r=1
  if r is not None:
   u.reg_write(base.UC_ARM_REG_R0,r);u.reg_write(base.UC_ARM_REG_PC,u.reg_read(base.UC_ARM_REG_LR));return
  super().hook(u,a,size,ctx)

results=[]
for case in ['normal','lost-put-completion','lost-ack-completion','cancel-completes','legacy','corrupt-frame','stuck','close-failure','mapping-failure','network-thread-failure','base-thread-failure','preexisting-session']:
 v=VM(case)
 if case=='preexisting-session':v.put(v.net,0x314e5a41);v.put(v.net+4,17200);v.put(v.net+20,1)
 attached=v.attach()
 if case=='base-thread-failure':assert attached==0 and v.get(v.accept)==0;results.append(case);continue
 assert attached==1 and v.get(v.accept)==1
 if case=='mapping-failure':assert len(v.threads)==1;results.append(case);continue
 if case=='network-thread-failure':assert v.get(v.net+24)==0x1006;results.append(case);continue
 assert v.attach()==0 and v.get(v.accept)==0 # A live worker fences reconnect.
 v.put(v.net+20,1);v.put(v.net+800,0);v.put(v.net+804,len(v.target));v.u.mem_write(v.net+808,v.target)
 v.call(v.network_worker,[0])
 if case in ['normal','lost-put-completion','lost-ack-completion','cancel-completes']:
  assert v.get(v.net+804)==0 and v.get(v.net+9004)==len(v.target),case
  head=v.get(v.net+9000);data=bytes(v.u.mem_read(v.net+9008+head,len(v.target)));assert data==v.target
  assert v.get(v.net+24)==0
 elif case=='legacy':
  assert len(v.network_calls)==3 and v.get(v.net+24)==0x2001
  v.call(v.worker,[0]);assert 0x42 in v.calls and 0x43 in v.calls and v.get(v.mail+28+672+664)==1
 elif case=='preexisting-session':assert 0x48 not in v.network_calls and v.get(v.net+9004)==0 and v.get(v.net+24)==0x2002
 elif case=='corrupt-frame':assert v.get(v.net+9004)==0 and v.get(v.net+24)==0x2003
 else:
  assert v.get(v.net+24)==(0x1001 if case=='stuck' else 0x1007),case
  assert bytes(v.u.mem_read(v.dma,256))==v.last_put and v.attach()==0
 if case in ['normal','lost-put-completion','lost-ack-completion','cancel-completes']:
  v.call(v.worker,[0]);assert v.attach()==1
 results.append(case)
files=[Path(__file__),HERE/'ce/driver.c',HERE/'build-usb-client.py',HERE/'usb-client.h',HERE/'usb-stream.h',HERE/'net_mailbox.h',HERE/'usb-device-model.c',HERE.parent/'tests/driver_arm_test.py',HERE.parent/'ce/driver.c',HERE.parent/'ce/ce_abi.h',HERE.parent/'ce/wifi_worker.h',HERE.parent/'ce/mailbox.h',HERE.parent/'ce/wifi_mailbox.h',HERE.parent/'shared/bridge_protocol.h',HERE.parent/'shared/wifi_control.h']
report=dict(passed=True,cases=results,driverSHA256=hashlib.sha256(ns['PATH'].read_bytes()).hexdigest(),sourceSHA256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in files},
 scope='Actual combined ARM CE DLL; CE APIs, thread scheduling and USB completion are fixtures; C device wire protocol echoes serial bytes. Not physical USB, original-ROM scheduling, ESP runtime, PPP or RF.')
(out/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(HERE/'ce-usb-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
