"""Execute production ARM Wi-Fi controls/worker with bounded CE mailbox peers."""
from pathlib import Path
import contextlib,importlib.util,io,json,struct,zlib
HERE=Path(__file__).resolve().parent
spec=importlib.util.spec_from_file_location('phone_ui',HERE/'validate-phone-ui.py');base=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(base)

def status():
 p=bytearray(32);p[:8]=b'AZWS\1\1\2\0';struct.pack_into('<I',p,24,1);struct.pack_into('<I',p,28,zlib.crc32(p[:28]));return bytes(p)
def ap(name=b'lab'):
 p=bytearray(48);p[:9]=b'AZWA\1\3\6\xd8'+bytes((len(name),));p[12:12+len(name)]=name;struct.pack_into('<I',p,44,zlib.crc32(p[:44]));return bytes(p)
def snapshot(clock):return struct.pack('<11I',0x314d5741,572,1,2,0,clock,0,0,0,2,1)+status()+ap()+ap(b'second')+b'\0'*(6*48+112)

class UI(base.UI):
 def __init__(self,mode=None):
  super().__init__();self.mode=mode;self.stop=False;self.done=False;self.ticks=0;self.mapping=0x780000;self.requests=[];self.views=[]
  self.u.mem_write(self.mapping,snapshot(self.clock))
 def raw(self,p,n):return bytes(self.u.mem_read(p,n))
 def ascii(self,p):
  b=bytearray()
  while self.raw(p+len(b),1)!=b'\0':b.extend(self.raw(p+len(b),1))
  return bytes(b)
 def hook(self,u,pc,size,data):
  name=self.hooks.get(pc)
  if not name:return
  a=[u.reg_read(r) for r in base.REGS];sp=u.reg_read(base.UC_ARM_REG_SP)
  if name=='GetModuleFileNameW':self.ret(0);return # Explicit missing optional module fixture.
  if name=='CreateFileW':   # 2.0.16 saved networks: \DiskA3\GMarket\wifi-saved.dat only
   path=self.wide(a[0]);disp=self.words(sp,1)[0];assert path=='\DiskA3\GMarket\wifi-saved.dat',path
   if disp==3 and path not in FILES:self.ret(0xffffffff);return
   if disp==2:FILES[path]=b''
   self.open_file=path;self.ret(70);return
  if name=='ReadFile':
   assert a[0]==70;data=FILES[self.open_file][:a[2]];u.mem_write(a[1],data);self.put(a[3],len(data));self.ret(1);return
  if name=='WriteFile':
   assert a[0]==70;FILES[self.open_file]+=self.raw(a[1],a[2]);self.put(a[3],a[2]);self.ret(1);return
  if name=='DeleteFileW':FILES.pop(self.wide(a[0]),None);self.ret(1);return
  if name=='CreateMutexW':self.ret(62 if a[2] else 61);return
  if name=='CreateEventW':self.ret(63);return
  if name=='EventModify':self.stop=True;self.ret(1);return
  if name=='GetFileAttributesW':self.ret(0xffffffff);return   # no USB stick: wifi-bridge.log stays off (no module path either)
  if name=='CreateFileMappingW':
   if self.wide(self.words(sp+4,1)[0])=='AzeraBridgeLab.Mail.v1':self.ret(0);return   # 2.0.1 diagnostics peek: optional, absent here
   assert self.words(sp,1)==(572,) and self.wide(self.words(sp+4,1)[0])=='AzeraBridgeLab.Wifi.v1';self.ret(64);return
  if name=='MapViewOfFile':self.ret(self.mapping);return
  if name=='UnmapViewOfFile':self.ret(1);return
  if name=='MultiByteToWideChar':
   out,cap=self.words(sp,2);text=self.raw(a[2],a[3]).decode('utf-8');encoded=text.encode('utf-16le');assert len(encoded)//2<=cap;u.mem_write(out,encoded);self.ret(len(encoded)//2);return
  if name=='WaitForSingleObject':
   if a[0]==63:
    assert a[1]==100;self.ticks+=1;self.clock+=500
    if self.words(self.mapping+24,1)[0]:
     packet=self.raw(self.mapping+460,112);assert packet[:5]==b'AZWC\1' and zlib.crc32(packet[:108])==struct.unpack_from('<I',packet,108)[0]
     self.requests.append(packet);self.put(self.mapping+24,0);self.put(self.mapping+28,1);u.mem_write(self.mapping+460,b'\0'*112)
    if self.mode=='identity':self.put(self.mapping,0)
    elif self.mode=='generation':self.put(self.mapping+8,2)
    elif self.mode=='bad-status':u.mem_write(self.mapping+44,b'FAIL')
    elif self.mode=='bad-ap':u.mem_write(self.mapping+76,b'FAIL')
    if self.mode!='stale':self.put(self.mapping+20,self.clock)
    else:self.put(self.mapping+20,0)
    self.ret(0 if self.stop or self.ticks>14 else 258);return
   if a[0]==62:
    self.ret(258 if self.mode=='locked' else 0);return
   if a[0]==61:self.ret(0);return
   if a[0] in self.jobs:self.ret(0 if self.done else 258);return
  if name=='ReleaseMutex':
   if a[0]==61:self.views.append(self.raw(base.symbols['gm_wifi_published'],612))
   self.ret(1);return
  super().hook(u,pc,size,data)
 def open(self):
  self.set('gm_page',3);self.touch(580,270);assert self.word('gm_page')==15 and self.word('gm_wifi_thread')
 def seed(self):
  data=snapshot(self.clock)+b'\0'*40
  for name in ('gm_wifi_view','gm_wifi_published'):self.u.mem_write(base.symbols[name],data)
 def run(self):
  handle=self.word('gm_wifi_thread');job=self.jobs[handle];self.call(job['fn'],job['arg']);self.done=True
  self.call('gm_wifi_poll');assert self.call('gm_wifi_drained')==1

FILES={}
cases=[]
x=UI();x.open();assert not x.requests and not x.word('gm_wifi_request_pending')
x.paint();assert any('Waiting for' in d for d in x.status_details())
x.seed();text=x.paint();assert 'lab' in text and not any(label[0] in ('Scan','Wi-Fi off') and label[2]==368 for label in x.labels)
for _,xx,yy,w,h in x.labels:assert xx>=0 and yy>=0 and xx+w<=800 and yy+h<=480
cases.append('Settings opens a passive reader; centered controls and labels fit 800x480')

x.touch(100,390);assert x.word('gm_wifi_request_pending')==1
x.touch(100,390);assert x.word('gm_wifi_request_pending')==1
x.run();assert len(x.requests)==1 and x.requests[0][5]==1
assert not any(x.raw(base.symbols['gm_wifi_request'],112)) and any(v[460:572]==b'\0'*112 for v in x.views)
cases.append('Explicit Scan queues once; actual ARM worker transfers one bounded command and clears its private buffer')

x=UI();x.open();x.seed();x.touch(100,160);assert x.word('gm_page')==16
glyphs={32}
for bank in range(4):
 x.set('gm_wifi_bank',bank);keys=x.ascii(x.call('gm_wifi_keys'));glyphs.update(keys)
 for index,char in enumerate(keys):
  assert x.call('gm_wifi_key_rect',index,0x790000,0x790004)==1
  left,top=x.words(0x790000,2);assert left>=0 and left+66<=800 and top+48<=306
  x.touch(left+33,top+24);assert x.word('gm_wifi_password_length')==1 and x.raw(base.symbols['gm_wifi_password'],1)==bytes((char,))
  x.call('gm_wifi_leave')
assert glyphs==set(range(32,127)),sorted(set(range(32,127))-glyphs)
x.set('gm_wifi_bank',0)
for y,n in [(150,10),(204,9),(258,7)]:
 x.paint();row=[label for label in x.labels if label[2]==y and label[3:]==(66,48)]
 assert len(row)==n and min(label[1] for label in row)+max(label[1]+66 for label in row)==800
for i in range(8):x.touch(60+i*74,172)
assert x.word('gm_wifi_password_length')==8
password=x.raw(base.symbols['gm_wifi_password'],8);assert password==b'qwertyui'
text=x.paint();assert 'qwertyui' in text and '********' not in text   # 2.0.16: shown as typed
for _,xx,yy,w,h in x.labels:assert xx>=0 and yy>=0 and xx+w<=800 and yy+h<=480
x.touch(100,390);assert x.word('gm_page')==15 and x.word('gm_wifi_password_length')==0
x.run();assert len(x.requests)==1 and x.requests[0][5]==2 and x.requests[0][44:52]==password and x.requests[0][12:15]==b'lab'
cases.append('Every printable password character is tapped through actual centered keyboard rows; typing is shown as typed and JOIN carries the exact selected SSID/password')
assert not FILES,'nothing saved before the network is joined'
def online(x,state):
 p=bytearray(status());p[5]=state;struct.pack_into('<I',p,28,zlib.crc32(p[:28]))
 for name in ('gm_wifi_view','gm_wifi_published'):x.u.mem_write(base.symbols[name]+44,bytes(p))
x.clock+=4000;online(x,5);x.call('gm_wifi_poll');assert not FILES and not x.word('gm_wifi_joined_at')   # rejected password: not saved
x.set('gm_wifi_joined_at',x.clock|1);x.set('gm_wifi_joined_password_length',8);x.u.mem_write(base.symbols['gm_wifi_joined_password'],password)
online(x,4);x.call('gm_wifi_poll');saved=FILES['\DiskA3\GMarket\wifi-saved.dat']
assert len(saved)==800 and saved[:2]==bytes((3,8)) and saved[2:5]==b'lab' and saved[34:42]==password and not any(saved[100:])
assert not x.word('gm_wifi_joined_at') and not any(x.raw(base.symbols['gm_wifi_joined_password'],64))
x=UI();x.open();x.seed();text=x.paint();assert 'lab  (saved)' in text and 'second  (saved)' not in text
x.touch(100,160);assert x.word('gm_page')==16 and x.word('gm_wifi_password_length')==8 and x.raw(base.symbols['gm_wifi_password'],8)==password
assert 'qwertyui' in x.paint() and any(l[0]=='Forget' and l[1]==280 for l in x.labels)
x.touch(400,390);assert not FILES and not x.word('gm_wifi_password_length')
x.touch(650,390);assert x.word('gm_page')==15;x.touch(100,214);assert x.word('gm_page')==16 and not x.word('gm_wifi_password_length')
cases.append('A password is saved only after the ESP32 reports the network joined; saved networks are marked, prefill the password, and Forget deletes the saved file')

for point in [(580,390),(250,448)]:
 x=UI();x.open();x.seed();x.touch(100,160);x.touch(60,172);x.touch(*point)
 assert x.word('gm_page')!=16 and x.word('gm_wifi_password_length')==0 and not any(x.raw(base.symbols['gm_wifi_password'],64))
cases.append('Cancel and footer navigation erase the password without connecting')

x=UI();x.open();x.seed();x.touch(100,160)
for i in range(70):x.touch(60,172)
assert x.word('gm_wifi_password_length')==63
x.touch(550,338);assert x.word('gm_wifi_password_length')==62
x.touch(690,338);assert not x.word('gm_wifi_password_length')
for point in [(30,172),(103,172),(60,200),(799,172),(-1,172)]:x.touch(*point)
assert not x.word('gm_wifi_password_length')
cases.append('63-character limit, backspace, clear and key gaps/edges are enforced')

for mode in ('identity','stale','bad-status','bad-ap','generation','locked'):
 x=UI(mode);x.open();x.seed();x.touch(100,390);x.run();assert not x.requests,mode
 assert not any(x.raw(base.symbols['gm_wifi_request'],112)),mode
cases.append('Identity, stale heartbeat, corrupt status/AP, replacement device and busy mutex cannot forward a queued command')

x=UI();x.open();x.seed();x.touch(100,160)
for i in range(8):x.touch(60,172)
x.put(base.symbols['gm_wifi_view']+8,2);x.touch(100,390)
assert x.word('gm_page')==15 and not x.word('gm_wifi_request_pending') and not x.word('gm_wifi_password_length')
cases.append('Replacing the USB bridge while entering a password cancels the stale selection')

x=UI();x.open();x.seed();x.touch(100,390);x.call('gm_wifi_close')
assert x.stop and x.call('gm_wifi_drained')==0;x.run();assert not x.requests and x.call('gm_wifi_drained')==1
cases.append('Shutdown signals the worker, clears a queued request, and waits for terminal join')

x=UI();x.open();x.seed();p=bytearray(status());p[5]=4;struct.pack_into('<I',p,28,zlib.crc32(p[:28]));x.u.mem_write(base.symbols['gm_wifi_view']+44,bytes(p))
network=base.symbols['gm_wifi_view']+580
x.put(network+4,8);x.paint();assert any('service is missing' in d for d in x.status_details())
x.touch(100,390);assert not x.word('gm_wifi_request_pending')
x.put(network+4,4);x.put(network+24,x.clock);x.u.mem_write(network+28,bytes((10,77,0,2)))
assert 'Headunit network connected.' in x.paint() and 'Headunit address: 10.77.0.2' in x.paint()
x.put(network+4,6);x.put(network+8,619)
x.paint();assert any('connection failed' in d for d in x.status_details()) and 'Error 619' in x.paint()
x.clock+=2500;x.put(base.symbols['gm_wifi_view']+20,x.clock);x.paint();assert any('Waiting for headunit network status' in d for d in x.status_details())
cases.append('Wi-Fi association alone never claims a headunit data link; missing service, fresh connected IP, failure code and stale status render distinctly; connected Scan is blocked')
report=dict(passed=True,compiledARM=True,cases=cases,source_sha256=base.pins,scope='Production ARM Wi-Fi UI/worker; CE handles, scheduling and driver mailbox are fixtures, not original-ROM execution or physical Wi-Fi')
out=HERE/'build/wifi-tests';out.mkdir(exist_ok=True);(out/'ui-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='source_sha256'},indent=2))
