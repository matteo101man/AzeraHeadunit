"""Actual recovery-manager ARM with targeted owner/proxy storage faults."""
from pathlib import Path
import hashlib,json
HERE=Path(__file__).resolve().parent;OUT=HERE.parent/'GMarket-v2-candidate'
path=HERE/'validate.py';ns={'__file__':str(path)};code=path.read_text();exec(compile(code[:code.index('\nresults=[]')],str(path),'exec'),ns)
Run=ns['Run'];BT=ns['BT'];PROXY=ns['PROXY'];ORIGINAL=ns['ORIGINAL'];TARGET=ns['TARGET'];RECOVERY=ns['RECOVERY'];REG=ns['REG'];ROOT=ns['ROOT']
DERIVED=(ROOT/'analysis/prototypes/bt-owner-bridge/candidate/btNeoP.exe').read_bytes()
BACKUP=r'\DiskA3\GMarketRecovery\btNeoP.original-v1.exe'
cases=[]
def record(name):cases.append({'case':name,'passed':True});print(name,flush=True)
d=Run();assert d.action(101).startswith('Installed');assert d.files[BT]==DERIVED and d.files[BACKUP]==ORIGINAL and PROXY in d.files
assert [op for op in d.ops if op[0]=='rename'][-1][-1]==TARGET
installed=dict(d.files);assert 'quarantined' in d.action(102,True);assert d.files[BT]==ORIGINAL and PROXY not in d.files
assert d.action(101,True).startswith('Installed');assert d.action(103,True).startswith('Homebrew');assert d.files[BT]==ORIGINAL
record('install at unchanged owner path; quarantine/uninstall restore byte-identical original and retain backup')
for name in ('btNeoP.exe','HGaPcomH.exe'):
 d=Run();d.running=name;d.action(101);assert not d.deployment_ops and d.files[BT]==ORIGINAL
record('live owner and supervisor block installation without termination')
for files in ({BT:b'unknown owner'},{PROXY:b'unknown proxy'},{BACKUP:b'unknown backup'}):
 d=Run(files=files);assert not d.action(101).startswith('Installed');assert d.files[BT]==files.get(BT,ORIGINAL)
record('unknown owner/proxy/backup preserved and never activated')
class Fault(Run):
 def __init__(self,kind):self.kind=kind;self.hit=False;super().__init__()
 def hook(self,u,addr,size,data):
  name=self.shims[addr];a=[u.reg_read(r) for r in REG];fail=False
  if not self.hit:
   if name=='MoveFileW' and self.kind=='owner-activation' and self.wide(a[1])==BT:fail=True
   elif name=='ReadFile' and self.kind=='owner-readback' and self.handles[a[0]][1]==BT and self.files.get(BT)==DERIVED:
    self.put(a[3],0);fail=True
   elif name=='WriteFile' and self.kind=='proxy-write' and self.handles[a[0]][1].startswith(PROXY+'.pending-'):self.put(a[3],0);fail=True
  if fail:
   self.error=5;self.hit=True;u.reg_write(ns['UC_ARM_REG_R0'],0);u.reg_write(ns['UC_ARM_REG_PC'],u.reg_read(ns['UC_ARM_REG_LR']));return
  return super().hook(u,addr,size,data)
for kind in ('owner-activation','owner-readback','proxy-write'):
 d=Fault(kind);assert not d.action(101).startswith('Installed');assert d.hit and d.files[BT]==ORIGINAL and TARGET not in d.files
 logs=[v.decode('utf-16') for p,v in d.files.items() if '\\GMarket-install-' in p and p.endswith('.txt')]
 assert len(logs)==1 and 'FIRST FAILURE' in logs[0]
 if kind=='owner-activation':assert 'activation rename' in logs[0] and 'CE error 0x00000005' in logs[0] and 'ROLLBACK verified original owner.' in logs[0]
 if kind=='owner-readback':assert 'readback read' in logs[0] and 'CE error 0x00000005' in logs[0] and 'ROLLBACK verified original owner.' in logs[0]
 if kind=='proxy-write':assert 'staging write' in logs[0] and 'CE error 0x00000005' in logs[0]
 record(kind+' failure restores/preserves original before any Homebrew hook activation')
d=Run(files={BT:b'',BACKUP:ORIGINAL});d.files.pop(BT);assert d.action(101).startswith('Installed');assert d.files[BT]==DERIVED
record('interrupted absent-owner activation repaired only with exact original backup')
d=Run(files={RECOVERY:b'earlier recovery manager'});assert d.action(101).startswith('Installed');assert b'earlier recovery manager' in d.files.values()
record('earlier recovery manager retained under quarantine during verified upgrade')
class DiagnosticStorage(Run):
 def __init__(self,deny_all=False):self.deny_all=deny_all;super().__init__()
 def hook(self,u,addr,size,data):
  if self.shims[addr]=='CreateFileW':
   a=[u.reg_read(r) for r in REG];path=self.wide(a[0])
   if a[1]==0x40000000 and '\\GMarket-install-' in path and (self.deny_all or path.startswith('\\DiskB\\')):
    self.error=5;u.reg_write(ns['UC_ARM_REG_R0'],0xffffffff);u.reg_write(ns['UC_ARM_REG_PC'],u.reg_read(ns['UC_ARM_REG_LR']));return
  return super().hook(u,addr,size,data)
d=DiagnosticStorage();status=d.action(101);assert status.startswith('Installed') and 'Diagnostics saved:' in status
logs=[(p,v.decode('utf-16')) for p,v in d.files.items() if '\\GMarket-install-' in p and p.endswith('.txt')]
assert len(logs)==1 and logs[0][0].startswith('\\DiskA3\\GMarketRecovery\\') and 'RESULT | Installed' in logs[0][1]
record('USB report write refusal falls back to internal recovery with flushed UTF-16 result')
d=DiagnosticStorage(True);status=d.action(101);assert status.startswith('Installed') and 'Diagnostics could not be fully saved' in status
assert d.files[TARGET]==(OUT/'MatMessage.dll').read_bytes()
record('unavailable diagnostic storage is reported explicitly without changing successful deployment')
d=Run();d.action(101);before={p:v for p,v in d.files.items() if '\\GMarket-install-' in p};d.action(101)
assert len([p for p in d.files if '\\GMarket-install-' in p])==2 and all(d.files[p]==v for p,v in before.items())
d=Run();d.running='btNeoP.exe';status=d.action(101)
assert not d.deployment_ops and any('CE recovery desktop' in v.decode('utf-16') for p,v in d.files.items() if '\\GMarket-install-' in p and p.endswith('.txt'))
record('repeated attempts preserve previous reports and process refusal saves a USB report without deployment')
class CorruptStage(Run):
 def __init__(self,kind):self.kind=kind;self.hit=False;super().__init__()
 def hook(self,u,addr,size,data):
  a=[u.reg_read(r) for r in REG]
  if self.shims[addr]=='ReadFile' and not self.hit:
   path=self.handles[a[0]][1]
   if path.startswith(BT+'.pending-') and self.files.get(path)==DERIVED:
    self.hit=True
    self.files[path]=ORIGINAL if self.kind=='original' else DERIVED[:-7] if self.kind=='truncated' else DERIVED+b'extra'
  return super().hook(u,addr,size,data)
for kind in ('original','truncated','extra'):
 d=CorruptStage(kind);status=d.action(101);assert not status.startswith('Installed') and d.hit and d.files[BT]==ORIGINAL and TARGET not in d.files
 log=next(v.decode('utf-16') for p,v in d.files.items() if p.endswith('.txt') and '\\GMarket-install-' in p)
 actual=next(v for p,v in d.files.items() if p.endswith('.actual.bin'))
 expected=next(v for p,v in d.files.items() if p.endswith('.expected.bin'))
 assert expected==DERIVED and actual==(ORIGINAL if kind=='original' else DERIVED[:-7] if kind=='truncated' else DERIVED+b'extra')
 assert 'EVIDENCE expected verified' in log and 'ROLLBACK verified original owner' in log and 'available low' in log and 'attributes' in log
 if kind=='original':
  differences=[i for i,(a,b) in enumerate(zip(ORIGINAL,DERIVED)) if a!=b]
  assert len(differences)==3
  for offset in differences:assert f'mismatch absolute offset 0x{offset:08X}' in log
  assert 'differing bytes within expected length 0x00000003' in log and 'context expected:' in log and 'context actual:' in log
 elif kind=='truncated':assert 'readback short' in log and 'short read returned' in log
 else:assert 'readback extra bytes' in log
 record(kind+' staged-file corruption records complete byte evidence without activating it')
class EvidenceCopyFailure(CorruptStage):
 def hook(self,u,addr,size,data):
  a=[u.reg_read(r) for r in REG]
  if self.shims[addr]=='CopyFileW' and self.wide(a[1]).endswith('.actual.bin'):
   self.error=112;u.reg_write(ns['UC_ARM_REG_R0'],0);u.reg_write(ns['UC_ARM_REG_PC'],u.reg_read(ns['UC_ARM_REG_LR']));return
  return super().hook(u,addr,size,data)
d=EvidenceCopyFailure('original');status=d.action(101);assert not status.startswith('Installed') and d.files[BT]==ORIGINAL and TARGET not in d.files
log=next(v.decode('utf-16') for p,v in d.files.items() if p.endswith('.txt') and '\\GMarket-install-' in p)
assert 'actual evidence copy API error 0x00000070' in log and 'FIRST FAILURE' in log and 'mismatch absolute offset' in log
assert not any(p.endswith('.actual.bin') for p in d.files) and any(p.endswith('.expected.bin') for p in d.files)
record('evidence export storage failure preserves mismatch details and original-owner rollback')
class SpaceQueryFailure(Run):
 def hook(self,u,addr,size,data):
  if self.shims[addr]=='GetDiskFreeSpaceExW':
   self.error=5;u.reg_write(ns['UC_ARM_REG_R0'],0);u.reg_write(ns['UC_ARM_REG_PC'],u.reg_read(ns['UC_ARM_REG_LR']));return
  return super().hook(u,addr,size,data)
d=SpaceQueryFailure();assert d.action(101).startswith('Installed')
assert any('free space API error 0x00000005' in v.decode('utf-16') for p,v in d.files.items() if p.endswith('.txt') and '\\GMarket-install-' in p)
record('unavailable free-space diagnostics report API errors without weakening exact installation checks')
SOURCE=r'\DiskB\BluetoothOwner\btNeoP.exe'
d=Run(files={SOURCE:DERIVED});status=d.action(101);assert status.startswith('Installed') and d.files[BT]==DERIVED
assert any(op[0]=='copy' and op[1].startswith(BT+'.pending-') for op in d.ops)
assert any('METHOD: verified USB source + CE CopyFile' in v.decode('utf-16') for p,v in d.files.items() if p.endswith('.txt') and '\\GMarket-install-' in p)
record('USB owner uses verified source and CopyFile to staging before exact active readback')
d=Run(files={SOURCE:b'tampered'});assert not d.action(101).startswith('Installed') and d.files[BT]==ORIGINAL and TARGET not in d.files
assert not any(op[0]=='copy' and op[1].startswith(BT+'.pending-') for op in d.ops)
record('wrong USB owner bytes refused before copying or active-owner replacement')
class CopyDenied(Run):
 def __init__(self,partial=False,deny_ram=False,missing=False):
  self.partial=partial;self.deny_ram=deny_ram;self.copy_hits=0
  super().__init__(files={SOURCE:DERIVED,**({BACKUP:ORIGINAL} if missing else {})})
  if missing:self.files.pop(BT)
 def hook(self,u,addr,size,data):
  a=[u.reg_read(r) for r in REG];name=self.shims[addr]
  if name=='CopyFileW' and self.wide(a[1]).startswith(BT+'.pending-'):
   self.copy_hits+=1
   if self.partial:self.files[self.wide(a[1])]=b'partial denied copy'
   self.error=5;u.reg_write(ns['UC_ARM_REG_R0'],0);u.reg_write(ns['UC_ARM_REG_PC'],u.reg_read(ns['UC_ARM_REG_LR']));return
  if name=='WriteFile' and self.deny_ram and self.handles[a[0]][1].startswith(BT+'.pending-'):
   self.put(a[3],0);self.error=5;u.reg_write(ns['UC_ARM_REG_R0'],0);u.reg_write(ns['UC_ARM_REG_PC'],u.reg_read(ns['UC_ARM_REG_LR']));return
  return super().hook(u,addr,size,data)
for partial,missing in ((False,False),(True,False),(True,True)):
 d=CopyDenied(partial=partial,missing=missing);assert d.action(101).startswith('Installed') and d.files[BT]==DERIVED and d.copy_hits==1
 if partial:assert b'partial denied copy' in d.files.values()
 log=next(v.decode('utf-16') for p,v in d.files.items() if p.endswith('.txt') and '\\GMarket-install-' in p)
 assert 'FALLBACK: CopyFile access denied' in log and 'CopyFile API error 0x00000005' in log
record('access-denied CopyFile retries RAM once, preserves partial copy and handles absent owner with exact backup')
d=CopyDenied(partial=True,deny_ram=True);assert not d.action(101).startswith('Installed') and d.files[BT]==ORIGINAL and TARGET not in d.files and d.copy_hits==1
assert b'partial denied copy' in d.files.values()
record('CopyFile and RAM both denied preserve original and block startup-hook activation')
d=Run(files={BACKUP:ORIGINAL});d.files.pop(BT);assert 'quarantined' in d.action(102) and d.files[BT]==ORIGINAL and TARGET not in d.files
record('quarantine restores missing factory owner from exact backup without activating homebrew')
class CopyZeros(Run):
 def hook(self,u,addr,size,data):
  a=[u.reg_read(r) for r in REG];name=self.shims[addr];dest=self.wide(a[1]) if name=='CopyFileW' else ''
  result=super().hook(u,addr,size,data)
  if name=='CopyFileW' and dest.startswith(BT+'.pending-'):self.files[dest]=bytes(len(DERIVED))
  return result
d=CopyZeros(files={SOURCE:DERIVED});assert not d.action(101).startswith('Installed') and d.files[BT]==ORIGINAL and TARGET not in d.files
assert any(v==bytes(len(DERIVED)) for p,v in d.files.items() if p.endswith('.actual.bin'))
record('CopyFile falsely succeeding with zero-filled bytes still blocks activation and exports evidence')
class ImageBufferDriver(Run):
 def hook(self,u,addr,size,data):
  a=[u.reg_read(r) for r in REG];name=self.shims[addr];path=self.handles[a[0]][1] if name=='WriteFile' else ''
  if name=='WriteFile' and path.startswith('\\DiskA\\'):
   assert a[1]==self.sym('gm_ram') and a[1]%4096==0 and a[2]<=4096
  return super().hook(u,addr,size,data)
d=ImageBufferDriver();assert d.action(101).startswith('Installed') and d.files[BT]==DERIVED
assert 'METHOD: writable page-aligned RAM buffer' in next(v.decode('utf-16') for p,v in d.files.items() if p.endswith('.txt') and '\\GMarket-install-' in p)
record('embedded payloads go through writable page-aligned RAM in bounded 4096-byte writes')
d=Run(files=installed);d.put(d.sym('gm_manual_mode'),1);assert d.action(101).startswith('Manual installation verified') and not d.deployment_ops
before=dict(d.files);d.files.pop(TARGET);assert d.action(101).startswith('Manual copy verified; startup hook absent') and TARGET not in d.files and not d.deployment_ops
record('copy checker verifies complete manual install and pre-hook state without internal mutations')
for path in (BT,PROXY,BACKUP,RECOVERY,TARGET):
 d=Run(files={**installed,path:b'bad manual copy'});d.put(d.sym('gm_manual_mode'),1);assert not d.action(101).startswith('Manual') and not d.deployment_ops and d.files[path]==b'bad manual copy'
record('copy checker rejects wrong owner/proxy/original backup/recovery manager/hook while preserving all internal bytes')
for action in (102,103,104,105):
 d=Run(files=installed);d.put(d.sym('gm_manual_mode'),1);assert 'read-only' in d.action(action) and not d.ops
record('copy checker cannot quarantine/uninstall/change logging through maintenance actions')
class PartitionAccess(Run):
 def __init__(self,kind='normal',attrs=0x12):
  self.kind=kind;self.attrs=attrs;self.original_attrs=attrs;self.sets=[]
  super().__init__()
  for i,name in enumerate(('OpenStore','OpenPartition','GetPartitionInfo','SetPartitionAttributes')):
   addr=0x50e000+i*4;self.optional[name]=addr;self.shims[addr]=name
 def hook(self,u,addr,size,data):
  name=self.shims[addr];a=[u.reg_read(r) for r in REG];ret=1
  if name=='OpenStore':
   assert self.wide(a[0])=='DSK1:';ret=self.handle(['store','DSK1:',0])
  elif name=='OpenPartition':
   assert self.handles[a[0]][0]=='store' and self.wide(a[1])=='Part00';ret=self.handle(['part','Part00',0])
  elif name=='GetPartitionInfo':
   assert self.words(a[1],1)[0]==296
   self.outwide(a[1]+4,'Part00');self.outwide(a[1]+132,'DiskB' if self.kind=='wrong-volume' else 'DiskA');self.put(a[1]+288,self.attrs)
   if self.kind=='info-denied':ret=0;self.error=5
  elif name=='SetPartitionAttributes':
   self.sets.append(a[1]);assert (a[1]&~2)==(self.original_attrs&~2)
   if self.kind=='clear-denied' and not(a[1]&2):ret=0;self.error=5
   elif self.kind=='restore-denied' and a[1]&2:ret=0;self.error=5
   elif self.kind!='clear-ignored':self.attrs=a[1]
  elif name in ('CreateFileW','WriteFile','CopyFileW','MoveFileW'):
   if name=='CreateFileW':p=self.wide(a[0]);writing=a[1]==0x40000000
   elif name=='WriteFile':p=self.handles[a[0]][1];writing=True
   else:p=self.wide(a[1]);writing=True
   if writing and p.startswith('\\DiskA\\'):assert not(self.attrs&2),'protected partition write attempted'
   if self.kind=='proxy-write' and name=='WriteFile' and p.startswith(PROXY+'.pending-'):
    self.put(a[3],0);self.error=5;ret=0
   else:return super().hook(u,addr,size,data)
  else:return super().hook(u,addr,size,data)
  u.reg_write(ns['UC_ARM_REG_R0'],ret);u.reg_write(ns['UC_ARM_REG_PC'],u.reg_read(ns['UC_ARM_REG_LR']))
d=PartitionAccess();assert d.action(101).startswith('Installed') and d.files[BT]==DERIVED and d.attrs==0x12 and d.sets==[0x10,0x12]
log=next(v.decode('utf-16') for p,v in d.files.items() if p.endswith('.txt') and '\\GMarket-install-' in p)
assert 'temporarily cleared and verified' in log and 'original READONLY protection restored and verified' in log
record('verified DiskA partition READONLY temporarily cleared for installation and restored at operation end')
for kind in ('wrong-volume','info-denied','clear-denied','clear-ignored'):
 d=PartitionAccess(kind);assert not d.action(101).startswith('Installed') and not d.deployment_ops and d.files[BT]==ORIGINAL and d.attrs==0x12
record('wrong partition, denied queries/clear and falsely successful clear block all installation writes')
d=PartitionAccess('proxy-write');assert not d.action(101).startswith('Installed') and d.files[BT]==ORIGINAL and d.attrs==0x12 and TARGET not in d.files
record('failed payload write still restores original DiskA partition protection')
d=PartitionAccess('restore-denied');assert 'protection restore failed' in d.action(101) and d.attrs==0x10
record('failed protection restoration is explicit and never reports installation success')
d=PartitionAccess(attrs=0x10);assert d.action(101).startswith('Installed') and d.attrs==0x10 and not d.sets
record('already writable partition attributes remain unchanged')
d=PartitionAccess();d.running='btNeoP.exe';d.action(101);assert not d.sets and not d.deployment_ops and 'OpenStore' not in d.calls
record('live OEM processes block partition access changes before any storage mutation')
d=PartitionAccess();d.put(d.sym('gm_manual_mode'),1);d.action(101);assert not d.sets and 'OpenStore' not in d.calls
record('manual copy checker never calls partition attribute APIs')
class RedirectRun(PartitionAccess):
 def __init__(self,mode='relocate'):
  self.redirect_mode=mode;self.launch='AutoStartUp.exe';self.remounted=False;self.mounted=True;self.flush_hit=False
  super().__init__(attrs=0x10)
  self.files[r'\DiskA\Application\systemCfg.xml']=(ROOT/'My Device/DiskA/application/systemCfg.xml').read_bytes()
  self.files[r'\DiskA\Application\UComH_New.exe']=(ROOT/'My Device/DiskA/application/UComH_New.exe').read_bytes()
  for i,name in enumerate(('RegOpenKeyExW','RegQueryValueExW','RegSetValueExW','RegFlushKey','RegCloseKey','DismountPartition','MountPartition')):
   addr=0x50f000+i*4;self.optional[name]=addr;self.shims[addr]=name
 def hook(self,u,addr,size,data):
  name=self.shims[addr];a=[u.reg_read(r) for r in REG];sp=u.reg_read(ns['UC_ARM_REG_SP']);ret=0
  if name=='RegOpenKeyExW':
   assert self.wide(a[1]) in ('Init','Loader','System'+chr(92)+'StorageManager'+chr(92)+'Profiles'+chr(92)+'moviNAND');self.put(self.words(sp,1)[0],self.handle(['registry','Init',0]))
  elif name=='RegQueryValueExW':
   assert self.wide(a[1])=='Launch100';ptr,count=self.words(sp,2);b=self.launch.encode('utf-16le')+b'\0\0'
   assert self.words(count,1)[0]>=len(b);u.mem_write(ptr,b);self.put(count,len(b));self.put(a[3],1)
  elif name=='RegSetValueExW':
   ptr,count=self.words(sp,2);assert a[3]==1 and self.wide(a[1])=='Launch100'
   self.launch=bytes(u.mem_read(ptr,count)).decode('utf-16le').rstrip('\0');self.ops.append(('registry-set',self.launch))
  elif name=='RegFlushKey':
   if self.redirect_mode=='registry-flush-fails' and self.launch.startswith(chr(92)+'DiskA3') and not self.flush_hit:self.flush_hit=True;ret=5
  elif name=='RegCloseKey':self.handles.pop(a[0])
  elif name=='DismountPartition':
   self.mounted=False;self.ops.append(('dismount','DiskA'));ret=1
  elif name=='MountPartition':
   ret=int(self.redirect_mode!='mount-fails');self.mounted=bool(ret);self.remounted=bool(ret);self.ops.append(('mount','DiskA',ret))
  elif name=='WriteFile':
   p=self.handles[a[0]][1]
   result=super().hook(u,addr,size,data)
   if p.startswith(BT+'.pending-') and not(self.redirect_mode=='remount-repairs' and self.remounted):self.files[p]=bytes(len(self.files[p]))
   return result
  elif name=='RegEnumValueW':ret=259
  else:return super().hook(u,addr,size,data)
  u.reg_write(ns['UC_ARM_REG_R0'],ret);u.reg_write(ns['UC_ARM_REG_PC'],u.reg_read(ns['UC_ARM_REG_LR']))
REDIRECT=r'\DiskA3\GMarketBT\AutoStartUp.exe'
d=RedirectRun('remount-repairs');assert d.action(101).startswith('Installed') and d.remounted and d.files[BT]==DERIVED and d.launch=='AutoStartUp.exe'
record('failed DiskA staging retries after guarded remount and uses original startup when readback passes')
d=RedirectRun();assert d.action(101).startswith('Installed') and d.launch==REDIRECT and d.files[BT]==ORIGINAL
assert d.files[r'\DiskA3\GMarketBT\btNeoP.exe']==DERIVED and d.files[r'\DiskA3\GMarketRecovery\InitLaunch100.original.bin']=='AutoStartUp.exe'.encode('utf-16le')+b'\0\0'
activation=next(i for i,op in enumerate(d.ops) if op==('registry-set',REDIRECT));assert any(op[0]=='rename' and op[-1]==TARGET for op in d.ops[:activation])
assert d.action(102).startswith('Homebrew quarantined') and d.launch=='AutoStartUp.exe' and TARGET not in d.files
record('remount still failing deploys exact DiskA3 chain then redirects one startup entry last; quarantine restores original startup')
d=RedirectRun();d.files.pop(BT);d.files[BACKUP]=ORIGINAL;assert d.action(101).startswith('Installed') and d.launch==REDIRECT and BT not in d.files
assert d.action(102).startswith('Homebrew quarantined') and d.launch==REDIRECT and d.files[r'\DiskA3\GMarketBT\btNeoP.exe']==ORIGINAL
record('missing DiskA owner uses relocated chain and quarantine keeps a stock relocated owner rather than booting a missing executable')
d=RedirectRun('mount-fails');assert not d.action(101).startswith('Installed') and d.launch=='AutoStartUp.exe' and TARGET not in d.files
record('failed remount blocks hook and registry activation instead of redirecting startup onto unavailable factory storage')
d=RedirectRun('registry-flush-fails');assert not d.action(101).startswith('Installed') and d.flush_hit and d.launch=='AutoStartUp.exe' and TARGET not in d.files
record('failed redirected startup persistence restores original registry and removes hook')
for kind in ('registry','config','backup'):
 d=RedirectRun();d.put(d.sym('gm_relocate_mode'),1)
 if kind=='registry':d.launch='UnknownStartup.exe'
 elif kind=='config':d.files[r'\DiskA\Application\systemCfg.xml']=b'changed config'
 else:d.files[BACKUP]=b'unknown backup'
 assert not d.action(101).startswith('Installed') and d.launch==('UnknownStartup.exe' if kind=='registry' else 'AutoStartUp.exe') and TARGET not in d.files
record('unknown startup/configuration/original backup are preserved and prevent relocated activation')
d=RedirectRun();d.put(d.sym('gm_relocate_mode'),1);assert d.action(101).startswith('Installed') and d.launch==REDIRECT and not d.remounted
assert not any(op[0]=='open-write' and str(op[1]).startswith(chr(92)+'DiskA'+chr(92)) for op in d.ops)
record('dedicated relocation mode installs DiskA3 chain without attempting protected DiskA writes')
class CollectRun(RedirectRun):
 def __init__(self):
  super().__init__();addr=0x50f100;self.optional['RegEnumValueW']=addr;self.shims[addr]='RegEnumValueW'
 def hook(self,u,addr,size,data):
  name=self.shims[addr];a=[u.reg_read(r) for r in REG];sp=u.reg_read(ns['UC_ARM_REG_SP']);ret=0
  if name=='RegOpenKeyExW':self.put(self.words(sp,1)[0],self.handle(['registry',self.wide(a[1]),0]))
  elif name=='RegEnumValueW':
   rows=[('Launch100',1,(self.launch+'\0').encode('utf-16le')),('Depend100',3,bytes.fromhex('14001e00')),('Launch150',1,('UnexpectedStartup.exe'+'\0').encode('utf-16le'))]
   if a[1]>=len(rows):ret=259
   else:
    nm,ty,b=rows[a[1]];reserved,typeptr,ptr,sizeptr=self.words(sp,4);self.outwide(a[2],nm);self.put(a[3],len(nm));self.put(typeptr,ty);self.put(sizeptr,len(b));u.mem_write(ptr,b)
  else:return super().hook(u,addr,size,data)
  u.reg_write(ns['UC_ARM_REG_R0'],ret);u.reg_write(ns['UC_ARM_REG_PC'],u.reg_read(ns['UC_ARM_REG_LR']))

d=CollectRun();d.put(d.sym('gm_relocate_mode'),1);d.running='UComH_New.exe';before=dict(d.files)
assert d.action(104).startswith('Startup report collected') and d.launch=='AutoStartUp.exe'
assert all(d.files[p]==b for p,b in before.items()) and not d.deployment_ops and not d.sets
assert 'OpenStore' not in d.calls and not any(op[0]=='registry-set' for op in d.ops)
log=next(v.decode('utf-16') for p,v in d.files.items() if p.endswith('.txt') and 'GMarket-install-' in p)
assert all(x in log for x in ('Launch100','Depend100','UnexpectedStartup.exe','registry raw bytes: 14001E00','SNAPSHOT IDENTITY: byte-exact','RELOCATION SNAPSHOT'))
assert any('.collected-' in p and b==before[r'\DiskA\Application\systemCfg.xml'] for p,b in d.files.items())
record('relocation collector captures all startup/dependency registry values and exact configuration without internal deployment or registry/partition changes, including live OEM processes')

d=CollectRun();d.put(d.sym('gm_relocate_mode'),1);d.files[r'\DiskA\Application\systemCfg.xml']=b'unknown changed config';assert not d.action(101).startswith('Installed')
assert d.launch=='AutoStartUp.exe' and TARGET not in d.files and any('.collected-' in p and b==b'unknown changed config' for p,b in d.files.items())
record('failed relocation automatically preserves unknown factory configuration in uniquely named collection files and leaves startup unchanged')
d=CollectRun();d.put(d.sym('gm_relocate_mode'),1);assert d.action(105).startswith('Automatic logging allowed') and ns['INTERNAL']+chr(92)+'Logging.enabled' in d.files
assert d.launch=='AutoStartUp.exe' and not d.sets
record('relocation launcher enables next-boot runtime logging through its Logging ON action without changing factory startup')
report={'passed':True,'cases':cases,'managerSHA256':hashlib.sha256((OUT/'GMarketManage.exe').read_bytes()).hexdigest(),'physicalTested':False,'method':'actual compiled ARM; simulated CE filesystem/processes with targeted faults'}
(OUT/'bluetooth-install-validation.json').write_text(json.dumps(report,indent=2)+'\n')
