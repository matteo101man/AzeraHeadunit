"""Execute candidate ARM PE instructions with fault-injected CE storage APIs.
Not a native CE or vehicle test. No physical storage writes.
"""
from pathlib import Path
import importlib.util,json,struct,sys,hashlib
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];OUT=HERE.parent/'GMarket-v2-candidate'
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import UC_HOOK_CODE
from unicorn.arm_const import *
spec=importlib.util.spec_from_file_location('ce',ROOT/'usb-collector/source/validate.py');ce=importlib.util.module_from_spec(spec);spec.loader.exec_module(ce)
REG=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]
INTERNAL=r'\DiskA3\GMarket-v2';TARGET=r'\DiskA3\Isv\MatMessage.dll';RECOVERY=r'\DiskA3\GMarketRecovery\GMarketManage.exe';USB=r'\DiskB\GMarketManage.exe'
BT=r'\DiskA\application\BT\btNeoP.exe';PROXY=r'\DiskA\application\BT\ABH.dll'
ORIGINAL=(ROOT/'My Device/DiskA/application/BT/btNeoP.exe').read_bytes()
class Run(ce.Device):
 def __init__(self,part='manager',binary='GMarketManage.exe',files=None,fault='',base=None):
  if base is None:base=0x1000000 if part=='manager' else 0x10000
  super().__init__(base,exe=OUT/binary)
  with (HERE/part/'build/collector.elf').open('rb') as f:
   e=ELFFile(f);self.symbols={s.name:s['st_value']+base-0x10000 for s in e.get_section_by_name('.symtab').iter_symbols() if s['st_value']}
  self.files={USB:(OUT/'GMarketManage.exe').read_bytes(),BT:ORIGINAL,**(files or {})};self.dirs={r'\DiskA3',r'\DiskB',r'\DiskA3\Isv',INTERNAL,INTERNAL+'\\Logs',r'\DiskA3\GMarketRecovery',r'\DiskA',r'\DiskA\application',r'\DiskA\application\BT'}
  self.fault=fault;self.ops=[];self.calls=[];self.running='';self.thread=0
  if 'gm_modal' in self.symbols:
   # Custom touch modal is a UI boundary here: record its text and answer Yes.
   def modal(u,addr,size,data):
    self.dialogs.append(self.wide(u.reg_read(UC_ARM_REG_R0)));u.reg_write(UC_ARM_REG_R0,6);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
   address=self.symbols['gm_modal'];self.u.hook_add(UC_HOOK_CODE,modal,begin=address,end=address)
  for i,name in enumerate(('CreateToolhelp32Snapshot','Process32First','Process32Next','CloseToolhelp32Snapshot','InterlockedExchange','InterlockedIncrement','CreateThread','Sleep','GetExitCodeThread')):
   addr=0x50d000+i*4;self.optional[name]=addr;self.shims[addr]=name
 def sym(self,n):return self.symbols[n]
 @property
 def deployment_ops(self):return [op for op in self.ops if not any('\\GMarket-install-' in str(p) for p in op[1:])]
 def value(self,n):return self.words(self.sym(n),1)[0]
 def call(self,n,*args):
  self.u.reg_write(UC_ARM_REG_SP,0x71e000);self.u.reg_write(UC_ARM_REG_LR,0x71fff0)
  for r,v in zip(REG,args):self.u.reg_write(r,v)
  self.u.emu_start(self.sym(n),0x71fff0,count=1000000000)
  assert self.u.reg_read(UC_ARM_REG_PC)==0x71fff0,(n,'instruction limit')
  return self.u.reg_read(UC_ARM_REG_R0)
 def action(self,n,internal=False):
  self.outwide(self.sym('gm_exe'),RECOVERY if internal else USB);self.call('gm_run',n)
  assert not self.handles,self.handles
  return self.wide(self.value('gm_result'))
 def hook(self,u,addr,size,data):
  name=self.shims[addr];a=[u.reg_read(r) for r in REG];sp=u.reg_read(UC_ARM_REG_SP);ret=1;self.calls.append(name)
  if name=='GetLastError':ret=self.error
  elif name in ('GetModuleHandleW','LoadLibraryW'):ret=99
  elif name=='FreeLibrary':pass
  elif name=='GetProcAddressW':ret=self.optional.get(self.wide(a[1]),0)
  elif name=='GetFileAttributesW':
   p=self.wide(a[0]);ret=16 if p in self.dirs else 128 if p in self.files else 0xffffffff;self.error=2 if ret==0xffffffff else 0
   if self.fault=='attributes':ret=0xffffffff;self.error=5
  elif name=='GetFileSize':
   ret=len(self.files[self.handles[a[0]][1]]);self.put(a[1],0)
  elif name=='GetDiskFreeSpaceExW':
   for pointer in a[1:]:self.put(pointer,64*1024*1024);self.put(pointer+4,0)
  elif name=='CreateDirectoryW':
   p=self.wide(a[0]);self.dirs.add(p);self.ops.append(('mkdir',p))
  elif name=='CopyFileW':
   x,y=self.wide(a[0]),self.wide(a[1]);assert a[2]==1 and y not in self.files;self.files[y]=self.files[x];self.ops.append(('copy',y))
  elif name=='CreateFileW':
   p=self.wide(a[0]);creation=self.words(sp,1)[0]
   if a[1]==0x80000000:
    ret=self.handle(['read',p,0]) if p in self.files else 0xffffffff;self.error=2 if ret==0xffffffff else 0
   else:
    assert p!=TARGET and ('.pending-' in p or '\\GMarket-install-' in p),('direct live write',p)
    assert creation in (1,3)
    if creation==1:
     assert p not in self.files;self.files[p]=b''
    ret=self.handle(['write',p,0]);self.ops.append(('open-write',p))
  elif name=='ReadFile':
   kind,p,pos=self.handles[a[0]];chunk=self.files[p][pos:pos+a[2]]
   if (self.fault=='readback' and '.pending-' in p) or (self.fault in ('active-readback','quarantine-fail') and p==TARGET):chunk=b'';ret=0
   if chunk:u.mem_write(a[1],chunk)
   self.put(a[3],len(chunk));self.handles[a[0]][2]+=len(chunk)
  elif name=='WriteFile':
   _,p,pos=self.handles[a[0]];assert a[1]%4==0,('unaligned write',p)
   chunk=bytes(u.mem_read(a[1],a[2]));count=17 if self.fault=='short' else len(chunk)
   self.files[p]+=chunk[:count];self.put(a[3],count);self.ops.append(('write',p))
  elif name=='FlushFileBuffers':ret=int(self.fault!='flush')
  elif name=='CloseHandle':
   obj=self.handles.pop(a[0],None);ret=int(not(self.fault=='close' and obj and obj[0]=='write'))
  elif name=='MoveFileW':
   x,y=self.wide(a[0]),self.wide(a[1]);assert y not in self.files
   if self.fault=='rename' or (self.fault=='quarantine-fail' and x==TARGET):ret=0
   else:self.files[y]=self.files.pop(x);self.ops.append(('rename',x,y))
  elif name=='DeleteFileW':
   p=self.wide(a[0]);assert p.startswith(INTERNAL+'\\') or p==PROXY;self.files.pop(p);self.ops.append(('delete',p))
  elif name=='CreateToolhelp32Snapshot':ret=self.handle(['snapshot','',0])
  elif name=='Process32First':
   self.outwide(a[1]+36,self.running or 'explorer.exe');ret=int(self.fault!='enumeration')
  elif name=='Process32Next':self.error=5 if self.fault=='enumeration-next' else 18;ret=0
  elif name=='CloseToolhelp32Snapshot':self.handles.pop(a[0]);ret=int(self.fault!='snapshot-close')
  elif name=='PostMessageW':pass
  elif name=='MessageBoxW':self.dialogs.append(self.wide(a[1]));ret=6
  elif name=='CreateThread':self.thread=a[2];ret=777
  elif name=='GetTickCount':ret=1000
  elif name=='GetForegroundWindow':ret=0
  elif name=='InterlockedExchange':ret=self.words(a[0],1)[0];self.put(a[0],a[1])
  elif name=='InterlockedIncrement':ret=self.words(a[0],1)[0]+1;self.put(a[0],ret)
  elif name=='OutputDebugStringW':pass
  elif name=='ExitThread':u.emu_stop();return
  else:raise AssertionError(name)
  u.reg_write(UC_ARM_REG_R0,ret&0xffffffff);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))

results=[]
def record(name):results.append({'case':name,'passed':True});print(name,flush=True)
d=Run();result=d.action(101);assert result.startswith('Installed'),result
assert d.files[TARGET]==(OUT/'MatMessage.dll').read_bytes() and RECOVERY in d.files
installed=dict(d.files)
activation=[x for x in d.ops if x[0]=='rename'][-1];assert activation[-1]==TARGET
record('full install verifies recovery and payloads before hook activation')
captured=(HERE/'base/previous-capture-loader-20261013.dll').read_bytes()
d=Run(files={TARGET:captured});assert d.action(101).startswith('Installed')
record('exact physically captured GMarket loader upgrades through verified installation')
changed=bytearray(captured);changed[400]^=1
d=Run(files={TARGET:bytes(changed)});assert 'Unrecognized active hook' in d.action(101) and not d.deployment_ops
record('one-byte changed captured loader is refused without deployment')
d=Run(files={TARGET:(HERE/'base/previous-usb-policy-loader.dll').read_bytes()});assert d.action(101).startswith('Installed') and d.files[TARGET]==installed[TARGET]
record('exact previously deployed revision-6 loader upgrades to USB-default logging without quarantine')
d=Run(files={TARGET:(HERE/'base/previous-usb-policy-loader.dll').read_bytes()});b=bytearray(d.files[TARGET]);b[0x300]^=1;d.files[TARGET]=bytes(b);d.action(101);assert d.files[TARGET]==bytes(b) and not d.deployment_ops
record('damaged revision-6 loader is refused without deployment')

d=Run(files=installed);assert 'quarantined' in d.action(102,True);assert TARGET not in d.files
assert len(d.files)>=len(installed)
assert d.action(101,True).startswith('Installed');assert d.files[TARGET]==installed[TARGET]
record('USB-free quarantine and repair')
d=Run(files={k:v for k,v in installed.items() if k!=USB});assert 'uninstalled' in d.action(103,True)
assert TARGET not in d.files and RECOVERY in d.files
assert d.action(101,True).startswith('Installed')
record('USB-free uninstall retains recovery and can reinstall')
for process in ('HGAMedia.exe','UComH_New.exe','AzeraVoice.exe','AzeraHeronSplash.exe','AzeraWifiCheck.exe','AzeraDesktop.exe'):
 d=Run(files=installed);d.running=process;d.action(101);assert not d.deployment_ops
record('all live OEM/helper processes block maintenance')
for fault in ('enumeration','enumeration-next','snapshot-close','attributes'):
 d=Run(fault=fault);d.action(101);assert TARGET not in d.files and not d.deployment_ops
record('incomplete process/storage state fails closed')
d=Run(files={TARGET:b'foreign'});d.action(101);assert d.files[TARGET]==b'foreign' and not d.deployment_ops
record('unknown active hook is preserved without writes')
for fault in ('short','flush','close','readback','rename'):
 d=Run(fault=fault);d.action(101);assert TARGET not in d.files
 record('interrupted/faulted deployment: '+fault)
# Single-file write faults execute the same real deployed manager instructions.
for fault in ('active-readback','quarantine-fail'):
 d=Run(fault=fault);d.outwide(0x700000,TARGET);d.u.mem_write(0x701000,b'abcd'*8)
 assert not d.call('gm_write_source',0x700000,0x701000,32,0)
 if fault=='active-readback':assert TARGET not in d.files and any('.gmarket-quarantine-' in p for p in d.files)
 else:assert TARGET in d.files
 record('post-activation failure: '+fault)
d=Run(files=installed);bad=INTERNAL+'\\AzeraVoice.exe';d.files[bad]=b'damaged';result=d.action(101,True)
assert result.startswith('Installed') and d.files[bad]==(OUT/'AzeraVoice.exe').read_bytes()
assert any(p.startswith(bad+'.gmarket-quarantine-') and v==b'damaged' for p,v in d.files.items())
record('offline repair preserves damaged asset then restores embedded bytes')
d=Run(files=installed);d.files[bad]=b'unknown';d.action(103,True);assert d.files[bad]==b'unknown' and TARGET not in d.files
record('uninstall preserves changed assets')
d=Run(files=installed);assert 'allowed' in d.action(104,True);assert INTERNAL+'\\Logging.enabled' in d.files
assert 'disabled' in d.action(105,True);assert INTERNAL+'\\Logging.enabled' not in d.files and INTERNAL+'\\Logging.disabled' in d.files
assert 'allowed' in d.action(104,True) and INTERNAL+'\\Logging.disabled' not in d.files
record('global logging on/off persists and reads back')
for enabled in (False,True):
 d=Run(part='scene',binary='AzeraScene.dll')
 if not enabled:d.dirs.discard(r'\DiskB');d.files[INTERNAL+chr(92)+'Logging.enabled']=b'\1'
 d.u.mem_write(0x700100,b'\0'*32);d.call('MatM_WndProc',0x700100)
 assert bool(d.thread)==enabled
 d.outwide(0x700000,'test');d.call('logline',0x700000)
 if not enabled:
  assert not d.ops and 'InterlockedExchange' not in d.calls
  d.call('bt_diag_mark_report');assert not d.thread
 record('scene USB logging '+('on by default without enable flag' if enabled else 'off without USB despite legacy enable flag'))
d=Run(part='scene',binary='AzeraScene.dll',files={INTERNAL+chr(92)+'Logging.disabled':b'\1'})
d.u.mem_write(0x700100,b'\0'*32);d.call('MatM_WndProc',0x700100);assert not d.thread and not d.ops
record('manual logging OFF overrides connected USB')
d=Run(part='scene',binary='AzeraScene.dll');d.u.mem_write(0x700100,b'\0'*32);d.call('MatM_WndProc',0x700100);assert d.value('gm_logging')==1
d.dirs.discard(r'\DiskB');d.put(d.sym('runtime_published'),1);before=len(d.ops);d.call('runtime_writer',0)
assert d.value('runtime_failed')==1 and len(d.ops)==before and 'WriteFile' not in d.calls
record('runtime writer aborts without creating or writing a log when USB is removed before worker runs')
class UnplugRun(Run):
 def hook(self,u,addr,size,data):
  name=self.shims[addr];a=[u.reg_read(r) for r in REG]
  if name=='CreateFileW' and self.wide(a[0]).startswith(INTERNAL+'\\Logs\\Azera-menu-runtime-'):
   path=self.wide(a[0]);assert path not in self.files;self.files[path]=b'';ret=self.handle(['write',path,0]);self.ops.append(('open-write',path))
  elif name=='Sleep':
   self.dirs.discard(r'\DiskB');self.after_unplug=len([x for x in self.ops if x[0]=='write']);ret=0
  else:return super().hook(u,addr,size,data)
  u.reg_write(UC_ARM_REG_R0,ret);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
d=UnplugRun(part='scene',binary='AzeraScene.dll');d.u.mem_write(0x700100,b'\0'*32);d.call('MatM_WndProc',0x700100)
d.call('runtime_writer',0);assert d.value('gm_logging')==0 and d.value('runtime_failed')==1 and not d.handles
assert d.after_unplug>0 and len([x for x in d.ops if x[0]=='write'])==d.after_unplug
record('active runtime writer stops and closes its file after USB removal without another write')

for part,binary,function in [('voice','AzeraVoice.exe','write_diagnostic'),('splash','AzeraHeronSplash.exe','trace')]:
 d=Run(part=part,binary=binary);d.outwide(0x700000,'test');d.call(function,0x700000,4)
 assert not d.calls and not d.ops
 record(part+' off performs no diagnostic APIs')
report={'passed':True,'scope':'actual ARM instructions, mocked CE APIs; not physical/native validation','cases':results,'runtimeLogging':{'defaultOnWithUSB':True,'offWithoutUSB':True,'manualOffOverridesUSB':True,'unplugStopsWrites':True,'activationAtComponentStartup':True},'managerSHA256':hashlib.sha256((OUT/'GMarketManage.exe').read_bytes()).hexdigest()}
(OUT/'arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({'passed':True,'cases':len(results)}))
