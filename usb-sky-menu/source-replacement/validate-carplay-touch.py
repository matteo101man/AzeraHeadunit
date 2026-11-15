"""Actual ARM UI: bounded local contacts, capture ownership and cache leases."""
from pathlib import Path
import contextlib,importlib.util,io,json,struct
HERE=Path(__file__).resolve().parent
spec=importlib.util.spec_from_file_location('carplay_ui',HERE/'validate-carplay-ui.py');base=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(base)
symbols=base.symbols;job=symbols['gm_carplay_touch']
class TouchUI(base.UI):
 def __init__(self):
  super().__init__();self.capture=0;self.touch_busy=False;self.release_fail=False;self.blits=0
  self.set('app',77);self.set('gm_page',20);self.set('gm_carplay_visible',1);self.set('gm_carplay_valid',1)
  m=self.shared();m[6]=4;m[9]=71;self.u.mem_write(symbols['gm_carplay_view'],struct.pack('<32I',*m))
  frame=[0x46565a41,1,768128,71,71,1,self.clock,800,480,1600,768000,1,1,1,self.clock,100,60,600,360]+[0]*13
  self.u.mem_write(symbols['gm_carplay_video_present'],struct.pack('<32I',*frame));self.set('gm_carplay_video_presented',1);self.set('gm_carplay_video_validated',self.clock)
  self.put(job,603);self.u.mem_write(job+68,struct.pack('<9I',71,71,1,800,480,100,60,600,360));self.put(job+376,1);self.set('gm_carplay_touch_thread',999)
 def hook(self,u,pc,size,data):
  name=self.hooks.get(pc);a=[u.reg_read(r) for r in base.base.REGS]
  if name=='GetForegroundWindow':return self.ret(77)
  if name=='IsWindowVisible':return self.ret(int(a[0]==77))
  if name=='GetCapture':return self.ret(self.capture)
  if name=='SetCapture':old=self.capture;self.capture=a[0];return self.ret(old)
  if name=='ReleaseCapture':self.capture=0;return self.ret(1)
  if name=='WaitForSingleObject' and a[0]==603:assert a[1]==0;return self.ret(258 if self.touch_busy else 0)
  if name=='ReleaseMutex' and a[0]==603:return self.ret(int(not self.release_fail))
  if name=='StretchBlt':self.blits+=1;return self.ret(1)
  return super().hook(u,pc,size,data)
 def queue(self,m,x=200,y=120):return self.call('gm_carplay_touch_queue',m,int(m!=0x202),x|(y<<16))
 def event(self,m,x=200,y=120):return self.call('gm_carplay_touch_event',77,m,int(m!=0x202),x|(y<<16))
 def count(self):return self.words(job+364,1)[0]
checks=[]
x=TouchUI();assert x.queue(0x201) and x.queue(0x200,300,180) and x.queue(0x200,450,250) and x.count()==2;assert x.words(job+104+16,4)[:3]==(0x200,1,450|(250<<16));assert x.queue(0x202) and x.count()==3
x=TouchUI()
for i in range(16):assert x.queue(0x201 if i%2==0 else 0x202)
assert not x.queue(0x201) and x.count()==16 and x.words(job+380,1)[0]>0
checks.append('local contact queue bounds memory at sixteen entries, coalesces adjacent moves, and reserves cancellation when full')
x=TouchUI();x.touch_busy=True;assert not x.queue(0x201) and x.words(job+380,1)[0]==1 and x.count()==0
x=TouchUI();x.release_fail=True;assert not x.queue(0x201) and x.word('gm_carplay_touch_locked');x.release_fail=False;assert x.call('gm_carplay_touch_unlock') and not x.word('gm_carplay_touch_locked')
checks.append('contended UI locks never wait; failed releases retain ownership and dropped contacts request cancellation')
x=TouchUI();x.capture=77;x.call('gm_carplay_touch_stop');assert x.capture==77
x=TouchUI();assert x.event(0x201) and x.capture==77 and x.word('gm_carplay_touch_contact');assert x.event(0x200,790,470) and x.event(0x202,400,448) and not x.capture and x.word('gm_page')==20
x=TouchUI();assert x.event(0x201);x.call('gm_carplay_touch_event',77,8,0,0);assert not x.capture and not x.word('gm_carplay_touch_contact') and x.words(job+380,1)[0]==1
x=TouchUI();x.clock+=1500;assert x.event(0x201) and not x.capture and not x.count()
checks.append('capture belongs only to projection contacts; outside drags and footer releases stay in that gesture, focus loss cancels, stale frames reject new input')
x=TouchUI();x.set('gm_carplay_video_thread',998);x.set('gm_carplay_video_selected',1);x.set('gm_carplay_video_pixels',1);x.set('gm_carplay_video_dc',98);x.set('gm_carplay_video_sequence',1);x.set('gm_carplay_video_revision',1)
stamp=x.word('gm_carplay_video_validated');assert x.call('gm_carplay_video_cached_draw',1) and x.blits==1 and x.word('gm_carplay_video_validated')==stamp;x.set('gm_carplay_video_locked',1);assert not x.call('gm_carplay_video_cached_draw',1);x.set('gm_carplay_video_locked',0);x.put(symbols['gm_carplay_video']+12,1);assert not x.call('gm_carplay_video_cached_draw',1);x.put(symbols['gm_carplay_video']+12,0);x.clock+=1500;assert not x.call('gm_carplay_video_cached_draw',1) and x.blits==1
checks.append('handoff contention can redraw only an already owned image within its existing lease; cached drawing never refreshes freshness')
report=dict(passed=True,compiledARM=True,groups=len(checks),checks=checks,producerSHA256=base.base.sha(Path(__file__)),baseValidatorSHA256=base.base.sha(HERE/'validate-carplay-ui.py'),source_sha256=base.base.pins,fixtureELFSHA256=base.base.sha(base.base.BUILD/'collector.elf'),nativeOSInThisProof=False,encryptedHIDInThisProof=False)
out=HERE/'build/carplay-touch-tests';out.mkdir(exist_ok=True);(out/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='source_sha256'},indent=2))
