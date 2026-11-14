"""Execute real OEM ARM wrappers and v6 UI callbacks; record packet contracts.
The transport is a controlled fixture. Physical tuner/amplifier is not emulated.
"""
from pathlib import Path
import sys,json,struct
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
sys.path.insert(0,str(ROOT/'desktop-emulator/source'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
import animated_runtime
from animated_runtime import AnimatedRuntime
animated_runtime.DLL=ROOT/'usb-sky-menu/AzeraSkyMenu-v10/MatMessage.dll'
REGS=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)

class OEM:
 def __init__(self,name,object_address,fields):
  self.path=next((ROOT/'My Device').rglob(name));self.pe=pefile.PE(str(self.path));self.base=self.pe.OPTIONAL_HEADER.ImageBase
  self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);data=self.pe.get_memory_mapped_image();self.u.mem_map(self.base,(len(data)+4095)&~4095);self.u.mem_write(self.base,data)
  self.u.mem_map(0x500000,0x10000);self.u.mem_map(0x700000,0x20000);self.shims={};address=0x500000
  for d in self.pe.DIRECTORY_ENTRY_IMPORT:
   for imp in d.imports:
    self.shims[address]=(d.dll.decode(),imp.name.decode() if imp.name else str(imp.ordinal));self.put(imp.address,address);address+=4
  for offset,value,size in fields:
   self.u.mem_write(object_address+offset,int(value).to_bytes(size,'little'))
  self.exports={s.name.decode():self.base+s.address for s in self.pe.DIRECTORY_ENTRY_EXPORT.symbols if s.name}
  self.packets=[];self.transport=1;self.u.hook_add(UC_HOOK_CODE,self.hook,begin=0x500000,end=0x50ffff)
 def put(self,p,v):self.u.mem_write(p,struct.pack('<I',v))
 def hook(self,u,addr,size,user):
  if addr==0x50fff0:u.emu_stop();return
  dll,name=self.shims[addr];a=[u.reg_read(r) for r in REGS]
  assert name=='lCommSendData',(dll,name)
  self.packets.append({'device':a[0],'opcode':a[1],'payload':bytes(u.mem_read(a[3],a[2])).hex() if a[2] else ''})
  u.reg_write(UC_ARM_REG_R0,self.transport);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
 def call(self,name,*args):
  self.u.reg_write(UC_ARM_REG_SP,0x71fff0);self.u.reg_write(UC_ARM_REG_LR,0x50fff0)
  for r,v in zip(REGS,args):self.u.reg_write(r,v)
  self.u.emu_start(self.exports[name],0,count=10000);return self.u.reg_read(UC_ARM_REG_R0)

class UI(AnimatedRuntime):
 def __init__(self,mode='ready',settings_parent=None):
  self.pcm_attempts=[];self.pcm_ok=True;self.launches=[];self.closed=[];self.helper_exists=True;self.launch_ok=True;self.settings_parent=settings_parent;self.controller_mode=mode;self.requests=[];self.bt_packets=[];self.oem_names={};self.band=0x81;self.authority=1;self.frequency=9950;self.seek_state=0;self.volume=12;self.basic=1;self.mute=-1;self.bt_status=2
  super().__init__()
 def scene_snapshot(self):
  snapshot=super().scene_snapshot()
  glow=next((c for c in self.commands if c.get('fill')=='#b3fbfa' and c.get('rect',[0])[0]==27),None)
  snapshot['selected']=round((glow['rect'][1]+8-40)/82) if glow else -1
  return snapshot
 def hook(self,u,addr,size,data):
  name=self.shims[addr];a=[u.reg_read(r) for r in REGS];ret=1
  if name=='waveOutGetNumDevs':ret=2
  elif name=='waveInGetNumDevs':ret=1
  elif name in ('waveOutGetDevCaps','waveInGetDevCaps'):
   assert a[2]==(84 if name=='waveOutGetDevCaps' else 80)
   assert 0<=a[0]<(2 if name=='waveOutGetDevCaps' else 1)
   caps=bytearray(a[2]);caps[8:28]='OEM device'.encode('utf-16-le');struct.pack_into('<IH',caps,72,0x0fff,1);u.mem_write(a[1],bytes(caps));ret=0
  elif name=='GetParent' and self.controller_mode=='root-parent':ret=55 if a[0]==42 else 0
  elif name=='GetClientRect' and a[0]==55:u.mem_write(a[1],struct.pack('<4i',0,0,800,480));ret=1
  elif name=='PlaySoundW' and a[0]:
   assert a[1:3]==[0,7];wave=bytes(u.mem_read(a[0],1004));assert wave[:4]==b'RIFF' and wave[8:12]==b'WAVE';self.pcm_attempts.append(wave)
   if self.pcm_ok:return super().hook(u,addr,size,data)
   ret=0
  elif name=='GetFileAttributesW':
   path=self.wide(a[0])
   if path.startswith(r'\DiskB\Azera-menu-runtime-'):ret=0x80 if path in self.files else 0xffffffff
   elif path==r'\DiskA3\CeAccess\AzeraDesktop.exe':ret=0xffffffff
   else:assert path==r'\DiskB\AzeraSkyMenu-v10\AzeraWifiCheck.exe';ret=0x80 if self.helper_exists else 0xffffffff
  elif name=='CreateProcessW':
   assert self.wide(a[0])==r'\DiskB\AzeraSkyMenu-v10\AzeraWifiCheck.exe';assert a[1:]==[0,0,0];extra=self.words(u.reg_read(UC_ARM_REG_SP),6);assert extra[:5]==(0,0,0,0,0);self.launches.append(self.wide(a[0]));u.mem_write(extra[5],struct.pack('<4I',810,811,900,901));ret=int(self.launch_ok)
  elif name=='CloseHandle' and a[0] in (810,811):self.closed.append(a[0])
  elif name=='GetWindowTextW' and a[0]==42 and self.settings_parent:
   self.outwide(a[1],self.settings_parent);ret=len(self.settings_parent)
  elif name=='GetModuleHandleW' and self.wide(a[0])=='coredll.dll':
   ret=0 if self.controller_mode=='missing' else 26
  elif name=='GetModuleHandleW' and self.wide(a[0]).startswith('Lib'):
   ret=0 if self.controller_mode=='missing' else {'LibRadio.dll':21,'LibSound.dll':22,'LibXM.dll':23,'LibUSB.dll':24,'LibSystem.dll':25,'LibTMU.dll':27,'LibComm.dll':28}.get(self.wide(a[0]),0)
  elif name=='FindWindowW':
   assert self.wide(a[0]) in ('UComH','PComh') and a[1]==0;ret=0 if self.controller_mode=='transportfail' else 901
  elif name=='GetProcAddressW' and a[0] in (21,22,23,24,25,26,27,28):
   export=self.wide(a[1]);ret=next((p for p,n in self.oem_names.items() if n==export),None)
   if ret is None:ret=0x50e000+len(self.oem_names)*4;self.oem_names[ret]=export;self.shims[ret]=export
  elif name=='SendMessageW':
   assert a[0]==901 and a[1]==0x4a and a[2]==0;identifier,size,pointer=self.words(a[3],3);assert identifier==0 and size==4;self.bt_packets.append(bytes(u.mem_read(pointer,size)).hex());ret=0
  elif name in ('waveOutOpen','waveInOpen'):
   flags=self.words(u.reg_read(UC_ARM_REG_SP)+4,1)[0];assert flags in (0,1)
   assert flags==1 or name=='waveInOpen'
   ret=0 if flags==1 else 4 # microphone already owned by OEM in this UI fixture
  elif name=='ITMUGetIsBTCall':ret=getattr(self,'call_active',0)
  elif name.startswith(('lRadio','lSound','lXM','lUSB','lSystem','lTMU')):
   if name=='lTMUBTStatus':ret=self.bt_status
   elif name=='lSystemGetBTModlStatus':ret=1
   elif name=='lRadioGetRadioStatusData':u.mem_write(0x71c000,struct.pack('<II',self.frequency,self.band|(self.seek_state<<8))+b'\0'*120);ret=0x71c000
   elif name=='lSoundGetBasicStatusReceived':ret=self.basic
   elif name=='lSoundGetVUIStatus':ret=getattr(self,'voice_active',0)
   elif name=='lSystemGetRearViewState':ret=getattr(self,'rear_state',0)
   elif name=='lTMUGetReceiveBasicStatus':ret=1
   elif name=='lRadioGetBand':ret=self.band
   elif name=='lSoundGetSoundAuthority':ret=self.authority
   elif name=='lSoundGetVolumeValue':ret=self.volume
   elif name=='lSoundGetMuteValue':ret=self.mute&0xffffffff
   else:
    self.requests.append((name,a[0] if name=='lRadioSetBand' else None));ret=0 if self.controller_mode in ('transportfail','queuedzero') or name=='lUSBRequestModeStart' else 1
  else:return super().hook(u,addr,size,data)
  u.reg_write(UC_ARM_REG_R0,ret);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))

class MicUI(UI):
 def __init__(self):
  self.mic_headers=[];self.mic_closed=False
  super().__init__()
 def hook(self,u,addr,size,data):
  name=self.shims[addr];a=[u.reg_read(r) for r in REGS]
  if not name.startswith('waveIn') or name in ('waveInGetNumDevs','waveInGetDevCaps'):return super().hook(u,addr,size,data)
  if name=='waveInOpen':
   flags=self.words(u.reg_read(UC_ARM_REG_SP)+4,1)[0]
   if flags==0:self.put(a[0],0xbeef)
  else:
   assert a[0]==0xbeef
   if name=='waveInPrepareHeader':
    self.mic_headers.append(a[1]);self.put(a[1]+16,self.words(a[1]+16,1)[0]|2)
   elif name=='waveInAddBuffer':self.put(a[1]+16,self.words(a[1]+16,1)[0]&~1)
   elif name=='waveInUnprepareHeader':self.put(a[1]+16,0)
   elif name=='waveInClose':self.mic_closed=True
   else:assert name in ('waveInStart','waveInStop','waveInReset')
  u.reg_write(UC_ARM_REG_R0,0);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))

cases=[]
radio=OEM('LibRadio.dll',0x10708c,[(0x18,0x81,1)])
sound=OEM('LibSound.dll',0x104060,[])
specs=[(radio,'lRadioSetBand',[0x71],0x71,1,''),(radio,'lRadioSetBand',[0x81],0x81,1,''),
 (radio,'lRadioSeekDown',[],0x81,0x28,''),(radio,'lRadioSeekUp',[],0x81,0x27,''),
 (radio,'lRadioTuneDown',[],0x81,0x25,'00'),(radio,'lRadioTuneUp',[],0x81,0x24,'00'),
 (sound,'lSoundSendAudioOnCode',[],0xd0,0xa2,'01'),(sound,'lSoundSendAudioOffCode',[],0xd0,0xa2,'00'),
 (sound,'lSoundSendMuteToggleCode',[],0xd0,0xa2,'ff'),(sound,'lSoundSendVolumeDnCode',[],0xd0,0xa1,'0003'),(sound,'lSoundSendVolumeUpCode',[],0xd0,0xa1,'0002')]
for fixture,name,args,device,opcode,payload in specs:
 for transport in (0,1):
  fixture.transport=transport;assert fixture.call(name,*args)==transport,name
  packet=fixture.packets[-1];assert packet==dict(device=device,opcode=opcode,payload=payload),(name,packet)
  cases.append({'name':name,'queuedCallRegisterFixture':transport,'packet':packet,'passed':True})
for mode in ('ready','missing','transportfail','queuedzero'):
 ui=UI(mode);initial=list(ui.requests);assert initial==([] if mode in ('missing','transportfail') else [('lSoundSendAudioOnCode',None),('lSoundRequestBasicStatus',None)])
 assert any('PCM device counts: output=2 input=1' in data.decode('utf-16',errors='ignore') and 'PCM output device=1 capsResult=0' in data.decode('utf-16',errors='ignore') for data in ui.files.values())
 ui.requests=[]
 for x,y in [(116,72),(116,154),(116,236),(116,318),(116,400),(300,318),(714,318),(300,398),(714,398)]:ui.touch(x,y)
 if mode in ('missing','transportfail'):assert not ui.requests
 else:
  expected=['lRadioSetBand','lRadioSetBand','lXMRequestModeStart','lRadioSeekDown','lRadioSeekUp','lSoundSendVolumeDnCode','lSoundSendVolumeUpCode']
  assert [n for n,a in ui.requests]==expected,ui.requests
 assert not ui.pcm_attempts # plugin does not use the inaudible default mapper
 assert ui.bt_packets==[]
 assert any(c.get('kind')=='Rectangle' and c.get('rect')==[0,0,800,8] for c in ui.commands)
 # Old Play/Tune/Mute targets are inert, but still get a visual tap ring.
 before=len(ui.requests);pcm=len(ui.pcm_attempts)
 for x,y in [(300,265),(714,265),(300,353),(714,353),(300,435)]:ui.touch(x,y)
 assert len(ui.requests)==before and len(ui.pcm_attempts)==pcm
 assert not any(c.get('text') in ('Play','Audio off','Mute','Tune -','Tune +','BT Previous','BT Next') for c in ui.commands)
 ui.touch(700,435);assert not ui.window() and not ui.timers and len(ui.objects)==4
 cases.append({'name':'Simplified ARM UI '+mode,'passed':True})
for title in ('IDC_SHOT_HMISOUND','IDC_SHOT_CHMICLOCKSETUP'):
 ui=UI(settings_parent=title);before=list(ui.requests);sounds=len(ui.pcm_attempts);ui.touch(116,400)
 assert ui.window() and ui.requests==before and len(ui.pcm_attempts)==sounds
 assert not any(c.get('text') in ('MEDIA','OEM settings') for c in ui.commands)
 ui.touch(700,435);assert not ui.window() and not ui.timers and len(ui.objects)==4
 cases.append({'name':'Removed OEM settings target inert '+title,'passed':True})
for scenario in ('ready','missing-helper','launch-failed'):
 ui=UI();ui.helper_exists=scenario!='missing-helper';ui.launch_ok=scenario!='launch-failed';ui.touch(700,30)
 assert len(ui.launches)==(0 if scenario=='missing-helper' else 1)
 assert ui.closed==([810,811] if scenario=='ready' else [])
 expected={'ready':'Wi-Fi check opened','missing-helper':'Wi-Fi helper missing','launch-failed':'Wi-Fi helper could not start'}[scenario]
 assert any(expected in c.get('text','') for c in ui.commands),scenario
 ui.touch(700,435);assert not ui.window()
 cases.append({'name':'Wi-Fi helper launch '+scenario,'passed':True})
ui=UI('root-parent');assert ui.window()['parent']==55;ui.touch(700,435);assert len(ui.objects)==4
cases.append({'name':'Overlay stays inside the Media owner window across source shots','passed':True})
# A real status fixture change affects paint and click routing without source taps.
ui=UI();ui.requests=[];ui.bt_status=1;ui.advance(7)
assert any(c.get('text')=='Bluetooth music connected' for c in ui.commands)
ui.touch(300,318);ui.touch(714,318);assert ui.bt_packets==['c9025200','c9025201'] and not ui.requests
ui.bt_status=2;ui.touch(714,318);assert ui.requests==[('lRadioSeekUp',None)]
assert not any(c.get('text') in ('Seek','Track') for c in ui.commands)
ui.band=0x71;ui.frequency=1010;ui.volume=24;ui.advance(7)
assert any(c.get('text')=='1010 kHz' for c in ui.commands)
assert any(c.get('text')=='Volume 24' for c in ui.commands)
assert ui.scene_snapshot()['selected']==0
ui.authority=6;ui.advance(7);assert ui.scene_snapshot()['selected']==2
ui.authority=0x13;ui.advance(7);assert ui.scene_snapshot()['selected']==-1
ui.authority=0x20;ui.bt_status=1;ui.advance(7);assert ui.scene_snapshot()['selected']==3
ui.bt_status=2;ui.advance(7);assert ui.scene_snapshot()['selected']==-1
before=list(ui.requests);ui.advance(8);assert ui.requests==before # no repeated automatic audio-on
ui.touch(700,435);assert len(ui.objects)==4
cases.append({'name':'Live OEM cache changes update radio/source/volume and Bluetooth swaps controls','passed':True})
ui=UI();ui.requests=[];ui.pcm_ok=False;ui.touch(116,154);assert ui.requests==[('lRadioSetBand',0x81)]
ui.touch(714,318);assert ui.requests[-1][0]=='lRadioSeekUp'
assert any('Earcon suppressed:' in data.decode('utf-16',errors='ignore') for name,data in ui.files.items() if name.startswith(r'\DiskB\Azera-menu-runtime-'))
ui.touch(700,435);assert len(ui.objects)==4
cases.append({'name':'Sound failure does not block source/seek','passed':True})
ui=UI();ui.advance(7);ui.seek_state=4;ui.advance(7)
assert all(any(c.get('fill')=='#b3fbfa' and c.get('rect',[0])[0]==x and c.get('rect',[0,0])[1]==282 for c in ui.commands) for x in (213,627))
ui.seek_state=0;ui.advance(8);ui.advance(8);ui.frequency+=10;ui.advance(7);assert any(c.get('fill')=='#b3fbfa' and c.get('rect',[0])[0]==627 and c.get('rect',[0,0])[1]==282 for c in ui.commands)
ui.volume-=1;ui.advance(7);assert any(c.get('fill')=='#b3fbfa' and c.get('rect',[0])[0]==213 and c.get('rect',[0,0])[1]==368 for c in ui.commands)
for _ in range(3):ui.advance(8)
assert not any(c.get('fill')=='#b3fbfa' and c.get('rect',[0])[0] in (213,627) for c in ui.commands)
ui.touch(700,435);assert len(ui.objects)==4
cases.append({'name':'Physical station/volume updates glow matching icons and expire','passed':True})
# Same guitar pose at t=40/1280/2560 isolates head and transient ring changes.
from elftools.elf.elffile import ELFFile
with (ROOT/'usb-sky-menu/source-v10/build/plugin-symbols.elf').open('rb') as f:
 symbols={x.name:x['st_value']+0x1f0000 for x in ELFFile(f).get_section_by_name('.symtab').iter_symbols()}
def state(ui,name):return struct.unpack('<i',bytes(ui.u.mem_read(symbols[name],4)))[0]
ui=UI();ui.advance(1);baseline=[c for c in ui.commands if c.get('kind')=='Polygon' and len(c.get('points',[]))==3]
ui.touch(116,154);immediate=ui.scene_snapshot();ui.advance(1)
look=[c for c in ui.commands if c.get('kind')=='Polygon' and len(c.get('points',[]))==3]
assert look!=baseline
assert -142<state(ui,'gaze_x')<0 and -100<state(ui,'gaze_y')<0
first=state(ui,'gaze_x');ui.advance(1);assert state(ui,'gaze_x')<first
rings=[c for c in ui.commands if c.get('kind')=='Polygon' and len(c.get('points',[]))==4 and 40<min(p[0] for p in c['points'])<170 and 80<min(p[1] for p in c['points'])<180]
assert len(rings)>=24
for _ in range(3):ui.advance(8)
assert state(ui,'gaze_x')<0 # still looking after the old 520ms return time
for _ in range(10):ui.advance(8)
assert not any(c.get('kind')=='Polygon' and len(c.get('points',[]))==4 and 40<min(p[0] for p in c['points'])<170 and 80<min(p[1] for p in c['points'])<180 for c in ui.commands)
assert state(ui,'gaze_x')==0 and state(ui,'gaze_y')==0 and state(ui,'tap_active')==0
ui.touch(500,120);assert state(ui,'tap_active')==1 and state(ui,'gaze_x')==0
ui.touch(700,435);assert not ui.window() and len(ui.objects)==4
cases.append({'name':'Native head interpolation, transient ring, and cleanup','passed':True})
ui=UI();ui.advance(1)
assert any(c.get('text')=='99.50 MHz' for c in ui.commands)
assert all(any(c.get('text')==letter for c in ui.commands) for letter in 'RADIO')
ui.touch(512,290);ui.advance(4)
assert any(c.get('text')=='Y' for c in ui.commands)
assert not any(c.get('text')=='99.50 MHz' or c.get('text','') in ('R','A','D','I','O') for c in ui.commands)
assert not any(c.get('rect',[0,0])[:2]==[218,204] for c in ui.commands)
ui.advance(8);assert any(c.get('text')=='Yes?' for c in ui.commands)
for _ in range(12):ui.advance(8)
assert not any(c.get('text') in ('Y','Ye','Yes','Yes?') for c in ui.commands)
assert any(c.get('text')=='99.50 MHz' for c in ui.commands)
assert all(any(c.get('text')==letter for c in ui.commands) for letter in 'RADIO')
ui.touch(700,435);assert len(ui.objects)==4
cases.append({'name':'KK reply bubble typewriter and expiry; manual preview only','passed':True})
ui=MicUI();ui.advance(1);assert len(ui.mic_headers)==4
baseline=[c for c in ui.commands if c.get('kind')=='Polygon' and len(c.get('points',[]))==3]
header=ui.mic_headers[0];buffer,size=ui.words(header,2)
ui.u.mem_write(buffer,struct.pack('<512h',*([2000,-2000]*256)));ui.put(header+8,1024);ui.put(header+16,3)
ui.advance(1)
assert state(ui,'beat_bob')==8
moving=[c for c in ui.commands if c.get('kind')=='Polygon' and len(c.get('points',[]))==3]
assert moving!=baseline and any(c.get('text')=='Mic rhythm' for c in ui.commands)
ui.advance(8);assert state(ui,'beat_bob')==0
ui.touch(700,435);assert ui.mic_closed and len(ui.objects)==4
cases.append({'name':'Captured PCM onset moves KK; silence decay and owned microphone cleanup','passed':True})
ui=UI();ui.advance(1)
fuel=next(c for c in ui.commands if c.get('text')=='Fuel: no data')
assert fuel['rect'][0]==30 and fuel['rect'][1]==416
before=list(ui.requests);before_bt=list(ui.bt_packets)
ui.touch(100,428);assert ui.requests==before and ui.bt_packets==before_bt
logs=''.join(data.decode('utf-16',errors='ignore') for name,data in ui.files.items() if name.startswith(r'\DiskB\Azera-menu-runtime-'))
assert logs.count('Fuel diagnostics: source=none')==2 and 'PID 2F support=untested request=not_sent' in logs
assert 'Voice detection: unavailable;' in logs and 'no wake listener active.' in logs
ui.touch(512,290)
logs=''.join(data.decode('utf-16',errors='ignore') for name,data in ui.files.items() if name.startswith(r'\DiskB\Azera-menu-runtime-'))
assert 'KK reply: manual preview; not a recognized wake event.' in logs
ui.touch(700,435);assert len(ui.objects)==4
cases.append({'name':'Fuel unknown label below microphone; tap logs unlinked source without car commands; voice and bubble evidence explicit','passed':True})
report={'physicalDeviceTested':False,'method':'Actual recovered OEM ARM exports and v10 ARM UI callbacks / live cache fixtures','cases':cases}
(ROOT/'usb-sky-menu/v10-controller-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
