"""Actual released scene observes B003 then merges stale getter poll and lights icons."""
from pathlib import Path
import json,hashlib,struct
ROOT=Path(__file__).resolve().parents[2];HERE=ROOT/'usb-sky-menu/source-safe-scene'
p=HERE/'validate-voice-ui.py';ns={'__file__':str(p)};code=p.read_text(encoding='utf-8');exec(compile(code[:code.index('\ncases=[]')],str(p),'exec'),ns);api=ns['ns']
class StatusUI(ns['VoiceUI']):
 def __init__(self):self.ring_reads=[];super().__init__()
 def hook(self,u,address,size,data):
  if self.shims[address]=='lCommGetProtocol':
   slot=u.reg_read(api['UC_ARM_REG_R0']);self.ring_reads.append(slot);assert slot==5
   u.reg_write(api['UC_ARM_REG_R0'],0x71a000);u.reg_write(api['UC_ARM_REG_PC'],u.reg_read(api['UC_ARM_REG_LR']));return
  return super().hook(u,address,size,data)
 def packet(self,dev,op,data,length=None,event=None):
  raw=bytes([dev,len(data)+1 if length is None else length,op])+bytes(data);self.u.mem_write(0x71a000,raw+bytes(259-len(raw)))
  message=struct.pack('<6I',42,0xb003,0,(0x500|dev) if event is None else event,self.clock_ms,0);self.u.mem_write(0x71a200,message)
  before=bytes(self.u.mem_read(0x71a000,259));requests=len(self.requests)
  self.call(self.address('MatM_WndProc'),0x71a200)
  assert bytes(self.u.mem_read(0x71a000,259))==before and bytes(self.u.mem_read(0x71a200,24))==message
  assert len(self.requests)==requests # observer submits no source/status requests
 def signed(self,name):v=self.word(name);return v if v<0x80000000 else v-0x100000000
 def lights(self):return self.words(self.address('control_lit_until'),4)
cases=[];x=StatusUI();assert x.signed('controller_frequency')==9950
x.packet(0x81,0x59,[0x81,56,0,2]+[0]*11);x.advance(7)
assert x.frequency==9950 and x.signed('controller_frequency')==9875 and x.word('controller_band')==0x81
assert x.lights()[0]>x.clock_ms and x.wide(x.address('glyph_title'))=='FM 98.75 MHz'
cases.append(dict(case='Queued native59 while app open overrides stale original frequency and lights downward station icon',passed=True))
x.packet(0xd0,0xb1,[13]);x.advance(7)
assert x.volume==12 and x.word('controller_volume')==13 and x.lights()[3]>x.clock_ms
cases.append(dict(case='Queued physical knobB1 overrides stale volume getter and lights up icon',passed=True))
x.packet(0xd0,0xb1,[11]);x.advance(7);assert x.word('controller_volume')==11 and x.lights()[2]>x.clock_ms
cases.append(dict(case='Physical volume decrease lights matching down icon',passed=True))
x.packet(0x81,0x59,[0x81,56,0x40,2]+[0]*11);x.advance(7)
assert x.word('controller_seek_active')==1 and all(t>x.clock_ms for t in x.lights()[:2])
cases.append(dict(case='Actual seeking operation lights both icons without guessed direction',passed=True))
x.packet(0x81,0x59,[0x81,56,0,2]+[0]*11);x.advance(7);assert x.word('controller_seek_active')==0
cases.append(dict(case='Received seek completion clears native busy shadow',passed=True))
x.packet(0xd0,0xb2,[2]);x.advance(7);assert x.signed('controller_mute')==-2
x.packet(0xd0,0x59,[21,1]+[0]*10);x.advance(7);assert x.word('controller_volume')==21 and x.signed('controller_mute')==-1
cases.append(dict(case='Mute enums and complete nativeSound59 merge per field',passed=True))
x=StatusUI();x.packet(0x81,0x59,[0x81,56,0,2]+[0]*11,length=15);x.advance(7);assert x.word('controller_frequency')==9950
x.packet(0x81,0x59,[0x81,56,0,2]+[0]*11,event=0x5081);assert len(x.ring_reads)==1
cases.append(dict(case='Truncated radio59 and out-of-bounds ring index leave getter fallback',passed=True))
x=StatusUI();x.authority=6;x.packet(0x81,0x59,[0x81,56,0,2]+[0]*11);x.advance(7);assert x.word('controller_active_source')==2 and x.signed('controller_frequency')==-1
cases.append(dict(case='Background radio status cannot fabricate selected source on satellite',passed=True))
logs='\n'.join(bytes(v).decode('utf-16-le',errors='ignore') for k,v in x.files.items() if 'Azera-menu-runtime-' in k);assert 'Status observer: read-only OEM B003' in logs
cases.append(dict(case='Numeric read-only receive provenance reaches Unicode runtime log',passed=True))
dll=api['animated_runtime'].DLL
report=dict(method=__doc__,sceneSha256=hashlib.sha256(dll.read_bytes()).hexdigest(),physicalDeviceTested=False,cases=cases)
(ROOT/'usb-sky-menu/safe-status-observer-scene-validation.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(report,indent=2))
