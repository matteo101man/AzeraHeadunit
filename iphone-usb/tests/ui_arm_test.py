"""Actual compiled ARM UI, with simulated CE/GDI/registry; no device access."""
from pathlib import Path
import struct,json,hashlib
HERE=Path(__file__).resolve().parent
scope={'__file__':str(HERE/'arm_test.py')}
exec((HERE/'arm_test.py').read_text().split('results=[]')[0],scope)
scope['PATH']=scope['ROOT']/'iphone-usb/dist/AzeraIPhoneTest.exe'
VM=scope['VM'];REGS=scope['REGS'];SP=scope['UC_ARM_REG_SP'];PC=scope['UC_ARM_REG_PC'];LR=scope['UC_ARM_REG_LR'];R0=scope['UC_ARM_REG_R0']
class UI(VM):
 def __init__(self,pid=b'12A8',location='\\DiskA3\\IPhoneLab\\AzeraIPhoneTest.exe',fail='',existing=False,registry=None,mode=None):
  self.modefile=mode;self.pidfile=pid;self.location=location;self.fail=fail;self.existing=existing;self.files={};self.ops=[];self.proc=0;self.wpath='';self.usb=False;self.copies=[];self.rects=[];self.labels=[];self.destroyed=False;self.fontdata={};self.color=0;self.shapes={};self.selected={};self.nextgdi=100;self.drawing=[];self.brush=0;self.font=0
  self.registry={} if registry is None else registry;self.keys={};self.registry_writes=[];self.load_paths=[]
  for path in list(self.registry):
   if '\\LoadClients\\' in path:self.registry.setdefault(path.rsplit('\\',1)[0],{})
  super().__init__()
 def wide(self,p):
  b=bytearray()
  while p:
   c=bytes(self.u.mem_read(p,2));p+=2
   if c==b'\0\0':break
   b.extend(c)
  return b.decode('utf-16le')
 def hook(self,u,a,size,ctx):
  if a==0x50fff0:u.emu_stop();return
  n=self.shims[a];v=[u.reg_read(r) for r in REGS]+list(struct.unpack('<8I',u.mem_read(u.reg_read(SP),32)));ret=1
  if n=='GetMessageW':u.reg_write(PC,0x50fff0);u.emu_stop();return
  if n=='GetLastError':ret=183 if self.existing else 123
  elif n=='GetTickCount':ret=self.tick
  elif n=='GetModuleFileNameW':u.mem_write(v[1],(self.location+'\0').encode('utf-16le'));ret=len(self.location)
  elif n=='CreateMutexW':ret=10
  elif n=='WaitForSingleObject':ret=0
  elif n=='CreateFileMappingW':ret=14 if v[4]==40 else 15 if v[4]==6160 else 11
  elif n=='MapViewOfFile':ret=0x740000 if v[0]==14 else 0x750000 if v[0]==15 else self.mail
  elif n=='CreateFileW':
   self.wpath=self.wide(v[0]);ret=40 if v[1]==0x80000000 else 42
   if v[1]==0x80000000:assert self.wpath.endswith(('AzeraIPhone.pid','AzeraIPhone.mode'));ret=40 if (self.modefile if self.wpath.endswith('.mode') else self.pidfile) is not None else 0xffffffff
   else:assert self.wpath.endswith(('AzeraIPhone-report.bin','AzeraIPhone-session.txt','AzeraIPhone-transfers.bin')) or '\\AzeraIPhone-run-' in self.wpath
  elif n=='ReadFile':b=(self.modefile if self.wpath.endswith('.mode') else self.pidfile)[:v[2]];u.mem_write(v[1],b);self.put(v[3],len(b))
  elif n=='WriteFile':self.files[self.wpath]=bytes(u.mem_read(v[1],v[2]));self.put(v[3],v[2]);ret=0 if self.fail=='write' else 1
  elif n=='LoadLibraryW':
   path=self.wide(v[0]);assert path=='\\DiskA3\\IPhoneLab\\AzeraIPhone.dll';self.load_paths.append(path);ret=0 if self.fail=='dll' else 41
  elif n in ('RegOpenKeyExW','RegCreateKeyExW'):
   assert v[0]==0x80000002;path=self.wide(v[1]);assert path in ('Drivers\\USB\\ClientDrivers\\AzeraIPhoneLab.v1','Drivers\\USB\\LoadClients\\1452_4776\\Default\\Default\\AzeraIPhoneLab.v1','Drivers\\USB\\LoadClients\\1452_4776\\Default\\Default')
   create=n=='RegCreateKeyExW';ret=5 if self.fail==('identity' if 'ClientDrivers' in path else 'binding') else 0 if create or path in self.registry else 2
   if ret==0:
    if create:
     self.registry.setdefault(path,{});self.ops.append('create:'+path)
     if '\\LoadClients\\' in path:self.registry.setdefault(path.rsplit('\\',1)[0],{})
    handle=200+len(self.keys);self.keys[handle]=path;self.put(v[7] if create else v[4],handle)
    if create and v[8]:self.put(v[8],1)
  elif n=='RegSetValueExW':
   path=self.keys[v[0]];name=self.wide(v[1]);assert (name=='DLL' and v[3]==1) or (name in ('bConfigurationValue','MuxConfigOwned.v1') and v[3]==4 and v[5]==4)
   ret=5 if self.fail=='write_registry' or (self.fail=='config_write' and name=='bConfigurationValue') else 0
   if not ret:self.registry[path][name]=bytes(u.mem_read(v[4],v[5]));self.registry_writes.append(path)
  elif n=='RegQueryValueExW':
   path=self.keys[v[0]];name=self.wide(v[1]);data=self.registry[path].get(name);ret=2 if data is None else 0
   if data is not None:
    if self.fail=='readback' and self.registry_writes and name=='DLL':data='wrong\0'.encode('utf-16le')
    if self.fail=='config_readback' and self.registry_writes and name=='bConfigurationValue':data=struct.pack('<I',1)
    u.mem_write(v[4],data);self.put(v[5],len(data));self.put(v[3],1 if name=='DLL' else 4)
  elif n=='RegDeleteValueW':
   path=self.keys[v[0]];name=self.wide(v[1]);assert name=='bConfigurationValue';self.registry[path].pop(name,None);self.ops.append('delete_value:'+path);ret=0
  elif n=='RegCloseKey':ret=0
  elif n=='RegDeleteKeyW':
   path=self.wide(v[1]);assert path.endswith('AzeraIPhoneLab.v1');self.ops.append('delete:'+path);ret=0 if path in self.registry else 2;self.registry.pop(path,None)
  elif n=='GetProcAddressW':
   name=self.wide(v[1]);ret=0x505000+4*len(self.shims);self.shims[ret]='api:'+name
   if self.fail=='export' and name=='USBDeviceAttach':ret=0
  elif n.startswith('api:'):
   name=n[4:];assert name!='USBDeviceAttach';self.ops.append(name)
   if name.endswith('Settings'):
    p=v[2] if name.startswith('Un') else v[3]
    assert struct.unpack('<10I',u.mem_read(p,40))==(40,0x05ac,0x12a8,*([0xffffffff]*7))
    if not name.startswith('Un'):assert self.wide(v[0])=='\\DiskA3\\IPhoneLab\\AzeraIPhone.dll'
   if self.fail==name:ret=0
  elif n=='RegisterClassW':self.proc=self.get(v[0]+4)
  elif n=='CreateWindowExW':
   assert v[4]==0xfffffff0 and v[5:8]==[0,800,480];ret=70
  elif n=='SetWindowPos':assert v[2]==0xfffffff0 and v[3]==0 and v[6]==0x41
  elif n=='SetTimer':assert v[1:3]==[1,500]
  elif n=='GetFileAttributesW':ret=0 if self.wide(v[0]) in self.files else 16 if self.usb and self.wide(v[0])=='\\DiskB\\IPhoneLab' else 0xffffffff
  elif n=='CopyFileW':
   source,target=self.wide(v[0]),self.wide(v[1]);assert target.startswith('\\DiskB\\IPhoneLab\\');assert source in self.files
   self.copies.append(target)
  elif n=='CreateFontIndirectW':
   ret=self.nextgdi;self.nextgdi+=1;self.fontdata[ret]=struct.unpack('<5i',u.mem_read(v[0],20))[0]
  elif n in ('CreateSolidBrush','CreatePen'):ret=self.nextgdi;self.nextgdi+=1;self.shapes[ret]=(n,v[0] if n=='CreateSolidBrush' else v[2])
  elif n=='SelectObject':
   ret=self.selected.get(v[0],0);self.selected[v[0]]=v[1]
   if v[1] in self.fontdata:self.font=v[1]
   if v[1] in self.shapes and self.shapes[v[1]][0]=='CreateSolidBrush':self.brush=v[1]
  elif n=='FillRect':
   r=struct.unpack('<4i',u.mem_read(v[1],16));self.rects.append(r);self.drawing.append(('rect',r,self.shapes[v[2]][1]))
  elif n in ('RoundRect','Ellipse'):
   r=tuple(v[1:5]);self.rects.append(r);self.drawing.append(('round' if n=='RoundRect' else 'ellipse',r,self.shapes[self.brush][1]))
  elif n=='SetTextColor':self.color=v[1]
  elif n=='DrawTextW':
   r=struct.unpack('<4i',u.mem_read(v[3],16));s=self.wide(v[1]);self.labels.append((s,r));self.drawing.append(('text',r,self.color,s,abs(self.fontdata.get(self.font,-20))))
  elif n=='DestroyWindow':self.destroyed=True
  elif n=='ExitThread':u.reg_write(PC,0x50fff0);u.emu_stop();return
  elif n=='MessageBoxW':raise AssertionError('Modal prompt in automated UI')
  elif n not in ('CloseHandle','ReleaseMutex','FreeLibrary','UnmapViewOfFile','FlushFileBuffers','GetModuleHandleW','InvalidateRect','BeginPaint','EndPaint','DeleteObject','SetBkMode','Ellipse','SetCapture','ReleaseCapture','KillTimer','PostQuitMessage','DefWindowProcW'):raise AssertionError(n)
  u.reg_write(R0,ret);u.reg_write(PC,u.reg_read(LR))
 def event(self,m,w=0,l=0):return self.call(self.proc,[70,m,w,l])
 def refresh(self):self.tick+=500;self.event(0x113)
 def stage(self,state,generation=1,ep=True):
  for offset,value in [(0,0x31504941),(4,33104),(8,generation),(12,state),(20,self.tick),(24,0),(28,0x05ac),(32,0x12a8),(52,0x81 if ep else 0),(56,2 if ep else 0)]:self.put(self.mail+offset,value)
 def tap(self,index):
  x=[30,216,402,588][index]+50;l=(410<<16)|x;self.event(0x201,0,l);self.event(0x202,0,l)
results=[]
def passed(name):results.append({'case':name,'passed':True})
u=UI();assert len(u.ops)==2 and len(u.registry_writes)==3;assert any('session' in p for p in u.files);passed('automatic exact-PID binding and configuration policy with readback')
u.stage(2);u.refresh();assert u.get(u.mail+24)==2;u.put(u.mail+24,0);u.refresh();assert u.get(u.mail+24)==0;passed('one automatic app test per generation')
u.stage(8);u.put(u.mail+60,2);u.refresh();u.event(15);assert any('Unplug the iPhone and reinsert' in s for s,r in u.labels);binary=u.files['\\DiskA3\\IPhoneLab\\AzeraIPhone-report.bin'];assert struct.unpack_from('<I',binary,12)[0]==8
u.stage(0);u.refresh();assert u.files['\\DiskA3\\IPhoneLab\\AzeraIPhone-report.bin']==binary;passed('successful snapshot preserved after detach')
u.usb=True;u.tick+=3000;u.refresh();assert len(u.copies)==4;passed('automatic flash-drive report export including completed run archive')
u.u.mem_write(0x750000,struct.pack('<4I',0x33544941,6160,0,0));u.tap(0);assert any(p.endswith('AzeraIPhone-transfers.bin') for p in u.copies);passed('transfer evidence saved and automatically exported')
u.event(6,1);u.event(15);assert (30,384,204,454) in u.rects;assert any(s=='G Market' for s,r in u.labels);passed('G Market paint, large buttons, and left offset on activation')
u.tap(2);assert not any(n.startswith('delete:') for n in u.ops);u.tap(2);assert len([n for n in u.ops if n.startswith('delete:')])==2;passed('removal requires explicit two taps')
u=UI();u.tap(1);u.stage(2);u.refresh();assert u.get(u.mail+24)==0;u.tap(1);u.refresh();assert u.get(u.mail+24)==2;passed('pause and resume control')
u=UI(mode=b'3');u.stage(2);u.refresh();assert u.get(u.mail+24)==3;passed('service mode file selects app-free socket proof')
u=UI(mode=b'1');u.stage(2);u.refresh();assert u.get(u.mail+24)==1;passed('version-only fallback mode')
u=UI();u.stage(6);u.put(u.mail+84,5);u.u.mem_write(u.mail+108,b'hello');u.refresh();u.event(15);assert any(s=='hello' for s,r in u.labels);assert any('run-' in p for p in u.files);passed('confirmed application text painted and archived')
u=UI();u.stage(2,ep=False);u.refresh();assert u.get(u.mail+24)==0;passed('no handshake without active endpoints')
u=UI();u.stage(2);u.put(u.mail+20,0);u.tick=4000;u.refresh();assert u.get(u.mail+24)==0;passed('no handshake against stale driver status')
u=UI();u.stage(2);u.refresh();u.stage(2,2);u.refresh();assert u.get(u.mail+24)==2;passed('new attachment generation can test again')
for pid in [None,b'12A8X',b'0000',b'\xef\xbb\xbf12A8']:
 u=UI(pid=pid);assert not u.ops;passed('invalid PID blocks setup '+repr(pid))
u=UI(location='\\DiskB\\IPhoneLab\\AzeraIPhoneTest.exe');assert not u.ops;passed('USB location cannot register a removable DLL path')
for failure in ['dll','export','identity','binding','write_registry','readback','config_write','config_readback']:
 u=UI(fail=failure);u.stage(2);u.refresh();assert u.get(u.mail+24)==0;passed('setup failure blocks test: '+failure)
u=UI();u.stage(2);u.refresh();u.tap(2);u.tap(2);assert not any(n.startswith('delete:') for n in u.ops);passed('removal blocked while attached')
binding='Drivers\\USB\\LoadClients\\1452_4776\\Default\\Default\\AzeraIPhoneLab.v1'
u=UI(registry={binding:{'DLL':'foreign.dll\0'.encode('utf-16le')}});assert not u.ops and not u.registry_writes;passed('foreign binding refused without overwriting registry')
u=UI(registry={binding:{'DLL':'\\DiskA3\\IPhoneLab\\AzeraIPhone.dll\0'.encode('utf-16le')}});assert len(u.registry_writes)==3;passed('existing matching binding repaired and verified')
policy=binding.rsplit('\\',1)[0];identity='Drivers\\USB\\ClientDrivers\\AzeraIPhoneLab.v1'
u=UI(registry={policy:{'bConfigurationValue':struct.pack('<I',1)}});u.stage(2);u.refresh();assert u.get(u.mail+24)==0 and u.registry[policy]['bConfigurationValue']==struct.pack('<I',1);passed('conflicting existing configuration policy preserved')
u=UI(registry={policy:{'bConfigurationValue':struct.pack('<I',3)}});assert 'MuxConfigOwned.v1' not in u.registry[identity];u.tap(2);u.tap(2);assert u.registry[policy]['bConfigurationValue']==struct.pack('<I',3);passed('preexisting config 3 policy retained on removal')
u=UI();u.tap(2);u.tap(2);assert 'bConfigurationValue' not in u.registry[policy];passed('lab-owned configuration policy removed, parent retained')
u=UI();u.registry[policy]['bConfigurationValue']=struct.pack('<I',4);u.tap(2);u.tap(2);assert u.registry[policy]['bConfigurationValue']==struct.pack('<I',4);passed('externally changed policy retained on removal')
u=UI(existing=True);assert not u.ops and not u.proc;passed('singleton refuses duplicate setup/UI')
u=UI();u.tap(3);assert u.destroyed;passed('large Close button ends window')
report={'binary_sha256':hashlib.sha256(scope['PATH'].read_bytes()).hexdigest(),'hardware_tested':False,'cases':results}
(scope['ROOT']/'iphone-usb/dist/ui-test-results.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
# Preview uses GDI calls made by the actual ARM paint routine. Windows CE font
# metrics and physical display scaling still need a car check.
from PIL import Image,ImageDraw,ImageFont
u=UI();u.tick=17000;u.refresh();u.event(15)
image=Image.new('RGB',(800,480));draw=ImageDraw.Draw(image)
def color(n):return (n&255,(n>>8)&255,(n>>16)&255)
for op in u.drawing:
 kind,r,c,*extra=op;c=color(c)
 if kind=='rect':draw.rectangle(r,fill=c)
 elif kind=='round':draw.rounded_rectangle(r,radius=12,fill=c,outline=(72,117,171),width=2)
 elif kind=='ellipse':draw.ellipse(r,fill=c)
 else:
  s,size=extra;font=ImageFont.truetype('C:/Windows/Fonts/comic.ttf',size);x,y,right,bottom=r
  for raw in s.replace('\r','').split('\n'):
   current=''
   for word in raw.split(' '):
    candidate=(current+' '+word).strip()
    if current and draw.textlength(candidate,font=font)>right-x:
     if y+size<=bottom:draw.text((x,y),current,font=font,fill=c)
     y+=size+4;current=word
    else:current=candidate
   if y+size<=bottom:draw.text((x,y),current,font=font,fill=c)
   y+=size+4
preview=Image.new('RGB',(800,480),(0,0,0));preview.paste(image,(-16,0))
preview.save(scope['ROOT']/'iphone-usb/dist/ui-preview.png')
