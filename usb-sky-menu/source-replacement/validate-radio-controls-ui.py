"""Actual ARM page, queue admission and fresh-state guards with CE boundaries."""
from pathlib import Path
import contextlib,importlib.util,io,json,struct
HERE=Path(__file__).resolve().parent
spec=importlib.util.spec_from_file_location('phone_ui',HERE/'validate-phone-ui.py');base=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(base)
class UI(base.UI):
 def __init__(self,ready=True):
  super().__init__();self.set('gm_lock',61);self.set('gm_wake',62);self.call('gm_reset',base.symbols['gm_core'],9);self.set('gm_page',17)
  values=[0]*38;values[0]=3;values[1:6]=[1,1,1,1,1];values[10]=4;values[14:18]=[1,self.clock,1,self.clock];values[21]=0x81;values[22]=9155;values[23:29]=[8750,8770,8790,8810,8830,8850]
  if not ready:values[5]=0
  self.u.mem_write(base.symbols['gm_radio'],struct.pack('<38I',*values));self.call('gm_radio_publish',self.clock)
 def hook(self,u,pc,size,data):
  if self.hooks.get(pc) in ['ReleaseMutex','EventModify']:self.ret(1);return
  super().hook(u,pc,size,data)
 def pop(self):
  if not self.call('gm_pop',base.symbols['gm_core'],0x790000):return None
  return self.words(0x790000,8)
cases=[]
x=UI(False);assert 'Station: --' in x.paint() and x.word('gm_status_present');x.touch(145,178);assert x.pop() is None
cases.append('Unavailable radio displays no station and cannot enqueue a band request')
x=UI();text=x.paint();assert 'FM1 91.55 MHz' in text and all(s in text for s in ['FM1','FM2']) and not any(s in text for s in ['Tune down','Tune up','Seek down','Seek up','Presets','Sources'])
for _,left,top,width,height in x.labels:assert 0<=left and 0<=top and left+width<=800 and top+height<=480
cases.append('All labels/56-pixel radio targets fit 800x480; FM1/FM2 band targets (AM source removed)')
for point,operation,arg in [((595,178),18,0x82),((200,250),4,-1),((590,250),4,1),((200,318),3,-1),((590,318),3,1)]:
 x=UI();x.touch(*point);q=x.pop();assert q and q[5:7]==(operation,arg&0xffffffff),q
 assert x.word('gm_radio_ui_queued')==q[4];assert x.call('gm_runtime_radio_control',3,1)==4
 assert 'FM1 91.55 MHz' in x.paint() and any('waiting for station readback' in d for d in x.status_details())
cases.append('Band/tune/seek taps enqueue typed requests once, retain observed station and reject overlap')
x=UI();x.touch(400,178);assert x.pop() is None
for point in [(205,178),(270,178),(400,250),(200,214),(590,284),(20,178),(780,178)]:x.touch(*point)  # FM1 is the current band
assert x.pop() is None
cases.append('Same-band selection and target gaps/edges enqueue no hardware command')
x=UI();x.clock+=3001;assert 'Station: --' in x.paint() and x.word('gm_status_present');x.touch(145,178);assert x.pop() is None
cases.append('Expired observations disable controls and hide stale frequency')
x=UI();assert x.call('gm_runtime_radio_control',18,0x72)==3 and x.call('gm_runtime_radio_control',4,2)==3
x.set('gm_preset_request',3);assert x.call('gm_runtime_radio_control',18,0x71)==4
cases.append('Invalid bands/directions and an already queued preset are rejected')
x=UI();x.touch(200,385);assert x.word('gm_page')==12;x.set('gm_page',17);x.touch(590,385);assert x.word('gm_page')==1
x.touch(200,108);assert x.word('gm_page')==17  # Sources hub: FM / HD tile
x=UI();x.set('gm_page',12);x.set('gm_presets_store',1);x.put(base.symbols['gm_radio']+23*4,0);x.paint();x.touch(205,129)
assert x.word('gm_preset_request') and not x.word('gm_status_modal')
cases.append('Presets/Sources navigation and radio source entry route to the actual pages')
report=dict(passed=True,compiledARM=True,cases=cases,source_sha256=base.pins,producerSHA256=base.sha(Path(__file__)),fixtureELFSHA256=base.sha(base.BUILD/'collector.elf'),scope='Actual ARM page and radio queue admission; CE drawing/locks/clock are fixtures. Native original-ROM tuner-peer proof is separate.')
out=HERE/'build/radio-controls-tests';out.mkdir(exist_ok=True);(out/'ui-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='source_sha256'},indent=2))
