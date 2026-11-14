"""Original/candidate AbortQueue and real deleting destructor chain as ARM."""
from pathlib import Path
import hashlib,json,struct,sys
ROOT=Path(__file__).resolve().parents[2];HERE=ROOT/'carplay-ce';BUILD=HERE/'build/hcd-abort-fix'
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE,UC_HOOK_MEM_READ
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
class VM:
 def __init__(self,path,table):
  self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);self.u.mem_map(0xc08c0000,0x20000);self.u.mem_write(0xc08c0000,pefile.PE(str(path)).get_memory_mapped_image());self.u.mem_map(0x200000,0x100000);self.u.mem_map(0x700000,0x100000)
  self.pipe=0x201000;self.context=0x202000;self.next=0x210000;self.put(self.pipe,table);self.put(self.pipe+0x64,self.context);self.sizes={};self.dma={};self.freed=set();self.completed=set();self.transfers=[];self.depth=0;self.unsafe=[];self.events=[]
  self.u.hook_add(UC_HOOK_CODE,self.hook);self.u.hook_add(UC_HOOK_MEM_READ,self.read)
 def put(self,p,n):self.u.mem_write(p,struct.pack('<I',n&0xffffffff))
 def word(self,p):return struct.unpack('<I',self.u.mem_read(p,4))[0]
 def alloc(self,size):
  p=self.next;self.next+=(size+31)&~31;self.sizes[p]=size;self.u.mem_write(p,bytes(size));return p
 def transfer(self,setup,tds):
  p=self.alloc(108);self.transfers.append(p);self.put(p,0xc08c23a8);self.put(p+8,0x203000);self.put(p+20,self.alloc(32768));self.dma[self.word(p+20)]=32768;self.put(p+64,self.word(p+20)+0x10000000)
  if setup:self.put(p+16,self.alloc(8));self.dma[self.word(p+16)]=8;self.put(p+24,self.word(p+16)+0x10000000)
  head=0
  for i in range(tds):node=self.alloc(56);self.put(node+8,head);head=node
  self.put(p+104,head);return p
 def ret(self,n=0):self.u.reg_write(UC_ARM_REG_R0,n);self.u.reg_write(UC_ARM_REG_PC,self.u.reg_read(UC_ARM_REG_LR))
 def read(self,u,access,address,size,value,data):
  if any(p<=address<p+self.sizes[p] for p in self.freed):self.unsafe.append((hex(u.reg_read(UC_ARM_REG_PC)),hex(address)))
 def hook(self,u,pc,size,data):
  a=[u.reg_read(r) for r in [UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]]
  if pc==0xc08d0930:self.depth+=1;self.ret();return
  if pc==0xc08d0910:self.depth-=1;assert self.depth>=0;self.ret();return
  if pc==0xc08d0990:assert a[0]==2;self.events.append('sleep');self.ret();return
  if pc==0xc08d09b0:self.ret();return
  if pc==0xc08c8e78:assert a[0] in self.transfers;self.events.append(('abort',a[0]));self.ret();return
  if pc==0xc08c930c:self.completed.add(a[0]);self.events.append(('complete',a[0]));self.ret(0);return
  if pc==0xc08cb958:
   assert a[0]==0x203000 and a[1] in self.dma and a[2]==a[1]+0x10000000 and a[3]==2
   self.dma.pop(a[1]);self.freed.add(a[1]);self.events.append(('dma_free',a[1]));self.ret();return
  if pc==0xc08d0ea4:
   assert a[0] in self.sizes and a[0] not in self.freed
   if a[0] in self.transfers:assert a[0] in self.completed
   self.freed.add(a[0]);self.u.mem_write(a[0],b'\xdd'*self.sizes[a[0]]);self.events.append(('delete',a[0]));self.ret();return
 def cycle(self,queued,active,setup,tds):
  head=0
  for i in range(queued):p=self.transfer(setup,tds);self.put(p+12,head);head=p
  self.put(self.pipe+104,head);self.put(self.pipe+108,self.transfer(setup,tds) if active else 0);self.put(self.context+4,1)
  self.u.reg_write(UC_ARM_REG_R0,self.pipe);self.u.reg_write(UC_ARM_REG_SP,0x7ff000);self.u.reg_write(UC_ARM_REG_LR,0x700000);self.u.emu_start(0xc08c75ac,0x700000,count=300000)
  assert self.u.reg_read(UC_ARM_REG_PC)==0x700000 and self.depth==0 and not self.unsafe,self.unsafe[:3]
  assert self.word(self.pipe+104)==self.word(self.pipe+108)==0
  if active:assert self.word(self.context+4)==0
original=HERE/'build/hcd-short-fix/musbhcd-short-candidate.dll';candidate=BUILD/'musbhcd-abort-candidate.dll';cases=0
for table in [0xc08c2560,0xc08c2628,0xc08c2670]:
 for queued in range(5):
  for active in [0,1]:
   for setup in [0,1]:
    for tds in [0,1,3]:
     old=VM(original,table);new=VM(candidate,table)
     for cycle in range(1,4):
      old.cycle(queued,active,setup,tds);new.cycle(queued,active,setup,tds)
      assert not new.dma and all(p in new.freed for p in new.transfers)
      assert sum(old.dma.values())==active*cycle*(32768+8*setup)
     cases+=1
files=[original,candidate,BUILD/'emulator-only-abort-fix.nb0',BUILD/'build.json',HERE/'build-hcd-abort-fix.py',Path(__file__)]
report=dict(passed=True,originalARMExecuted=True,candidateARMExecuted=True,actualDeletingDestructorChainExecuted=True,matrixCases=cases,cyclesPerCase=3,pipeClasses=3,originalLeakPerActiveAbort=32768,candidateDMALeaks=0,doubleFrees=0,freedStorageReads=0,sourceSHA256={str(p.relative_to(ROOT)):sha(p) for p in files},scope='Actual HCD AbortQueue, virtual deleting destructor and transfer/base destructor ARM. Abort/completion notification, OS locking, object delete and DMA allocator free are explicit fixtures. Real allocator accounting is checked by independent native CE snapshots.')
(BUILD/'arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
