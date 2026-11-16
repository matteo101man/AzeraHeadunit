"""Actual integrated ARM mic UI/worker, with faulting CE capture boundaries."""
from pathlib import Path
import contextlib,importlib.util,io,json,struct
HERE=Path(__file__).resolve().parent
spec=importlib.util.spec_from_file_location('phone_ui',HERE/'validate-phone-ui.py');base=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(base)
class UI(base.UI):
 def __init__(self,fault=None):
  super().__init__();self.instruction_budget=8000000;self.mic_fault=fault;self.events={};self.handle_kind={};self.waits=0;self.prepared=[];self.queued=[];self.wave_started=False;self.last_error=0;self.trace=[];self.wave_calls=[];self.failures={};self.mic_running=False
  self.hooks[base.symbols['gm_factory_owners_absent']]='owners'
 def allocate(self,kind):self.next_handle+=1;self.handle_kind[self.next_handle]=kind;return self.next_handle
 def once(self,name):
  self.failures[name]=self.failures.get(name,0)+1
  return self.mic_fault==name and self.failures[name]==1
 def hook(self,u,pc,size,data):
  name=self.hooks.get(pc)
  if name is None:return
  a=[u.reg_read(r) for r in base.REGS];sp=u.reg_read(base.UC_ARM_REG_SP);r=0
  if name=='owners':r=int(self.mic_fault!='owners' and not(self.mic_fault=='owner-appears' and self.waits>=3))
  elif name=='CreateMutexW':
   n=self.wide(a[2]);kind='owner' if n=='GMarketReplacement-v1-microphone' else 'voice' if n=='Voice_Handler' else 'guard'
   r=self.allocate(kind);self.last_error=183 if kind=='voice' and self.mic_fault=='voice' else 0
  elif name=='CreateEventW':r=self.allocate('stop');self.events[r]=bool(a[2])
  elif name=='EventModify':
   assert a[0] in self.events and a[1] in (2,3);self.events[a[0]]=a[1]==3;r=1
  elif name=='GetLastError':r=self.last_error
  elif name=='SetLastError':self.last_error=a[0]
  elif name=='ReleaseMutex':r=1
  elif name=='WaitForSingleObject':
   h,timeout=a[:2];kind=self.handle_kind.get(h)
   if h in self.jobs:r=258 if self.jobs[h]['result']==259 else 0
   elif kind=='stop':
    if timeout==20:
     self.waits+=1;self.clock+=100
     if self.wave_started and self.queued and not self.events[h] and self.mic_fault!='stall':self.deliver(self.queued.pop(0))
     if self.waits>=(70 if self.mic_fault=='stall' else 10):self.events[h]=True
    r=0 if self.events[h] else 258
   elif kind=='owner':r=258 if self.mic_fault=='exclusive' else 0
   else:r=258 if self.mic_fault=='snapshot-lock' and self.mic_running else 0
  elif name=='Sleep':self.clock+=a[0]
  elif name=='CloseHandle':
   if a[0] in self.jobs and self.mic_fault=='join-close':self.last_error=6;r=0
   else:self.closed.append(a[0]);r=1
  elif name.startswith('waveIn'):
   self.wave_calls.append(name)
   if name=='waveInOpen':
    assert a[1]==0xffffffff and self.words(a[2],5)[1:3]==(16000,32000)
    ctx,flags=self.words(sp,2);assert flags==0x30000 and a[3]==base.symbols['gm_microphone_callback']
    self.capture=ctx;self.put(a[0],500);r=31 if self.once('open') else 0
   elif name=='waveInPrepareHeader':
    assert a[0]==500 and a[2]==32;self.prepared.append(a[1]);self.put(a[1]+16,2);r=31 if self.once('prepare') else 0
   elif name=='waveInAddBuffer':
    assert a[0]==500 and a[2]==32
    if self.mic_fault=='add' and self.wave_started:r=31;self.mic_fault='add-fired'
    else:self.queued.append(a[1]);r=0
   elif name=='waveInStart':self.wave_started=True;r=31 if self.once('start') else 0
   elif name=='waveInReset':self.wave_started=False;self.queued=[];r=31 if self.once('reset') else 0
   elif name=='waveInUnprepareHeader':r=31 if self.once('unprepare') else 0
   elif name=='waveInClose':r=31 if self.once('wave-close') else 0
  else:return super().hook(u,pc,size,data)
  self.ret(r)
 def deliver(self,header):
  address=self.words(header,1)[0];self.u.mem_write(address,struct.pack('<1100h',*([8192,-8192]*550)))
  self.put(header+8,2200);self.put(header+16,3)
  # Fault fixtures model completion state; native proof executes real callbacks.
  self.put(header+36,1)
  slot=self.prepared.index(header)
  self.put(base.symbols['gm_microphone_job']+self.capture_size()+self.processor_size()+self.view_size()+slot*4,self.clock-(300 if self.mic_fault=='stale' else 0))
  self.put(base.symbols['gm_microphone_job']+self.capture_size()+self.processor_size()+self.view_size()+32+slot*4,1)
 def capture_size(self):return 10*4+7*4+8*(32+8+2200)
 def processor_size(self):return 20+44
 def view_size(self):return 28+44
 def run_worker(self):
  h=self.word('gm_microphone_thread');job=self.jobs[h];self.mic_running=True
  job['result']=self.call(job['fn'],job['arg']);self.mic_running=False
  self.call('gm_microphone_poll');return h
cases=[]
x=UI();x.set('gm_page',3);x.touch(550,190);assert x.word('gm_page')==19 and not x.jobs
text=x.paint();assert 'Software input gain: 100%' in text and 'Active: --' in text
for _,left,top,width,height in x.labels:assert 0<=left and 0<=top and left+width<=800 and top+height<=480
for _ in range(30):x.touch(600,337)
assert x.word('gm_microphone_gain')==1024 and not x.jobs
for _ in range(30):x.touch(200,337)
assert x.word('gm_microphone_gain')==64
cases.append('Centered settings, icon controls and bounded gain edits never start capture')
# Android/iPhone microphones stay grayed out until the device is detected (no phone link and
# no USB iPhone in this fixture): tapping them keeps the car microphone and starts nothing.
for tap in (400,590):
 x=UI();x.set('gm_page',19);before=x.word('gm_microphone_source');x.touch(tap,100)
 assert x.word('gm_microphone_source')==before and not x.jobs and not x.word('gm_microphone_thread')
cases.append('Undetected Android and iPhone microphones are grayed out and cannot be selected')
for fault in (None,'owners','exclusive','voice','open','prepare','start','add','reset','unprepare','wave-close','stale','stall','owner-appears','snapshot-lock'):
 x=UI(fault);x.set('gm_page',19);x.touch(400,337);assert x.word('gm_microphone_thread')
 h=x.run_worker();assert x.word('gm_microphone_thread')==0 and h in x.closed
 view=x.words(base.symbols['gm_microphone_view'],18)
 assert view[3]==0 and view[7:]==(0,)*11
 if fault in ('owners','exclusive','voice'):assert 'waveInOpen' not in x.wave_calls
 elif fault=='stale':assert view[6]==0
 elif fault not in ('open','prepare','start'):assert 'waveInClose' in x.wave_calls
 if fault in ('reset','unprepare','wave-close'):assert x.failures[{'reset':'reset','unprepare':'unprepare','wave-close':'wave-close'}[fault]]>=2
 if fault=='stall':assert view[0]==4 and view[1]==1460 and view[6]==0
 if fault=='owner-appears':assert view[1]==170
 cases.append('Worker acquisition, real lease cleanup and terminal join '+str(fault))
x=UI('join-close');x.set('gm_page',19);x.touch(400,337);h=x.run_worker();assert x.word('gm_microphone_thread')==h
before=len(x.jobs);x.touch(400,337);assert len(x.jobs)==before
x.mic_fault=None;x.call('gm_microphone_poll');assert not x.word('gm_microphone_thread')
cases.append('Failed thread-handle cleanup retains owner memory and prevents restart until close succeeds')
# The Android microphone is grayed out (not detected), so tapping it during car capture changes nothing.
x=UI();x.set('gm_page',19);x.touch(400,337);x.touch(400,100)
assert x.word('gm_microphone_source')==1 and not x.word('gm_microphone_closing') and x.word('gm_microphone_thread')
cases.append('An undetected phone microphone cannot interrupt a running car-microphone capture')
for mode in ('back','footer','shutdown'):
 x=UI();x.set('gm_page',19);x.touch(400,337)
 if mode=='back':x.touch(400,396);assert x.word('gm_page')==3
 elif mode=='footer':x.touch(90,448);assert x.word('gm_page')==0
 else:x.call('gm_microphone_shutdown')
 assert x.events[x.word('gm_microphone_stop')];x.run_worker()
 if mode=='shutdown':x.call('gm_microphone_poll');assert x.call('gm_microphone_drained') and not x.word('gm_microphone_stop') and not x.word('gm_microphone_guard')
 cases.append('Capture stop and join on '+mode)
report=dict(passed=True,compiledARM=True,cases=cases,source_sha256=base.pins,producerSHA256=base.sha(Path(__file__)),scope='Integrated ARM mic page and worker with fixture wave APIs, descriptor completion state, clock, exclusion and cleanup failures. Native callback/driver/UI proof is separate.',physicalReadiness=False,phoneStreamingValidated=False)
out=HERE/'build/microphone-ui-tests';out.mkdir(exist_ok=True);(out/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k!='source_sha256'},indent=2))
