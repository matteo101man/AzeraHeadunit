"""First screen activation executes the production ARM worker without a frame."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
parent=HERE/'validate-carplay-navigation.py'
exec(compile(parent.read_text().split('\ncases=[]',1)[0],str(parent),'exec'))
class Admission(Navigation):
 def __init__(self):
  super().__init__();self.on_sleep=None;self.instruction_budget=16000000
 def hook(self,u,pc,size,data):
  if self.hooks.get(pc)=='Sleep' and self.on_sleep:self.on_sleep(self)
  return super().hook(u,pc,size,data)
 def assert_idle(self):
  for _ in range(3):self.clock+=4000;self.ack();self.call('gm_carplay_screen_poll')
  assert not self.word('gm_carplay_screen_thread')
cases=[]
x=Admission();x.verified();assert not x.word('gm_carplay_video_presented') and x.word('gm_carplay_screen_thread');x.sfinish()
assert x.screen_commands==[(1,4,71,1,9)] and x.sm()[9:11]==[1,1];x.assert_idle()
cases.append('verified first entry sends exactly one permanent Untake before any video; 200 never changes phone ownership')
for empty in [False,True]:
 x=Admission();x.verified();m=x.sm();m[7]=0
 if empty:m=[0]*32
 x.spublish(m);start=x.clock
 def ready(x):
  if x.clock-start>=5000:
   x.on_sleep=None;x.spublish([0x53505a41,1,128,71,1,9,x.clock,1,1,2,2,1]+[0]*20)
 x.on_sleep=ready;x.sfinish();assert x.clock-start>=5000 and x.screen_commands==[(1,4,71,1,9)] and x.sm()[9:11]==[2,2]
cases.append('worker waits for a not-yet-published or unready channel without blocking render, then requests native-owned screen')
for state in ['empty','unready','lock']:
 x=Admission();x.verified();m=x.sm()
 if state=='empty':m=[0]*32
 elif state=='unready':m[7]=0
 else:x.screen_lock_result=258
 x.spublish(m);start=x.clock;x.sfinish();assert x.clock-start==30000 and not x.screen_commands and not x.word('gm_carplay_screen_unknown');x.assert_idle()
cases.append('30-second first-admission deadline covers missing publisher, readiness and lock contention; no background mutation retry')
x=Admission();x.verified();x.leave();x.sfinish();assert not x.screen_commands
if x.word('gm_carplay_screen_thread'):x.sfinish()
assert [c[1] for c in x.screen_commands]==[3]
x.reopen();x.sfinish();assert [c[1] for c in x.screen_commands]==[3,4]
cases.append('leave cancels an unsent initial Untake; rapid return activates again after compensating Take')
x=Admission();x.verified();x.screen_final=False;x.sfinish();assert x.word('gm_carplay_screen_unknown')==1
x.leave();x.clock+=250;x.call('gm_carplay_screen_poll');x.sfinish();assert [c[1] for c in x.screen_commands]==[4]
x.screen_final=True;x.ack();x.clock+=250;x.call('gm_carplay_screen_poll');x.sfinish();assert x.word('gm_carplay_screen_thread');x.sfinish();assert [c[1] for c in x.screen_commands]==[4,3]
cases.append('leaving during uncertain initial submission resolves it read-only before the matching compensating Take')
for field,value in [(0,1),(1,2),(3,72),(4,2),(23,1)]:
 x=Admission();x.verified();m=x.sm();m[field]=value;x.spublish(m);x.sfinish();assert not x.screen_commands and x.word('gm_carplay_screen_result')==3;x.assert_idle()
x=Admission();x.verified();m=x.sm();m[7]=0;x.spublish(m);start=x.clock
def replace(x):
 if x.clock-start>=100:x.on_sleep=None;m=x.sm();m[5]=10;m[7]=1;x.spublish(m)
x.on_sleep=replace;x.sfinish();assert not x.screen_commands and x.word('gm_carplay_screen_result')==3
cases.append('malformed or different publisher, USB epoch or paired generation never receives old activation')
for result in [404,500]:
 x=Admission();x.verified();x.screen_status=result;x.sfinish();assert x.word('gm_carplay_screen_result')==6;x.assert_idle();assert len(x.screen_commands)==1
x=Admission();x.verified();x.call('gm_carplay_close');x.sfinish();assert not x.screen_commands and x.call('gm_carplay_screen_drained')
cases.append('remote rejection does not retry; shutdown cancels initial admission and drains all mapping handles')
# Abandonment is rejected even when the mapping has never been initialized.
x=Admission();x.verified();x.spublish([0]*32);x.screen_lock_result=0x80;x.sfinish();assert not x.screen_commands and x.word('gm_carplay_screen_result')==3 and not x.screen_locked
# A reconnect while the page stays visible gets one new initial activation.
x=Admission();x.verified();x.sfinish();m=x.shared();m[9]=2;x.publish(m);x.touch(400,330);x.finish()
m=x.sm();m[4]=2;m[5]=10;m[12:23]=[0]*11;x.spublish(m);x.call('gm_carplay_screen_poll');assert x.word('gm_carplay_screen_thread');x.sfinish();assert x.screen_commands==[(1,4,71,1,9),(1,4,71,2,10)];x.assert_idle()
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,producerSHA256=base.sha(Path(__file__)),baseValidatorSHA256=base.sha(parent),navigationValidatorSHA256=base.sha(HERE/'validate-carplay-navigation.py'),source_sha256=base.pins,fixtureELFSHA256=base.sha(base.BUILD/'collector.elf'),firstActivationBeforeVideo=True,nativeCETested=False,physicalPhoneTested=False,scope='Production ARM UI admission and navigation, with mocked IPC/thread/clock boundaries; native encrypted peer test is separate.')
out=HERE/'build/carplay-admission-tests';out.mkdir(parents=True,exist_ok=True);(out/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='source_sha256'},indent=2))
