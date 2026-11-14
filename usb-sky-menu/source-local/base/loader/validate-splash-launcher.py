"""Execute loader ARM startup worker and lazy Homebrew paths with fault-injected CE APIs."""
from pathlib import Path
import struct,json,hashlib
HERE=Path(__file__).resolve().parent
p=HERE/'validate-loader.py';ns={'__file__':str(p)};code=p.read_text();exec(compile(code[:code.index('\ncases=[]')],str(p),'exec'),ns)
regs=(ns['UC_ARM_REG_R0'],ns['UC_ARM_REG_R1'],ns['UC_ARM_REG_R2'],ns['UC_ARM_REG_R3'])
class Launcher(ns['Device']):
 def __init__(self,mode='ready'):
  self.launch_mode=mode;self.jobs={};self.starts=0;self.launches=[];self.logs=[];self.closed_new=[];self.async_api=[];super().__init__(ns['SCENE'])
 def hook(self,u,addr,size,ctx):
  name=self.shims[addr];a=[u.reg_read(r) for r in regs];ret=None;sp=u.reg_read(ns['UC_ARM_REG_SP'])
  if name=='GetModuleHandleW' and self.wide(a[0])=='coredll.dll':ret=0 if self.launch_mode=='core' else 26
  elif name=='GetProcAddressW' and a[0]==26:
   n=self.wide(a[1]);ret=0 if (self.launch_mode=='thread-api' and n in ('CreateThread','GetExitCodeThread')) or(self.launch_mode=='process-api' and n=='CreateProcessW') else next((p for p,v in self.shims.items() if v==n),None)
   if ret is None:ret=0x50e000+len(self.shims)*4;self.shims[ret]=n
  elif name=='CreateThread':
   assert a[:2]==[0,0] and self.base<=a[2]<self.base+0x10000 and a[3]==0 and self.words(sp,2)==(0,0)
   self.starts+=1;ret=0 if self.launch_mode=='thread-fail' else self.handle(['startup-worker','',0])
   if ret:self.jobs[ret]=[a[2],259]
  elif name=='GetExitCodeThread':assert a[0] in self.jobs;self.put(a[1],self.jobs[a[0]][1]);ret=1
  elif name=='GetFileAttributesW':
   path=self.wide(a[0]);assert path in (r'\DiskB\AzeraSafeMenu-v1\DisableHeronSplash.txt',r'\DiskB\AzeraSafeMenu-v1\AzeraHeronSplash.exe')
   self.async_api.append(name)
   ret=(0x80 if self.launch_mode=='optout' else 0xffffffff) if path.endswith('DisableHeronSplash.txt') else(0xffffffff if self.launch_mode=='missing' else 0x80)
  elif name=='CreateProcessW':
   assert self.wide(a[0])==r'\DiskB\AzeraSafeMenu-v1\AzeraHeronSplash.exe' and a[1:]==[0,0,0]
   extra=self.words(sp,6);assert extra[:5]==(0,0,0,0,0);self.launches.append(self.wide(a[0]));self.async_api.append(name)
   self.u.mem_write(extra[5],struct.pack('<4I',810,811,900,901));ret=int(self.launch_mode!='launch-fail')
  elif name=='GetTickCount':ret=12345
  elif name=='CreateFileW' and self.wide(a[0]).startswith(r'\DiskB\Azera-splash-launch-'):
   assert a[1:]==[0x40000000,1,0] and self.words(sp,3)==(1,0x80,0)
   self.async_api.append(name);ret=0xffffffff if self.launch_mode=='log-fail' else self.handle(['startup-log','',0])
  elif name=='WriteFile' and self.handles[a[0]][0]=='startup-log':
   self.logs.append(bytes(u.mem_read(a[1],a[2])));self.put(a[3],a[2]);self.async_api.append(name);ret=1
  elif name=='FlushFileBuffers':self.async_api.append(name);ret=1
  elif name=='CloseHandle' and a[0] in (810,811):self.closed_new.append(a[0]);ret=1
  elif name=='CloseHandle' and self.handles.get(a[0],[''])[0] in ('startup-log','startup-worker'):self.handles.pop(a[0]);ret=1
  elif name=='IsWindow' and a[0]==42 and self.launch_mode=='invalid-frame':ret=0
  if ret is not None:
   self.calls.append(name);u.reg_write(ns['UC_ARM_REG_R0'],ret&0xffffffff);u.reg_write(ns['UC_ARM_REG_PC'],u.reg_read(ns['UC_ARM_REG_LR']));return
  return super().hook(u,addr,size,ctx)
 def finish(self):
  for h,job in self.jobs.items():job[1]=self.call(job[0],0)
  self.call(self.callback,0x71e000)
 def logtext(self):return b''.join(self.logs).decode('utf-16-le',errors='ignore')

cases=[]
x=Launcher();assert x.starts==1 and not x.async_api and not x.loads
for i in range(30):x.call(x.callback,0x71e000)
assert x.starts==1 and not x.async_api and not x.loads and not x.launches
assert 'ReadFile' not in x.calls and 'CreateFileW' not in x.calls and 'Sleep' not in x.calls
cases.append({'case':'First valid media frame starts one actual ARM worker; repeated callback has no USB reads/writes, processlaunch, sleeps or scene loads','passed':True})
x.finish();assert len(x.launches)==1 and x.closed_new==[811,810] and not x.handles
assert 'launch submitted' in x.logtext()
for i in range(30):x.call(x.callback,0x71e000)
assert x.starts==1 and len(x.launches)==1 and not x.loads
cases.append({'case':'Actual background worker launches exact USB helper once, closes child process/thread handles, logs and never retries','passed':True})
for mode in ('invalid-frame','core','thread-api','thread-fail','optout','missing','process-api','launch-fail','log-fail'):
 y=Launcher(mode)
 for i in range(5):y.call(y.callback,0x71e000)
 assert not y.async_api and not y.loads
 if y.jobs:y.finish()
 if mode=='log-fail':assert len(y.launches)==1 and y.closed_new==[811,810]
 elif mode=='launch-fail':assert len(y.launches)==1 and not y.closed_new and 'launch failed' in y.logtext()
 else:assert not y.launches,(mode,y.launches)
 if mode=='invalid-frame':assert not y.starts
 for i in range(5):y.call(y.callback,0x71e000)
 assert y.starts<=1 and len(y.launches)<=1 and not y.loads and not y.posts
 assert not any(n in y.calls for n in ('ShowWindow','DestroyWindow','LoadLibraryW','SendMessageW','TerminateProcess','DeleteFileW','MoveFileW'))
cases.append({'case':'Invalid frame, missingcore/threadAPI/threadlaunch/helper/optout/processAPI/processlaunch/logfault fail open without OEM actions or retry','passed':True})
h=next(iter(x.windows));x.call(x.classes['AzeraSafeMenuLauncher'],h,0x202,0,0)
assert x.loads==1 and x.posts==[[2000,0x202,0,0]]
x.call(x.callback,0x71e000);assert x.loads==1 and x.forwarded==2 and x.starts==1 and len(x.launches)==1
cases.append({'case':'Homebrew remains lazy and verified; explicit launcher tap loads once and forwards callbacks independently of startuphelper','passed':True})
report={'passed':True,'method':__doc__,'sha256':hashlib.sha256(ns['DLL'].read_bytes()).hexdigest(),'cases':cases,'physicalDeviceTested':False}
(HERE.parent/'safe-splash-launcher-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
