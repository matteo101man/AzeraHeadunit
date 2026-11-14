"""Compiled ARM worker/UI execution with deterministic thread scheduling.
This models interleaving; it is not a physical storage-driver stress test.
"""
from pathlib import Path
import json,struct
ROOT=Path(__file__).resolve().parents[3]
source=ROOT/'analysis/prototypes/asr-backup/validate.py'
ns={'__file__':str(source)}
exec(compile(source.read_text(encoding='utf-8').split('cases=[]')[0].replace('AzeraASRBackup-v2','AzeraASRBackup-v3'),str(source),'exec'),ns)
Base=ns['Device'];SRC=ns['SRC'];REQ=ns['REQ'];USB=ns['USB'];OUT=ns['OUT'];RUN=ns['RUN']
from unicorn.arm_const import *
REGS=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_R4,UC_ARM_REG_R5,UC_ARM_REG_R6,UC_ARM_REG_R7,UC_ARM_REG_R8,UC_ARM_REG_R9,UC_ARM_REG_R10,UC_ARM_REG_R11,UC_ARM_REG_R12,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC]
class Device(Base):
 def __init__(self,mode='normal',base=0x10000):
  super().__init__(mode,base)
  self.u.mem_map(0x730000,0x20000)
  self.return_shim=max(self.shims)+4;self.shims[self.return_shim]='__worker_return'
  self.thread=0;self.worker_started=False;self.worker_finished=False;self.thread_entry=0;self.saved_ui=None;self.saved_worker=None;self.waits=0;self.ui_pumps=0;self.blocked_read=False;self.ui_alive_during_read=False
 def hook(self,u,addr,size,data):
  name=self.shims[addr];a=[u.reg_read(r) for r in (UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)];ret=1
  if name=='CreateThread':
   if self.mode=='threadfail':ret=0;self.error=8
   else:self.thread=self.handle(['thread',0,0]);self.thread_entry=a[2];ret=self.thread
  elif name=='WaitForSingleObject':
   assert a[0]==self.thread and a[1]==0;self.waits+=1
   if self.worker_finished:ret=0
   elif self.waits==1:ret=258
   else:
    self.saved_ui={r:u.reg_read(r) for r in REGS}
    if self.saved_worker:
     for r,v in self.saved_worker.items():u.reg_write(r,v)
     self.saved_worker=None
    else:
     self.worker_started=True;u.reg_write(UC_ARM_REG_SP,0x74fff0);u.reg_write(UC_ARM_REG_R0,0);u.reg_write(UC_ARM_REG_LR,self.return_shim);u.reg_write(UC_ARM_REG_PC,self.thread_entry)
    return
  elif name=='__worker_return':
   self.worker_finished=True
   for r,v in self.saved_ui.items():u.reg_write(r,v)
   u.reg_write(UC_ARM_REG_R0,0);u.reg_write(UC_ARM_REG_PC,self.saved_ui[UC_ARM_REG_LR]);return
  elif name=='Sleep':assert a[0]==50;self.ui_pumps+=1
  elif name in ('InitializeCriticalSection','EnterCriticalSection','LeaveCriticalSection','DeleteCriticalSection'):pass
  elif name=='ReadFile' and self.mode=='slowread' and not self.blocked_read and self.handles[a[0]][1]==REQ:
   # Pause the actual ARM worker inside its read and return control to the UI.
   self.blocked_read=True;self.saved_worker={r:u.reg_read(r) for r in REGS}
   for r,v in self.saved_ui.items():u.reg_write(r,v)
   u.reg_write(UC_ARM_REG_R0,258);u.reg_write(UC_ARM_REG_PC,self.saved_ui[UC_ARM_REG_LR]);return
  elif name=='PeekMessageW' and self.mode=='slowread' and self.blocked_read and not self.cancelled:
   u.mem_write(a[0],struct.pack('<7I',50,0x10,0,0,0,0,0));self.cancelled=True;self.ui_alive_during_read=True
  else:
   if name=='CloseHandle' and a[0]==self.thread:
    assert self.worker_finished;self.handles.pop(a[0])
   else:return super().hook(u,addr,size,data)
  u.reg_write(UC_ARM_REG_R0,ret&0xffffffff);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
cases=[]
def test(mode='normal',base=0x10000):
 d=Device(mode,base).run();cases.append({'case':mode,'base':hex(base),'passed':True});return d
for base in (0x10000,0x200000):
 d=test(base=base);assert d.exitcode==0 and d.worker_finished and d.ui_pumps and 'REQUIRED VOICE FONT COPIED' in d.log()
 for p,v in d.original.items():
  if p.startswith(SRC+'\\'):assert d.files[d.output_run+r'\ASR_DB'+p[len(SRC):]]==v
for mode in ['existing','missing','missingasset','openfail','readfail','diskfull','shortwrite','fileflush','closefail','enumfail','sizemismatch','largeexpected','deep','longpath','special','collision','cancel','emptyfont','threadfail','slowread']:
 d=test(mode)
 if mode=='existing':assert d.exitcode==0
 else:assert d.exitcode==1,mode
 if mode=='slowread':assert d.ui_alive_during_read and d.worker_finished and d.ui_pumps>=2
for mode in ['wrongdrive','setupfail','containerfile','reportcreate','reportwrite','reportflush']:
 d=test(mode);assert not d.reads and d.exitcode==1
report={'passed':True,'cases':cases,'method':'Actual compiled ARM PE with deterministic separate worker/UI stacks, relocated image, source preservation and storage-read suspension/UI cancellation interleaving','physical_device_tested':False,'limitations':'Synthetic API scheduling cannot establish real driver latency or cancellation of blocked CE I/O'}
(ROOT/'usb-asr-backup/arm-validation-v3.json').write_text(json.dumps(report,indent=2)+'\n');print(len(cases),'ARM threaded backup cases passed')
