"""Execute original/candidate USBD detach/pipe/transfer ARM; boundary fixtures."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
ROOT=Path(__file__).resolve().parents[2];HERE=ROOT/'carplay-ce';BUILD=HERE/'build/usbd-detach-fix'
subprocess.run([sys.executable,str(HERE/'build-usbd-detach-fix.py')],check=True,capture_output=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE,UC_HOOK_MEM_READ
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
original=ROOT/'analysis/firmware/os-extracted/fs/Windows/usbd.dll';candidate=BUILD/'usbd-detach-candidate.dll';imports=json.loads((ROOT/'analysis/carplay-research/ce-usbd/inputs/usbd.dll.json').read_text())['imports']
class VM:
 def __init__(self,path,pipes,transfers,completed,cleanup,callback_result,hcd_close_result=1):
  self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);self.u.mem_map(0xc0630000,0x10000);self.u.mem_write(0xc0630000,pefile.PE(str(path)).get_memory_mapped_image());self.u.mem_map(0x200000,0x100000);self.u.mem_map(0x700000,0x100000)
  self.hooks={};self.events=[];self.freed=set();self.sizes={};self.locks={};self.next=0x210000;self.cleanup=cleanup;self.cb_result=callback_result;self.unsafe_reads=[];self.notified_live=None;self.callback_return=None;self.clean_queue=[]
  self.hcd_close_result=hcd_close_result
  for i,item in enumerate(imports):
   address=0x710000+i*4;self.hooks[address]=item['name'];self.put(int(item['iat'],16),address)
  for address,name in [(0x711000,'notify'),(0x711004,'notify_return'),(0x711008,'hcd_abort'),(0x71100c,'hcd_close')]:self.hooks[address]=name
  self.device=self.alloc(0x114);self.root=self.alloc(16);self.table=self.alloc(0x40);self.put(self.device,0x76654453);self.put(self.device+4,self.root);self.put(self.root,0x1234);self.put(self.root+4,self.table);self.put(self.table+0x18,0x71100c);self.put(self.table+0x28,0x711008)
  self.pipes=[];self.transfers=[]
  for index in range(pipes):
   pipe=self.alloc(0x58);self.pipes.append(pipe);self.put(pipe,0x70695053);self.put(pipe+12,self.device);self.put(pipe+0x34,index+1);self.put(self.device+0x1c+4*index,pipe)
   if transfers:
    array=self.alloc(transfers*4);self.put(pipe+0x2c,transfers);self.put(pipe+0x30,array)
    for slot in range(transfers):
     transfer=self.alloc(100);self.transfers.append(transfer);self.put(transfer,0x6e725453);self.put(transfer+12,pipe);self.put(transfer+16,slot);self.put(transfer+0x3c,completed);self.put(array+slot*4,transfer)
  node=self.alloc(12);self.put(node,0x711000);self.put(node+4,0xabcdef);self.put(self.device+0xb8,node)
  module=self.alloc(8);self.put(module,77);self.put(self.device+0xd0,module)
  self.u.hook_add(UC_HOOK_CODE,self.hook);self.u.hook_add(UC_HOOK_MEM_READ,self.read)
 def put(self,p,n):self.u.mem_write(p,struct.pack('<I',n&0xffffffff))
 def word(self,p):return struct.unpack('<I',self.u.mem_read(p,4))[0]
 def alloc(self,n):
  p=self.next;self.next+=(n+15)&~15;self.sizes[p]=n;self.u.mem_write(p,bytes(n));return p
 def ret(self,n=0,pc=None):self.u.reg_write(UC_ARM_REG_R0,n);self.u.reg_write(UC_ARM_REG_PC,pc if pc is not None else self.u.reg_read(UC_ARM_REG_LR))
 def read(self,u,access,address,size,value,data):
  if any(p<=address<p+self.sizes[p] for p in self.freed):self.unsafe_reads.append((hex(u.reg_read(UC_ARM_REG_PC)),hex(address)))
 def close_next(self):
  if self.clean_queue:
   self.u.reg_write(UC_ARM_REG_R0,self.clean_queue.pop(0));self.u.reg_write(UC_ARM_REG_LR,0x711004);self.u.reg_write(UC_ARM_REG_PC,0xc0633694)
  else:self.events.append('client_cleanup_complete');self.ret(self.cb_result,self.callback_return)
 def hook(self,u,pc,size,data):
  if pc==0xc063480c:self.events.append('dispatch')
  if pc not in self.hooks:return
  name=self.hooks[pc];a=[u.reg_read(r) for r in [UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]];sp=u.reg_read(UC_ARM_REG_SP)
  if name=='notify':
   assert a[0:2]==[0xabcdef,1];self.events.append('notify');self.notified_live=all(p not in self.freed and self.word(p)==0x6e725453 for p in self.transfers) and all(p not in self.freed and self.word(p)==0x70695053 for p in self.pipes)
   if self.cleanup and self.notified_live:
    self.callback_return=u.reg_read(UC_ARM_REG_LR);self.clean_queue=list(self.pipes);self.close_next();return
   self.ret(self.cb_result);return
  if name=='notify_return':assert a[0]==self.hcd_close_result;self.close_next();return
  if name=='hcd_abort':
   transfer=self.word(sp+4);self.put(transfer+0x3c,1);self.put(transfer+0x44,5);self.events.append('abort');self.ret(1);return
  if name=='hcd_close':self.events.append('hcd_close');self.ret(self.hcd_close_result);return
  if name=='EnterCriticalSection':self.locks[a[0]]=self.locks.get(a[0],0)+1
  elif name=='LeaveCriticalSection':self.locks[a[0]]-=1;assert self.locks[a[0]]>=0
  elif name in ['InitializeCriticalSection','DeleteCriticalSection','CloseHandle','EventModify','SetLastError','Sleep']:pass
  elif name=='WaitForSingleObject':self.ret(0);return
  elif name in ['InterlockedIncrement','InterlockedDecrement']:
   value=(self.word(a[0])+(1 if name=='InterlockedIncrement' else -1))&0xffffffff;self.put(a[0],value);self.ret(value);return
  elif name=='CreateEventW':self.ret(88);return
  elif name=='??2@YAPAXI@Z':self.ret(self.alloc(a[0]));return
  elif name=='??3@YAXPAX@Z':
   if a[0]:
    assert a[0] not in self.freed;self.freed.add(a[0]);self.u.mem_write(a[0],b'\xdd'*self.sizes[a[0]]);self.events.append('free_transfer' if a[0] in self.transfers else 'free_other')
  elif name=='FreeLibrary':assert a[0]==77;self.events.append('unload_client')
  elif name=='CeFreeAsynchronousBuffer':pass
  else:raise AssertionError((name,hex(pc)))
  self.ret(1)
 def run(self,null=False):
  self.u.reg_write(UC_ARM_REG_R0,0 if null else self.device);self.u.reg_write(UC_ARM_REG_SP,0x7ff000);self.u.reg_write(UC_ARM_REG_LR,0x700000);self.u.emu_start(0xc0633ca0,0x700000,count=3000000)
  assert self.u.reg_read(UC_ARM_REG_PC)==0x700000 and self.u.reg_read(UC_ARM_REG_R0)==1
  assert not self.unsafe_reads,self.unsafe_reads[:3]
  if not null:
   assert self.device in self.freed and all(p in self.freed for p in self.transfers+self.pipes) and all(v==0 for v in self.locks.values())
   assert self.events.index('notify')<self.events.index('unload_client')
  return self
cases=0;baseline=None;fixed=None
for pipes in [0,1,2,4]:
 for transfers in [0,1,2,8]:
  for completed in [0,1]:
   for cleanup in [False,True]:
    for result in [0,1]:
     old=VM(original,pipes,transfers,completed,cleanup,result).run();new=VM(candidate,pipes,transfers,completed,cleanup,result).run();cases+=1
     if pipes and transfers:
      assert not old.notified_live and new.notified_live
      assert old.events.index('free_transfer')<old.events.index('notify') and new.events.index('notify')<new.events.index('free_transfer')
      if cleanup:assert 'client_cleanup_complete' in new.events
      if baseline is None:baseline=old.events;fixed=new.events
VM(original,1,1,0,False,1).run(True);VM(candidate,1,1,0,False,1).run(True)
failed_close_cases=0
for pipes in [1,2,4]:
 for transfers in [0,1,8]:
  for completed in [0,1]:
   old=VM(original,pipes,transfers,completed,True,1,0).run();new=VM(candidate,pipes,transfers,completed,True,1,0).run()
   assert new.notified_live and 'client_cleanup_complete' in new.events
   failed_close_cases+=1
files=[original,candidate,BUILD/'emulator-only-detach-fix.nb0',BUILD/'build.json',BUILD/'triage.json',HERE/'build-usbd-detach-fix.py',Path(__file__)]
report=dict(passed=True,originalARMExecuted=True,candidateARMExecuted=True,lifecycleCases=cases,closePipeFalseRetirementCases=failed_close_cases,nullDeviceCases=2,stockTransferRetiredBeforeNotify=True,candidateNotifyBeforeTransferRetirement=True,clientCleanupInsideNotificationVerified=True,moduleUnloadAfterCallbackVerified=True,freedStorageReads=0,baselineEvents=baseline,candidateEvents=fixed,sourceSHA256={str(p.relative_to(ROOT)):sha(p) for p in files},nativeSessionTested=False,physicalDeviceTested=False,scope='Original/candidate USBD ARM detach, pipe, transfer and notification routines. Critical sections, allocation, HCD abort/close and OS APIs are explicit fixtures; not native thread scheduling or physical unplug acceptance.')
(BUILD/'arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','baselineEvents','candidateEvents']},indent=2))
