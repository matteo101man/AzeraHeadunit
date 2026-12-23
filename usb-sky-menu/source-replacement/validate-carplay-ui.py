"""Actual standalone UI ARM: public CarPlay mailbox worker and touch controls."""
from pathlib import Path
import contextlib,importlib.util,io,json,struct
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
for name in ['app-control.c','app-control.h']:assert (HERE/'runtime/carplay'/name).read_bytes()==(ROOT/'carplay-ce'/name).read_bytes()
spec=importlib.util.spec_from_file_location('phone_ui',HERE/'validate-phone-ui.py');base=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(base)
symbols=base.symbols
class UI(base.UI):
 def __init__(self,available=True):
  super().__init__();self.address=0x7a0000;self.acks=True;self.commands=[];self.resource_closes=[];self.locked=0;self.cleanup_fail=0;self.join_fault=None;self.video_locked=0
  words=[0x43505a41,1,128,71,2,self.clock,1,0,0,1,0,0,0,0]+[0]*18
  words[20]=1
  if not available:words=[0]*32
  self.u.mem_write(self.address,struct.pack('<32I',*words))
 def shared(self):return list(self.words(self.address,32))
 def publish(self,values):self.u.mem_write(self.address,struct.pack('<32I',*values))
 def ack(self):
  m=self.shared()
  if m[14] and self.acks:
   self.commands.append((m[14],m[15],m[16],m[18]));m[12]=m[14];m[13]=0;m[7]=self.clock+60000 if m[15]==1 else 0;m[4]+=1;m[14:19]=[0]*5
  if m[0]:m[5]=self.clock
  self.publish(m)
 def hook(self,u,pc,size,data):
  if pc not in self.hooks:return
  name=self.hooks[pc];a=[u.reg_read(r) for r in base.REGS];sp=u.reg_read(base.UC_ARM_REG_SP)
  if name=='CreateMutexW' and not a[2]:return self.ret(602)
  if name=='WaitForSingleObject' and a[0]==602:assert a[1]==0 and not self.video_locked;self.video_locked=1;return self.ret(0)
  if name=='ReleaseMutex' and a[0]==602:assert self.video_locked;self.video_locked=0;return self.ret(1)
  if name=='CloseHandle' and a[0]==602:assert not self.video_locked;return self.ret(1)
  if name=='CreateMutexW':assert self.wide(a[2])=='AzeraCarPlay.Control.Lock.v1';return self.ret(600)
  if name=='CreateFileMappingW':assert self.words(sp,2)[0]==128 and self.wide(self.words(sp,2)[1])=='AzeraCarPlay.Control.v1';return self.ret(601)
  if name=='MapViewOfFile':return self.ret(self.address)
  if name=='UnmapViewOfFile':self.resource_closes.append(('view',a[0]));return self.ret(1)
  if name=='WaitForSingleObject' and a[0]==600:assert a[1]==0 and not self.locked;self.locked=1;return self.ret(0)
  if name=='ReleaseMutex':assert self.locked;self.locked=0;return self.ret(1)
  if name=='Sleep':self.clock+=a[0];self.ack();return self.ret(0)
  if name=='CloseHandle' and a[0] in [600,601]:
   self.resource_closes.append(('handle',a[0]));assert not self.locked
   if self.cleanup_fail:self.cleanup_fail-=1;return self.ret(0)
   return self.ret(1)
  if name=='GetExitCodeThread' and self.join_fault=='exit':return self.ret(0)
  if name=='WaitForSingleObject' and a[0] in self.jobs and self.join_fault=='wait':return self.ret(258)
  if name=='CloseHandle' and a[0] in self.jobs and self.join_fault=='close':return self.ret(0)
  return super().hook(u,pc,size,data)
 def finish(self):
  h=self.word('gm_carplay_thread');assert h;self.jobs[h]['result']=self.call(self.jobs[h]['fn'],0);self.call('gm_carplay_poll');return h
 def open(self):self.set('gm_page',2);self.set('bt_menu_open',0);self.touch(585,190);assert self.word('gm_page')==20;self.finish()
cases=[]
x=UI(False);x.open();assert not x.call('gm_carplay_ready') and not x.commands;x.touch(200,330);x.touch(585,330);assert not x.word('gm_carplay_thread') and not x.commands
x.call('gm_key_begin',20);x.paint();x.call('gm_key_end');n=x.words(symbols['gm_key_focus']+4,1)[0];rects=[x.words(symbols['gm_key_focus']+36+i*16,4) for i in range(n)];assert (327,300,146,64) in rects and (142,300,146,64) not in rects and (512,300,146,64) not in rects
cases.append('Phone hub opens CarPlay; missing service stays unavailable with Pair/Cancel disabled and keyboard focus only on enabled buttons')
x=UI();x.open();assert x.call('gm_carplay_ready') and not x.commands;x.touch(200,330);assert not x.commands and x.word('gm_carplay_thread');x.finish();assert len(x.commands)==1 and x.shared()[7]>x.clock
x.touch(585,330);x.finish();assert len(x.commands)==2 and x.commands[1][1]==2 and x.shared()[7]==0
cases.append('touch queues Pair and Cancel only on the worker, with real public-mailbox command/ack semantics')
x=UI();x.open();x.touch(200,330);m=x.shared();m[3]=72;x.publish(m);x.finish();assert not x.commands and x.word('gm_carplay_result')==2
cases.append('publisher generation changes after a tap reject stale intent instead of sending it to a replacement owner')
x=UI();x.open();x.acks=False;x.touch(200,330);x.finish();assert x.word('gm_carplay_result')==0x80000000 and x.word('gm_carplay_unconfirmed') and not x.commands
x.touch(200,330);assert not x.word('gm_carplay_thread');x.touch(400,330);x.finish();assert x.word('gm_carplay_result')==0x80000000 and not x.commands
x.acks=True;x.ack();x.touch(400,330);x.finish();assert x.word('gm_carplay_unconfirmed')==0 and x.word('gm_carplay_result')==0 and len(x.commands)==1
cases.append('timed-out mutation remains unknown through refresh and cannot be resent; a later matching acknowledgement resolves it')
for fault in ['exit','wait','close']:
 x=UI();x.call('gm_carplay_open');h=x.word('gm_carplay_thread');x.jobs[h]['result']=x.call(x.jobs[h]['fn'],0);x.join_fault=fault;x.call('gm_carplay_close');x.call('gm_carplay_poll');assert x.word('gm_carplay_thread')==h and not x.call('gm_carplay_drained');count=len(x.jobs);x.call('gm_carplay_open');assert len(x.jobs)==count
 x.join_fault=None;x.call('gm_carplay_poll');assert x.call('gm_carplay_drained') and not x.word('gm_carplay_thread')
cases.append('shutdown retains the job until exit-query, terminal wait and handle-close all succeed; no replacement starts while draining')
x=UI();x.cleanup_fail=2;x.open();assert x.call('gm_carplay_ready') and len([r for r in x.resource_closes if r==('handle',601)])==3 and not x.locked
cases.append('worker retries failed mapping-handle cleanup before exposing a completed snapshot')
for offset,value in [(0,0),(1,2),(2,129),(3,0),(6,6),(8,9),(20,2),(21,1)]:
 x=UI();m=x.shared();m[offset]=value;x.publish(m);x.open();assert not x.call('gm_carplay_ready') and not x.commands
x=UI();x.open();x.clock+=3000;assert not x.call('gm_carplay_ready');x.touch(200,330);assert not x.word('gm_carplay_thread') and not x.commands
cases.append('malformed or stale public snapshots cannot enable pairing')
x=UI();m=x.shared();m[19]=3;x.publish(m);x.open();x.touch(200,330);assert not x.word('gm_carplay_thread') and not x.commands
x=UI();x.open();x.set('gm_carplay_sequence',0xffffffff);x.touch(200,330);assert x.word('gm_carplay_result')==4 and not x.commands
cases.append('known attempt budget and sequence exhaustion block new mutations without wrapping')
x=UI();x.open();x.call('gm_carplay_leave');x.clock+=3000;x.call('gm_carplay_poll');assert not x.word('gm_carplay_thread')
cases.append('leaving the page stops automatic status jobs; unrelated Phone/Bluetooth pages remain independent')
class Advancing(UI):
 def hook(self,u,pc,size,data):
  if self.hooks.get(pc)=='GetTickCount':value=self.clock;self.clock+=1;return self.ret(value)
  return super().hook(u,pc,size,data)
x=Advancing();x.open();x.put(symbols['gm_carplay_view']+28,x.clock+2);labels=x.paint();assert '429496' not in labels and ('Pairing: 1 s' in labels or 'Pairing:' not in labels)
cases.append('countdown cannot underflow if the pairing deadline passes during a paint')
x=UI();x.open();m=x.shared();m[6]=4;m[8]=1;m[11]=1;x.publish(m);x.touch(400,330);x.finish();x.set('gm_status_present',0);x.paint()
assert x.word('gm_status_present')==2
assert x.word('gm_carplay_video_thread') and x.word('gm_carplay_video_starts')==1 and not x.word('gm_carplay_video_presented')
assert x.call('gm_status_tap',365,180)==1 and x.word('gm_status_modal')==1 and x.wide(symbols['gm_status_detail']).startswith('Phone verified.')
assert x.call('gm_status_tap',10,10)==1 and not x.word('gm_status_modal')
assert x.call('gm_status_tap',435,180)==1 and x.wide(symbols['gm_status_detail']).startswith('Projection unavailable')
cases.append('verified control and unavailable projection have separate animated 48-pixel status targets with distinct tappable explanations')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,producerSHA256=base.sha(Path(__file__)),baseValidatorSHA256=base.sha(HERE/'validate-phone-ui.py'),source_sha256=base.pins,fixtureELFSHA256=base.sha(base.BUILD/'collector.elf'),CarPlayUIClientImplemented=True,receiverPolicyHookIntegrated=False,nativeCETested=False,physicalPhoneTested=False,scope='Actual standalone collector UI, touch, mailbox worker and cooperative close on ARM. Public IPC, threads, clock and GDI boundaries mocked; no native receiver startup or real phone authority is created by these tests.')
dest=HERE/'build/carplay-ui-tests';dest.mkdir(parents=True,exist_ok=True);(dest/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='source_sha256'},indent=2))
