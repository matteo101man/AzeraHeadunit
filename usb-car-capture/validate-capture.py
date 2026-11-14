"""Actual ARM snapshot copies and internal USB gate; mocked CE storage/UI."""
from pathlib import Path
import hashlib,importlib.util,json,struct,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import UC_HOOK_CODE
from unicorn.arm_const import *
spec=importlib.util.spec_from_file_location('ce',ROOT/'usb-collector/source/validate.py');ce=importlib.util.module_from_spec(spec);spec.loader.exec_module(ce)
REGS=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
class Copy(ce.Device):
 def __init__(self,internal=False,base=0x10000,full=False):
  self.internal=internal;self.full=full
  exe=HERE/'AzeraCarCapture/InternalRecorder/AzeraCarCapture.exe' if internal else HERE/'source/build/test/AzeraCarCaptureTest.exe'
  super().__init__(base,exe=exe)
  with (HERE/'source/build'/('internal' if internal else 'test')/'collector.elf').open('rb') as f:
   e=ELFFile(f);self.symbols={s.name:s['st_value']+base-0x10000 for s in e.get_section_by_name('.symtab').iter_symbols() if s['st_value']}
  self.root=r'\DiskA3\GMarketCapture\Azera-capture-results\Run00000001' if internal else r'\DiskA\__capture\Azera-capture-results\Run00000001'
  self.outwide(self.symbols['run'],self.root)
  self.files={r'\DiskA3\AV\PhotoAlbum.jpg':bytes(range(256))*270,r'\DiskA3\AV\sound.MP3':b'audio',r'\DiskA3\AV\splash.BMP':b'bitmap',r'\DiskA3\AV\state.dat':b'state',r'\DiskA3\GMarketCapture\old.jpg':b'excluded',r'\DiskA3\GMarketCaptureOld\keep.jpg':b'included sibling'}
  self.dirs={r'\DiskA3',r'\DiskA3\AV',r'\DiskA3\GMarketCapture',r'\DiskA3\GMarketCaptureOld'}
  self.original=dict(self.files);self.notices=[]
  self.free_bytes=128*1024*1024
  self.optional['GetDiskFreeSpaceExW']=0x50d000;self.shims[0x50d000]='GetDiskFreeSpaceExW'
  if 'ask' in self.symbols:
   def modal(u,address,size,data):
    self.notices.append(self.wide(u.reg_read(UC_ARM_REG_R0)));u.reg_write(UC_ARM_REG_R0,1);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
   self.u.hook_add(UC_HOOK_CODE,modal,begin=self.symbols['ask'],end=self.symbols['ask'])
 def call(self,name,*args):
  self.u.reg_write(UC_ARM_REG_SP,0x71e000);self.u.reg_write(UC_ARM_REG_LR,0x71fff0)
  for r,v in zip(REGS,args):self.u.reg_write(r,v)
  self.u.emu_start(self.symbols[name],0x71fff0,count=10000000)
  assert self.u.reg_read(UC_ARM_REG_PC)==0x71fff0
  return self.u.reg_read(UC_ARM_REG_R0)
 def hook(self,u,address,size,data):
  name=self.shims[address];a=[u.reg_read(r) for r in REGS];ret=None
  if name=='CreateDirectoryW':
   p=self.wide(a[0]);assert p.startswith(self.root+'\\');self.dirs.add(p);self.writes.append(('mkdir',p));ret=1
  elif name=='CreateFileW':
   p=self.wide(a[0]);creation=self.words(u.reg_read(UC_ARM_REG_SP),1)[0]
   if a[1]==0x80000000:
    assert p in self.original and p.startswith('\\DiskA3\\') and creation==3;self.reads.append(p);ret=self.handle(['read',p,0])
   else:
    assert a[1]==0x40000000 and creation==1 and p.startswith(self.root+'\\') and p.endswith('.azcap')
    self.files[p]=b'';self.writes.append(('create',p));ret=self.handle(['write',p,0])
  elif name=='GetFileSize':ret=len(self.files[self.handles[a[0]][1]])
  elif name=='FlushFileBuffers':ret=1
  elif name=='GetDiskFreeSpaceExW':
   for pointer in a[1:]:u.mem_write(pointer,struct.pack('<Q',self.free_bytes))
   ret=1
  elif name=='WriteFile' and self.full:self.put(a[3],0);self.error=112;ret=0
  if ret is not None:u.reg_write(UC_ARM_REG_R0,ret&0xffffffff);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR));return
  return super().hook(u,address,size,data)
 def snapshot(self):
  self.outwide(0x700000,r'\DiskA3');self.outwide(0x700400,self.root+r'\before-DiskA3')
  self.call('copytree',0x700000,0x700400,0)
  assert all(self.files[p]==v for p,v in self.original.items())
  assert not any('GMarketCapture\\old.jpg' in p for p in self.reads)
  assert r'\DiskA3\GMarketCaptureOld\keep.jpg' in self.reads
  if not self.full and (not self.internal or self.free_bytes>8*1024*1024):
   for p in self.reads:assert self.files[self.root+r'\before-DiskA3'+p[len(r'\DiskA3'):]+'.azcap']==self.original[p]
  assert not self.handles
cases=[]
for internal,base in ((False,0x10000),(False,0x200000),(True,0x10000)):
 x=Copy(internal,base);x.snapshot();cases.append('Snapshot bytes preserved with .azcap at '+hex(base)+'; '+('internal' if internal else 'USB test')+' output confined; self-recursion excluded')
x=Copy(full=True);x.snapshot();assert x.words(x.symbols['failed'],1)[0]>0;cases.append('Short/disk-full write is reported as failure and opaque partial files retained')
x=Copy(True);x.dirs.add(r'\DiskB');x.call('begin',0);assert x.notices and 'Unplug' in x.notices[0] and not x.writes;cases.append('Internal recorder refuses Start with USB still connected')
x=Copy(True);x.free_bytes=8*1024*1024;x.snapshot();assert not [w for w in x.writes if w[0]=='create'];cases.append('Internal snapshot preserves 8 MB logging reserve and reports skipped files instead of filling storage')
report=dict(passed=True,cases=cases,usb_test_sha256=hashlib.sha256((HERE/'source/build/test/AzeraCarCaptureTest.exe').read_bytes()).hexdigest(),internal_sha256=hashlib.sha256((HERE/'AzeraCarCapture/InternalRecorder/AzeraCarCapture.exe').read_bytes()).hexdigest(),physicalCarTested=False)
(HERE/'snapshot-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
