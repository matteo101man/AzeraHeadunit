from pathlib import Path
import sys,importlib.util,struct,json
ROOT=Path(__file__).resolve().parents[3]
spec=importlib.util.spec_from_file_location('collector_fixture',ROOT/'usb-collector/source/validate.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
from unicorn.arm_const import *
SRC=r'\DiskA2\ASR_DB';REQ=SRC+r'\RealSpeakSolov4\speech\components\ps_vf_samanthaslow_dri40s_vssq5_f22.dat'
USB=r'\DiskB\AzeraASRBackup-v2';OUT=USB+r'\Azera-ASR-backup';RUN=OUT+r'\Run00000001'
class Device(m.Device):
 def __init__(self,mode='normal',base=0x10000):
  super().__init__(base,mode,ROOT/'usb-asr-backup/AzeraASRBackup-v2/AzeraASRBackup.exe')
  self.dirs={r'\DiskB',USB,r'\DiskA2',SRC,SRC+r'\RealSpeakSolov4',SRC+r'\RealSpeakSolov4\speech',SRC+r'\RealSpeakSolov4\speech\components',SRC+r'\資料'}
  self.files={REQ:bytes(range(256))*400,SRC+r'\資料\resource.dat':b'private unicode fixture',SRC+r'\zero.dat':b'',r'\DiskA2\maps\do-not-read.bin':b'original maps'}
  self.proc=0;self.showed=False;self.cancelled=False;self.ops=[];self.output_run=RUN
  self.tick=0;self.status_text=[];self.flushed_reports=[]
  if mode=='emptyfont':self.files[REQ]=b''
  if mode=='missing':self.dirs={p for p in self.dirs if not p.startswith(SRC)};self.files={p:v for p,v in self.files.items() if not p.startswith(SRC)}
  if mode=='missingasset':del self.files[REQ]
  if mode=='existing':self.dirs|={OUT,RUN};self.files[RUN+r'\old.txt']=b'keep old backup';self.output_run=OUT+r'\Run00000002'
  if mode=='containerfile':self.files[OUT]=b'foreign file'
  if mode=='deep':
   path=SRC
   for i in range(22):path+=r'\a';self.dirs.add(path)
   self.files[path+r'\deep.dat']=b'not reached'
  if mode=='longpath':self.files[SRC+'\\'+'z'*240]=b'not reached'
  self.original=dict(self.files)
 def fillfind(self,p,path):
  super().fillfind(p,path)
  if path==REQ and self.mode=='sizemismatch':self.put(p+32,len(self.files[path])+1)
  if path==REQ and self.mode=='largeexpected':self.put(p+28,1)
  if path==SRC+r'\zero.dat' and self.mode=='special':self.put(p,0x480)
 def hook(self,u,addr,size,data):
  name=self.shims[addr];a=[u.reg_read(r) for r in (UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)];sp=u.reg_read(UC_ARM_REG_SP);ret=1
  if name=='GetModuleFileNameW':
   path=(r'\DiskA\AzeraASRBackup.exe' if self.mode=='wrongdrive' else USB+r'\AzeraASRBackup.exe');self.outwide(a[1],path);ret=len(path)
  elif name=='GetFileAttributesW':
   p=self.wide(a[0]);assert not p.startswith(r'\DiskA2') or p==SRC or p.startswith(SRC+'\\'),p
   ret=16 if p in self.dirs else 0x80 if p in self.files else 0xffffffff
   if ret==0xffffffff:self.error=2
  elif name=='CreateDirectoryW':
   p=self.wide(a[0]);assert p==OUT or p.startswith(OUT+'\\Run'),p;self.ops.append(('mkdir',p))
   if self.mode=='setupfail':ret=0;self.error=5
   elif p in self.dirs or p in self.files:ret=0;self.error=5
   else:self.dirs.add(p);self.writes.append(('mkdir',p))
  elif name=='CreateFileW':
   p=self.wide(a[0]);creation=self.words(sp,1)[0];self.ops.append(('open',p,a[1],creation))
   if a[1]==0x80000000:
    assert p.startswith(SRC+'\\') and creation==3;self.reads.append(p)
    if p not in self.files or self.mode=='openfail' and p==REQ:self.error=5;ret=0xffffffff
    else:ret=self.handle(['read',p,0])
   else:
    assert a[1]==0x40000000 and creation==1 and p.startswith(self.output_run+'\\'),p
    if self.mode=='collision' and p.endswith(REQ[len(SRC):]):self.files[p]=b'foreign race file';self.original[p]=self.files[p]
    if p in self.files:ret=0xffffffff;self.error=5
    elif self.mode=='reportcreate' and p.endswith('report.txt'):ret=0xffffffff;self.error=112
    else:self.files[p]=b'';self.writes.append(('create',p));ret=self.handle(['write',p,0])
  elif name=='ReadFile':
   kind,p,pos=self.handles[a[0]];assert kind=='read'
   assert any('COPY START '+p in log and 'FIRST READ pending' in log for log in self.flushed_reports)
   if self.mode=='readfail' and p==REQ:self.put(a[3],0);ret=0;self.error=23
   else:
    chunk=self.files[p][pos:pos+a[2]];u.mem_write(a[1],chunk);self.put(a[3],len(chunk));self.handles[a[0]][2]+=len(chunk)
  elif name=='WriteFile':
   kind,p,pos=self.handles[a[0]];assert kind=='write';chunk=bytes(u.mem_read(a[1],a[2]))
   if self.mode=='reportwrite' and p.endswith('report.txt'):self.put(a[3],0);ret=0;self.error=112
   elif self.mode in ('diskfull','shortwrite') and not p.endswith('report.txt'):
    count=17 if self.mode=='shortwrite' else 0;self.files[p]+=chunk[:count];self.put(a[3],count);ret=int(self.mode=='shortwrite');self.error=112
   else:self.files[p]+=chunk;self.put(a[3],len(chunk));self.writes.append(('write',p))
  elif name=='FlushFileBuffers':
   kind,p,pos=self.handles[a[0]]
   if p.endswith('report.txt'):self.flushed_reports.append(self.files[p].decode('utf-16',errors='replace'))
   if self.mode=='reportflush' and p.endswith('report.txt') or self.mode=='fileflush' and not p.endswith('report.txt'):ret=0;self.error=112
  elif name=='CloseHandle':
   kind,p,pos=self.handles.pop(a[0]);ret=0 if self.mode=='closefail' and kind=='write' and not p.endswith('report.txt') else 1
  elif name=='FindFirstFileW':
   pattern=self.wide(a[0]);parent=pattern[:-2];assert parent==SRC or parent.startswith(SRC+'\\')
   items=sorted(p for p in self.dirs|self.files.keys() if p.rsplit('\\',1)[0]==parent)
   if self.mode=='enumfail' and parent==SRC:items=[];self.error=5;ret=0xffffffff
   elif not items:self.error=18;ret=0xffffffff
   else:
    if parent==SRC:items=[SRC+r'\.',SRC+r'\..']+items
    self.fillfind(a[1],items[0]);ret=self.handle(['find',items,1])
  elif name=='FindNextFileW':
   _,items,i=self.handles[a[0]]
   if i>=len(items):self.error=18;ret=0
   else:self.fillfind(a[1],items[i]);self.handles[a[0]][2]+=1
  elif name=='FindClose':self.handles.pop(a[0])
  elif name=='GetLastError':ret=self.error
  elif name=='GetModuleHandleW':ret=1
  elif name=='RegisterClassW':self.proc=self.words(a[0]+4,1)[0]
  elif name=='CreateWindowExW':ret=50
  elif name=='ShowWindow':self.showed=True
  elif name=='PeekMessageW':
   if self.mode=='cancel' and self.showed and not self.cancelled:u.mem_write(a[0],struct.pack('<IIIIIII',50,0x10,0,0,0,0,0));self.cancelled=True
   else:ret=0
  elif name=='DispatchMessageW':
   hwnd,msg,wp,lp=self.words(a[0],4)
   for r,v in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3),(hwnd,msg,wp,lp)):u.reg_write(r,v)
   u.reg_write(UC_ARM_REG_PC,self.proc);return
  elif name=='GetTickCount':self.tick+=1250;ret=self.tick
  elif name=='SetWindowTextW':self.status_text.append(self.wide(a[1]))
  elif name in ('DestroyWindow','TranslateMessage','DefWindowProcW'):pass
  elif name=='MessageBoxW':self.dialogs.append(self.wide(a[1]))
  elif name=='ExitThread':self.exited=True;self.exitcode=a[0];u.emu_stop();return
  else:raise AssertionError(name)
  u.reg_write(UC_ARM_REG_R0,ret&0xffffffff);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
 def run(self):
  self.u.emu_start(self.entry,0,count=30000000);assert self.exited and not self.handles
  assert all(self.files[p]==v for p,v in self.original.items())
  assert all(p==OUT or p.startswith(self.output_run) for _,p in self.writes)
  return self
 def log(self):return self.files.get(self.output_run+r'\report.txt',b'').decode('utf-16',errors='replace')
cases=[]
def test(name,mode='normal',base=0x10000):
 d=Device(mode,base).run();cases.append({'case':name,'passed':True,'base':hex(base),'source_reads':len(d.reads)});return d
for base in (0x10000,0x200000):
 d=test('recursive unicode/large/zero file copies, dot entries skipped',base=base);assert d.exitcode==0 and 'REQUIRED VOICE FONT COPIED' in d.log()
 for p,v in d.original.items():
  if p.startswith(SRC+'\\'):assert d.files[d.output_run+r'\ASR_DB'+p[len(SRC):]]==v
 assert 'files_copied=0x00000003' in d.log()
 assert 'PROGRESS bytes(high:low)=' in d.log() and any('65536 / 102400 bytes copied' in x for x in d.status_text)
 assert d.flushed_reports[-1]==d.log()
d=test('existing backup skipped without overwrite','existing');assert d.output_run.endswith('00000002') and ('mkdir',RUN) not in d.ops
for mode in ['wrongdrive','setupfail','containerfile','reportcreate','reportwrite','reportflush']:
 d=test('USB setup refusal '+mode,mode);assert not d.reads and d.exitcode==1 and not d.showed
for mode in ['emptyfont','missing','missingasset','openfail','readfail','diskfull','shortwrite','fileflush','closefail','enumfail','sizemismatch','largeexpected','deep','longpath','special','collision','cancel']:
 d=test(mode,mode);assert d.exitcode==1 and d.files[r'\DiskA2\maps\do-not-read.bin']==b'original maps',mode
 assert 'REQUIRED VOICE FONT' in d.log()
 if mode in ['missing','missingasset','openfail','readfail','enumfail','collision','cancel','sizemismatch','largeexpected']:assert 'REQUIRED VOICE FONT NOT COPIED' in d.log()
report={'method':'Actual compiled ARM CE PE with relocated images and bounded read/write filesystem fixtures; durable pre-read checkpoints and visible progress asserted','executable':str(ROOT/'usb-asr-backup/AzeraASRBackup-v2/AzeraASRBackup.exe'),'physical_device_tested':False,'cases':cases}
(ROOT/'usb-asr-backup/arm-validation-v2.json').write_text(json.dumps(report,indent=2)+'\n');print(f'{len(cases)} ARM backup cases passed')
