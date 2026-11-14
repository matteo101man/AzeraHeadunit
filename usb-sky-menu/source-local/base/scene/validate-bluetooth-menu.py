"""Actual released ARM Bluetooth menus with controlled CE/OEM file/status fixtures."""
from pathlib import Path
import struct,json,hashlib
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
path=HERE/'validate-bluetooth-routing.py';ns={'__file__':str(path)}
code=path.read_text();exec(compile(code[:code.index('\ncases=[]')],str(path),'exec'),ns)
api=ns['api'];fixture=(ROOT/'My Device/DiskA3/Bluetooth/bt_backup.dat').read_bytes()
assert len(fixture)==760
class MenuUI(ns['RouteUI']):
 def __init__(self,backup=fixture,fault=None,**kw):
  self.backup=backup;self.file_fault=fault;self.saved_reads=[];self.offset=0;self.saved_fn=None;self.saved_result=259;self.worker_starts=0;super().__init__(**kw)
 def hook(self,u,addr,size,data):
  name=self.shims[addr];a=[u.reg_read(r) for r in api['REGS']];ret=None
  if name=='GetProcAddressW' and self.file_fault=='thread-api' and self.wide(a[1]) in ('CreateThread','GetExitCodeThread'):ret=0
  elif name=='CreateThread' and a[2]==self.address('bluetooth_saved_worker'):
   assert a[:2]==[0,0] and a[3]==0 and self.words(u.reg_read(api['UC_ARM_REG_SP']),2)==(0,0)
   self.saved_fn=a[2];self.saved_result=259;self.worker_starts+=1
   ret=0 if self.file_fault=='thread' else self.handle(['saved-thread','',0])
  elif name=='GetExitCodeThread':
   assert self.handles[a[0]][0]=='saved-thread';self.put(a[1],self.saved_result);ret=1
  elif name=='CreateFileW' and self.wide(a[0])==r'\DiskA3\Bluetooth\bt_backup.dat':
   assert a[1:]==[0x80000000,3,0] and self.words(u.reg_read(api['UC_ARM_REG_SP']),3)==(3,0x80,0)
   self.offset=0;ret=0xffffffff if self.backup is None else self.handle(['saved-phones','',0])
  elif name=='ReadFile':
   assert self.handles[a[0]][0]=='saved-phones' and a[2] in (760,1)
   self.saved_reads.append(a[2]);blob=self.backup[self.offset:self.offset+a[2]]
   if self.file_fault=='short' and a[2]==760:blob=blob[:100]
   self.offset+=len(blob);u.mem_write(a[1],blob) if blob else None;self.put(a[3],len(blob));ret=int(self.file_fault!='read')
  elif name=='CloseHandle' and self.handles.get(a[0],[''])[0]=='saved-phones':
   self.handles.pop(a[0]);ret=int(self.file_fault!='close')
  elif name=='WriteFile':
   assert self.handles[a[0]][0]!='saved-phones' # saved file may never be written
  if ret is not None:
   u.reg_write(api['UC_ARM_REG_R0'],ret);u.reg_write(api['UC_ARM_REG_PC'],u.reg_read(api['UC_ARM_REG_LR']));return
  return super().hook(u,addr,size,data)
 def finish_worker(self):
  if self.saved_fn is not None and self.file_fault not in ('thread','thread-api'):
   self.saved_result=self.call(self.saved_fn,0);self.saved_fn=None;self.advance(7)
 def phones(self):self.touch(500,142);self.finish_worker();self.paint()
cases=[]
x=MenuUI();x.select();x.paint()
assert x.word('bt_menu_open') and all(t in x.texts() for t in ('Music','Phones','Details','Use Bluetooth'))
assert x.bt_packets==['c90101'] and 'Bluetooth music connected' not in x.texts()
cases.append(dict(case='Bluetooth opens themed music page and requests original source without fabricated connection',passed=True))
x=MenuUI(blocked='lSystemGetBTModlStatus');x.bt_status=1;x.select();x.advance(7);x.paint()
assert x.bt_packets==['c90101'] and x.word('selected')==3 and x.word('bt_menu_open')
assert x.scene_snapshot()['selected']==3
assert 'Audio source: waiting for Hyundai' in x.texts() and x.authority==1
x.touch(700,285);x.advance(7);assert x.bt_packets==['c90101'] and x.word('selected')==3
x.touch(675,142);x.paint();assert 'Module: music connected; module flag not reported' in x.texts()
x.touch(735,100);x.advance(7);assert x.word('selected')==x.word('controller_active_source') and not x.word('bt_menu_open')
cases.append(dict(case='Bluetooth menu highlight persists through OEM polling while actual radio authority remains unchanged; Back restores native source selection',passed=True))
x=MenuUI();x.select();x.paint()
x.phones();assert x.word('bt_saved_count')==1
assert 'Matteo’s iPhone' in x.texts() and 'Saved phones' in x.texts() and x.saved_reads==[760,1]
assert x.bt_status==2 and x.authority==1 and x.bt_packets==['c90101']
cases.append(dict(case='Real recovered factory backup displays UTF-8 saved phone name read-only, without live connection claim',passed=True))
for backup,fault in ((None,None),(fixture[:-1],None),(fixture+b'x',None),(fixture,'short'),(fixture,'read'),(fixture,'close'),(fixture,'thread'),(fixture,'thread-api')):
 x=MenuUI(backup,fault);x.select();x.phones();assert x.word('bt_saved_count')==0 and 'Matteo’s iPhone' not in x.texts()
cases.append(dict(case='Missing, truncated, appended, failed/short read and close failure suppress saved names',passed=True))
for name in (b'A'*33,b'\xc0\xaf\0',b'\xed\xa0\x80\0',b'\xf4\x90\x80\x80\0',b'\xe2\0',b'\x01name\0'):
 data=bytearray(fixture);data[0x17:0x38]=name.ljust(33,b'\0')
 x=MenuUI(bytes(data));x.select();x.phones();assert x.word('bt_saved_count')==0
data=bytearray(fixture);data[0x2f4]=6
x=MenuUI(bytes(data));x.select();x.phones();assert x.word('bt_saved_count')==0
cases.append(dict(case='Five-slot count bound and 33-byte UTF-8 name boundary reject invalid saved data',passed=True))
data=bytearray(760);data[0x2f4]=5
for i in range(5):data[i*92+0x17:i*92+0x17+7]=f'Phone {i}'.encode()
x=MenuUI(bytes(data));x.select();x.phones();assert x.word('bt_saved_count')==5 and all(f'Phone {i}' in x.texts() for i in range(5))
x.touch(715,185);x.finish_worker();assert x.saved_reads==[760,1,760,1]
cases.append(dict(case='All five saved phones render; Refresh rereads without writing factory data',passed=True))
x=MenuUI();x.select();x.touch(675,142);x.paint()
assert 'Song title / artist and play state: unavailable' in x.texts()
x.bt_status=1;x.authority=32;x.advance(7);x.touch(310,142);x.paint()
assert 'Audio source: Bluetooth' in x.texts()
x.bt_packets.clear();x.touch(310,285);x.touch(500,285);assert x.bt_packets==['c9025200','c9025201']
cases.append(dict(case='Live OEM updates reflected in menu; original previous/next packets only with connected music',passed=True))
x=MenuUI(blocked='ITMUGetIsBTCall');x.bt_status=1;x.select();x.bt_packets.clear();x.touch(310,285);x.touch(500,285);assert not x.bt_packets
x=MenuUI();x.select();x.bt_packets.clear();x.touch(310,285);x.touch(500,285);assert not x.bt_packets
cases.append(dict(case='Disconnected or factory call busy controls do not send transport',passed=True))
x=MenuUI();x.select();x.touch(735,100);assert not x.word('bt_menu_open') and x.word('bt_route_pending') and len(x.bt_packets)==1
x.touch(116,318);x.touch(116,72);assert not x.word('bt_menu_open')
cases.append(dict(case='Menu Back preserves route; FM selection closes menu and remains functional',passed=True))
x=MenuUI();x.select();x.wake();x.clock_ms+=1500;x.paint();assert 'Music' not in x.texts() and 'Stop music' in x.texts()
x.touch(260,180);assert not x.word('reply_listening') and any(n=='lSoundSendMuteToggleCode' for n,_ in x.requests)
cases.append(dict(case='Recognized wake bubble hides menu and its command chips retain priority',passed=True))
x=MenuUI();x.select();x.touch(500,142);assert x.worker_starts==1 and not x.saved_reads
x.clock_ms+=2600;x.advance(7);x.paint();assert any('read is slow' in t for t in x.texts())
x.touch(715,185);assert x.worker_starts==1 # no duplicate work or blocking wait
x.touch(675,142);x.paint();assert x.word('bt_menu_page')==2
x.touch(735,100);assert not x.word('bt_menu_open')
x.touch(116,72);assert any(n=='lRadioSetBand' for n,_ in x.requests)
x.touch(700,435);assert not x.word('app') and x.worker_starts==1
x.finish_worker();assert x.saved_reads==[760,1]
cases.append(dict(case='Slow background filesystem read cannot block tabs, Back, FM or app close; one worker only',passed=True))
report=dict(passed=True,method=__doc__,sha256=hashlib.sha256(api['animated_runtime'].DLL.read_bytes()).hexdigest(),cases=cases,
 fullPairingConnectInterfaceImplemented=False,physicalAudioVerified=False)
(HERE.parent/'safe-bluetooth-menu-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
