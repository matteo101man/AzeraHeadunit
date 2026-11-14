"""Execute the real ARM lifecycle DLL with a cooperative CE/RAS scheduler."""
from pathlib import Path
import hashlib,json,struct,sys
ROOT=Path(__file__).resolve().parents[2];HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
REGS=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]
DLL=HERE/'dist/service/AzeraNetwork.dll'

class VM:
 def __init__(self,case='normal'):
  self.case=case;self.tick=100;self.tasks={};self.current=None;self.next_handle=100;self.closed=[];self.calls=[];self.key=case=='existing-key';self.profile=case=='existing-profile';self.active=False;self.connection=0;self.disconnected=False;self.fresh=True;self.backend=True;self.net_locked=False;self.deleted=[]
  self.p=pefile.PE(str(DLL));self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);data=self.p.get_memory_mapped_image();self.u.mem_map(0x10000,(len(data)+4095)&~4095);self.u.mem_write(0x10000,data)
  self.u.mem_map(0x500000,0x10000);self.u.mem_map(0x700000,0x100000);self.shims={};self.net=0x720000;self.out=0x730000
  for d in self.p.DIRECTORY_ENTRY_IMPORT:
   for imp in d.imports:
    address=0x500000+4*len(self.shims);self.shims[address]=imp.name.decode();self.put(imp.address,address)
  self.u.hook_add(UC_HOOK_CODE,self.hook,begin=0x500000,end=0x50ffff)
  self.exports={e.name.decode():0x10000+e.address for e in self.p.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
  self.put(self.net,0x314e5a41);self.put(self.net+4,17200);self.put(self.net+8,1);self.refresh()
  self.call(self.p.OPTIONAL_HEADER.AddressOfEntryPoint+0x10000,0x10000,1,0)
 def put(self,p,n):self.u.mem_write(p,struct.pack('<I',n&0xffffffff))
 def get(self,p):return struct.unpack('<I',self.u.mem_read(p,4))[0]
 def wide(self,p):
  if not p:return ''
  data=bytearray()
  for i in range(260):
   c=bytes(self.u.mem_read(p+i*2,2))
   if c==b'\0\0':break
   data+=c
  return data.decode('utf-16le')
 def refresh(self):
  if self.fresh:self.put(self.net+12,self.tick)
  self.put(self.net+16,int(self.backend))
 def registers(self,address,args,sp,ret):
  for i,reg in enumerate(REGS):self.u.reg_write(reg,args[i] if i<len(args) else 0)
  for i,value in enumerate(args[4:]):self.put(sp+i*4,value)
  self.u.reg_write(UC_ARM_REG_SP,sp);self.u.reg_write(UC_ARM_REG_LR,ret);self.u.reg_write(UC_ARM_REG_PC,address)
 def call(self,name,*args):
  saved=self.u.context_save();address=self.exports[name] if isinstance(name,str) else name
  self.current=None;self.registers(address,args,0x7ff000,0x50fff0);self.u.emu_start(address,0,count=2000000)
  assert self.u.reg_read(UC_ARM_REG_PC)==0x50fff0,'API did not return promptly'
  result=self.u.reg_read(UC_ARM_REG_R0);self.u.context_restore(saved);return result
 def step(self,n=1):
  for _ in range(n):
   self.tick+=50;self.refresh()
   for handle,task in list(self.tasks.items()):
    if task['done'] or task['blocked']:continue
    self.current=handle;self.u.context_restore(task['context']);pc=self.u.reg_read(UC_ARM_REG_PC);self.u.emu_start(pc,0,count=2000000)
    assert task['yielded'] or task['done'],'Worker failed to yield'
    task['yielded']=False;task['context']=self.u.context_save();self.current=None
 def until(self,state,n=100):
  for _ in range(n):
   self.step()
   if self.status()[1]==state:return True
  return False
 def status(self):
  assert self.call('AzeraNetworkSnapshot',self.out,32)
  return struct.unpack('<8I',self.u.mem_read(self.out,32))
 def start(self):
  assert self.call('AzeraNetworkInit')==1;assert self.call('AzeraNetworkRequest',1,7)==1
 def close(self):
  self.call('AzeraNetworkClose')
  for _ in range(100):
   self.step()
   if self.call('AzeraNetworkDrained'):return
  raise AssertionError('Shutdown failed to drain')
 def hook(self,u,pc,size,ctx):
  if pc==0x50fff0:u.emu_stop();return
  if pc==0x50ffe0:
   self.tasks[self.current]['done']=True;u.emu_stop();return
  name=self.shims[pc];v=[u.reg_read(r) for r in REGS]+list(struct.unpack('<6I',u.mem_read(u.reg_read(UC_ARM_REG_SP),24)));r=1;pause=False
  if name=='GetTickCount':r=self.tick
  elif name=='GetLastError':r=5
  elif name=='GetModuleFileNameW':
   data='\\DiskB\\AzeraNetwork.dll\0'.encode('utf-16le');u.mem_write(v[1],data);r=len(data)//2-1
  elif name=='LoadLibraryW':r=0 if self.case=='missing-stream' and self.wide(v[0]).endswith('AzeraNetStream.dll') else 0x10000
  elif name=='FreeLibrary':pass
  elif name=='CreateMutexW':r={None:10,'':10,'Azera.Headunit.NetworkOwner.v1':11,'AzeraBridgeLab.NetLock.v1':12}[self.wide(v[2])]
  elif name=='WaitForSingleObject':
   if v[0] in self.tasks:r=0 if self.tasks[v[0]]['done'] else 258
   elif v[0]==11 and self.case=='owner-busy':r=258
   elif v[0]==12 and self.net_locked:r=258
   else:r=0
  elif name=='CreateFileMappingW':r=13
  elif name=='MapViewOfFile':r=0 if self.case=='mapping-failure' else self.net
  elif name=='UnmapViewOfFile':self.calls.append('unmap')
  elif name=='ReleaseMutex':self.calls.append('release-'+str(v[0]))
  elif name=='CloseHandle':self.closed.append(v[0])
  elif name=='InterlockedCompareExchange':
   r=self.get(v[0])
   if r==v[2]:self.put(v[0],v[1])
  elif name=='InterlockedExchange':r=self.get(v[0]);self.put(v[0],v[1])
  elif name=='CreateThread':
   if self.case=='dial-thread-failure' and self.tasks:r=0
   else:
    self.next_handle+=1;r=self.next_handle;saved=u.context_save();self.registers(v[2],[v[3]],0x7ef000-(r-101)*0x10000,0x50ffe0)
    self.tasks[r]=dict(context=u.context_save(),done=False,blocked=False,yielded=False);u.context_restore(saved)
  elif name=='Sleep':pause=True
  elif name=='RegCreateKeyExW':
   key=self.wide(v[1]);self.put(v[7],20 if key.startswith('Drivers') else 21);self.put(v[8],2 if self.key and key.startswith('Drivers') else 1)
   if key.startswith('Drivers'):self.key=True
   r=0
  elif name=='RegSetValueExW':r=5 if self.case=='registry-write-failure' else 0
  elif name=='RegCloseKey':r=0
  elif name=='RegDeleteKeyW':
   key=self.wide(v[1]);r=5 if self.case=='registry-delete-failure' else 0
   if not r:self.deleted.append(key)
   if not r and key=='Drivers\\AzeraWifiNet':self.key=False
  elif name=='ActivateDeviceEx':self.active=self.case!='activate-failure';r=30 if self.active else 0
  elif name=='DeactivateDevice':
   self.calls.append('deactivate');r=int(self.case!='deactivate-failure')
   if r:self.active=False
  elif name=='RasValidateEntryName':assert self.wide(v[1])=='AzeraWifiLab';r=183 if self.profile else 0
  elif name=='RasSetEntryProperties':
   assert v[3]==3472 and self.get(v[2])==3472 and self.get(v[2]+4)==0x10
   self.profile=True;r=0
  elif name=='RasDeleteEntry':
   self.calls.append('delete-profile');r=5 if self.case=='profile-delete-failure' else 0
   if not r:self.profile=False
  elif name=='RasDial':
   assert self.get(v[2])==1464 and self.wide(v[2]+4)=='AzeraWifiLab'
   self.calls.append('dial');self.connection+=1;self.disconnected=False;self.put(v[5],900+self.connection);r=633 if self.case=='dial-failure' else 0
   if self.case=='held-dial':self.tasks[self.current]['blocked']=True;pause=True;r=619
  elif name=='RasHangUp':
   self.calls.append('hangup');self.disconnected=True;r=0
   for task in self.tasks.values():task['blocked']=False
  elif name=='RasGetConnectStatus':self.put(v[1]+4,8193 if self.disconnected else 8192);self.put(v[1]+8,0);r=0
  elif name=='RasGetProjectionInfoW':
   assert v[1]==0x8021 and self.get(v[3])==40 and self.get(v[2])==40
   self.put(v[2]+4,0);u.mem_write(v[2]+8,'10.77.0.2\0'.encode('utf-16le'));r=0
  else:raise AssertionError('Unhandled CE boundary '+name)
  u.reg_write(UC_ARM_REG_R0,r);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
  if pause:
   assert self.current;self.tasks[self.current]['yielded']=True;u.emu_stop()

cases=[]
def record(name,fn):
 fn();cases.append(name);print(name+' passed',flush=True)
def normal():
 v=VM();v.start();assert v.until(4);assert v.status()[7]==0x02004d0a
 assert v.call('AzeraNetworkRequest',0,7);assert v.until(0);assert 'hangup' in v.calls
 assert v.call('AzeraNetworkRequest',1,7);assert v.until(4);assert v.calls.count('dial')==2
 v.close();assert not v.key and not v.profile and not v.active and v.status()[1:3]==(7,0)
record('connect-off-reconnect-close',normal)
def failures():
 for case,error in [('missing-stream',5),('existing-key',183),('existing-profile',183),('registry-write-failure',13),('activate-failure',5),('dial-thread-failure',21),('dial-failure',633)]:
  v=VM(case);v.start();assert v.until(6),(case,v.status());assert v.status()[2]==error,(case,v.status());v.step(20);assert v.calls.count('dial')<=1
  v.close();assert not v.active
  if case=='existing-key':assert v.key and not v.deleted
  elif case=='existing-profile':assert v.profile and 'delete-profile' not in v.calls
record('preparation-and-dial-failures-preserve-unowned-state',failures)
def cancel():
 v=VM('held-dial');v.start();v.step(20);assert v.calls.count('dial')==1 and any(t['blocked'] for t in v.tasks.values())
 assert v.call('AzeraNetworkRequest',0,7);assert v.until(0);assert 'hangup' in v.calls;v.close()
record('cancel-blocked-dial-and-join',cancel)
def epoch():
 v=VM();v.start();assert v.until(4);assert v.call('AzeraNetworkRequest',1,8);assert v.until(4);assert v.status()[4]==8 and v.calls.count('dial')==2;v.close()
record('generation-change-drains-before-redial',epoch)
def partial_map():
 v=VM('mapping-failure');v.start();v.step(2);assert v.status()[1:3]==(6,21);v.close();assert 12 in v.closed and 13 in v.closed,v.closed
record('mapping-failure-closes-partial-resources',partial_map)
def lost_bridge():
 for stale in [False,True]:
  v=VM();v.start();assert v.until(4)
  if stale:v.fresh=False;v.tick+=2100
  else:v.backend=False
  assert v.until(6),v.status();assert 'hangup' in v.calls;assert v.status()[2]==1167;v.close()
record('lost-or-stale-bridge-drops-carrier',lost_bridge)
def busy_bridge():
 v=VM();v.start();assert v.until(4);v.net_locked=True;v.step(25);assert v.status()[1]==4 and 'hangup' not in v.calls
 v.net_locked=False;v.close()
record('contended-bridge-mutex-does-not-fabricate-disconnection',busy_bridge)
def stuck_mutex():
 v=VM();v.start();assert v.until(4);v.net_locked=True;v.step(50);assert v.status()[1]==6 and v.status()[2]==1167
 v.net_locked=False;v.close()
record('permanently-locked-bridge-cannot-retain-connected-status',stuck_mutex)
def owner_busy():
 v=VM('owner-busy');v.start();v.step(2);assert v.status()[1:3]==(6,170);v.close();assert 'release-11' not in v.calls and not v.key
record('another-service-owner-is-preserved',owner_busy)
def absent_bridge():
 v=VM();v.backend=False;v.start();v.step(30);assert v.status()[1]==1 and 'dial' not in v.calls and not v.key;v.close()
record('offline-bridge-waits-without-creating-provider',absent_bridge)
def close_blocked():
 v=VM('held-dial');v.start();v.step(20);assert any(t['blocked'] for t in v.tasks.values());v.close()
 assert 'hangup' in v.calls and all(t['done'] for t in v.tasks.values()) and not v.active and not v.profile
 assert v.call('AzeraNetworkRequest',1,7)==0
record('close-blocked-dial-joins-before-releasing-provider',close_blocked)
def recovery():
 v=VM();v.start();assert v.until(4);v.put(v.net+24,0x2002);assert v.until(6);assert v.status()[2]==v.status()[5]==0x2002
 v.put(v.net+24,0);v.step(20);assert v.status()[1]==6 and v.calls.count('dial')==1
 assert v.call('AzeraNetworkRequest',0,7);assert v.until(0);assert v.call('AzeraNetworkRequest',1,7);assert v.until(4);assert v.calls.count('dial')==2;v.close()
record('bridge-fault-is-sticky-until-explicit-retry',recovery)
def cleanup_failure():
 for case in ['registry-delete-failure','profile-delete-failure','deactivate-failure']:
  v=VM(case);v.start();assert v.until(4);v.close();assert v.status()[1:3]==(7,5),(case,v.status())
record('cleanup-failures-are-reported',cleanup_failure)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
files=[Path(__file__),HERE/'ce/service.c',HERE/'service-api.h',HERE/'net_mailbox.h',HERE.parent/'ce/ce_abi.h']
report=dict(passed=True,compiledARMDLL=True,cases=cases,driverSHA256=sha(DLL),sourceSHA256={str(p.relative_to(ROOT)):sha(p) for p in files},scope='Actual ARM DLL with cooperative CE/RAS boundary fixtures; not original-ROM failure injection or physical timing')
(HERE/'ce-service-validation.json').write_text(json.dumps(report,indent=2)+'\n')
