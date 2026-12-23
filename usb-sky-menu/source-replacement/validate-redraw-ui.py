"""Execute production ARM window routing with controlled timer/draw boundaries."""
from pathlib import Path
import contextlib,importlib.util,io,json
HERE=Path(__file__).resolve().parent
spec=importlib.util.spec_from_file_location('phone_ui',HERE/'validate-phone-ui.py');base=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(base)
class UI(base.UI):
 def __init__(self,page):
  super().__init__();self.visible=True;self.front=1;self.capture=0;self.capture_failure=False;self.draws=0;self.paints=0;self.polls={};self.set('app',1);self.set('gm_page',page)
  self.skipped=('gm_cloud_poll','gm_clock_keep_poll','earcon_update','beat_update','voice_poll','beat_available','gm_brightness_poll','gm_storage_poll','gm_files_poll','gm_wifi_poll','gm_runtime_snapshot','gm_dimmer_control_poll','bluetooth_menu_poll','homebrew_foreground_sync','status_update','gaze_update','scene')
  for name in self.skipped:self.hooks[base.symbols[name]]=name
 def hook(self,u,pc,size,data):
  name=self.hooks.get(pc)
  if name is None:return
  if name in self.skipped:
   self.polls[name]=self.polls.get(name,0)+1
   if name=='status_update':self.set('status_polled',self.clock)
   if name=='scene':self.paints+=1
   self.ret(0);return
  if name=='InvalidateRect':self.draws+=1;self.ret(1);return
  if name=='IsWindowVisible':self.ret(int(self.visible));return
  if name=='GetForegroundWindow':self.ret(self.front);return
  if name=='GetCapture':self.ret(self.capture);return
  if name=='SetCapture':
   previous=self.capture
   if not self.capture_failure:self.capture=1
   self.ret(previous);return
  if name=='ReleaseCapture':self.capture=0;self.ret(1);return
  if name=='DefWindowProcW':self.ret(0);return
  if name=='BeginPaint':self.ret(1);return
  if name=='CreateCompatibleDC':self.ret(0);return
  if name=='EndPaint':self.ret(1);return
  super().hook(u,pc,size,data)
 def event(self,message,w=0,l=0):
  before=self.draws;self.call('appproc',1,message,w,l)
  if self.draws>before:self.call('appproc',1,0xf,0,0)
cases=[]
for page,expected in ((14,5),(15,5),(16,5),(0,25)):
 x=UI(page)
 for time in range(40,1001,40):x.clock=10000+time;x.event(0x113,7)
 assert x.draws==x.paints==expected,(page,x.draws,x.paints)
 for worker in ('gm_brightness_poll','gm_storage_poll','gm_files_poll','gm_wifi_poll','gm_cloud_poll','gm_runtime_snapshot','gm_dimmer_control_poll'):
  assert x.polls[worker]==25,(worker,x.polls)
 cases.append({'page':page,'timerTicks':25,'paints':x.paints,'workerPollsEach':25})
x=UI(14);x.clock=10000;x.event(0x113,7);before=x.draws
x.clock=10001;x.event(0x201,1,(448<<16)|248);x.event(0x202,0,(448<<16)|248)
assert x.word('gm_page')==1 and x.draws==before+1
x.event(0x8053);assert x.draws==before+2
cases.append({'case':'tap navigation and queued status paint immediately between static refresh ticks'})
x.visible=False;x.clock=10040;before=x.draws;x.event(0x113,7);assert x.draws==before
x.visible=True;x.clock=10041;x.event(0x113,7);assert x.draws==before+1
cases.append({'case':'worker polls continue while hidden and foreground restoration paints immediately'})
x=UI(14);x.set('tap_active',1);x.set('tap_started',10000)
for time in range(40,1001,40):x.clock=10000+time;x.event(0x113,7)
assert x.paints==13 and x.polls['gm_storage_poll']==25,(x.paints,x.polls)
cases.append({'case':'tap animation runs briefly at 40ms then returns to static cadence without delaying worker polls','paints':x.paints,'workerPollsEach':25})
report={'passed':True,'compiledARM':True,'cases':cases,'source_sha256':base.pins,
        'scope':'Production timer/tap/status/paint routing; CE drawing and component poll boundaries are controlled, not a physical CPU/FPS measurement'}
out=HERE/'build/redraw-tests';out.mkdir(exist_ok=True)
(out/'ui-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='source_sha256'},indent=2))
