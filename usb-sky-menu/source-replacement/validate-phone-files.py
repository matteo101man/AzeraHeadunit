"""Run the production ARM inbox worker/UI against CE storage + bridge peers."""
from pathlib import Path
import contextlib, importlib.util, io, json, struct, zlib
HERE=Path(__file__).resolve().parent
spec=importlib.util.spec_from_file_location('phone_ui',HERE/'validate-phone-ui.py')
base=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(base)

class Inbox(base.UI):
 def __init__(self,fault=None):
  super().__init__();self.mode=fault;self.err=0;self.ticks=0;self.stopped=False;self.done=False
  self.content=bytes(range(130));crc=zlib.crc32(self.content)
  self.messages=[f'AZF1 B 12345678 00000082 {crc:08X} song.mp3']
  self.messages += [f'AZF1 D 12345678 {i:08X} '+self.content[i:i+64].hex().upper() for i in (0,64,128)]
  self.messages += ['AZF1 E 12345678']
  self.sent=0;self.replies=[];self.seq=65530;self.output=bytearray();self.partial=None;self.final=None
  self.file_open=False;self.flushed=False;self.calls=[];self.views=[]
  self.mapping=0x780000
  for i,v in enumerate((0x31425a41,1372,1,2,0,self.clock,1)):self.put(self.mapping+4*i,v)
  if fault=='identity':self.put(self.mapping,0)
  if fault=='queue-state':self.put(self.mapping+28+660,32)
 def queue(self,text):
  b=text.encode('ascii');p=self.mapping+700
  assert self.words(p+660,3)[1]==0
  f=[]
  for off in range(0,len(b),8):
   part=b[off:off+8];flags=(1 if off==0 else 0)|(2 if off+len(part)==len(b) else 0)
   head=bytes([65,90,1,3])+struct.pack('<HBB',self.seq,len(part),flags)+part.ljust(8,b'\0')
   frame=head+struct.pack('<I',zlib.crc32(head));f.append(frame);self.seq=(self.seq+1)&65535
  assert len(f)<=32
  self.u.mem_write(p,b''.join(f));self.u.mem_write(p+640,f[-1]);self.put(p+660,0);self.put(p+664,len(f));self.put(p+668,1)
 def peer(self):
  p=self.mapping+28;head,count,has=self.words(p+660,3)
  for i in range(count):
   frame=bytes(self.u.mem_read(p+20*((head+i)%32),20))
   assert frame[:4]==b'AZ\x01\x03' and zlib.crc32(frame[:16])==struct.unpack('<I',frame[16:])[0]
   if frame[7]&1:self.output.clear()
   self.output.extend(frame[8:8+frame[6]])
   if frame[7]&2:
    text=self.output.decode('ascii');self.replies.append(text)
    if text.startswith('AZF1 R '):self.stopped=True
  if count:self.put(p+660,(head+count)%32);self.put(p+664,0)
  if self.mode=='disconnect' and len(self.replies)>=2:
   self.put(self.mapping+12,4);self.put(self.mapping+24,2)
   if self.ticks>10:self.stopped=True
   return
  if self.mode=='timeout' and self.sent>=1:
   self.clock+=5000
   if self.ticks>12:self.stopped=True
   return
  if not self.stopped and self.sent<len(self.messages) and (self.sent==0 or len(self.replies)>=self.sent):
   self.queue(self.messages[self.sent]);self.sent+=1
 def hook(self,u,pc,size,data):
  name=self.hooks.get(pc)
  if name is None:return
  a=[u.reg_read(r) for r in base.REGS];sp=u.reg_read(base.UC_ARM_REG_SP)
  if name=='CreateMutexW':
   assert a[:2]==[0,0];n=self.wide(a[2]);assert n in ('','AzeraBridgeLab.Lock.v1');self.ret(62 if n else 61);return
  if name=='CreateEventW':assert a[:3]==[0,1,0];self.ret(63);return
  if name=='EventModify':assert a[:2]==[63,3];self.stopped=True;self.ret(1);return
  if name=='CreateFileMappingW':
   assert a==[0xffffffff,0,4,0] and self.words(sp,1)==(1372,)
   assert self.wide(self.words(sp+4,1)[0])=='AzeraBridgeLab.Mail.v1';self.ret(64);return
  if name=='MapViewOfFile':assert a==[64,2,0,0];self.ret(self.mapping);return
  if name=='UnmapViewOfFile':assert a[0]==self.mapping;self.ret(1);return
  if name=='WaitForSingleObject':
   if a[0]==63:
    assert a[1]==100;self.ticks+=1;self.clock+=100
    if self.mode!='queue-state':self.peer()
    if self.mode!='stale':self.put(self.mapping+20,self.clock)
    else:self.put(self.mapping+20,0)
    assert self.ticks<50,'worker did not stop'
    self.ret(0 if self.stopped or (self.mode in ('identity','stale','queue-state') and self.ticks>8) else 258);return
   if a[0] in (61,62):assert a[1]==0;self.ret(0);return
   if a[0] in self.jobs:self.ret(0 if self.done else 258);return
  if name=='ReleaseMutex':
   if a[0]==61:
    address=base.symbols['gm_files_published'];self.views.append(self.words(address,7))
   assert a[0] in (61,62);self.ret(1);return
  if name=='GetFileAttributesW':
   path=self.wide(a[0]);self.err=2
   if path=='\\DiskA3\\GMarketInbox':self.ret(16);return
   assert path=='\\DiskA3\\GMarketInbox\\song.mp3'
   self.ret(0x80 if self.mode=='existing' else 0xffffffff);return
  if name=='GetDiskFreeSpaceExW':
   assert self.wide(a[0])=='\\DiskA3\\GMarketInbox'
   self.u.mem_write(a[1],struct.pack('<Q',1024 if self.mode=='full' else 128*1024*1024))
   self.u.mem_write(a[2],struct.pack('<Q',256*1024*1024));self.u.mem_write(a[3],struct.pack('<Q',128*1024*1024));self.ret(1);return
  if name=='CreateFileW':
   assert self.wide(a[0])=='\\DiskA3\\GMarketInbox\\12345678.azpart'
   assert a[1:]==[0x40000000,0,0] and self.words(sp,3)==(1,0x80,0)
   self.calls.append('create-new');self.partial=bytearray();self.file_open=True;self.ret(88);return
  if name=='WriteFile':
   assert a[0]==88 and 0<a[2]<=64 and self.file_open
   n=a[2]-1 if self.mode=='short' else a[2]
   self.partial.extend(bytes(u.mem_read(a[1],n)));self.put(a[3],n);self.err=29;self.calls.append('write');self.ret(1);return
  if name=='FlushFileBuffers':
   assert a[0]==88 and self.file_open;self.flushed=True;self.calls.append('flush');self.err=29;self.ret(int(self.mode!='flush'));return
  if name=='CloseHandle' and a[0]==88:
   assert self.file_open;self.file_open=False;self.calls.append('close-file');self.ret(1);return
  if name=='MoveFileW':
   assert self.wide(a[0])=='\\DiskA3\\GMarketInbox\\12345678.azpart'
   assert self.wide(a[1])=='\\DiskA3\\GMarketInbox\\song.mp3'
   assert self.flushed and not self.file_open
   self.err=80
   if self.mode=='rename':self.ret(0);return
   self.calls.append('publish');self.final=bytes(self.partial);self.partial=None;self.ret(1);return
  if name=='DeleteFileW':
   assert self.wide(a[0])=='\\DiskA3\\GMarketInbox\\12345678.azpart' and not self.file_open
   self.calls.append('delete-partial');self.partial=None;self.ret(1);return
  if name=='GetLastError':self.ret(self.err);return
  if name=='CreateDirectoryW':raise AssertionError('existing inbox must not be recreated')
  super().hook(u,pc,size,data)
 def run(self):
  self.call('gm_files_start');assert self.word('gm_files_thread')
  handle=self.word('gm_files_thread');job=self.jobs[handle]
  self.call(job['fn'],job['arg']);self.done=True;self.call('gm_files_poll')
  assert self.call('gm_files_drained')==1 and not self.file_open

cases=[]
def check(name,fn):fn();cases.append(name)
def success():
 x=Inbox();x.run()
 assert x.final==x.content and x.partial is None
 assert x.replies==['AZF1 A 12345678 00000000','AZF1 A 12345678 00000040','AZF1 A 12345678 00000080','AZF1 A 12345678 00000082','AZF1 R 12345678 00000000']
 assert x.calls[-3:]==['flush','close-file','publish']
 assert any(v[1]==2 and v[2]==130 for v in x.views)
check('Secure bridge peer streams file through actual ARM worker, CRC, flush, close and atomic publish before success reply',success)
def storage_faults():
 for fault in ('full','existing','short','flush','rename'):
  x=Inbox(fault);x.run();assert x.final is None and x.partial is None
  assert x.replies[-1]=='AZF1 R 12345678 00000003'
  if fault in ('full','existing'):assert 'create-new' not in x.calls
  else:assert x.calls[-1]=='delete-partial'
check('Full drive, existing destination, short writes, flush and rename failures never publish and clean partial output',storage_faults)
def lost_link():
 for fault in ('disconnect','timeout','identity','stale','queue-state'):
  x=Inbox(fault);x.run();assert x.final is None and x.partial is None
  assert 'AZF1 R 12345678 00000000' not in x.replies
  if fault in ('identity','stale','queue-state'):assert not x.calls
  else:assert 'delete-partial' in x.calls,(fault,x.calls,x.replies)
check('Epoch/disconnect and inactivity cancel partials; wrong mailbox identity and stale heartbeats cannot write files',lost_link)
def ui():
 # 1.9.9: Phone > Files opens the merged Files page on the Phone source, which starts the receiver;
 # switching source (tap the path bar) stops it again.
 x=Inbox();x.set('gm_page',2);x.touch(200,190);assert x.word('gm_page')==23 and x.word('gm_fx_source')==2
 assert x.word('gm_files_thread'),'receiver not started'
 x.set('gm_fx_thread',0);x.touch(200,72);assert x.word('gm_fx_source')==0 and x.stopped   # (listing worker finished)
check('Phone > Files opens the merged Files page on the Phone source with the receiver on; switching source stops it',ui)
report={'passed':True,'compiledARM':True,'checks':len(cases),'cases':cases,'source_sha256':base.pins,
        'scope':'Integrated production ARM UI/worker, real shared framing and streaming receiver; USB/BLE, filesystem and scheduler boundaries are simulated',
        'physicalBluetoothTested':False,'nativeCEFileStorageTested':False}
out=HERE/'build/phone-files-tests';out.mkdir(exist_ok=True)
(out/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k!='source_sha256'},indent=2))
