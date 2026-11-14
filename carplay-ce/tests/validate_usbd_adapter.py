"""Production IO handoff and firmware guard ARM, with explicit CE/USB fixtures."""
from pathlib import Path
import contextlib,importlib.util,io,json,struct
spec=importlib.util.spec_from_file_location('ceio',Path(__file__).with_name('validate_ce_io.py'));base=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(base)
class VM(base.VM):
 def __init__(self,stock=False,fault=None):
  self.module_fault=None;self.library_refs=0;self.pipe_mode=None;self.native_mode=False
  super().__init__(fault=fault);self.native_mode=True;self.next=0x750000
  self.u.mem_map(0xc0630000,0x10000)
  path=base.ROOT/'analysis/firmware/os-extracted/fs/Windows/usbd.dll' if stock else base.HERE/'build/usbd-detach-fix/usbd-detach-candidate.dll'
  self.u.mem_write(0xc0630000,base.pefile.PE(str(path)).get_memory_mapped_image())
  for index,at,name in [(26,0xc0633694,'closepipe'),(32,0xc0633038,'complete'),(33,0xc0633158,'status'),(36,0xc0633c0c,'close')]:self.put(base.TABLE+index*4,at);self.shims[at]=name
 def hook(self,u,pc,size,data):
  name=self.shims.get(pc)
  if name=='LoadLibraryW':
   if self.module_fault=='missing':self.ret(0);return
   self.library_refs+=1;self.ret(77);return
  if name=='GetProcAddressW':self.ret(0 if self.module_fault=='export' else 0xc0633ca0);return
  if name=='FreeLibrary':self.library_refs-=1;assert self.library_refs>=0;self.ret(1);return
  if name=='closepipe' and self.pipe_mode:
   handle=u.reg_read(base.UC_ARM_REG_R0);assert handle in self.pipes and not self.transfer
   self.events.append(('closepipe',handle))
   if self.pipe_mode=='consumed' or (self.pipe_mode=='first-consumed' and len(self.pipes)==2):self.pipes.remove(handle);self.put(handle,0xdeaddead)
   self.ret(0);return
  super().hook(u,pc,size,data)
  if name=='open' and self.native_mode:
   handle=u.reg_read(base.UC_ARM_REG_R0)
   if handle:self.put(handle,0x70695053)
 def early(self):return self.call('cp_ce_usbd_early',base.TABLE)
 def detach(self):return self.call('cp_ce_usbd_detach',self.ctx)
 def handoff(self):
  self.ready();self.quiesce_on='bulk';assert self.read()[0:2]==(6,0);self.quiesce_on=None
  return self
cases=[]
v=VM();assert v.early()==1 and v.library_refs==0
v=VM(stock=True);assert v.early()==0 and v.library_refs==0
for fault in ['missing','export']:
 v=VM();v.module_fault=fault;assert v.early()==0 and v.library_refs==0
for offset in [0x3cc0,0x3cf0,0x3694,0x36d0]:
 v=VM();v.put(0xc0630000+offset,0);assert v.early()==0 and v.library_refs==0
for index in [26,32,33,36]:
 v=VM();v.put(base.TABLE+index*4,0);assert v.early()==0 and v.library_refs==0
cases.append('Firmware guard accepts exact early patch/API layout and refuses stock, altered code, wrong pointers, absent module/export without leaking library refs')
v=VM().ready();before=list(v.events);assert v.detach()==1 and v.events==before
v.call('cp_ceio_quiesce',v.ctx);v.put(v.ctx+4,1);assert v.detach()==2;v.put(v.ctx+4,0);assert v.detach()==0;v.clean()
cases.append('Detach requires explicit quiescence and exclusive context ownership before native cleanup')
for mode in [None,'consumed']:
 v=VM().handoff();v.pipe_mode=mode;assert v.detach()==0;v.clean()
 assert v.word(v.ctx+8)==2 and v.word(v.ctx+12+172)==0 and v.library_refs==0
 before=list(v.events);assert v.detach()==1 and v.events==before
 first,second=v.bind(1),v.bind(2);assert (first,second)==(1,0),(mode,first,second)
 assert v.open()==0;v.pipe_mode=None;assert v.close()==0
cases.append('Joined-worker handoff retires transfer and both pipes including FALSE-after-consumption; repeated detach cannot replay handles and rebind requires a new epoch')
v=VM(stock=True).handoff();before=list(v.events);assert v.detach()==1 and v.events==before and v.transfer and len(v.pipes)==2
cases.append('Unsupported stack refuses cleanup without passing retained handles to native close APIs')
for fault in ['timeout','transfer-close-fails']:
 v=VM(fault=fault).handoff();assert v.detach()==6 and v.transfer and len(v.pipes)==2
 assert not any(e[0]=='abort' for e in v.events)
 v.fault=None;assert v.detach()==0;v.clean()
cases.append('Incomplete transfer and failed transfer closure retain state and buffers without worker-side abort or premature pipe closure')
v=VM().handoff();v.pipe_mode='unconsumed';assert v.detach()==6 and v.transfer is None and len(v.pipes)==2
v.pipe_mode='consumed';assert v.detach()==0;v.clean()
v=VM().handoff();v.pipe_mode='first-consumed';assert v.detach()==6 and v.transfer is None and len(v.pipes)==1
v.pipe_mode='consumed';assert v.detach()==0;v.clean()
closed=[e[1] for e in v.events if e[0]=='closepipe'];assert closed.count(closed[0])==1
cases.append('A FALSE pipe close without retirement keeps ownership; only a verified consumed pipe is cleared')
paths=[Path(__file__),base.HERE/'build/usbd-detach-fix/usbd-detach-candidate.dll',base.HERE/'build/usbd-detach-fix/build.json']
pins={**base.pins,**{str(p.relative_to(base.ROOT)):base.sha(p) for p in paths}}
report=dict(passed=True,compiledARM=True,cases=cases,sourceSHA256=pins,USBAndOSAreExplicitFixtures=True,physicalUnplugTested=False,productionReceiverOwnerTested=False,scope='Production CE IO quiescence, guarded USBD capability detection and callback cleanup as ARM. Actual original/candidate bytes back the guard; USB/loader/interlocked/time calls are fixtures. Native original-stack proof is separate.')
out=base.HERE/'build/usbd-detach-fix/adapter-arm-validation.json';out.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
