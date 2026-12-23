"""Execute native window keyboard focus/routing with explicit CE input fixtures."""
from pathlib import Path
import contextlib,importlib.util,io,json
HERE=Path(__file__).resolve().parent
spec=importlib.util.spec_from_file_location('redraw',HERE/'validate-redraw-ui.py');base=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(base)
class UI(base.UI):
 def __init__(self,page=3):
  super().__init__(page);self.skipped=tuple(n for n in self.skipped if n!='scene');self.hooks.pop(base.base.symbols['scene']);self.instruction_budget=8000000;self.event(0xf)
 def focus(self):return self.words(base.base.symbols['gm_key_focus'],9)
 def key(self,key,repeat=False):self.event(0x100,key,(1<<30) if repeat else 0)
cases=[]
x=UI();assert x.focus()[1]==13 and x.focus()[3]==0   # 8 Settings tiles (2.0.17: + Radio view) + 5 navigation
x.key(9);assert x.focus()[3]==1 and x.focus()[5:]==(125,74,160,70)
x.key(39);assert x.focus()[5:]==(505,74,160,70)
x.key(40);assert x.focus()[5:]==(505,156,160,70)
x.key(13);assert x.word('gm_page')==19 and x.capture==0
cases.append('Tab focus, spatial arrows and Enter open the painted microphone button')
x=UI();x.key(9);x.key(16);x.key(9);assert x.focus()[5:]==(632,424,144,48);x.event(0x101,16);assert x.focus()[4]==0
x.key(32);assert x.word('gm_page')==4
cases.append('Shift Tab wraps backward and Space activates footer navigation')
x=UI();x.key(9);x.key(13,True);assert x.word('gm_page')==3 and x.focus()[3]==1
x.key(13);assert x.word('gm_page')==18
cases.append('activation autorepeat is ignored')
for event in [(8,0),(6,0),(0x18,0),(0x215,0)]:
 x=UI();x.key(9);x.event(*event);assert x.focus()[3:5]==(0,0)
cases.append('focus loss, deactivation, hide and capture change clear keyboard focus/modifiers')
for hidden in [True,False]:
 x=UI();x.key(9)
 if hidden:x.visible=False
 else:x.front=2
 x.key(13);assert x.word('gm_page')==3 and x.focus()[3]==0
cases.append('background/hidden key events cannot activate controls')
x=UI();x.key(9);x.event(0x201,1,((448<<16)|248));assert x.focus()[3]==0
x.event(0x202,0,((448<<16)|248));assert x.word('gm_page')==1
cases.append('ordinary mouse press/release replaces keyboard focus and retains pen routing')
x=UI();x.key(9);x.set('gm_page',1);x.key(13);assert x.word('gm_page')==1
cases.append('stale page focus cannot activate a previous page target')
x=UI();x.key(9);x.key(39);x.event(0x201,1,((448<<16)|248));x.event(0x202,0,((448<<16)|248));assert x.word('gm_page')==1
for _ in range(4):x.key(9)
assert x.focus()[5:]==(505,156,160,70)
cases.append('new page starts Tab traversal at its first target even when old geometry matches')
x=UI();x.call('gm_key_begin',99)
x.call('gm_key_target',10,20,100,40,0);x.call('gm_key_target',-1,20,100,40,1);assert x.focus()[1]==0
x.call('gm_key_target',10,20,100,40,1);x.call('gm_key_target',10,20,100,40,1);assert x.focus()[1]==1
for i in range(150):x.call('gm_key_target',i,80,30,30,1)
assert x.focus()[1]==128;x.call('gm_key_end')
cases.append('disabled/off-panel/duplicate targets excluded and capacity bounded')
report=dict(passed=True,compiledARM=True,cases=cases,source_sha256=base.base.pins,physicalUSBHIDTested=False,scope='Actual app painting registers enabled targets; native ARM window events traverse/activate them through existing pen input. OS HID driver/physical keyboard not exercised.')
out=HERE/'build/keyboard-tests';out.mkdir(parents=True,exist_ok=True);(out/'ui-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='source_sha256'},indent=2))
