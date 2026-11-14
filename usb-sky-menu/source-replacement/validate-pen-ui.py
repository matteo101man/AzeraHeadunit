"""Execute production ARM pen/window routing, with controlled CE capture APIs."""
from pathlib import Path
import contextlib,importlib.util,io,json
HERE=Path(__file__).resolve().parent
spec=importlib.util.spec_from_file_location('redraw_ui',HERE/'validate-redraw-ui.py');base=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(base)
UI=base.UI
def point(x,y):return ((y&65535)<<16)|(x&65535)
def contact(x,px=248,py=448):x.event(0x201,1,point(px,py))
def release(x,px=248,py=448):x.event(0x202,0,point(px,py))
cases=[]
def check(name,fn):fn();cases.append(name)
def orphan():
 x=UI(14);release(x);assert x.word('gm_page')==14 and x.capture==0
check('orphan release does not navigate',orphan)
def valid():
 x=UI(14);contact(x);assert x.capture==1 and x.word('gm_page')==14
 release(x);assert x.word('gm_page')==1 and x.capture==0
 x.set('gm_page',14);release(x);assert x.word('gm_page')==14
check('complete contact activates once, on release, and releases capture',valid)
for dx,dy in ((12,12),(-12,-12),(0,0)):
 x=UI(14);contact(x);release(x,248+dx,448+dy);assert x.word('gm_page')==1
cases.append('12 px per-axis panel jitter accepted at the boundary')
x=UI(14);contact(x,319,448);release(x,329,448);assert x.word('gm_page')==1
cases.append('release wobble into adjacent navigation target activates the original press point')
for px,py in ((261,448),(248,461),(-1,448),(800,448),(248,-1),(248,480)):
 x=UI(14);contact(x);x.event(0x200,1,point(px,py));release(x);assert x.word('gm_page')==14 and x.capture==0
cases.append('drag beyond jitter, all off-panel edges and drag-return cancel permanently')
for px,py in ((-1,448),(800,448),(248,-1),(248,480)):
 x=UI(14);contact(x,px,py);release(x);assert x.word('gm_page')==14
cases.append('signed outside-panel press cannot arm a later inside release')
for message,w in ((0x1f,0),(8,0),(0x215,0),(6,0),(0x18,0)):
 x=UI(14);contact(x);x.event(message,w,99);release(x);assert x.word('gm_page')==14 and x.capture==0
cases.append('cancel mode, lost focus/capture, deactivation and hide cancel contact')
x=UI(14);contact(x);x.capture=99;release(x);assert x.word('gm_page')==14 and x.capture==99
cases.append('capture stolen by another window is neither used nor released')
x=UI(14);x.capture_failure=True;contact(x);release(x);assert x.word('gm_page')==14
cases.append('capture failure rejects a contact')
for visible,front in ((False,1),(True,99)):
 x=UI(14);x.visible=visible;x.front=front;contact(x);release(x);assert x.word('gm_page')==14
cases.append('hidden/background windows cannot start a contact')
x=UI(14);contact(x);x.front=99;release(x);assert x.word('gm_page')==14 and x.capture==0
cases.append('background release cannot activate')
x=UI(14);contact(x);x.set('gm_page',6);release(x);assert x.word('gm_page')==6
cases.append('page changes cancel before release')
x=UI(2);contact(x);x.set('bt_menu_open',1);release(x);assert x.word('gm_page')==2
cases.append('Bluetooth menu changes cancel before release')
x=UI(14);contact(x);contact(x);release(x);assert x.word('gm_page')==14
contact(x);release(x);assert x.word('gm_page')==1
cases.append('duplicate down cancels, then next complete contact recovers')
x=UI(14);contact(x);x.event(0x200,0,point(248,448));release(x);assert x.word('gm_page')==14
cases.append('move without held-button flag cancels')
for at,delta,expected in ((10000,3000,1),(10000,3001,14),(0xfffffff0,32,1),(0xfffffff0,3001,14)):
 x=UI(14);x.clock=at;contact(x);x.clock=(at+delta)&0xffffffff;release(x);assert x.word('gm_page')==expected
cases.append('contact timeout and unsigned tick wrap checked at exact boundaries')
x=UI(14);contact(x);x.clock+=3001;x.event(0x113,7);assert x.capture==0;release(x);assert x.word('gm_page')==14
cases.append('periodic polling expires and releases a stale held contact')
report={'passed':True,'compiledARM':True,'cases':cases,'source_sha256':base.base.pins,
        'scope':'Production ARM window/contact routing with controlled CE visibility/capture APIs; physical panel jitter/calibration still unverified'}
out=HERE/'build/pen-tests';out.mkdir(exist_ok=True);(out/'ui-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k!='source_sha256'},indent=2))
