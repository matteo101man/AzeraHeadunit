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
animated_runtime.DLL=ROOT/'usb-sky-menu/AzeraSkyMenu-v6/MatMessage.dll'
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
  self.pcm_attempts=[];self.pcm_ok=True;self.launches=[];self.closed=[];self.helper_exists=True;self.launch_ok=True;self.settings_parent=settings_parent;self.controller_mode=mode;self.requests=[];self.bt_packets=[];self.oem_names={};self.band=0x81;self.authority=1
  super().__init__()
 def hook(self,u,addr,size,data):
  name=self.shims[addr];a=[u.reg_read(r) for r in REGS];ret=1
  if name=='PlaySoundW' and a[0]:
   assert a[1:3]==[0,7];wave=bytes(u.mem_read(a[0],1004));assert wave[:4]==b'RIFF' and wave[8:12]==b'WAVE';self.pcm_attempts.append(wave)
   if self.pcm_ok:return super().hook(u,addr,size,data)
   ret=0
  elif name=='GetFileAttributesW':
   assert self.wide(a[0])==r'\DiskB\AzeraSkyMenu-v6\AzeraWifiCheck.exe';ret=0x80 if self.helper_exists else 0xffffffff
  elif name=='CreateProcessW':
   assert self.wide(a[0])==r'\DiskB\AzeraSkyMenu-v6\AzeraWifiCheck.exe';assert a[1:]==[0,0,0];extra=self.words(u.reg_read(UC_ARM_REG_SP),6);assert extra[:5]==(0,0,0,0,0);self.launches.append(self.wide(a[0]));u.mem_write(extra[5],struct.pack('<4I',810,811,900,901));ret=int(self.launch_ok)
  elif name=='CloseHandle' and a[0] in (810,811):self.closed.append(a[0])
  elif name=='GetWindowTextW' and a[0]==42 and self.settings_parent:
   self.outwide(a[1],self.settings_parent);ret=len(self.settings_parent)
  elif name=='GetModuleHandleW' and self.wide(a[0])=='coredll.dll':
   ret=0 if self.controller_mode=='missing' else 26
  elif name=='GetModuleHandleW' and self.wide(a[0]).startswith('Lib'):
   ret=0 if self.controller_mode=='missing' else {'LibRadio.dll':21,'LibSound.dll':22,'LibXM.dll':23,'LibUSB.dll':24,'LibSystem.dll':25}.get(self.wide(a[0]),0)
  elif name=='FindWindowW':
   assert self.wide(a[0]) in ('UComH','PComh') and a[1]==0;ret=0 if self.controller_mode=='transportfail' else 901
  elif name=='GetProcAddressW' and a[0] in (21,22,23,24,25,26):
   export=self.wide(a[1]);ret=next((p for p,n in self.oem_names.items() if n==export),None)
   if ret is None:ret=0x50e000+len(self.oem_names)*4;self.oem_names[ret]=export;self.shims[ret]=export
  elif name=='SendMessageW':
   assert a[0]==901 and a[1]==0x4a and a[2]==0;identifier,size,pointer=self.words(a[3],3);assert identifier==0 and size==4;self.bt_packets.append(bytes(u.mem_read(pointer,size)).hex());ret=0
  elif name.startswith(('lRadio','lSound','lXM','lUSB','lSystem')):
   if name=='lSystemGetBTModlStatus':ret=1
   elif name=='lRadioGetBand':ret=self.band
   elif name=='lSoundGetSoundAuthority':ret=self.authority
   elif name=='lSoundGetVolumeValue':ret=12
   elif name=='lSoundGetMuteValue':ret=0
   else:
    self.requests.append((name,a[0] if name=='lRadioSetBand' else None));ret=0 if self.controller_mode in ('transportfail','queuedzero') or name=='lUSBRequestModeStart' else 1
  else:return super().hook(u,addr,size,data)
  u.reg_write(UC_ARM_REG_R0,ret);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))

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
 ui=UI(mode)
 for x,y in [(116,72),(116,154),(116,236),(116,318),(116,400),(300,265),(714,265),(300,309),(714,309),(300,353),(714,353),(300,397),(714,397),(300,435)]:ui.touch(x,y)
 if mode in ('missing','transportfail'):assert not ui.requests
 else:
  expected=['lRadioSetBand','lRadioSetBand','lXMRequestModeStart','lUSBRequestModeStart','lSoundSendAudioOnCode','lSoundSendAudioOffCode','lRadioSeekDown','lRadioSeekUp','lRadioTuneDown','lRadioTuneUp','lSoundSendVolumeDnCode','lSoundSendVolumeUpCode','lSoundSendMuteToggleCode']
  assert [n for n,a in ui.requests]==expected,ui.requests
  before=len(ui.requests);ui.authority=2;ui.touch(300,309);assert len(ui.requests)==before
  ui.authority=1;ui.band=0x70;ui.touch(714,353);assert len(ui.requests)==before
 ui.touch(503,265);ui.touch(503,309)
 assert len(ui.pcm_attempts)==(16 if mode in ('missing','transportfail') else 18)
 assert len(set(ui.pcm_attempts))==5
 assert ui.bt_packets==([] if mode in ('missing','transportfail') else ['c9025200','c9025201'])
 assert any('connection status unavailable' in c.get('text','') for c in ui.commands)
 ui.touch(700,435);assert not ui.window() and not ui.timers and len(ui.objects)==4
 cases.append({'name':'ARM UI '+mode,'requests':ui.requests,'btPackets':ui.bt_packets,'passed':True})
for title in ('IDC_SHOT_HMISOUND','IDC_SHOT_CHMICLOCKSETUP'):
 ui=UI(settings_parent=title);ui.touch(116,400);assert not ui.window() and not ui.timers and len(ui.objects)==4
 cases.append({'name':'OEM settings return '+title,'passed':True})
for scenario in ('ready','missing-helper','launch-failed'):
 ui=UI();ui.helper_exists=scenario!='missing-helper';ui.launch_ok=scenario!='launch-failed';ui.touch(700,30)
 assert len(ui.launches)==(0 if scenario=='missing-helper' else 1)
 assert ui.closed==([810,811] if scenario=='ready' else [])
 expected={'ready':'Wi-Fi check opened','missing-helper':'Wi-Fi helper missing','launch-failed':'Wi-Fi helper could not start'}[scenario]
 assert any(expected in c.get('text','') for c in ui.commands),scenario
 ui.touch(700,435);assert not ui.window()
 cases.append({'name':'Wi-Fi helper launch '+scenario,'passed':True})
ui=UI();ui.pcm_ok=False;ui.touch(116,154);assert ui.requests==[('lRadioSetBand',0x81)] and len(ui.pcm_attempts)==1
ui.touch(714,309);assert ui.requests[-1][0]=='lRadioSeekUp' and len(ui.pcm_attempts)==2
assert any('Selection sound unavailable' in data.decode('utf-16',errors='ignore') for name,data in ui.files.items() if name.startswith(r'\DiskB\Azera-menu-runtime-'))
ui.touch(500,120);assert len(ui.pcm_attempts)==2
ui.touch(700,435);assert not ui.window()
cases.append({'name':'Sound failure keeps source/seek working and blank touches silent','passed':True})
report={'physicalDeviceTested':False,'method':'Actual recovered OEM ARM export machine code with queued dispatch fixture; actual v6 ARM UI callbacks with loaded-library fixtures','cases':cases}
(ROOT/'usb-sky-menu/v6-controller-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
