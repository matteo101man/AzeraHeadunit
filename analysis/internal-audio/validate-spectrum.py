"""Actual original codec ARM output -> read-only scene observer -> ARM FFT/poses.

CE wave driver and decoder PCM data are explicit boundary fixtures. This does
not establish Bluetooth PCM, physical playback or headunit timing.
"""
from pathlib import Path
import hashlib,json,math,struct,sys,wave
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
sys.path.insert(0,str(ROOT/'analysis/prototypes/bt-route-proof'))
from execute_request_route import Original
from elftools.elf.elffile import ELFFile
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE,UC_HOOK_MEM_WRITE
from unicorn.arm_const import *

def original_codec():
 a=Original('LibMMCodec.dll');a.buffer_index=0;a.wave_format=None;a.submissions=[]
 index=json.loads((HERE/'corpus/LibMMCodec.dll/index.json').read_text())
 entries={r['name']:int(r['address'],16) for r in index}
 def zero(args):a.u.mem_write(args[0],bytes([args[1]&255])*args[2]);return args[0]
 def allocate(args):p=0x720000+a.buffer_index*0x4800;a.buffer_index+=1;assert args[0]==0x4800;return p
 def open_wave(args):
  a.wave_format=struct.unpack('<HHIIHHH',bytes(a.u.mem_read(args[2],18)))
  extra=struct.unpack('<2I',bytes(a.u.mem_read(a.u.reg_read(UC_ARM_REG_SP),8)))
  assert args[1]==0 and extra==(0x6259f8,0x30000)
  a.word(args[0],0x3456);return 0
 def fill(args):
  pointer=struct.unpack('<I',bytes(a.u.mem_read(0x625a80+args[0]*4,4)))[0]
  pcm=[round(11000*math.sin(2*math.pi*110*i/44100)) for i in range(0x4800//4)]
  a.u.mem_write(pointer,struct.pack('<'+'h'*len(pcm)*2,*[v for n in pcm for v in (n,-n)]))
  return 0x4800
 def prepare(args):a.word(args[1]+16,2);return 0
 def write(args):
  h=struct.unpack('<8I',bytes(a.u.mem_read(args[1],32)))
  a.word(args[1]+16,h[4]|16)
  a.submissions.append({'handle':args[0],'header':args[1],'pointer':h[0],'bytes':h[1]})
  return 0
 a.hooks[entries['memset']]=zero;a.hooks[entries['malloc']]=allocate
 a.hooks[entries['waveOutOpen']]=open_wave;a.hooks[entries['waveOutPrepareHeader']]=prepare
 a.hooks[entries['waveOutWrite']]=write;a.hooks[entries['waveOutSetVolume']]=lambda args:0
 a.hooks[entries['NKDbgPrintfW']]=lambda args:0
 a.hooks[entries['GetTickCount']]=lambda args:1000
 a.hooks[0x119198]=lambda args:0;a.hooks[0x115210]=lambda args:0;a.hooks[0x115fa8]=fill
 a.word(0x240ca0,0x43);a.word(0x240ca4,44100);a.word(0x240ca8,2)
 a.done=False;a.run(0x1163e8,0)
 assert a.wave_format==(1,2,44100,176400,4,16,0)
 a.word(0x17a348,1);a.done=False;a.run(0x116bc4)
 assert [r['header'] for r in a.submissions]==[0x6259fc+i*32 for i in range(4)]
 return a

path=ROOT/'usb-sky-menu/source-safe-scene/validate-voice-ui.py'
code=(ROOT/'usb-sky-menu/source-local/base/scene/validate-voice-ui.py').read_text()
ns={'__file__':str(path)};exec(compile(code[:code.index('\ncases=[]')],str(path),'exec'),ns)
PRODUCTION='--production' in sys.argv
DLL=ROOT/'usb-sky-menu/GMarket-v2-candidate/AzeraScene.dll' if PRODUCTION else HERE/'candidate/AzeraScene.dll'
ns['ns']['animated_runtime'].DLL=DLL
ELF=ROOT/'usb-sky-menu/source-local/scene/build/collector.elf' if PRODUCTION else HERE/'scene/build/collector.elf'
with ELF.open('rb') as f:
 e=ELFFile(f);ns['symbols']={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}

class MusicUI(ns['VoiceUI']):
 def __init__(self,codec=None):
  self.codec=codec;self.read_fault=False;self.position=0;self.position_type=4;self.position_error=False
  self.race=False;self.read_calls=[];self.module_exists=codec is not None
  super().__init__()
  self.foreground=self.window()['hwnd']
 def hook(self,u,address,size,data):
  name=self.shims[address];a=[u.reg_read(r) for r in ns['ns']['REGS']];ret=None
  if name=='GetFileAttributesW' and (self.wide(a[0]).startswith('\\DiskA3\\GMarket-v2\\') or self.wide(a[0])==r'\DiskB'):ret=0xffffffff
  elif name=='GetModuleHandleW' and self.wide(a[0])=='LibMMCodec.dll':ret=0x85cbf810 if self.module_exists else 0
  elif name=='GetProcAddressW' and self.wide(a[1])=='lmmCodecGetImageWidth':ret=0x1138e0 if self.module_exists else 0
  elif name=='GetProcAddressW' and self.wide(a[1])=='waveOutGetPosition':
   self.shims[0x50df00]='waveOutGetPosition';ret=0x50df00
  elif name=='OpenProcess':
   assert a==[0x10,0,111,a[3]]
   ret=self.handle(['music-process','',0])
  elif name=='waveOutGetPosition':
   assert a[0]==0x3456 and a[2]==16
   self.put(a[1],self.position_type);self.put(a[1]+4,self.position);ret=int(self.position_error)
  elif name=='ReadProcessMemory':
   self.read_calls.append((a[1],a[3]));got=self.words(u.reg_read(UC_ARM_REG_SP),1)[0]
   if self.read_fault:ret=0
   else:
    try:u.mem_write(a[2],bytes(self.codec.u.mem_read(a[1],a[3])));self.put(got,a[3]);ret=1
    except Exception:ret=0
   if self.race and a[1]>=0x720000:self.codec.word(0x6259fc+16,2)
  if ret is not None:
   u.reg_write(UC_ARM_REG_R0,ret);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR));return
  return super().hook(u,address,size,data)
 def invoke(self,name,*args):
  if len(args)>4:self.u.mem_write(0x71f000,struct.pack('<'+'I'*(len(args)-4),*args[4:]))
  return self.call(self.address(name),*args)
 def paint(self):
  # Native bitmap blits overwrite this viewport; discard prior fixture
  # vector commands rather than accumulating obsolete character meshes.
  name='gaze_pose.0' if 'gaze_pose.0' in ns['symbols'] else 'gaze_pose'
  dc=self.words(self.address(name),3)[0]
  if dc in self.dcs:self.dcs[dc]['commands']=[]
  return super().paint()
 def raw(self):return self.words(self.address('music_raw.0' if 'music_raw.0' in ns['symbols'] else 'music_raw'),6)
 def bands(self):return self.words(self.address('music_band.0' if 'music_band.0' in ns['symbols'] else 'music_band'),6)
 def tone(self,freq,rate=44100,channels=2,amplitude=11000,phase=0):
  samples=[round(amplitude*math.sin(2*math.pi*freq*(i+phase)/rate)) for i in range(1024)]
  pcm=[v for n in samples for v in ([n,-n] if channels==2 else [n])]
  self.u.mem_write(0x710000,struct.pack('<'+'h'*len(pcm),*pcm))
  self.invoke('music_analyze',0x710000,1024,rate,channels,self.clock_ms)
  self.invoke('music_animate',self.clock_ms)
 def tick(self,position,authority=0x0a):
  self.position=position;self.authority=authority;self.put(self.address('controller_authority'),authority)
  self.clock_ms+=120;self.advance(7)

cases=[];codec=original_codec()
cases.append({'case':'Original ARM creates PCM stereo 44100Hz16-bit device0 and queues four 0x4800-byte headers in order','passed':True})
x=MusicUI(codec);x.clock_ms=3000;x.tick(128)
assert x.word('music_verified')==1 and x.word('music_available')==1
assert max(range(6),key=lambda i:x.raw()[i])==0
assert 'music_nod' not in ns['symbols']
assert bytes(x.u.mem_read(x.address('music_pcm'),4096))==bytes(codec.u.mem_read(0x720000+128,4096))
cases.append({'case':'ARM observer copies exact current internal original playback samples; opposite stereo phase retains bass response','passed':True})
x.tick(0x4800-1024)
expected=bytes(codec.u.mem_read(0x720000+0x4800-1024,1024))+bytes(codec.u.mem_read(0x724800,3072))
assert bytes(x.u.mem_read(x.address('music_pcm'),4096))==expected
cases.append({'case':'Snapshot crossing queued header boundary preserves exact PCM order','passed':True})
for freq,band in [(110,0),(300,1),(900,2),(2800,3),(6000,4),(10000,5)]:
 x=MusicUI();x.tone(freq);assert max(range(6),key=lambda i:x.raw()[i])==band,(freq,x.raw())
cases.append({'case':'Six frequency bands discriminate 110/300/900/2800/6000/10000Hz using compiled Hann FFT','passed':True})
for rate in (8000,16000,22000,44100,48000):
 for channels in (1,2):
  x=MusicUI();x.tone(110,rate,channels);assert x.raw()[0]>18,(rate,channels,x.raw())
cases.append({'case':'PCM mono/stereo at five rates; stereo channels analyzed independently','passed':True})
x=MusicUI();x.tone(110);assert x.word('music_strum')==0
x=MusicUI();x.tone(900);x.clock_ms+=40;x.invoke('music_animate',x.clock_ms)
assert x.word('music_strum')>0
cases.append({'case':'Midrange onset drives an eased guitar stroke; bass does not drive body motion','passed':True})
x=MusicUI();x.paint()
def character_triangles(ui):
 return [c['points'] for c in ui.commands if c['kind']=='Polygon' and len(c['points'])==3 and
         all(392<=px<632 and 218<=py<438 for px,py in c['points'])]
rest=character_triangles(x);assert len(rest)>100
x.tone(900);x.clock_ms+=40;x.invoke('music_animate',x.clock_ms);x.paint()
stroke=character_triangles(x);assert len(stroke)==len(rest)
from collections import Counter
faces=lambda items:Counter(tuple(tuple(p) for p in triangle) for triangle in items)
changed=len(rest)-sum((faces(rest)&faces(stroke)).values())
assert 12<=changed<=20,changed
head=lambda items:faces([t for t in items if all(py<310 for px,py in t)])
feet=lambda items:faces([t for t in items if all(py>=380 for px,py in t)])
assert head(rest)==head(stroke) and feet(rest)==feet(stroke)
x.clock_ms+=301;x.invoke('music_animate',x.clock_ms);x.paint()
assert character_triangles(x)==rest
nod=[]
for frame in (0,11,22,34,45):
 x.put(x.address('frame'),frame);x.paint();pose=character_triangles(x)
 assert feet(pose)==feet(rest)
 value=x.word('head_nod');nod.append(value if value<0x80000000 else value-0x100000000)
 if frame==11:assert head(pose)!=head(rest)
assert nod[0]==nod[4]==0 and nod[1]>20 and nod[3]<-20,nod
joints=[]
def capture_joint(uc,address,size,data):
 args=[uc.reg_read(r) for r in ns['ns']['REGS']]+list(x.words(uc.reg_read(UC_ARM_REG_SP),2))
 joints.append(tuple(v if v<0x80000000 else v-0x100000000 for v in args))
x.u.hook_add(UC_HOOK_CODE,capture_joint,begin=x.address('kk_forearm'),end=x.address('kk_forearm'))
lengths=[];x.put(x.address('frame'),0);x.put(x.address('music_available'),1)
for blend in (0,64,128,192,256):
 x.put(x.address('music_strum'),blend);x.paint();a=joints[-1]
 assert a[:3]==(-20,7,27),a
 lengths.append(math.sqrt(sum((a[i+3]-a[i])**2 for i in range(3))))
assert max(lengths)-min(lengths)<2,lengths
cases.append({'case':'Fixed-length forearm pivots across strings; independent 1.8-second neck-pivot nod loops without translating the body','passed':True})
x=MusicUI();x.clock_ms=3000;x.tone(900);samples=[]
for elapsed in (0,20,40,60,100,140,180,220,260,300,340,380):
 x.clock_ms=3000+elapsed;x.tone(900);samples.append(x.word('music_strum'))
assert samples[0]==samples[-1]==0 and samples[5]==256,samples
assert samples[:6]==sorted(samples[:6]) and samples[5:]==sorted(samples[5:],reverse=True),samples
x=MusicUI();x.tone(900);x.clock_ms+=180;x.tone(900);before=x.word('music_strum')
x.tone(900,amplitude=22000);assert x.word('music_strum')==before
x.clock_ms+=20;x.tone(900,amplitude=22000);assert before<=x.word('music_strum')<=256
cases.append({'case':'Time-based eased downstroke/return stays bounded, completes at rest and retriggers without a positional jump','passed':True})
x=MusicUI();x.tone(110,amplitude=0);assert x.raw()==(0,)*6 and x.word('music_strum')==0
x.u.mem_write(0x710000,struct.pack('<1024h',*[18000]*1024))
x.invoke('music_analyze',0x710000,1024,44100,1,x.clock_ms);assert x.raw()==(0,)*6
x.tone(900);x.clock_ms+=301;x.invoke('music_animate',x.clock_ms)
assert not x.word('music_available') and x.word('music_strum')==0
cases.append({'case':'Silence/DC offset cause no spectrum strum; stale PCM clears the guitar stroke after300ms','passed':True})
for fault in ('read','flags','position','race','signature','format','module'):
 a=original_codec();x=MusicUI(a);x.clock_ms=3000
 if fault=='read':x.read_fault=True
 if fault=='flags':a.word(0x6259fc+16,2)
 if fault=='position':x.position_error=True
 if fault=='race':x.race=True
 if fault=='signature':a.word(0x1163e8,0)
 if fault=='format':a.word(0x240ca4,192000)
 if fault=='module':x.module_exists=False
 x.tick(128);assert not x.word('music_available'),fault
cases.append({'case':'Read failure, queue flags, cursor error, teardown race, changed codec, invalid format and absent module all fail closed','passed':True})
a=original_codec();x=MusicUI(a);x.clock_ms=3000;x.tick(128)
for _ in range(4):x.tick(128)
assert not x.word('music_available') and x.word('music_strum')==0
cases.append({'case':'Stationary playback cursor (pause) clears spectrum strumming without changing microphone/audio routes','passed':True})
for authority in (-1,1,6,0x12,0x20):
 a=original_codec();x=MusicUI(a);x.clock_ms=3000;x.tick(128,authority)
 assert not x.word('music_available') and not x.read_calls
cases.append({'case':'Radio, satellite, AUX, Bluetooth and unknown source authority cannot be mislabeled as decoder audio','passed':True})
if PRODUCTION:
 for hidden in (True,False):
  a=original_codec();x=MusicUI(a);x.clock_ms=3000
  if hidden:x.window()['visible']=False
  else:x.foreground=42
  x.tick(128);assert not x.read_calls and not x.word('music_available')
 cases.append({'case':'Hidden and non-foreground Homebrew perform no codec sample reads or FFT updates','passed':True})
a=original_codec();mapped_size=len(pefile.PE(str(a.path)).get_memory_mapped_image())
before=bytes(a.u.mem_read(0x100000,mapped_size));x=MusicUI(a);x.clock_ms=3000;x.tick(128);x.paint()
assert before==bytes(a.u.mem_read(0x100000,mapped_size))
assert not any(n in x.fixture_api_calls for n in ('WriteProcessMemory','VirtualProtect'))
cases.append({'case':'No OEM memory write or import hook; snapshot storage is Homebrew owned','passed':True})

# Execute the actual driver Input Mux route setter, recording every write.
p=ROOT/'analysis/firmware/os-extracted/fs/Windows/saf7730wav.dll';pe=pefile.PE(str(p))
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);image=pe.get_memory_mapped_image();u.mem_map(0xc0870000,(len(image)+4095)&~4095);u.mem_write(0xc0870000,image)
u.mem_map(0x700000,0x10000);writes=[];u.hook_add(UC_HOOK_MEM_WRITE,lambda uc,access,address,size,value,data:writes.append((address,size)))
u.hook_add(UC_HOOK_CODE,lambda uc,address,size,data:uc.emu_stop() if address==0x70fff0 else None)
for value,expected in [(0x1002,0),(0x1003,0),(0x1009,0),(0x1001,11)]:
 u.reg_write(UC_ARM_REG_R0,0x701000);u.reg_write(UC_ARM_REG_R1,value);u.reg_write(UC_ARM_REG_LR,0x70fff0)
 u.emu_start(0xc08790a4,0,count=1000);assert u.reg_read(UC_ARM_REG_R0)==expected
assert not writes
cases.append({'case':'Original driver Input Mux setter accepts LineInput/Microphone/CD labels but performs zero writes: no loopback route','passed':True})
report={'passed':True,'method':__doc__,'scene_sha256':hashlib.sha256(DLL.read_bytes()).hexdigest(),
 'codec_sha256':hashlib.sha256((ROOT/'My Device/DiskA/application/AV/LibMMCodec.dll').read_bytes()).hexdigest(),
 'cases':cases,'physical_audio_tested':False,'bluetooth_pcm_available':False,'deployed':False}
target=DLL.parent/'music-spectrum-validation.json' if PRODUCTION else HERE/'spectrum-validation.json'
target.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
