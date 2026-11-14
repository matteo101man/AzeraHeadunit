"""Execute icon pixels, action routing and status detail/animation code as ARM."""
from pathlib import Path
import contextlib,hashlib,importlib.util,io,json,struct
HERE=Path(__file__).resolve().parent
spec=importlib.util.spec_from_file_location('phone_ui',HERE/'validate-phone-ui.py');base=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(base)
class UI(base.UI):
 def __init__(self):super().__init__();self.instruction_budget=8000000;self.dibs=[];self.shapes=[];self.polys=[]
 def hook(self,u,pc,size,data):
  name=self.hooks.get(pc)
  if name is None:return
  a=[u.reg_read(r) for r in base.REGS];sp=u.reg_read(base.UC_ARM_REG_SP)
  if name=='GetLocalTime':self.u.mem_write(a[0],struct.pack('<8H',2026,11,5,13,10,0,0,0));self.ret(0);return
  if name=='AlphaBlend':
   tail=self.words(sp,7);ptr,width,height=self.gdi_bitmaps[self.gdi_selected[tail[1]]];pixels=bytes(u.mem_read(ptr,width*height*4))
   assert all(max(pixels[i:i+3])<=pixels[i+3] for i in range(0,len(pixels),4))
   self.dibs.append((a[1],a[2],a[3],tail[0],width,height,hashlib.sha256(pixels).hexdigest()))
  if name=='shape':self.shapes.append((a[2],a[3],*self.words(sp,2)));self.ret(0);return
  if name=='icon_poly':self.polys.append(struct.unpack('<'+'i'*(a[2]*2),u.mem_read(a[1],a[2]*8)));self.ret(0);return
  super().hook(u,pc,size,data)
 def string(self,text):p=0x7a0000;self.u.mem_write(p,(text+'\0').encode('utf-16le'));return p
cases=[]
x=UI()
for size in [32,56]:
 for icon in range(12):x.call('gm_aero_icon',1,icon,300,100,size)
assert len(x.dibs)==24
for left,top,width,height,source_w,source_h,digest in x.dibs:assert (left,top)==(300,100) and width==height and source_w==source_h==(64 if width==56 else 40)
assert len(x.gdi_bitmaps)==24
assert len({d[-1] for d in x.dibs})==24
for args in [(12,0,0,32),(0,0,0,48),(0,790,0,32),(0,0,470,32)]:x.call('gm_aero_icon',1,*args)
assert len(x.dibs)==24
x.call('gm_aero_icon',1,0,300,100,40);assert len(x.gdi_bitmaps)==24
x.call('gm_aero_icon',1,0,300,100,64);assert len(x.gdi_bitmaps)==24
assert x.dibs[-1][2:6]==(64,64,64,64)
x.call('gm_aero_release');assert len(x.gdi_deleted)==48
cases.append('All 24 premultiplied alpha DIBs retain distinct pixels, reuse native caches, reject invalid bounds and release GDI handles')
x=UI();x.set('gm_page',3);text=x.paint();assert text=='Settings' or ('Settings' in text and 'Sound / amplifier' not in text)
assert len(x.dibs)==11 # six illustrated settings tiles and five navigation icons
for point,page in [((180,109),18),((580,109),5),((400,448),2)]:
 y=UI();y.set('gm_page',3);y.touch(*point);assert y.word('gm_page')==page
cases.append('Settings hub and footer render icon-only controls while keeping original touch navigation')
x=UI()
for px,py,expected in [(125,74,0),(284,143,0),(124,100,-1),(285,100,-1),(504,100,-1),(505,74,1),(664,143,1),(665,100,-1),(200,144,-1),(200,156,2)]:
 assert x.call('gm_source_hit',px,py)==(expected&0xffffffff)
cases.append('Compact hub faces and source hit rectangles agree at edges and reject column/row gaps')

x=UI()
for caption in ['Lower','Higher','Apply volume','Mute','Unmute','Refresh status','Back to settings','Play','Pause','Stop']:
 before=len(x.labels);assert x.call('gm_action_caption',1,x.string(caption),30,100,350,60,1)==1 and len(x.labels)==before
assert x.call('gm_action_caption',1,x.string('A network named Error'),30,100,350,60,1)==0
cases.append('Common action captions become glyphs; arbitrary data strings are not treated as actions')
x=UI();x.set('tap_active',1);x.set('tap_x',50);x.set('tap_y',120);x.set('tap_started',x.clock)
values=[]
for age in [0,40,80,120,160,200,240,320,480]:x.clock=10000+age;values.append(x.call('gm_aero_bounce',30,100,350,60))
assert len(set(values))>3 and values[-2:]==[0,0] and x.call('gm_aero_bounce',420,100,350,60)==0
cases.append('Bounce changes only icon offsets for the tapped fixed rectangle and ends without persistent animation')
x=UI();message='Drive unavailable. Error 21'
x.call('gm_status_badge',1,20,x.string(message),372,112,56);first=list(x.polys);x.clock+=320;x.call('gm_status_badge',1,20,x.string(message),372,112,56);assert x.polys[len(first):]!=first
assert x.call('gm_status_tap',400,140)==1 and x.word('gm_status_modal')==1
x.call('gm_status_modal_draw',1);assert message in '\n'.join(t[0] for t in x.labels)
assert x.call('gm_status_tap',400,310)==1 and not x.word('gm_status_modal')
assert not x.packets and not x.jobs
cases.append('Disconnected status animates and opens exact diagnostic text; dismissing it sends no hardware request')
x=UI()
for message in ['Service unavailable','Phone disconnected','Transfer failed. Error 5','Waiting for bridge']:
 x.call('gm_status_label',1,x.string(message),30,100,740,40,20,0,0)
assert x.word('gm_status_present')==4 and not x.labels
cases.append('Unavailable, disconnect, error and waiting status messages become animated detail badges')
report=dict(passed=True,compiledARM=True,cases=cases,source_sha256=base.pins,producerSHA256=base.sha(Path(__file__)),scope='Production ARM icon, glyph and status code; GDI calls and time are explicit fixtures. Native rendering is tested separately.')
out=HERE/'build/aero-ui-tests';out.mkdir(exist_ok=True);(out/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='source_sha256'},indent=2))
