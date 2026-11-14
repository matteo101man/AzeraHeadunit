"""Execute released ARM passive Bluetooth diagnostics; CE/OEM endpoints are fixtures."""
from pathlib import Path
import json,struct,zlib,hashlib
HERE=Path(__file__).resolve().parent
p=HERE/'validate-voice-ui.py';ns={'__file__':str(p)};code=p.read_text();exec(compile(code[:code.index('\ncases=[]')],str(p),'exec'),ns)
api=ns['ns'];sources=(r'\DiskA3\Bluetooth\bt_backup.dat',r'\DiskA3\Bluetooth\bt_logo_file.dat',r'\DocFolder\application\bt_logo_file.dat')
backup=(HERE.parents[1]/'My Device/DiskA3/Bluetooth/bt_backup.dat').read_bytes()
class DiagUI(ns['VoiceUI']):
 def __init__(self,fault=None):
  self.diag_fault=fault;self.inputs=dict(zip(sources,(backup,bytes(range(256))*300,b'Native trace\n')));self.jobs={};self.starts=0;self.reads=[];self.copies={};super().__init__()
 def hook(self,u,address,size,data):
  name=self.shims[address];a=[u.reg_read(r) for r in api['REGS']];ret=None
  if name=='GetProcAddressW' and self.diag_fault=='api' and self.wide(a[1])=='ReadFile':ret=0
  elif name=='CreateThread' and a[2]==self.address('bt_diag_copy'):
   self.starts+=1;ret=0 if self.diag_fault=='thread' else self.handle(['diag-thread','',0])
   if ret:self.jobs[ret]=[a[2],259]
  elif name=='GetExitCodeThread' and a[0] in self.jobs:self.put(a[1],self.jobs[a[0]][1]);ret=1
  elif name=='CreateFileW' and self.wide(a[0]) in sources:
   path=self.wide(a[0]);assert a[1:]==[0x80000000,3,0];assert self.words(u.reg_read(api['UC_ARM_REG_SP']),3)==(3,0x80,0)
   ret=0xffffffff if self.diag_fault=='missing' else self.handle(['diag-input',path,0])
  elif name=='CreateFileW' and self.wide(a[0]).startswith(r'\DiskB\Azera-bt-'):
   path=self.wide(a[0]);assert a[1:]==[0x40000000,1,0];assert self.words(u.reg_read(api['UC_ARM_REG_SP']),3)==(1,0x80,0)
   self.copies[path]=b'';ret=0xffffffff if self.diag_fault=='output' else self.handle(['diag-output',path,0])
  elif name=='GetFileSize':
   h=self.handles[a[0]];assert h[0]=='diag-input';self.put(a[1],0);ret=759 if self.diag_fault=='size' else len(self.inputs[h[1]])
  elif name=='SetFilePointer':
   h=self.handles[a[0]];assert h[0]=='diag-input' and a[2:]==[0,0];h[2]=a[1];ret=0xffffffff if self.diag_fault=='seek' else a[1]
  elif name=='ReadFile':
   h=self.handles[a[0]];assert h[0]=='diag-input' and 1<=a[2]<=512
   blob=self.inputs[h[1]][h[2]:h[2]+a[2]];h[2]+=len(blob);self.reads.append((h[1],a[2]))
   if self.diag_fault=='short':blob=blob[:1]
   if blob:u.mem_write(a[1],blob)
   self.put(a[3],len(blob));ret=int(self.diag_fault!='read')
  elif name=='WriteFile' and self.handles[a[0]][0]=='diag-output':
   self.copies[self.handles[a[0]][1]]+=bytes(u.mem_read(a[1],a[2]));self.put(a[3],a[2]-1 if self.diag_fault=='write' else a[2]);ret=int(self.diag_fault!='write')
  elif name=='FlushFileBuffers' and self.handles[a[0]][0]=='diag-output':ret=int(self.diag_fault!='flush')
  elif name=='CloseHandle' and self.handles.get(a[0],[''])[0].startswith('diag-'):
   kind=self.handles[a[0]][0];self.handles.pop(a[0]);ret=int(not(self.diag_fault=='close' and kind=='diag-input') and not(self.diag_fault=='close-output' and kind=='diag-output'))
  if ret is not None:
   u.reg_write(api['UC_ARM_REG_R0'],ret&0xffffffff);u.reg_write(api['UC_ARM_REG_PC'],u.reg_read(api['UC_ARM_REG_LR']));return
  return super().hook(u,address,size,data)
 def finish(self):
  for h,job in self.jobs.items():
   if job[1]==259:job[1]=self.call(job[0],0)
  self.call(self.address('bt_diag_collect_done'))
 def logs(self):return '\n'.join(v.decode('utf-16-le',errors='ignore') for k,v in self.files.items())
 def results(self):return [struct.unpack('<5Ii',bytes(self.u.mem_read(self.address('bt_diag_files')+24*i,24))) for i in range(3)]

cases=[]
x=DiagUI();assert x.starts==1 and not x.reads and x.word('bt_diag_enabled')
x.call(x.address('bt_diag_mark_report'));assert x.starts==1 and 'no duplicate worker' in x.logs()
x.finish();r=x.results();assert [t[0] for t in r]==[760,65536,13] and all(t[5]==0 for t in r)
for i,label in enumerate(('paired.bin','pcom.log','btneo.log')):
 copied=next(v for k,v in x.copies.items() if k.endswith(label));expected=x.inputs[sources[i]][-65536:]
 assert copied==expected and r[i][2]==zlib.crc32(expected)
assert r[1][3]==11264 and r[1][4]==76800
assert all(n<=512 for _,n in x.reads) and x.inputs[sources[0]]==backup
cases.append({'case':'Original ARM background worker copies760-byte baseline and64KiB log tail with exact CRC32; bounded reads; duplicate worker blocked','passed':True})
for fault,status in (('api',2),('missing',3),('size',4),('seek',5),('output',6),('short',7),('read',7),('write',8),('flush',9),('close-output',10),('close',11)):
 y=DiagUI(fault);y.finish();assert y.results()[0][5]==status,(fault,y.results())
 assert 'BTDIAG snapshot' in y.logs()
cases.append({'case':'Missing/size/seek/open/short-read/read/write/flush/close failures logged by actual ARM worker','passed':True})
y=DiagUI('thread');assert not y.jobs and not y.reads and 'worker launch failed' in y.logs()
cases.append({'case':'Thread launch failure never falls back to blocking UI filesystem copy','passed':True})
x=DiagUI();x.touch(700,435);assert not x.word('app') and x.word('bt_diag_enabled')
x.requests.clear();x.bt_status=1;x.authority=32;x.foreground=42;x.clock_ms+=16000
x.call(x.address('bt_diag_proc'),x.word('bt_diag_window'),0x113,91,0);assert 'authority=32' in x.logs()
assert not x.requests and not x.bt_packets
assert (x.word('bt_diag_window'),91) in x.timers
x.clock_ms=x.word('bt_diag_started')+1800000;x.call(x.address('bt_diag_proc'),x.word('bt_diag_window'),0x113,91,0)
assert not x.word('bt_diag_enabled') and (x.word('bt_diag_window'),91) not in x.timers
assert '30-minute session ended' in x.logs()
cases.append({'case':'Passive polling survives Return, reflects native state without audio commands, stops at30minutes','passed':True})
report={'passed':True,'method':__doc__,'sha256':hashlib.sha256(api['animated_runtime'].DLL.read_bytes()).hexdigest(),'cases':cases,'physicalHardwareVerified':False}
(HERE.parent/'safe-bluetooth-diagnostics-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
