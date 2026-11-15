"""Actual ARM UI navigation -> public screen mailbox worker lifecycle."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
parent=HERE/'validate-carplay-ui.py';code=parent.read_text().split('\ncases=[]',1)[0];exec(compile(code,str(parent),'exec'))
for n in ['screen-control.h','screen-control.c']:assert (HERE/'runtime/carplay'/n).read_bytes()==(ROOT/'carplay-ce'/n).read_bytes()
class Navigation(UI):
 def __init__(self):
  super().__init__();self.screen_address=0x7b0000;self.screen_locked=False;self.screen_acks=True;self.screen_final=True;self.screen_status=200;self.screen_commands=[];self.screen_lock_result=0;self.screen_cleanup_fail=0
  m=[0x53505a41,1,128,71,1,9,self.clock,1,1,1,1,1]+[0]*20;self.spublish(m)
 def sm(self):return list(self.words(self.screen_address,32))
 def spublish(self,m):self.u.mem_write(self.screen_address,struct.pack('<32I',*m))
 def ack(self):
  super().ack();m=self.sm()
  if m[17] and self.screen_acks:
   self.screen_commands.append((m[17],m[18],m[19],m[20],m[21]));m[12:17]=[m[17],7,m[17]+100,0,m[18]];m[17:23]=[0]*6
  if m[13]==7 and self.screen_final:m[13]=0 if self.screen_status==200 else 6;m[15]=self.screen_status
  if m[0]:m[6]=self.clock
  self.spublish(m)
 def hook(self,u,pc,size,data):
  name=self.hooks.get(pc);a=[u.reg_read(r) for r in base.REGS];sp=u.reg_read(base.UC_ARM_REG_SP)
  if name=='CreateMutexW' and a[2] and self.wide(a[2])=='AzeraCarPlay.Screen.Lock.v1':return self.ret(610)
  if name=='CreateFileMappingW' and self.wide(self.words(sp,2)[1])=='AzeraCarPlay.Screen.v1':assert self.words(sp,2)[0]==128;return self.ret(611)
  if name=='MapViewOfFile' and a[0]==611:return self.ret(self.screen_address)
  if name=='WaitForSingleObject' and a[0]==610:
   assert a[1]==0 and not self.screen_locked
   if self.screen_lock_result in [0,0x80]:self.screen_locked=True
   return self.ret(self.screen_lock_result)
  if name=='ReleaseMutex' and a[0]==610:assert self.screen_locked;self.screen_locked=False;return self.ret(1)
  if (name=='UnmapViewOfFile' and a[0]==self.screen_address) or (name=='CloseHandle' and a[0] in [610,611]):
   assert not self.screen_locked
   if self.screen_cleanup_fail:self.screen_cleanup_fail-=1;return self.ret(0)
   return self.ret(1)
  return super().hook(u,pc,size,data)
 def verified(self):
  self.open();m=self.shared();m[6]=4;m[8]=1;m[11]=1;self.publish(m);self.touch(400,330);self.finish()
 def live(self):
  self.verified();self.sfinish();assert self.screen_commands==[(1,4,71,1,9)];self.screen_commands.clear()
  self.set('gm_carplay_video_presented',1);self.u.mem_write(symbols['gm_carplay_video_present'],struct.pack('<32I',0x46565a41,1,128,71,1,1,self.clock,800,480,1600,768000,1,1,1,self.clock,100,60,600,360,*([0]*13)))
 def leave(self):self.touch(95,448);assert self.word('gm_page')==0;self.call('gm_carplay_poll')
 def reopen(self):self.touch(400,448);assert self.word('gm_page')==2;self.touch(585,273);assert self.word('gm_page')==20;self.call('gm_carplay_poll')
 def sfinish(self):
  h=self.word('gm_carplay_screen_thread');assert h;self.jobs[h]['result']=self.call(self.jobs[h]['fn'],0);self.call('gm_carplay_screen_poll');return h
cases=[]
x=Navigation();x.open();assert not x.word('gm_carplay_screen_thread') and not x.screen_commands
x.live();x.leave();assert x.word('gm_carplay_screen_thread') and not x.screen_commands;x.sfinish();assert x.screen_commands==[(2,3,71,1,9)] and x.sm()[9]==1
x.clock+=5000;x.ack();x.reopen();x.sfinish();assert x.screen_commands==[(2,3,71,1,9),(3,4,71,1,9)] and x.sm()[9]==1
cases.append('normal footer leave and Phone/CarPlay reopen queue permanent Take/Untake on a worker, including after pairing status expires; ACK never supplies ownership')
x=Navigation();x.live();x.leave();x.screen_final=False;x.sfinish();assert x.word('gm_carplay_screen_unknown')==2 and len(x.screen_commands)==1
x.reopen();x.clock+=250;x.call('gm_carplay_screen_poll');x.sfinish();assert len(x.screen_commands)==1 and x.word('gm_carplay_screen_unknown')==2
x.screen_final=True;x.ack();x.clock+=250;x.call('gm_carplay_screen_poll');x.sfinish();assert not x.word('gm_carplay_screen_unknown') and x.word('gm_carplay_screen_thread');x.sfinish();assert [c[1] for c in x.screen_commands]==[3,4]
cases.append('rapid reopen preserves the latest intent while a queued request is uncertain; status-only jobs never duplicate it and final correlation releases return')
x=Navigation();x.live();x.leave();x.screen_acks=False;x.sfinish();assert x.word('gm_carplay_screen_unknown')==2 and not x.screen_commands
x.clock+=250;x.call('gm_carplay_screen_poll');x.sfinish();assert not x.screen_commands and x.sm()[17]==2
x.screen_acks=True;x.ack();x.clock+=250;x.call('gm_carplay_screen_poll');x.sfinish();assert len(x.screen_commands)==1 and not x.word('gm_carplay_screen_unknown')
cases.append('a submitted but unconsumed slot remains uncertain through repeated refresh and is never resent under a new sequence')
for field,value in [(3,72),(4,2),(0,0),(1,2),(2,129),(23,1)]:
 x=Navigation();x.live();x.leave();m=x.sm();m[field]=value;x.spublish(m);x.sfinish();assert not x.screen_commands and not x.word('gm_carplay_screen_thread') and x.word('gm_carplay_screen_result')==3
x=Navigation();x.live();x.leave();x.sfinish();x.reopen();m=x.sm();m[5]=10;x.spublish(m);x.sfinish();assert len(x.screen_commands)==1 and x.word('gm_carplay_screen_result')==3
cases.append('malformed, replacement publisher/USB identities and changed paired generation cannot receive stale navigation actions')
for fault in ['exit','wait','close']:
 x=Navigation();x.live();x.leave();h=x.word('gm_carplay_screen_thread');x.jobs[h]['result']=x.call(x.jobs[h]['fn'],0);x.join_fault=fault;x.call('gm_carplay_close');x.call('gm_carplay_screen_poll');assert x.word('gm_carplay_screen_thread')==h and not x.call('gm_carplay_screen_drained')
 x.join_fault=None;x.call('gm_carplay_screen_poll');assert x.call('gm_carplay_screen_drained') and len(x.screen_commands)==1
x=Navigation();x.live();x.leave();x.call('gm_carplay_close');x.sfinish();assert not x.screen_commands and x.call('gm_carplay_screen_drained')
cases.append('shutdown cancels unsent work and retains the worker until exit query, terminal wait and handle close all succeed')
for status in [404,500]:
 x=Navigation();x.live();x.leave();x.screen_status=status;x.sfinish();assert x.word('gm_carplay_screen_result')==6 and not x.word('gm_carplay_screen_unknown');x.clock+=10000;x.call('gm_carplay_screen_poll');assert len(x.screen_commands)==1 and not x.word('gm_carplay_screen_thread')
x=Navigation();x.live();x.leave();m=x.sm();m[12]=0xffffffff;x.spublish(m);x.sfinish();assert not x.screen_commands and x.word('gm_carplay_screen_result')==4
x=Navigation();x.live();x.leave();x.screen_cleanup_fail=3;x.sfinish();assert len(x.screen_commands)==1 and not x.screen_cleanup_fail and not x.screen_locked
cases.append('rejection and sequence exhaustion do not auto retry; failed view/handle cleanup completes before releasing the job')
x=Navigation();x.live();x.leave();x.screen_lock_result=258;x.sfinish();assert not x.screen_commands
x=Navigation();x.live();x.leave();x.screen_lock_result=0x80;x.sfinish();assert not x.screen_commands and not x.screen_locked
x=Navigation();x.open();x.call('gm_carplay_leave');x.call('gm_carplay_screen_poll');assert not x.word('gm_carplay_screen_thread')
cases.append('contended or abandoned mapping and leaving a nonprojecting pairing page cannot dispatch an implicit request')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,producerSHA256=base.sha(Path(__file__)),baseValidatorSHA256=base.sha(parent),source_sha256=base.pins,fixtureELFSHA256=base.sha(base.BUILD/'collector.elf'),normalNavigationImplemented=True,nativeCETested=False,physicalPhoneTested=False,scope='Actual standalone ARM UI and normal footer/hub routes. Thread, IPC, clock and GDI boundaries mocked. Screen ownership is intentionally never inferred by this fixture; real paired USB navigation proof is separate.')
out=HERE/'build/carplay-navigation-tests';out.mkdir(parents=True,exist_ok=True);(out/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='source_sha256'},indent=2))
