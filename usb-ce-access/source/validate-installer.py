"""Run compiled ARM machine code under Unicorn with a mocked CE filesystem."""
from pathlib import Path
import importlib.util,json,struct,sys
ROOT=Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location('collector_validation',ROOT/'usb-collector/source/validate.py')
module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
from unicorn.arm_const import *
from unicorn import UC_HOOK_MEM_READ,UC_HOOK_MEM_WRITE
FOLDER='\\DiskA3\\CeAccess';TARGET=FOLDER+'\\AzeraDesktop.exe'
PAYLOAD=(ROOT/'usb-ce-access/AzeraCEAccess-v1/AzeraDesktop.exe').read_bytes()
def islog(p):return p.startswith('\\DiskB\\Azera-ce-access-install-') or p.startswith('\\DiskB\\AzeraUsbProof\\Azera-ce-access-install-')
class ProofDevice(module.Device):
 def __init__(self,mode,base=0x10000,files=None,dirs=None,answers=None,demo=False):
  super().__init__(base,mode,ROOT/'usb-ce-access/AzeraCEAccess-v1/AzeraCEAccessInstall.exe')
  self.dirs={'\\DiskA','\\DiskA2','\\DiskA3','\\DiskB'}|set(dirs or [])
  self.files={'\\DiskA\\Application\\UComH_New.EXE':b'OEM','\\DiskA2\\maps\\huge.bin':b'MAPS',**(files or {})}
  self.original=dict(self.files);self.answers=list(answers or [2]);self.ops=[];self.launched=[];self.demo=demo
  if mode=='missingvolume':self.dirs.remove('\\DiskA3')
  self.u.hook_add(UC_HOOK_MEM_READ|UC_HOOK_MEM_WRITE,self.aligned)
 def aligned(self,u,access,addr,size,value,data):
  if size in (2,4,8):assert addr%min(size,4)==0,(hex(addr),size)
 def hook(self,u,addr,size,data):
  name=self.shims[addr];a=[u.reg_read(r) for r in (UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)];sp=u.reg_read(UC_ARM_REG_SP);ret=1
  if name=='GetModuleFileNameW':
   p=('\\DiskA' if self.mode=='wrongdrive' else '\\DiskB')+'\\AzeraUsbProof\\AzeraUsbProof.exe';self.outwide(a[1],p);ret=len(p)
  elif name=='GetFileAttributesW':ret=16 if self.wide(a[0]) in self.dirs else 0x80 if self.wide(a[0]) in self.files else 0xffffffff
  elif name=='CreateDirectoryW':
   p=self.wide(a[0]);assert p==FOLDER;self.ops.append(('mkdir',p))
   if p in self.dirs:self.error=183;ret=0
   elif self.mode=='readonly':self.error=5;ret=0
   else:self.dirs.add(p);self.writes.append(('mkdir',p))
  elif name=='CreateFileW':
   p=self.wide(a[0]);creation=self.words(sp,1)[0];self.ops.append(('open',p,a[1],creation));assert p==TARGET or islog(p)
   if a[1]==0x80000000:
    assert p==TARGET and creation==3;self.reads.append(p)
    if p not in self.files:self.error=2;ret=0xffffffff
    else:ret=self.handle(['read',p,0])
   else:
    assert a[1]==0x40000000 and creation==1
    if p in self.files:self.error=5 if self.mode=='cecollision' else 80;ret=0xffffffff
    elif self.mode=='rootdenied' and p.startswith('\\DiskB\\Azera-ce-access-install-'):self.error=5;ret=0xffffffff
    elif self.mode=='nolog' and p!=TARGET:self.error=112;ret=0xffffffff
    elif self.mode=='createfail' and p==TARGET:self.error=5;ret=0xffffffff
    else:self.files[p]=b'';self.writes.append(('create',p));ret=self.handle(['write',p,0])
  elif name=='ReadFile':
   kind,p,pos=self.handles[a[0]];assert kind=='read';chunk=self.files[p][pos:pos+a[2]]
   if self.mode=='readfail':self.error=5;self.put(a[3],0);ret=0
   else:
    if self.mode=='corruptread' and chunk:chunk=bytes([chunk[0]^1])+chunk[1:]
    u.mem_write(a[1],chunk);self.put(a[3],len(chunk));self.handles[a[0]][2]+=len(chunk)
  elif name=='WriteFile':
   kind,p,pos=self.handles[a[0]];assert kind=='write';chunk=bytes(u.mem_read(a[1],a[2]));self.writes.append(('write',p))
   if islog(p) and self.mode in ('logwritefail','logshortwrite'):
    self.put(a[3],0);self.error=112;ret=int(self.mode=='logshortwrite')
   elif p==TARGET and self.mode in ('diskfull','shortwrite'):
    self.files[p]+=chunk[:17];self.put(a[3],17);self.error=112;ret=int(self.mode=='shortwrite')
   else:self.files[p]+=chunk;self.put(a[3],len(chunk))
  elif name=='FlushFileBuffers':
   p=self.handles[a[0]][1]
   if self.mode=='flushfail' and p==TARGET:self.error=5;ret=0
   elif self.mode=='logflushfail' and islog(p):self.error=50;ret=0
  elif name=='CloseHandle':
   obj=self.handles.pop(a[0]);ret=0 if self.mode=='closefail' and obj[1]==TARGET else 1
  elif name=='DeleteFileW':
   p=self.wide(a[0]);assert p==TARGET;self.ops.append(('delete',p))
   if self.mode=='deletefail':self.error=32;ret=0
   else:assert p in self.files;del self.files[p];self.writes.append(('delete',p))
  elif name=='RemoveDirectoryW':
   p=self.wide(a[0]);assert p==FOLDER;self.ops.append(('rmdir',p))
   if any(k.startswith(p+'\\') for k in self.files):self.error=145;ret=0
   else:self.dirs.remove(p);self.writes.append(('rmdir',p))
  elif name=='MessageBoxW':
   self.dialogs.append(self.wide(a[1]));ret=self.answers.pop(0) if a[3] in (3,4) else 1
  elif name=='CreateProcessW':
   extra=self.words(sp,6);assert self.wide(a[0])==TARGET and a[1:]==[0,0,0];assert extra[:3]==(0,0,0);assert self.wide(extra[3])==FOLDER;assert self.words(extra[4],1)[0]==68
   if self.mode=='launchfail':self.error=2;ret=0
   else:
    self.launched.append(TARGET);h1=self.handle(['process','process',0]);h2=self.handle(['thread','thread',0]);u.mem_write(extra[5],struct.pack('<IIII',h1,h2,1,2))
  elif name=='GetLastError':ret=self.error
  elif name=='ExitThread':self.exited=True;self.exitcode=a[0];u.emu_stop();return
  else:raise AssertionError(name)
  u.reg_write(UC_ARM_REG_R0,ret&0xffffffff);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
 def run(self):
  self.u.emu_start(self.entry,0,count=30000000);assert self.exited;assert not self.handles,self.handles
  for p,v in self.original.items():
   if p!=TARGET:assert self.files[p]==v
  assert all(p==FOLDER or p==TARGET or islog(p) for _,p in self.writes)
  return self

def main():
 results=[]
 # Existing Homebrew installation is outside this installer's target.
 existing={'\\DiskA3\\Isv\\MatMessage.dll':b'keep homebrew'}
 d=ProofDevice('normal',files=existing,dirs={'\\DiskA3\\Isv'},answers=[6]).run()
 assert d.files[TARGET]==PAYLOAD and d.files['\\DiskA3\\Isv\\MatMessage.dll']==b'keep homebrew'
 results.append({'case':'existing Homebrew preserved','passed':True})
 def test(label,mode='normal',**kwargs):
  d=ProofDevice(mode,**kwargs).run();results.append({'case':label,'passed':True,'writes':len(d.writes),'base':hex(d.base)});return d
 for base in (0x10000,0x200000):
  d=test('install desktop helper',base=base,answers=[6]);assert d.files[TARGET]==PAYLOAD and not d.launched
  e=test('uninstall exact file',files=d.files,dirs=d.dirs,answers=[7,6]);assert TARGET not in e.files and FOLDER not in e.dirs
 for mode in ('readonly','createfail','diskfull','shortwrite','readfail','corruptread','flushfail','closefail'):
  d=test(mode,mode,answers=[6]);assert TARGET not in d.files and FOLDER not in d.dirs
 for mode in ('wrongdrive','missingvolume','nolog'):
  d=test(mode,mode);assert TARGET not in d.files;assert not any(p.startswith('\\DiskA3\\') for _,p in d.writes)
 d=test('cancel',answers=[2]);assert TARGET not in d.files
 d=test('existing folder refused',dirs={FOLDER},files={FOLDER+'\\foreign.txt':b'keep'},answers=[6]);assert TARGET not in d.files
 for data in (b'modified',PAYLOAD+b'extra',PAYLOAD[:-1]):
  d=test('altered proof uninstall refused',files={TARGET:data},dirs={FOLDER},answers=[7]);assert d.files[TARGET]==data
 d=test('uninstall cancelled',files={TARGET:PAYLOAD},dirs={FOLDER},answers=[7,7]);assert d.files[TARGET]==PAYLOAD
 d=test('foreign file preserved',files={TARGET:PAYLOAD,FOLDER+'\\foreign.txt':b'keep'},dirs={FOLDER},answers=[7,6]);assert TARGET not in d.files and FOLDER in d.dirs
 d=test('locked proof retained','deletefail',files={TARGET:PAYLOAD},dirs={FOLDER},answers=[7,6]);assert d.files[TARGET]==PAYLOAD
 old='\\DiskB\\Azera-ce-access-install-00000001.txt'
 for mode in ('normal','cecollision'):
  d=test('existing old log skipped '+mode,mode,files={old:b'old v3 report'},answers=[6]);assert d.files[old]==b'old v3 report' and d.files[TARGET]==PAYLOAD
  assert not any(op[0]=='open' and op[1]==old for op in d.ops)
  assert '\\DiskB\\Azera-ce-access-install-00000002.txt' in d.files
 d=test('root create denied uses installer folder','rootdenied',answers=[6]);assert d.files[TARGET]==PAYLOAD
 assert '\\DiskB\\AzeraUsbProof\\Azera-ce-access-install-00000001.txt' in d.files
 for mode,stage,code in [('nolog','create','00000070'),('logwritefail','write','00000070'),('logshortwrite','write','00000070'),('logflushfail','flush','00000032')]:
  d=test('short diagnostic '+mode,mode,answers=[6]);assert TARGET not in d.files and not any(p.startswith('\\DiskA3\\') for _,p in d.writes)
  assert any('Stage: '+stage in message and '0x'+code in message and 'Nothing installed.' in message for message in d.dialogs)
 report={'method':'Actual ARM PE execution in Unicorn, CE API mocks, strict halfword/word alignment and write confinement checks','physical_device_tested':False,'cases':results}
 (ROOT/'usb-ce-access/installer-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()

