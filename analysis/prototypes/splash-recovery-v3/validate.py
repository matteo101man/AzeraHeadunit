from pathlib import Path
import importlib.util,json,struct,sys
ROOT=Path(__file__).resolve().parents[3]
spec=importlib.util.spec_from_file_location('collector_fixture',ROOT/'usb-collector/source/validate.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
from unicorn.arm_const import *
USB=r'\DiskB\AzeraSplashCheck-v3';OUT=USB+r'\Azera-splash-results';RUN=OUT+r'\Run00000001';TARGET=r'\DiskA3\Isv\MatMessage.dll'
class Device(m.Device):
 def __init__(self,mode='normal',version=7,base=0x10000,events=None):
  super().__init__(base,mode,ROOT/'usb-splash-recovery/AzeraSplashCheck-v3/AzeraSplashCheck.exe')
  self.files={TARGET:(ROOT/f'usb-sky-menu/AzeraSkyMenu-v{version}/MatMessage.dll').read_bytes(),r'\DiskA\application\UComH_New.exe':b'original factory fixture',r'\DiskA3\unrelated.txt':b'keep me',r'\DiskA2\maps\untouched.bin':b'never access'}
  self.dirs={r'\DiskB',USB,r'\DiskA',r'\DiskA\application',r'\DiskA3',r'\DiskA3\Isv',r'\Windows'}
  if mode=='missing':del self.files[TARGET]
  if mode=='unknown':self.files[TARGET]=b'unknown OEM or third-party plugin'
  if mode=='existing':self.dirs|={OUT,RUN};self.files[RUN+r'\old.txt']=b'old results'
  if mode=='occupied':self.files[r'\DiskA3\Isv\MatMessage.disabled-00000001']=b'foreign quarantine name'
  self.original=dict(self.files);self.moves=[];self.show_requests=[];self.events=list(events or [2]);self.quit=False;self.proc=0;self.tick=0;self.report_flushes=0;self.changed=False;self.process_closed=False
  if mode.startswith('damaged'):
   b=self.files[TARGET];self.files[TARGET]=b[:24576]+bytes(8192)+b[32768:]
   if mode=='damaged-unknown':self.files[TARGET]=bytes(len(b))
   if mode=='damaged-wrong-size':self.files[TARGET]+=b'x'
   self.original=dict(self.files)
  self.allowed={x['device_path'] for x in json.loads((Path(__file__).with_name('baselines.json')).read_text())['original_files']}
  self.launches=[];self.launch_names=[];self.process_index=0
  if mode.startswith('launch'):
   if mode!='launch-plugin-present':del self.files[TARGET]
   for row in json.loads((Path(__file__).with_name('baselines.json')).read_text())['original_files'][:2]:self.files[row['device_path']]=Path(row['source']).read_bytes()
   if mode=='launch-controller-existing':self.launch_names=['UComH_New.exe']
   if mode=='launch-already-running':self.launch_names=['UComH_New.exe','HGAMedia.exe']
   if mode=='launch-bad-controller':self.files[r'\DiskA\application\UComH_New.exe']=b'changed controller'
   if mode=='launch-bad-media':self.files[r'\DiskA\application\AV\HGAMedia.exe']=b'changed media'
   self.original=dict(self.files)
  addr=max(self.shims)+4
  for name in ['CreateToolhelp32Snapshot','Process32First','Process32Next','CloseToolhelp32Snapshot']:
   self.shims[addr]=name;self.optional[name]=addr;addr+=4
 def hook(self,u,addr,size,data):
  name=self.shims[addr];a=[u.reg_read(r) for r in (UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)];sp=u.reg_read(UC_ARM_REG_SP);ret=1
  if name=='GetModuleFileNameW':
   p=(r'\DiskA\bad.exe' if self.mode=='wrongdrive' else USB+r'\AzeraSplashCheck.exe');self.outwide(a[1],p);ret=len(p)
  elif name=='GetFileAttributesW':
   p=self.wide(a[0]);ret=16 if p in self.dirs else 0x80 if p in self.files else 0xffffffff
   if p==TARGET and self.mode=='special':ret=0x480
   if ret==0xffffffff:self.error=2
  elif name=='CreateDirectoryW':
   p=self.wide(a[0]);assert p==OUT or p.startswith(OUT+r'\Run');self.writes.append(('mkdir',p))
   if self.mode=='setupfail':ret=0;self.error=5
   elif p in self.dirs:ret=0;self.error=183
   else:self.dirs.add(p)
  elif name=='CreateFileW':
   p=self.wide(a[0]);create=self.words(sp,1)[0]
   if a[1]==0x80000000:
    assert p in self.allowed or p==TARGET or p.startswith(OUT+'\\') or p.startswith((r'\DiskA3\Isv\MatMessage.disabled-',r'\DiskA3\Isv\MatMessage.damaged-v7-')),p
    assert create==3;self.reads.append(p)
    if p not in self.files:ret=0xffffffff;self.error=2
    else:ret=self.handle(['read',p,0])
   else:
    assert a[1]==0x40000000 and create==1 and p.startswith(OUT+'\\'),p
    if p in self.files:ret=0xffffffff;self.error=80
    elif self.mode=='createfail' and p.endswith('report.txt'):ret=0xffffffff;self.error=112
    else:self.files[p]=b'';self.writes.append(('create',p));ret=self.handle(['write',p,0])
  elif name=='ReadFile':
   kind,p,pos=self.handles[a[0]];assert kind=='read'
   if self.mode.startswith('damaged') and pos>=32768:ret=0;self.error=38;self.put(a[3],0)
   elif self.mode in ('readfail','capture-readfail') and p==TARGET:ret=0;self.error=23;self.put(a[3],0)
   else:
    b=self.files[p][pos:pos+a[2]];u.mem_write(a[1],b);self.put(a[3],len(b));self.handles[a[0]][2]+=len(b)
  elif name=='WriteFile':
   kind,p,pos=self.handles[a[0]];assert kind=='write';b=bytes(u.mem_read(a[1],a[2]))
   if self.mode=='backupwrite' and p.endswith('MatMessage-original.dll'):self.put(a[3],0);ret=0;self.error=112
   elif self.mode=='capture-writefail' and p.endswith('MatMessage-installed.dll'):self.put(a[3],0);ret=0;self.error=112
   elif self.mode=='logwrite' and p.endswith('report.txt'):self.put(a[3],0);ret=0;self.error=112
   else:self.files[p]+=b;self.put(a[3],len(b));self.writes.append(('write',p))
  elif name=='FlushFileBuffers':
   _,p,_=self.handles[a[0]]
   if p.endswith('report.txt'):self.report_flushes+=1
   if self.mode=='logflush' and p.endswith('report.txt') or self.mode=='backupflush' and p.endswith('MatMessage-original.dll'):ret=0;self.error=112
   if self.mode=='capture-flushfail' and p.endswith('MatMessage-installed.dll'):ret=0;self.error=112
  elif name=='CloseHandle':
   _,p,_=self.handles.pop(a[0])
   if self.mode=='sourcechanged' and p.endswith('MatMessage-original.dll') and not self.changed:self.files[TARGET]=b'changed while verifying';self.changed=True
   if self.mode=='capture-changed' and p.endswith('MatMessage-installed.dll') and not self.changed:self.files[TARGET]=b'changed during capture';self.changed=True
  elif name=='CreateProcessW':
   path=self.wide(a[0]);args=self.words(sp,6);assert a[1:]==[0,0,0] and list(args[:5])==[0,0,0,0,0]
   assert path in (r'\DiskA\application\UComH_New.exe',r'\DiskA\application\AV\HGAMedia.exe')
   if self.mode=='launch-createfail':ret=0;self.error=5
   else:
    self.launches.append(path);ph=self.handle(['spawn',path,0]);th=self.handle(['spawn-thread',path,0]);u.mem_write(args[5],struct.pack('<4I',ph,th,123,124))
    if self.mode=='launch-auto-media':self.launch_names+=['UComH_New.exe','HGAMedia.exe']
    elif self.mode not in ('launch-no-controller','launch-media-exits'):self.launch_names.append(path.rsplit('\\',1)[-1])
    elif self.mode=='launch-media-exits' and path.endswith('UComH_New.exe'):self.launch_names.append('UComH_New.exe')
  elif name=='FindFirstFileW':
   pattern=self.wide(a[0]);p=pattern[:-2];items=sorted(q for q in self.dirs|self.files.keys() if q.rsplit('\\',1)[0]==p) if pattern.endswith('\\*') else [pattern] if pattern in self.files else []
   if not items:ret=0xffffffff;self.error=18
   else:self.fillfind(a[1],items[0]);ret=self.handle(['find',items,1])
  elif name=='FindNextFileW':
   _,items,i=self.handles[a[0]]
   if i==len(items):ret=0;self.error=18
   else:self.fillfind(a[1],items[i]);self.handles[a[0]][2]+=1
  elif name=='FindClose':self.handles.pop(a[0])
  elif name=='MoveFileW':
   p,q=self.wide(a[0]),self.wide(a[1]);assert p==TARGET and q.startswith((r'\DiskA3\Isv\MatMessage.disabled-',r'\DiskA3\Isv\MatMessage.damaged-v7-'));assert self.mode.startswith('damaged') or self.files[p] in [(ROOT/f'usb-sky-menu/AzeraSkyMenu-v{v}/MatMessage.dll').read_bytes() for v in (7,8,9,10)]
   assert self.mode.startswith('damaged') or any(k.endswith('MatMessage-original.dll') and v==self.files[p] for k,v in self.files.items())
   if self.mode in ('locked','damaged-locked'):ret=0;self.error=32
   elif self.mode=='renamecollision':self.files[q]=b'foreign race file';ret=0;self.error=183
   else:assert q not in self.files;self.files[q]=self.files.pop(p);self.moves.append((p,q))
  elif name=='LoadLibraryW':ret=0 if self.mode=='notoolhelp' else 9
  elif name=='GetModuleHandleW':ret=1
  elif name=='GetProcAddressW':ret=self.optional.get(self.wide(a[1]),0)
  elif name=='FreeLibrary':pass
  elif name=='CreateToolhelp32Snapshot':assert a[0]==0x40000002;ret=self.handle(['process',0,0])
  elif name=='Process32First':
   assert self.words(a[1],1)[0]==564
   if self.mode=='processfail':ret=0;self.error=5
   else:
    self.process_index=0;self.process_names=['explorer.exe']+self.launch_names
    if self.mode in ('running','show','damaged-running'):self.process_names=['HGAMedia.exe']
    u.mem_write(a[1],bytes(564));self.put(a[1],564);self.put(a[1]+8,123);self.put(a[1]+20,2);self.outwide(a[1]+36,self.process_names[0])
  elif name=='Process32Next':
   self.process_index+=1
   if self.process_index<len(self.process_names):self.outwide(a[1]+36,self.process_names[self.process_index]);self.put(a[1]+8,123)
   else:ret=0;self.error=18
  elif name=='CloseToolhelp32Snapshot':self.handles.pop(a[0]);self.process_closed=True
  elif name=='RegOpenKeyExW':
   assert a[3]==0x20019
   if self.wide(a[1])=='Init':self.put(self.words(sp,1)[0],self.handle(['reg',0,0]));ret=0
   else:ret=2
  elif name=='RegEnumValueW':
   if a[1]:ret=259
   else:
    self.outwide(a[2],'Launch50');self.put(a[3],8);reserved,typ,dat,nb=self.words(sp,4);self.put(typ,1);b='AutoStartUp.exe\0'.encode('utf-16le');u.mem_write(dat,b);self.put(nb,len(b));ret=0
  elif name=='RegEnumKeyExW':ret=259
  elif name=='RegCloseKey':self.handles.pop(a[0])
  elif name=='GetForegroundWindow':ret=60
  elif name=='GetWindow':
   if a[1]==0:ret=60
   elif a[1]==2:ret=61 if a[0]==60 and (self.mode=='show' or 'HGAMedia.exe' in self.launch_names) else 0
   else:ret=0
  elif name=='GetParent':ret=0
  elif name=='GetWindowThreadProcessId':self.put(a[1],123 if a[0]==61 else 999);ret=2
  elif name=='GetWindowTextW':self.outwide(a[1],'OEM frame' if a[0]==61 else 'Desktop')
  elif name=='GetClassNameW':self.outwide(a[1],'MediaFrame' if a[0]==61 else 'DesktopExplorerWindow')
  elif name=='IsWindowVisible':ret=0 if a[0]==61 else 1
  elif name=='GetClientRect':u.mem_write(a[1],struct.pack('<iiii',0,0,800,480))
  elif name=='SetWindowPos':assert a[0]==61;self.show_requests.append(a[0])
  elif name=='GetSystemMetrics':ret=800 if a[0]==0 else 480
  elif name=='GlobalMemoryStatus':u.mem_write(a[0],struct.pack('<8I',32,10,256000000,120000000,0,0,0,0))
  elif name=='GetDiskFreeSpaceExW':
   ptrs=[a[1],a[2],a[3]]
   for p in ptrs:u.mem_write(p,struct.pack('<Q',1000000000))
  elif name=='GetTickCount':self.tick+=100;ret=self.tick
  elif name=='GetCurrentProcessId':ret=789
  elif name=='RegisterClassW':self.proc=self.words(a[0]+4,1)[0]
  elif name=='CreateWindowExW':ret=70
  elif name=='DestroyWindow':self.quit=True
  elif name=='GetMessageW':
   if self.quit or not self.events:ret=0
   else:
    e=self.events.pop(0);u.mem_write(a[0],struct.pack('<7I',70,0x113 if e in ('timer','launch-timer') else 0x111,1 if e=='timer' else 2 if e=='launch-timer' else e,0,0,0,0))
  elif name=='DispatchMessageW':
   values=self.words(a[0],4)
   for r,v in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3),values):u.reg_write(r,v)
   u.reg_write(UC_ARM_REG_PC,self.proc);return
  elif name=='MessageBoxW':self.dialogs.append(self.wide(a[1]));ret=7 if self.mode in ('cancel','damaged-cancel') and a[3]==4 else 6
  elif name=='SetTimer':
   if self.mode=='launch-timerfail' and a[1]==2:ret=0;self.error=8
  elif name in ('SetWindowTextW','ShowWindow','TranslateMessage','DefWindowProcW','PostQuitMessage','KillTimer'):pass
  elif name=='GetLastError':ret=self.error
  elif name=='ExitThread':self.exited=True;self.exitcode=a[0];u.emu_stop();return
  else:raise AssertionError(name)
  u.reg_write(UC_ARM_REG_R0,ret&0xffffffff);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
 def run(self):
  self.u.emu_start(self.entry,0,count=500000000);assert self.exited and not self.handles
  for p,v in self.original.items():
   if p==TARGET and (self.moves or self.changed):continue
   assert self.files[p]==v,p
  assert all(p.startswith(OUT+'\\') or p==OUT for _,p in self.writes)
  return self
 def log(self):return ''.join(v.decode('utf-16',errors='replace') for p,v in self.files.items() if p.startswith(OUT+'\\') and p.endswith('report.txt'))
cases=[]
def test(mode='normal',v=7,base=0x10000,events=None):
 d=Device(mode,v,base,events).run();cases.append({'mode':mode,'version':v,'base':hex(base),'passed':True});return d
for v in (7,8,9,10):
 d=test(v=v);assert len(d.moves)==1 and 'REPAIR PASS' in d.log() and TARGET not in d.files
d=test(base=0x200000);assert d.moves
d=test('occupied');assert d.moves[0][1].endswith('00000002')
d=test('existing');assert d.moves and d.files[RUN+r'\old.txt']==b'old results'
for mode in ('unknown','missing','special','readfail','running','notoolhelp','processfail','cancel','backupwrite','backupflush','sourcechanged','locked','renamecollision'):
 d=test(mode);assert not d.moves,mode
for mode in ('wrongdrive','setupfail','createfail','logwrite','logflush'):
 d=test(mode);assert not d.moves and not d.reads,mode
d=test('show',events=[3]);assert d.show_requests==[61] and not d.moves
d=test(events=[1,4]+['timer']*18);assert not d.moves and '90-second monitoring complete' in d.log()
d=test('unknown',events=[1]);assert d.files[RUN+r'\MatMessage-installed.dll']==d.files[TARGET] and 'CAPTURE VERIFIED' in d.log() and not d.moves and not d.launches
for mode in ('capture-readfail','capture-writefail','capture-flushfail','capture-changed'):
 d=test(mode,events=[1]);assert 'CAPTURE VERIFIED' not in d.log() and not d.moves and not d.launches
for mode in ('launch-normal','launch-controller-existing','launch-already-running','launch-createfail','launch-bad-controller','launch-bad-media','launch-no-controller','launch-media-exits','launch-timerfail','launch-auto-media','launch-plugin-present'):
 d=test(mode,events=[5]+['launch-timer']*15)
 if mode in ('launch-normal','launch-media-exits'):assert d.launches==[r'\DiskA\application\UComH_New.exe',r'\DiskA\application\AV\HGAMedia.exe']
 elif mode=='launch-controller-existing':assert d.launches==[r'\DiskA\application\AV\HGAMedia.exe']
 elif mode in ('launch-bad-media','launch-no-controller','launch-auto-media'):assert d.launches==[r'\DiskA\application\UComH_New.exe']
 else:assert not d.launches,mode
 if mode in ('launch-normal','launch-controller-existing','launch-already-running'):assert d.show_requests==[61]
 assert not d.moves
for mode in ('damaged-normal','damaged-cancel','damaged-unknown','damaged-wrong-size','damaged-locked','damaged-running'):
 d=test(mode,events=[6]);assert bool(d.moves)==(mode=='damaged-normal')
 if d.moves:assert d.moves[0][1].startswith(r'\DiskA3\Isv\MatMessage.damaged-v7-') and 'complete backup unavailable' in d.log()
result={'passed':True,'method':'Actual compiled ARM CE PE with relocated image and bounded filesystem/process/window/API fixtures','cases':cases,'physical_device_tested':False,'no_oem_file_writes':True}
(ROOT/'usb-splash-recovery/arm-validation-v3.json').write_text(json.dumps(result,indent=2)+'\n');print(f'{len(cases)} splash diagnostic ARM cases passed')
