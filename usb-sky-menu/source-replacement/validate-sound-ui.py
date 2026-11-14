"""Actual ARM Sound page, draft-only edits and owned queue admission."""
from pathlib import Path
import contextlib,importlib.util,io,json,struct
HERE=Path(__file__).resolve().parent
spec=importlib.util.spec_from_file_location('phone_ui',HERE/'validate-phone-ui.py');base=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(base)
class UI(base.UI):
 def __init__(self,ready=True):
  super().__init__();self.set('gm_lock',61);self.set('gm_wake',62);self.set('gm_transport_epoch',1);self.call('gm_reset',base.symbols['gm_core'],9)
  self.put(base.symbols['gm_mode']+5*4,1);self.put(base.symbols['gm_radio']+5*4,1)
  self.put(base.symbols['gm_vui_route'],7)
  values=[0]*25;values[0:5]=[2,1,1,1,100];values[5:11]=[17,self.clock,1,1,self.clock,1]
  if not ready:values[3]=0
  self.u.mem_write(base.symbols['gm_sound'],struct.pack('<25I',*values));self.set('gm_page',18);self.call('gm_sound_page_open')
 def hook(self,u,pc,size,data):
  if self.hooks.get(pc) in ['ReleaseMutex','EventModify']:self.ret(1);return
  super().hook(u,pc,size,data)
 def pop(self):
  if not self.call('gm_pop',base.symbols['gm_core'],0x790000):return None
  return self.words(0x790000,8)
cases=[]
x=UI();text=x.paint();assert 'Observed volume: 17 / 63' in text and 'Volume draft: 17' in text
for _,left,top,width,height in x.labels:assert 0<=left and 0<=top and left+width<=800 and top+height<=480
x.touch(650,248);x.touch(650,248);assert x.word('gm_sound_draft')==19 and x.pop() is None and 'Observed volume: 17' in x.paint()
x.touch(400,392);assert x.word('gm_page')==3 and x.pop() is None;x.touch(180,109);assert x.word('gm_page')==18 and x.word('gm_sound_draft')==17
cases.append('Centered page fits 800x480; edits and Back/Cancel do not enqueue or alter observed volume')
x=UI();x.touch(650,248);x.touch(400,248);q=x.pop();assert q and q[5:7]==(5,18)
assert x.word('gm_sound_ui_queued')==q[4] and x.call('gm_runtime_sound_control',6,1)==4 and x.pop() is None
cases.append('Explicit Apply queues one typed volume request and rejects overlap')
x=UI();x.touch(180,324);q=x.pop();assert q and q[5:7]==(6,1)
x=UI();x.put(base.symbols['gm_sound']+8*4,0);x.touch(180,324);q=x.pop();assert q and q[5:7]==(6,0)
cases.append('Mute/unmute uses the current observed state and typed boolean request')
x=UI(False);assert 'Observed volume: --' in x.paint() and x.word('gm_status_present');x.touch(650,248);x.touch(400,248);x.touch(180,324);assert x.pop() is None
x=UI();x.clock+=3001;assert 'Observed volume: --' in x.paint() and x.word('gm_status_present');x.touch(180,324);assert x.pop() is None
cases.append('Missing ownership and expired observations expose no working control or stale volume')
for kind in ['mode','voice','reverse']:
 x=UI()
 if kind=='mode':x.put(base.symbols['gm_mode']+5*4,0)
 if kind=='voice':x.put(base.symbols['gm_vui_route'],2)
 if kind=='reverse':
  x.put(base.symbols['gm_core']+20,32);x.put(base.symbols['gm_core']+52,1)
 assert x.call('gm_runtime_sound_control',5,18)==2,kind
cases.append('Non-radio authority, active voice and observed reverse deny sound mutations')
x=UI();x.touch(590,324);assert x.word('gm_sound_refresh_request')==1 and x.pop() is None
cases.append('Refresh queues only a worker status request, never a volume mutation')
report=dict(passed=True,compiledARM=True,cases=cases,source_sha256=base.pins,producerSHA256=base.sha(Path(__file__)),scope='Actual integrated ARM Sound page and queue guards; CE clock/locks/drawing are fixtures. Native original-ROM proof is separate.')
out=HERE/'build/sound-ui-tests';out.mkdir(exist_ok=True);(out/'ui-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='source_sha256'},indent=2))
