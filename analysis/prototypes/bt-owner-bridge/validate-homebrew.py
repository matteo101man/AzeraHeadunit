"""Actual Homebrew ARM touch/worker -> compiled owner -> original playback code."""
from pathlib import Path
import sys,json,struct,hashlib,argparse
parser=argparse.ArgumentParser();parser.add_argument('--local',action='store_true');options=parser.parse_args()
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[2]
sys.path.insert(0,str(HERE))
from validate import Bridge
scene=ROOT/'usb-sky-menu/source-safe-scene';path=scene/'validate-bluetooth-menu.py'
ns={'__file__':str(path)};code=path.read_text();exec(compile(code[:code.index('\ncases=[]')],str(path),'exec'),ns)
api=ns['api']
candidate=scene/'build/plugin-test.dll'
if options.local:
 from elftools.elf.elffile import ELFFile
 local=ROOT/'usb-sky-menu/source-local';candidate=ROOT/'usb-sky-menu/GMarket-v2-candidate/AzeraScene.dll'
 voice=ns['ns']['ns']
 voice['ns']['animated_runtime'].DLL=candidate
 with (local/'scene/build/collector.elf').open('rb') as stream:
  elf=ELFFile(stream);symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
 voice['symbols'].clear();voice['symbols'].update(symbols)
class UI(ns['MenuUI']):
 def select(self):self.touch(116,236 if options.local else 318)
 def __init__(self,available=True,timeout=False):
  self.bridge=Bridge();self.owner_available=available;self.owner_timeout=timeout;self.owner_fn=None;self.owner_result=259;self.owner_packets=[]
  super().__init__()
 def hook(self,u,address,size,data):
  name=self.shims[address];args=[u.reg_read(r) for r in api['REGS']];result=None
  if options.local and name=='GetFileAttributesW' and self.wide(args[0])==r'\DiskB':result=0xffffffff
  elif options.local and name=='GetFileAttributesW' and self.wide(args[0])==r'\DiskA3\GMarket-v2\AzeraVoice.exe':result=0xffffffff
  elif options.local and name=='GetFileAttributesW' and self.wide(args[0])==r'\DiskA3\GMarket-v2\AzeraWifiCheck.exe':result=0x80
  elif options.local and name=='GetFileAttributesW' and self.wide(args[0])==r'\DiskA3\GMarket-v2\AzeraDesktop.exe':result=0xffffffff
  elif name=='CreateThread' and args[2]==self.address('bluetooth_owner_worker'):
   self.owner_fn=args[2];self.owner_result=259;result=self.handle(['owner-worker','',0])
  elif name=='GetExitCodeThread' and self.handles.get(args[0],[''])[0]=='owner-worker':
   self.put(args[1],self.owner_result);result=1
  elif name=='FindWindowW' and self.wide(args[0])=='AzeraBtOwnerBridge1':result=0x444 if self.owner_available else 0
  elif name=='SendMessageTimeout':
   flags,timeout,pointer=self.words(u.reg_read(api['UC_ARM_REG_SP']),3);assert flags==0 and timeout==250
   tag,n,p=self.words(args[3],3);assert (tag,n) in ((0x41425431,24),(0x41425432,64))
   payload=bytes(u.mem_read(p,n));self.owner_packets.append(struct.unpack('<6I',payload[:24]))
   if self.owner_timeout:result=0
   else:
    a=self.bridge.arm;a.u.mem_write(0x710000,payload);a.u.mem_write(0x710100,struct.pack('<III',tag,n,0x710000))
    a.run(self.bridge.proc,0x444,0x4a,0,0x710100);self.put(pointer,a.u.reg_read(api['UC_ARM_REG_R0']));result=1
  if result is not None:
   u.reg_write(api['UC_ARM_REG_R0'],result&0xffffffff);u.reg_write(api['UC_ARM_REG_PC'],u.reg_read(api['UC_ARM_REG_LR']));return
  return super().hook(u,address,size,data)
 def finish_owner(self):
  if self.owner_fn is not None:self.owner_result=self.call(self.owner_fn,0);self.owner_fn=None
  self.call(self.address('bluetooth_owner_poll'))
 def open_connected(self):
  self.bt_status=1;self.authority=32;self.select();self.finish_owner();self.paint()
cases=[]
x=UI();x.open_connected();assert x.word('bt_owner_available')==1
assert 'Play' in x.texts() and 'Pause' in x.texts();assert not x.bridge.commands
x.touch(300,325);assert x.word('bt_owner_thread') and not x.bridge.commands
x.touch(300,325);assert len(x.owner_packets)==1 # Handshake only; worker not run yet.
x.finish_owner();assert x.bridge.peer.keys==[(5,1),(5,0)]
x.clock_ms+=5;x.touch(490,325);x.finish_owner();assert x.bridge.peer.keys[-2:]==[(6,1),(6,0)]
assert 'accepted' in x.wide(x.word('bt_request_status')) and 'unconfirmed' in x.wide(x.word('bt_request_status'))
cases.append('Play/Pause touch schedules one worker and executes genuine factory keys; acceptance is not acknowledgement')
x=UI(available=False);x.open_connected();x.touch(300,325);assert not x.bridge.commands and not x.owner_fn
cases.append('ordinary factory owner without adapter keeps controls unavailable')
x=UI();x.open_connected();x.authority=1;x.touch(300,325);assert not x.bridge.commands and not x.owner_fn
cases.append('radio source cannot trigger private playback')
x=UI();x.open_connected();x.owner_timeout=True;x.touch(300,325);x.finish_owner();assert not x.bridge.commands
assert 'unknown' in x.wide(x.word('bt_request_status')) and not x.owner_fn
cases.append('timeout reports unknown and performs no automatic retry')
x=UI();x.open_connected();x.touch(690,325);x.finish_owner();assert x.bridge.peer.keys==[(7,1),(7,0)]
cases.append('Stop button executes genuine factory stop key')
def phones(count=1,name='Eve’s phone'):
 x=UI();x.open_connected();a=x.bridge.arm;c=x.bridge.ctrl;x.management=[]
 def submit(args):
  x.management.append((args[2],list(struct.unpack('<4I',bytes(a.u.mem_read(a.u.reg_read(api['UC_ARM_REG_SP']),16))))));return 1
 a.hooks[0x88b04]=submit;a.u.mem_map(0x80000000,4096)
 a.hooks[0x80000004]=lambda args:0;a.hooks[0x80000008]=lambda args:0
 a.u.mem_write(c+0xd17,b'\0');a.u.mem_write(c+0xcb4,bytes([count]));a.u.mem_write(c+0x9c0,b'\x34\0\x12')
 raw=name.encode('utf-8');a.u.mem_write(c+0x9d7,raw+b'\0'*(33-len(raw)))
 x.touch(490,142);x.finish_owner();x.paint();return x
x=phones();assert x.word('bt_owner_snapshot_ready') and 'Eve’s phone' in x.texts()
x.touch(700,222);assert not x.management;x.finish_owner();assert x.management==[(0x1b,[0x12,0x34,1,1])]
cases.append('Live UTF-8 phone name and identity drive actual factory saved-connect on worker')
x=phones();x.bridge.arm.u.mem_write(x.bridge.ctrl+0x9c0,b'\x35\0\x12');x.touch(700,222);x.finish_owner();assert not x.management
cases.append('Changed live identity rejects a stale displayed phone without module submission')
x=phones(0);x.touch(300,185);x.finish_owner();assert x.management==[(0x12,[1,0,0,0])] or (x.management[0][0]==0x12 and x.management[0][1][0]==1)
cases.append('Add phone executes factory discoverability request; submission does not assert paired')
x=phones();x.bridge.arm.u.mem_write(x.bridge.ctrl+0x9b8,b'\1');x.touch(700,185);x.finish_owner();x.touch(490,185);x.finish_owner();assert x.management[0][0]==0x12 and x.management[0][1][0]==0
cases.append('Cancel pairing executes factory discoverability disable when active')
x=phones(name='x'*33);assert not x.word('bt_owner_snapshot_ready');x.touch(700,222);assert not x.management
cases.append('Unterminated live name rejects entire snapshot and cannot be used for connection')
x=phones();x.bridge.arm.u.mem_write(x.bridge.ctrl+0x19c,b'0042\0');x.bridge.arm.u.mem_write(x.bridge.ctrl+0x9b8,b'\1');x.touch(700,185);x.finish_owner();x.paint();assert 'Pairing PIN: 0042' in x.texts()
cases.append('Validated factory PIN displays four digits including leading zeroes during pairing')
x=phones();x.bridge.arm.u.mem_write(x.bridge.ctrl+0x19c,b'bad!!');x.touch(700,185);x.finish_owner();assert not x.word('bt_owner_has_pin') and x.word('bt_owner_snapshot_ready')
cases.append('Malformed PIN remains unavailable without invalidating valid live phone rows')
x=phones(0);x.touch(300,185);x.finish_owner();a=x.bridge.arm;c=x.bridge.ctrl
a.hooks[0x60f44]=lambda args:0
assert bytes(a.u.mem_read(c+0x9ba,1))==b'\1' and bytes(a.u.mem_read(c+0x9b8,1))==b'\0'
a.run(0x74084,0,0x12)
assert bytes(a.u.mem_read(c+0x9ba,1))==b'\0' and bytes(a.u.mem_read(c+0x9b8,1))==b'\1'
x.touch(700,185);x.finish_owner();assert x.word('bt_owner_pairing')
x.touch(490,185);x.finish_owner();a.run(0x74084,0,0x12)
assert bytes(a.u.mem_read(c+0x9b8,1))==b'\0'
cases.append('Synthetic parsed module OK events execute original callback for discoverability enable/cancel acknowledgement')
if options.local:
 x=UI();x.open_connected();x.touch(735,100);x.paint()
 assert all(t in x.texts() for t in ('AM','FM','Bluetooth'))
 assert not any(t in x.texts() for t in ('SAT','Fuel: no data','Music sync unavailable','Wi-Fi check'))
 x.touch(116,236);x.paint();assert x.word('bt_menu_open')
 cases.append('Three main sources remain; Bluetooth moves into former SAT row; retired labels and Wi-Fi control absent')
 x=UI();x.open_connected();before=x.word('rendered_poses');x.put(x.address('frame'),99);x.paint()
 assert x.word('rendered_poses')==before and not any(t in x.texts() for t in ('AM','FM','SAT','Return to Hyundai'))
 assert 'Music' in x.texts() and 'Calls' in x.texts()
 x.requests.clear();x.touch(116,72);x.touch(710,430);x.touch(710,32);x.touch(510,240)
 assert x.word('bt_menu_open') and not x.word('reply_active') and not x.requests
 x.call(x.address('appproc'),x.word('app'),0x100,40,0);assert x.word('bt_menu_open') and not x.requests
 cases.append('Bluetooth modal hides main controls/title/K.K. and consumes background touches and source shortcut keys')
 x.touch(735,100);x.paint();assert not x.word('bt_menu_open') and 'AM' in x.texts() and 'Return to Hyundai' in x.texts()
 cases.append('Modal Back restores main screen controls and rendering')
 x=UI(available=False);x.open_connected();x.touch(490,142);x.finish_worker();x.paint()
 assert 'Add phone' in x.texts() and 'Cancel pairing' in x.texts()
 assert not any('still require Hyundai' in t for t in x.texts())
 assert any('service unavailable' in t for t in x.texts()) and not x.bridge.commands
 cases.append('Offline service preserves pairing-control layout with honest unavailable status and no legacy Hyundai-only claim')
report={'passed':True,'cases':cases,'scene_candidate':str(scene/'build/plugin-test.dll'),
        'fixtures':['worker scheduling and CE timeout/marshalling','synthetic connected owner and public source state','terminal module boundary','synthetic parsed OK dispatch; OS mutex/timer boundaries'],
        'native_homebrew_ui_to_owner_verified':False,'physical_audio_verified':False}
report['scene_candidate']=str(candidate);report['scene_sha256']=hashlib.sha256(candidate.read_bytes()).hexdigest()
output=candidate.parent/'bluetooth-owner-validation.json' if options.local else HERE/'homebrew-validation.json'
output.write_text(json.dumps(report,indent=2)+'\n');print(str(len(cases))+' Homebrew ARM integration cases passed: '+str(candidate))
